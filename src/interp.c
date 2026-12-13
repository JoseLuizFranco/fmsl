/*
 * interp.c - Interpretador (tree-walking) da FMSL com servidor simulado.
 *
 * O interpretador percorre a AST já validada e anotada pelo semântico.
 * Como um plugin reage a EVENTOS do servidor, a execução é dirigida por um
 * arquivo de cenário (.cen), em que cada linha simula algo no servidor:
 *
 *   entrar Steve                    sair Steve
 *   conversar Steve ola a todos     morrer Steve
 *   quebrar Steve DIAMOND_ORE 10 12 -5
 *   colocar Steve STONE 1 64 1
 *   comando Steve /curar            comando Steve /dar 5
 *   permissao Steve fm.admin        esperar 60      (avança o relógio)
 *
 * A saída é idêntica à do simulador Java (runtime-java), o que permite
 * comparar o interpretador com o código traduzido para a JVM.
 */
#include "interp.h"

#include <ctype.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------ mundo simulado ------------------------------ */
typedef struct {
    char *nome;
    double vida;
    long long nivel;
    const char *mundo;
    double x, y, z;
    bool online;
    char **perms;
    int nperms, capperms;
} JogadorSim;

typedef struct {
    const char *tipo;
    long long x, y, z;
} BlocoSim;

typedef struct {
    Tipo t;
    long long i;
    double d;
    const char *s;
    bool b;
    JogadorSim *j;
    BlocoSim *bl;
} Valor;

typedef struct {
    const char *nome;
    Valor v;
} Var;

static Programa *P;
static Var *vars;                 /* pilha de variáveis (escopos aninhados) */
static int nvars, capvars;
static int base;                  /* início do quadro atual (função/evento) */
static int nglob;                 /* variáveis globais ficam em [0, nglob) */
static JogadorSim **jogadores;
static int njog, capjog;
static bool *cancelado;           /* flag do evento cancelável em execução */
static Valor retorno;
static int profundidade;
static long long *intervalos;
static jmp_buf erro_execucao;

static _Noreturn void falha(Posicao pos, const char *cod, const char *msg) {
    fflush(stdout);
    diag_erro(FASE_EXECUCAO, pos, cod, NULL, "%s", msg);
    longjmp(erro_execucao, 1);
}

/* ------------------------------ valores ------------------------------ */
static Valor v_int(long long i) { Valor v = {0}; v.t = T_INTEIRO; v.i = i; return v; }
static Valor v_dec(double d) { Valor v = {0}; v.t = T_DECIMAL; v.d = d; return v; }
static Valor v_txt(const char *s) { Valor v = {0}; v.t = T_TEXTO; v.s = s; return v; }
static Valor v_log(bool b) { Valor v = {0}; v.t = T_LOGICO; v.b = b; return v; }
static Valor v_vazio(void) { Valor v = {0}; v.t = T_VAZIO; return v; }

static double num(Valor v) { return v.t == T_DECIMAL ? v.d : (double)v.i; }

static Valor converter(Valor v, Tipo destino) {
    if (destino == T_DECIMAL && v.t == T_INTEIRO) return v_dec((double)v.i);
    return v;
}

static Valor padrao(Tipo t) {
    switch (t) {
    case T_INTEIRO: return v_int(0);
    case T_DECIMAL: return v_dec(0);
    case T_TEXTO: return v_txt("");
    case T_LOGICO: return v_log(false);
    default: return v_vazio();
    }
}

/* decimal -> texto: 2 casas, sem zeros à direita (mín. 1 casa): 20.0, 17.5, 3.33 */
static void formatar_decimal(double d, char *buf, size_t n) {
    snprintf(buf, n, "%.2f", d);
    if (strcmp(buf, "-0.00") == 0) strcpy(buf, "0.00");
    size_t t = strlen(buf);
    while (t > 2 && buf[t - 1] == '0' && buf[t - 2] != '.') buf[--t] = '\0';
}

static const char *texto(Valor v) {
    char buf[64];
    switch (v.t) {
    case T_INTEIRO: snprintf(buf, sizeof buf, "%lld", v.i); return xstrdup(buf);
    case T_DECIMAL: formatar_decimal(v.d, buf, sizeof buf); return xstrdup(buf);
    case T_TEXTO: return v.s;
    case T_LOGICO: return v.b ? "verdadeiro" : "falso";
    case T_JOGADOR: return v.j->nome;
    case T_BLOCO: return v.bl->tipo;
    default: return "";
    }
}

/* remove códigos de cor do Minecraft (&a, &l, ...) na saída do simulador */
static const char *sem_cores(const char *s) {
    Buffer b;
    buf_init(&b);
    for (; *s; s++) {
        if (*s == '&' && s[1] && strchr("0123456789abcdefklmnorABCDEFKLMNOR", s[1])) { s++; continue; }
        buf_putc(&b, *s);
    }
    return b.dados;
}

/* ------------------------------ variáveis ------------------------------ */
static Var *achar(const char *nome) {
    for (int i = nvars - 1; i >= base; i--)
        if (strcmp(vars[i].nome, nome) == 0) return &vars[i];
    for (int i = 0; i < nglob; i++)
        if (strcmp(vars[i].nome, nome) == 0) return &vars[i];
    return NULL;   /* impossível após a análise semântica */
}

static void definir(const char *nome, Valor v) {
    Var x = { nome, v };
    VEC_PUSH(vars, nvars, capvars, x);
}

/* ------------------------------ propriedades ------------------------------ */
static Valor ler_propriedade(Valor o, int prop) {
    switch (prop) {
    case PR_J_NOME: return v_txt(o.j->nome);
    case PR_J_VIDA: return v_dec(o.j->vida);
    case PR_J_NIVEL: return v_int(o.j->nivel);
    case PR_J_MUNDO: return v_txt(o.j->mundo);
    case PR_J_X: return v_dec(o.j->x);
    case PR_J_Y: return v_dec(o.j->y);
    case PR_J_Z: return v_dec(o.j->z);
    case PR_B_TIPO: return v_txt(o.bl->tipo);
    case PR_B_X: return v_int(o.bl->x);
    case PR_B_Y: return v_int(o.bl->y);
    case PR_B_Z: return v_int(o.bl->z);
    }
    return v_vazio();
}

static void gravar_propriedade(Valor o, int prop, Valor v) {
    char buf[64];
    if (prop == PR_J_VIDA) {
        double d = num(v);
        o.j->vida = d < 0 ? 0 : d > 20 ? 20 : d;
        formatar_decimal(o.j->vida, buf, sizeof buf);
        printf("[ação] vida de %s definida para %s\n", o.j->nome, buf);
    } else if (prop == PR_J_NIVEL) {
        o.j->nivel = v.i < 0 ? 0 : v.i;
        printf("[ação] nível de %s definido para %lld\n", o.j->nome, o.j->nivel);
    }
}

/* ------------------------------ expressões ------------------------------ */
static Valor avaliar(Expr *e);
typedef enum { NORMAL, RETORNOU } Fluxo;
static Fluxo executar_bloco(Bloco *b);

static bool tem_permissao(JogadorSim *j, const char *perm) {
    for (int i = 0; i < j->nperms; i++)
        if (strcmp(j->perms[i], perm) == 0 || strcmp(j->perms[i], "*") == 0) return true;
    return false;
}

static int online(void) {
    int n = 0;
    for (int i = 0; i < njog; i++) n += jogadores[i]->online;
    return n;
}

static Valor nativa(Expr *e, Valor *a) {
    char x[64], y[64], z[64];
    switch (e->nativa) {
    case NAT_ENVIAR:
        printf("[para %s] %s\n", a[0].j->nome, sem_cores(a[1].s));
        break;
    case NAT_ANUNCIAR:
        printf("[anúncio] %s\n", sem_cores(a[0].s));
        break;
    case NAT_ESCREVER:
        printf("[console] %s\n", sem_cores(a[0].s));
        break;
    case NAT_CURAR:
        a[0].j->vida = 20.0;
        printf("[ação] %s foi curado (vida: 20.0)\n", a[0].j->nome);
        break;
    case NAT_DAR_ITEM:
        printf("[ação] %s recebeu %lldx %s\n", a[0].j->nome, a[2].i, a[1].s);
        break;
    case NAT_TELEPORTAR:
        a[0].j->x = a[1].d;
        a[0].j->y = a[2].d;
        a[0].j->z = a[3].d;
        formatar_decimal(a[1].d, x, sizeof x);
        formatar_decimal(a[2].d, y, sizeof y);
        formatar_decimal(a[3].d, z, sizeof z);
        printf("[ação] %s foi teleportado para (%s, %s, %s)\n", a[0].j->nome, x, y, z);
        break;
    case NAT_TOCAR_SOM:
        printf("[som] %s ouviu %s\n", a[0].j->nome, a[1].s);
        break;
    case NAT_CANCELAR_EVENTO:
        if (cancelado) *cancelado = true;
        printf("[evento cancelado]\n");
        break;
    case NAT_TEM_PERMISSAO:
        return v_log(tem_permissao(a[0].j, a[1].s));
    case NAT_JOGADORES_ONLINE:
        return v_int(online());
    case NAT_TAMANHO: {
        long long n = 0;                       /* conta caracteres UTF-8 */
        for (const unsigned char *p = (const unsigned char *)a[0].s; *p; p++)
            if ((*p & 0xC0) != 0x80) n++;
        return v_int(n);
    }
    }
    return v_vazio();
}

static Valor chamar(Expr *e) {
    Valor nat[4];                    /* nativas têm no máximo 4 parâmetros */
    if (e->nativa >= 0) {
        for (int i = 0; i < e->nargs; i++)
            nat[i] = converter(avaliar(e->args[i]), NATIVAS[e->nativa].params[i]);
        return nativa(e, nat);
    }

    /* argumentos no heap: mantém pequeno o quadro de pilha de cada chamada */
    Valor *args = xmalloc(sizeof(Valor) * (size_t)(e->nargs ? e->nargs : 1));
    for (int i = 0; i < e->nargs; i++) args[i] = avaliar(e->args[i]);
    Funcao *f = e->fn;
    if (++profundidade > 1000) falha(e->pos, "EXE02", "recursão profunda demais (limite: 1000 chamadas)");
    int base_salva = base, n_salvo = nvars;
    bool *cancel_salvo = cancelado;
    base = nvars;
    cancelado = NULL;
    for (int i = 0; i < f->nparams; i++) definir(f->params[i].nome, converter(args[i], f->params[i].tipo));
    free(args);
    retorno = padrao(f->retorno);
    executar_bloco(&f->corpo);
    Valor r = converter(retorno, f->retorno);
    nvars = n_salvo;
    base = base_salva;
    cancelado = cancel_salvo;
    profundidade--;
    return r;
}

static bool iguais(Valor a, Valor b) {
    if (a.t == T_TEXTO) return strcmp(a.s, b.s) == 0;
    if (a.t == T_LOGICO) return a.b == b.b;
    if (a.t == T_DECIMAL || b.t == T_DECIMAL) return num(a) == num(b);
    return a.i == b.i;
}

static Valor binaria(Expr *e) {
    if (e->op == OP_E) return v_log(avaliar(e->a).b && avaliar(e->b).b);   /* curto-circuito */
    if (e->op == OP_OU) return v_log(avaliar(e->a).b || avaliar(e->b).b);

    Valor a = avaliar(e->a), b = avaliar(e->b);
    bool dec = a.t == T_DECIMAL || b.t == T_DECIMAL;
    switch (e->op) {
    case OP_SOMA:
        if (e->tipo == T_TEXTO) {
            Buffer buf;
            buf_init(&buf);
            buf_puts(&buf, texto(a));
            buf_puts(&buf, texto(b));
            return v_txt(buf.dados);
        }
        return dec ? v_dec(num(a) + num(b)) : v_int(a.i + b.i);
    case OP_SUB: return dec ? v_dec(num(a) - num(b)) : v_int(a.i - b.i);
    case OP_MUL: return dec ? v_dec(num(a) * num(b)) : v_int(a.i * b.i);
    case OP_DIV:
        if (num(b) == 0) falha(e->pos, "EXE01", "divisão por zero");
        return dec ? v_dec(num(a) / num(b)) : v_int(a.i / b.i);
    case OP_MOD:
        if (b.i == 0) falha(e->pos, "EXE01", "divisão por zero (resto)");
        return v_int(a.i % b.i);
    case OP_IGUAL: return v_log(iguais(a, b));
    case OP_DIF: return v_log(!iguais(a, b));
    case OP_MENOR: return v_log(dec ? num(a) < num(b) : a.i < b.i);
    case OP_MENOR_IG: return v_log(dec ? num(a) <= num(b) : a.i <= b.i);
    case OP_MAIOR: return v_log(dec ? num(a) > num(b) : a.i > b.i);
    case OP_MAIOR_IG: return v_log(dec ? num(a) >= num(b) : a.i >= b.i);
    default: return v_vazio();
    }
}

static Valor avaliar(Expr *e) {
    switch (e->k) {
    case EX_INTEIRO: return v_int(e->vi);
    case EX_DECIMAL: return v_dec(e->vd);
    case EX_TEXTO: return v_txt(e->vs);
    case EX_LOGICO: return v_log(e->vb);
    case EX_VAR: return achar(e->nome)->v;
    case EX_PROP: return ler_propriedade(avaliar(e->a), e->prop);
    case EX_CHAMADA: return chamar(e);
    case EX_BINARIA: return binaria(e);
    case EX_UNARIA: {
        Valor a = avaliar(e->a);
        if (e->op == OP_NAO) return v_log(!a.b);
        return a.t == T_DECIMAL ? v_dec(-a.d) : v_int(-a.i);
    }
    }
    return v_vazio();
}

/* ------------------------------ instruções ------------------------------ */
static Fluxo executar(Stmt *s) {
    switch (s->k) {
    case ST_DECL:
        definir(s->nome, converter(avaliar(s->valor), s->tipo_decl));
        return NORMAL;
    case ST_ATRIB: {
        Valor v = avaliar(s->valor);
        if (s->alvo->k == EX_VAR) {
            Var *x = achar(s->alvo->nome);
            x->v = converter(v, x->v.t);
        } else {
            gravar_propriedade(avaliar(s->alvo->a), s->alvo->prop, v);
        }
        return NORMAL;
    }
    case ST_CHAMADA:
        chamar(s->valor);
        return NORMAL;
    case ST_SE:
        return executar_bloco(avaliar(s->cond).b ? &s->corpo : &s->senao);
    case ST_ENQUANTO:
        while (avaliar(s->cond).b)
            if (executar_bloco(&s->corpo) == RETORNOU) return RETORNOU;
        return NORMAL;
    case ST_REPITA: {
        long long n = avaliar(s->valor).i;
        for (long long k = 0; k < n; k++)
            if (executar_bloco(&s->corpo) == RETORNOU) return RETORNOU;
        return NORMAL;
    }
    case ST_PARA: {
        long long ini = avaliar(s->valor).i, fim = avaliar(s->cond).i;
        int salvo = nvars;
        definir(s->nome, v_int(ini));
        int idx = nvars - 1;                   /* índice é estável mesmo com realloc */
        while (vars[idx].v.i <= fim) {
            if (executar_bloco(&s->corpo) == RETORNOU) { nvars = salvo; return RETORNOU; }
            vars[idx].v.i++;
        }
        nvars = salvo;
        return NORMAL;
    }
    case ST_RETORNE:
        if (s->valor) retorno = avaliar(s->valor);
        return RETORNOU;
    }
    return NORMAL;
}

static Fluxo executar_bloco(Bloco *b) {
    int salvo = nvars;                         /* variáveis do bloco somem ao sair */
    for (int i = 0; i < b->n; i++) {
        if (executar(b->itens[i]) == RETORNOU) {
            nvars = salvo;
            return RETORNOU;
        }
    }
    nvars = salvo;
    return NORMAL;
}

/* ------------------------------ eventos ------------------------------ */
static void disparar(TipoEvento tipo, JogadorSim *j, BlocoSim *b, const char *msg) {
    for (int i = 0; i < P->neventos; i++) {
        Evento *ev = P->eventos[i];
        if (ev->tipo != tipo) continue;
        bool canc = false;
        int base_salva = base, n_salvo = nvars;
        base = nvars;
        cancelado = &canc;
        Valor vj = {0};
        vj.t = T_JOGADOR;
        vj.j = j;
        definir("jogador", vj);
        if (b) { Valor vb = {0}; vb.t = T_BLOCO; vb.bl = b; definir("bloco", vb); }
        if (msg) definir("mensagem", v_txt(msg));
        executar_bloco(&ev->corpo);
        nvars = n_salvo;
        base = base_salva;
        cancelado = NULL;
        return;
    }
}

static bool converter_argumento(const char *s, Tipo t, Valor *out) {
    char *fim;
    switch (t) {
    case T_INTEIRO: {
        long long v = strtoll(s, &fim, 10);
        if (!*s || *fim) return false;
        *out = v_int(v);
        return true;
    }
    case T_DECIMAL: {
        double v = strtod(s, &fim);
        if (!*s || *fim) return false;
        *out = v_dec(v);
        return true;
    }
    case T_LOGICO:
        if (strcmp(s, "verdadeiro") == 0) { *out = v_log(true); return true; }
        if (strcmp(s, "falso") == 0) { *out = v_log(false); return true; }
        return false;
    default:
        *out = v_txt(xstrdup(s));
        return true;
    }
}

static void executar_comando(JogadorSim *j, const char *nome, char **args, int nargs) {
    Comando *c = NULL;
    for (int i = 0; i < P->ncomandos; i++)
        if (strcmp(P->comandos[i]->nome, nome) == 0) c = P->comandos[i];
    if (!c) {
        printf("[para %s] comando desconhecido: /%s\n", j->nome, nome);
        return;
    }
    if (c->permissao && !tem_permissao(j, c->permissao)) {
        printf("[para %s] você não tem permissão para usar /%s\n", j->nome, nome);
        return;
    }
    Valor vals[64];
    bool ok = nargs == c->nparams;
    for (int i = 0; ok && i < nargs && i < 64; i++) ok = converter_argumento(args[i], c->params[i].tipo, &vals[i]);
    if (!ok) {
        printf("[para %s] uso correto: /%s", j->nome, nome);
        for (int i = 0; i < c->nparams; i++)
            printf(" <%s:%s>", c->params[i].nome, tipo_nome(c->params[i].tipo));
        printf("\n");
        return;
    }
    int base_salva = base, n_salvo = nvars;
    base = nvars;
    Valor vj = {0};
    vj.t = T_JOGADOR;
    vj.j = j;
    definir("jogador", vj);
    for (int i = 0; i < c->nparams; i++) definir(c->params[i].nome, vals[i]);
    executar_bloco(&c->corpo);
    nvars = n_salvo;
    base = base_salva;
}

/* ------------------------------ cenário ------------------------------ */
static JogadorSim *jogador(const char *nome, bool criar) {
    for (int i = 0; i < njog; i++)
        if (strcmp(jogadores[i]->nome, nome) == 0) return jogadores[i];
    if (!criar) return NULL;
    JogadorSim *j = xcalloc(1, sizeof *j);
    j->nome = xstrdup(nome);
    j->vida = 20.0;
    j->mundo = "world";
    j->y = 64.0;
    VEC_PUSH(jogadores, njog, capjog, j);
    return j;
}

static void habilitar(void) {
    if (P->versao) printf("== Plugin %s v%s habilitado ==\n", P->nome, P->versao);
    else printf("== Plugin %s habilitado ==\n", P->nome);
    base = 0;
    for (int i = 0; i < P->nglobais; i++) {
        executar(P->globais[i]);
        nglob = nvars;
    }
    intervalos = xcalloc((size_t)P->ntimers + 1, sizeof *intervalos);
    for (int i = 0; i < P->ntimers; i++) {
        intervalos[i] = avaliar(P->timers[i]->intervalo).i;
        if (intervalos[i] <= 0)
            falha(P->timers[i]->intervalo->pos, "EXE03", "o intervalo de 'a_cada' deve ser maior que zero");
    }
}

static void avancar_tempo(long long segundos) {
    static long long relogio = 0;
    for (long long s = 0; s < segundos; s++) {
        relogio++;
        for (int i = 0; i < P->ntimers; i++) {
            if (relogio % intervalos[i] != 0) continue;
            int base_salva = base;
            base = nvars;
            executar_bloco(&P->timers[i]->corpo);
            base = base_salva;
        }
    }
}

/* separa a linha em palavras; devolve quantas */
static int palavras(char *linha, char **v, int max) {
    int n = 0;
    char *p = linha;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        v[n++] = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = '\0';
    }
    return n;
}

/* resto da linha a partir da palavra de índice k (preserva espaços internos) */
static const char *resto(const char *linha, int k) {
    const char *p = linha;
    for (int i = 0; i < k; i++) {
        while (*p == ' ' || *p == '\t') p++;
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static void cenario_erro(int linha, const char *msg, const char *arg) {
    printf("!! cenário linha %d: %s%s\n", linha, msg, arg ? arg : "");
}

static JogadorSim *online_ou_erro(const char *nome, int nl) {
    JogadorSim *j = jogador(nome, false);
    if (!j || !j->online) {
        cenario_erro(nl, "jogador não está online: ", nome);
        return NULL;
    }
    return j;
}

static bool coordenadas(char **w, long long *x, long long *y, long long *z) {
    char *f1, *f2, *f3;
    *x = strtoll(w[0], &f1, 10);
    *y = strtoll(w[1], &f2, 10);
    *z = strtoll(w[2], &f3, 10);
    return !*f1 && !*f2 && !*f3;
}

static void executar_cenario(char *texto) {
    int nl = 0;
    char *linha = texto;
    while (linha && *linha) {
        char *prox = strchr(linha, '\n');
        if (prox) *prox++ = '\0';
        nl++;
        size_t t = strlen(linha);
        while (t > 0 && (linha[t - 1] == '\r' || linha[t - 1] == ' ' || linha[t - 1] == '\t')) linha[--t] = '\0';
        while (*linha == ' ' || *linha == '\t') linha++;
        if (!*linha || *linha == '#') { linha = prox; continue; }

        char *copia = xstrdup(linha);
        char *w[64] = {0};
        int n = palavras(copia, w, 64);
        const char *cmd = w[0];
        JogadorSim *j;

        if (strcmp(cmd, "entrar") == 0 && n == 2) {
            j = jogador(w[1], true);
            if (j->online) cenario_erro(nl, "jogador já está online: ", w[1]);
            else {
                j->online = true;
                printf(">> %s entrou no servidor\n", j->nome);
                disparar(EV_ENTRAR, j, NULL, NULL);
            }
        } else if (strcmp(cmd, "sair") == 0 && n == 2) {
            if ((j = online_ou_erro(w[1], nl))) {
                printf(">> %s saiu do servidor\n", j->nome);
                disparar(EV_SAIR, j, NULL, NULL);
                j->online = false;
            }
        } else if (strcmp(cmd, "morrer") == 0 && n == 2) {
            if ((j = online_ou_erro(w[1], nl))) {
                printf(">> %s morreu\n", j->nome);
                disparar(EV_MORRER, j, NULL, NULL);
            }
        } else if (strcmp(cmd, "conversar") == 0 && n >= 3) {
            if ((j = online_ou_erro(w[1], nl))) {
                const char *msg = xstrdup(resto(linha, 2));
                printf(">> <%s> %s\n", j->nome, msg);
                disparar(EV_CONVERSAR, j, NULL, msg);
            }
        } else if ((strcmp(cmd, "quebrar") == 0 || strcmp(cmd, "colocar") == 0) && n == 6) {
            BlocoSim *b = xcalloc(1, sizeof *b);
            if (!coordenadas(&w[3], &b->x, &b->y, &b->z)) cenario_erro(nl, "coordenadas inválidas", NULL);
            else if ((j = online_ou_erro(w[1], nl))) {
                bool quebrar = cmd[0] == 'q';
                b->tipo = xstrdup(w[2]);
                printf(">> %s %s %s em (%lld, %lld, %lld)\n", j->nome, quebrar ? "quebrou" : "colocou",
                       b->tipo, b->x, b->y, b->z);
                disparar(quebrar ? EV_QUEBRAR_BLOCO : EV_COLOCAR_BLOCO, j, b, NULL);
            }
        } else if (strcmp(cmd, "comando") == 0 && n >= 3) {
            if ((j = online_ou_erro(w[1], nl))) {
                const char *nome = w[2][0] == '/' ? w[2] + 1 : w[2];
                printf(">> %s executou /%s", j->nome, nome);
                for (int i = 3; i < n; i++) printf(" %s", w[i]);
                printf("\n");
                executar_comando(j, nome, &w[3], n - 3);
            }
        } else if (strcmp(cmd, "permissao") == 0 && n == 3) {
            j = jogador(w[1], true);
            char *perm = xstrdup(w[2]);
            VEC_PUSH(j->perms, j->nperms, j->capperms, perm);
            printf(">> %s recebeu a permissão %s\n", j->nome, perm);
        } else if (strcmp(cmd, "esperar") == 0 && n == 2) {
            char *fim;
            long long s = strtoll(w[1], &fim, 10);
            if (*fim || s < 0) cenario_erro(nl, "tempo inválido: ", w[1]);
            else {
                printf(">> passam %lld segundos\n", s);
                avancar_tempo(s);
            }
        } else {
            cenario_erro(nl, "instrução de cenário inválida: ", linha);
        }
        linha = prox;
    }
}

int interpretar(Programa *prog, const char *cenario) {
    P = prog;
    static char *texto;
    texto = NULL;
    if (cenario) {
        texto = ler_arquivo(cenario);
        if (!texto) {
            fprintf(stderr, "fmc: não foi possível abrir o cenário '%s'\n", cenario);
            return 4;
        }
    }
    if (setjmp(erro_execucao)) return 3;
    habilitar();
    if (texto) executar_cenario(texto);
    printf("== Plugin %s desabilitado ==\n", P->nome);
    return 0;
}
