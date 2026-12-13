/*
 * semantic.c - Passo 3B: análise semântica.
 *
 * Percorre a AST (já sintaticamente correta) verificando o SIGNIFICADO:
 *
 *  REGRA PRINCIPAL 1 - Declaração de variáveis (tabela de símbolos com escopos)
 *    SEM01 uso de variável não declarada
 *    SEM02 declaração duplicada no mesmo escopo (ou que esconde outra)
 *  REGRA PRINCIPAL 2 - Sistema de tipos estático
 *    SEM03 tipo incompatível em declaração/atribuição/repetição
 *    SEM04 operandos incompatíveis com o operador
 *    SEM05 condição de 'se'/'enquanto' que não é logico
 *  Demais regras
 *    SEM06 função desconhecida        SEM07 quantidade de argumentos
 *    SEM08 tipo de argumento          SEM09 evento desconhecido
 *    SEM10 propriedade inexistente    SEM11 propriedade somente leitura
 *    SEM12 atribuição a constante     SEM13 'retorne' inválido
 *    SEM14 função sem retorno garantido
 *    SEM15 código inalcançável após 'retorne'
 *    SEM16 cancelar_evento() em evento não cancelável
 *    SEM17 função sem valor usada em expressão
 *    SEM18 evento/comando/função duplicados
 *    SEM19 valor inválido (intervalo, nome ou parâmetro de comando)
 *
 * Também ANOTA a AST: cada expressão recebe seu tipo (e->tipo), cada
 * chamada aponta para a função/nativa e cada propriedade para sua entrada.
 * O interpretador e o gerador de Java confiam nessas anotações.
 */
#include "semantic.h"

#include <stdarg.h>
#include <string.h>

typedef struct {
    const char *nome;
    Tipo tipo;
    bool constante;
    bool contexto;      /* jogador / bloco / mensagem: somente leitura */
    Posicao pos;
    int nivel;
} Simbolo;

static Programa *prog;
static Simbolo *tabela;
static int nsimb, capsimb, nivel;

/* contexto do corpo sendo analisado */
static const char *ctx_nome;     /* ex.: "quando entrar" */
static bool ctx_funcao;
static Tipo ctx_retorno;
static bool ctx_cancelavel;
static bool ok;

static void erro(Posicao pos, const char *cod, const char *dica, const char *fmt, ...) {
    char msg[768];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    diag_erro(FASE_SEMANTICA, pos, cod, dica, "%s", msg);
    ok = false;
}

/* --------------------- sugestão "você quis dizer ...?" --------------------- */
static int distancia(const char *a, const char *b) {     /* Levenshtein */
    int la = (int)strlen(a), lb = (int)strlen(b);
    if (la > 40 || lb > 40) return 99;
    int d[41][41];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++) {
            int c = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
            if (d[i - 1][j] + 1 < c) c = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < c) c = d[i][j - 1] + 1;
            d[i][j] = c;
        }
    return d[la][lb];
}

static char dica_buf[256];
static const char *sugestao(const char *nome, const char **candidatos, int n, const char *padrao) {
    const char *melhor = NULL;
    int md = 3;
    for (int i = 0; i < n; i++) {
        int dd = distancia(nome, candidatos[i]);
        if (dd < md) { md = dd; melhor = candidatos[i]; }
    }
    if (melhor) {
        snprintf(dica_buf, sizeof dica_buf, "você quis dizer '%s'?", melhor);
        return dica_buf;
    }
    return padrao;
}

/* --------------------------- tabela de símbolos --------------------------- */
static Simbolo *buscar(const char *nome) {
    for (int i = nsimb - 1; i >= 0; i--)
        if (strcmp(tabela[i].nome, nome) == 0) return &tabela[i];
    return NULL;
}

static void declarar(const char *nome, Tipo tipo, bool constante, bool contexto, Posicao pos) {
    Simbolo *s = buscar(nome);
    if (s) {
        if (s->contexto)
            erro(pos, "SEM02", "escolha outro nome", "'%s' já é uma variável de contexto de '%s'",
                 nome, ctx_nome);
        else if (s->nivel == nivel)
            erro(pos, "SEM02", "use outro nome ou remova 'var' para apenas atribuir",
                 "declaração duplicada: '%s' já foi declarada na linha %d", nome, s->pos.linha);
        else
            erro(pos, "SEM02", "FMSL não permite esconder variáveis: escolha outro nome",
                 "'%s' já foi declarada na linha %d (escopo externo)", nome, s->pos.linha);
        return;
    }
    Simbolo novo = { nome, tipo, constante, contexto, pos, nivel };
    VEC_PUSH(tabela, nsimb, capsimb, novo);
}

static void abrir_escopo(void) { nivel++; }
static void fechar_escopo(void) {
    while (nsimb > 0 && tabela[nsimb - 1].nivel == nivel) nsimb--;
    nivel--;
}

/* ------------------------------- tipos ------------------------------- */
static bool numerico(Tipo t) { return t == T_INTEIRO || t == T_DECIMAL; }

/* destino <- origem é permitido?  (inteiro promove para decimal) */
static bool compativel(Tipo destino, Tipo origem) {
    if (destino == T_ERRO || origem == T_ERRO) return true;
    return destino == origem || (destino == T_DECIMAL && origem == T_INTEIRO);
}

static const char *dica_conversao(Tipo destino, Tipo origem) {
    if (destino == T_INTEIRO && origem == T_DECIMAL)
        return "conversão implícita de decimal para inteiro não é permitida (perderia a parte fracionária)";
    if (destino == T_TEXTO && origem != T_TEXTO)
        return "para transformar em texto, concatene: \"\" + valor";
    if (origem == T_TEXTO && numerico(destino))
        return "texto não vira número automaticamente";
    return NULL;
}

/* ------------------------------ expressões ------------------------------ */
static Tipo expr(Expr *e);

static const char *dica_variavel(const char *nome) {
    if (strcmp(nome, "jogador") == 0)
        return "'jogador' só existe dentro de 'quando' e 'comando' (em funções, receba-o como parâmetro)";
    if (strcmp(nome, "bloco") == 0)
        return "'bloco' só existe em 'quando quebrar_bloco' e 'quando colocar_bloco'";
    if (strcmp(nome, "mensagem") == 0)
        return "'mensagem' só existe em 'quando conversar'";
    const char *nomes[256];
    int n = 0;
    for (int i = 0; i < nsimb && n < 256; i++) nomes[n++] = tabela[i].nome;
    return sugestao(nome, nomes, n, "declare antes de usar: var nome: tipo = valor");
}

static Tipo chamada(Expr *e) {
    for (int i = 0; i < e->nargs; i++) expr(e->args[i]);
    int np;
    const Tipo *tipos_param;
    Tipo params_fn[64];
    Tipo retorno;
    const char *assinatura;
    char assin_buf[256];

    Funcao *fn = NULL;
    for (int i = 0; i < prog->nfuncoes; i++)
        if (strcmp(prog->funcoes[i]->nome, e->nome) == 0) fn = prog->funcoes[i];

    if (fn) {
        e->fn = fn;
        np = fn->nparams;
        for (int i = 0; i < np && i < 64; i++) params_fn[i] = fn->params[i].tipo;
        tipos_param = params_fn;
        retorno = fn->retorno;
        snprintf(assin_buf, sizeof assin_buf, "%s(", fn->nome);
        for (int i = 0; i < np; i++)
            snprintf(assin_buf + strlen(assin_buf), sizeof assin_buf - strlen(assin_buf),
                     "%s%s: %s", i ? ", " : "", fn->params[i].nome, tipo_nome(fn->params[i].tipo));
        snprintf(assin_buf + strlen(assin_buf), sizeof assin_buf - strlen(assin_buf), ")");
        assinatura = assin_buf;
    } else {
        int nat = nativa_por_nome(e->nome);
        if (nat < 0) {
            const char *nomes[NAT_QTD + 64];
            int n = 0;
            for (int i = 0; i < NAT_QTD; i++) nomes[n++] = NATIVAS[i].nome;
            for (int i = 0; i < prog->nfuncoes && n < NAT_QTD + 64; i++) nomes[n++] = prog->funcoes[i]->nome;
            erro(e->pos, "SEM06", sugestao(e->nome, nomes, n, "declare-a com: funcao nome(...) ... fim"),
                 "função '%s' não existe", e->nome);
            return T_ERRO;
        }
        e->nativa = nat;
        np = NATIVAS[nat].nparams;
        tipos_param = NATIVAS[nat].params;
        retorno = NATIVAS[nat].retorno;
        assinatura = NATIVAS[nat].assinatura;
        if (nat == NAT_CANCELAR_EVENTO && !ctx_cancelavel)
            erro(e->pos, "SEM16",
                 "eventos canceláveis: conversar, quebrar_bloco e colocar_bloco",
                 "cancelar_evento() não pode ser usado em '%s'", ctx_nome);
    }

    if (e->nargs != np) {
        erro(e->pos, "SEM07", assinatura, "'%s' espera %d argumento%s, mas recebeu %d",
             e->nome, np, np == 1 ? "" : "s", e->nargs);
        return retorno;
    }
    for (int i = 0; i < np; i++) {
        Tipo t = e->args[i]->tipo;
        if (!compativel(tipos_param[i], t))
            erro(e->args[i]->pos, "SEM08", assinatura,
                 "argumento %d de '%s' deveria ser %s, mas é %s", i + 1, e->nome,
                 tipo_nome(tipos_param[i]), tipo_nome(t));
    }
    return retorno;
}

static Tipo binaria(Expr *e) {
    Tipo a = expr(e->a), b = expr(e->b);
    if (a == T_ERRO || b == T_ERRO) return T_ERRO;
    for (int lado = 0; lado < 2; lado++) {
        Tipo t = lado ? b : a;
        if (t == T_VAZIO) {
            erro((lado ? e->b : e->a)->pos, "SEM17", NULL,
                 "esta chamada não produz valor e não pode ser usada em uma expressão");
            return T_ERRO;
        }
    }
    const char *op = op_texto(e->op);
    switch (e->op) {
    case OP_SOMA:
        if (a == T_TEXTO || b == T_TEXTO) {            /* concatenação */
            Tipo outro = a == T_TEXTO ? b : a;
            if (outro == T_JOGADOR || outro == T_BLOCO) {
                erro(e->pos, "SEM04",
                     outro == T_JOGADOR ? "use jogador.nome para obter o nome" : "use bloco.tipo",
                     "não é possível concatenar texto com %s", tipo_nome(outro));
                return T_ERRO;
            }
            return T_TEXTO;
        }
        /* fallthrough */
    case OP_SUB: case OP_MUL: case OP_DIV:
        if (numerico(a) && numerico(b))
            return (a == T_DECIMAL || b == T_DECIMAL) ? T_DECIMAL : T_INTEIRO;
        erro(e->pos, "SEM04", e->op == OP_SOMA ? "'+' soma números ou concatena textos" : NULL,
             "operador '%s' não se aplica a %s e %s", op, tipo_nome(a), tipo_nome(b));
        return T_ERRO;
    case OP_MOD:
        if (a == T_INTEIRO && b == T_INTEIRO) return T_INTEIRO;
        erro(e->pos, "SEM04", "o resto da divisão '%' só é definido para inteiros",
             "operador '%%' não se aplica a %s e %s", tipo_nome(a), tipo_nome(b));
        return T_ERRO;
    case OP_MENOR: case OP_MENOR_IG: case OP_MAIOR: case OP_MAIOR_IG:
        if (numerico(a) && numerico(b)) return T_LOGICO;
        erro(e->pos, "SEM04", "comparações de ordem só valem para números",
             "operador '%s' não se aplica a %s e %s", op, tipo_nome(a), tipo_nome(b));
        return T_ERRO;
    case OP_IGUAL: case OP_DIF:
        if ((numerico(a) && numerico(b)) ||
            (a == b && (a == T_TEXTO || a == T_LOGICO))) return T_LOGICO;
        erro(e->pos, "SEM04",
             a == T_JOGADOR || b == T_JOGADOR ? "compare os nomes: j1.nome == j2.nome" : NULL,
             "não é possível comparar %s com %s usando '%s'", tipo_nome(a), tipo_nome(b), op);
        return T_ERRO;
    case OP_E: case OP_OU:
        if (a == T_LOGICO && b == T_LOGICO) return T_LOGICO;
        erro(e->pos, "SEM04", "'e'/'ou' combinam condições logicas, ex.: x > 0 e y > 0",
             "operador '%s' exige operandos logico, mas recebeu %s e %s", op, tipo_nome(a),
             tipo_nome(b));
        return T_ERRO;
    default:
        return T_ERRO;
    }
}

static Tipo expr_calcular(Expr *e) {
    switch (e->k) {
    case EX_INTEIRO: return T_INTEIRO;
    case EX_DECIMAL: return T_DECIMAL;
    case EX_TEXTO:   return T_TEXTO;
    case EX_LOGICO:  return T_LOGICO;
    case EX_VAR: {
        Simbolo *s = buscar(e->nome);
        if (!s) {
            erro(e->pos, "SEM01", dica_variavel(e->nome), "variável '%s' não foi declarada", e->nome);
            return T_ERRO;
        }
        return s->tipo;
    }
    case EX_PROP: {
        Tipo dono = expr(e->a);
        if (dono == T_ERRO) return T_ERRO;
        if (dono != T_JOGADOR && dono != T_BLOCO) {
            erro(e->pos, "SEM10", "apenas Jogador e Bloco possuem propriedades",
                 "o tipo %s não possui a propriedade '%s'", tipo_nome(dono), e->nome);
            return T_ERRO;
        }
        int p = propriedade_por_nome(dono, e->nome);
        if (p < 0) {
            erro(e->pos, "SEM10",
                 dono == T_JOGADOR ? "propriedades de Jogador: nome, vida, nivel, mundo, x, y, z"
                                   : "propriedades de Bloco: tipo, x, y, z",
                 "%s não possui a propriedade '%s'", tipo_nome(dono), e->nome);
            return T_ERRO;
        }
        e->prop = p;
        return PROPRIEDADES[p].tipo;
    }
    case EX_CHAMADA:
        return chamada(e);
    case EX_BINARIA:
        return binaria(e);
    case EX_UNARIA: {
        Tipo a = expr(e->a);
        if (a == T_ERRO) return T_ERRO;
        if (e->op == OP_NAO) {
            if (a == T_LOGICO) return T_LOGICO;
            erro(e->pos, "SEM04", NULL, "'nao' exige um valor logico, mas recebeu %s", tipo_nome(a));
            return T_ERRO;
        }
        if (numerico(a)) return a;
        erro(e->pos, "SEM04", NULL, "'-' exige um número, mas recebeu %s", tipo_nome(a));
        return T_ERRO;
    }
    }
    return T_ERRO;
}

static Tipo expr(Expr *e) {
    e->tipo = expr_calcular(e);
    return e->tipo;
}

/* expressão que precisa produzir valor */
static Tipo valor(Expr *e) {
    Tipo t = expr(e);
    if (t == T_VAZIO) {
        erro(e->pos, "SEM17", NULL, "'%s' não produz valor e não pode ser usada aqui",
             e->nome ? e->nome : "?");
        return T_ERRO;
    }
    return t;
}

static void condicao(Expr *e, const char *construcao) {
    Tipo t = valor(e);
    if (t != T_ERRO && t != T_LOGICO)
        erro(e->pos, "SEM05", "use uma comparação, por exemplo: x > 0",
             "a condição do '%s' deve ser logico, mas é %s", construcao, tipo_nome(t));
}

/* ------------------------------ instruções ------------------------------ */
static bool bloco(Bloco *b);

/* devolve true se a instrução SEMPRE executa 'retorne' */
static bool instrucao(Stmt *s) {
    switch (s->k) {
    case ST_DECL: {
        Tipo t = valor(s->valor);
        if (!compativel(s->tipo_decl, t))
            erro(s->valor->pos, "SEM03", dica_conversao(s->tipo_decl, t),
                 "tipo incompatível: '%s' é %s, mas o valor atribuído é %s", s->nome,
                 tipo_nome(s->tipo_decl), tipo_nome(t));
        declarar(s->nome, s->tipo_decl, s->constante, false, s->pos);
        return false;
    }
    case ST_ATRIB: {
        Tipo destino;
        const char *nome;
        if (s->alvo->k == EX_VAR) {
            nome = s->alvo->nome;
            Simbolo *sim = buscar(nome);
            if (!sim) {
                erro(s->alvo->pos, "SEM01", dica_variavel(nome), "variável '%s' não foi declarada", nome);
                destino = T_ERRO;
            } else {
                destino = sim->tipo;
                s->alvo->tipo = destino;
                if (sim->constante)
                    erro(s->alvo->pos, "SEM12", "declare com 'var' se o valor precisa mudar",
                         "'%s' é uma constante e não pode receber novo valor", nome);
                else if (sim->contexto)
                    erro(s->alvo->pos, "SEM12", NULL,
                         "'%s' é uma variável de contexto e não pode ser reatribuída", nome);
            }
        } else if (s->alvo->k == EX_PROP) {
            nome = s->alvo->nome;
            destino = expr(s->alvo);
            if (destino != T_ERRO && !PROPRIEDADES[s->alvo->prop].gravavel) {
                erro(s->alvo->pos, "SEM11", "propriedades alteráveis: jogador.vida e jogador.nivel",
                     "a propriedade '%s' é somente leitura", nome);
            }
        } else {
            erro(s->alvo->pos, "SEM03", NULL, "o lado esquerdo de '=' deve ser uma variável");
            return false;
        }
        Tipo t = valor(s->valor);
        if (!compativel(destino, t))
            erro(s->valor->pos, "SEM03", dica_conversao(destino, t),
                 "tipo incompatível: '%s' é %s, mas o valor atribuído é %s", nome,
                 tipo_nome(destino), tipo_nome(t));
        return false;
    }
    case ST_CHAMADA:
        expr(s->valor);
        return false;
    case ST_SE: {
        condicao(s->cond, "se");
        abrir_escopo();
        bool r1 = bloco(&s->corpo);
        fechar_escopo();
        abrir_escopo();
        bool r2 = bloco(&s->senao);
        fechar_escopo();
        return r1 && r2 && s->senao.n > 0;
    }
    case ST_ENQUANTO:
        condicao(s->cond, "enquanto");
        abrir_escopo();
        bloco(&s->corpo);
        fechar_escopo();
        return false;
    case ST_REPITA: {
        Tipo t = valor(s->valor);
        if (t != T_ERRO && t != T_INTEIRO)
            erro(s->valor->pos, "SEM03", NULL,
                 "a quantidade de repetições deve ser inteiro, mas é %s", tipo_nome(t));
        abrir_escopo();
        bloco(&s->corpo);
        fechar_escopo();
        return false;
    }
    case ST_PARA: {
        Tipo a = valor(s->valor), b = valor(s->cond);
        if (a != T_ERRO && a != T_INTEIRO)
            erro(s->valor->pos, "SEM03", NULL, "o início do 'para' deve ser inteiro, mas é %s", tipo_nome(a));
        if (b != T_ERRO && b != T_INTEIRO)
            erro(s->cond->pos, "SEM03", NULL, "o limite do 'para' deve ser inteiro, mas é %s", tipo_nome(b));
        abrir_escopo();
        declarar(s->nome, T_INTEIRO, false, false, s->pos);
        bloco(&s->corpo);
        fechar_escopo();
        return false;
    }
    case ST_RETORNE:
        if (ctx_funcao && ctx_retorno != T_VAZIO) {
            if (!s->valor) {
                erro(s->pos, "SEM13", NULL, "a função deve retornar um valor do tipo %s",
                     tipo_nome(ctx_retorno));
            } else {
                Tipo t = valor(s->valor);
                if (!compativel(ctx_retorno, t))
                    erro(s->valor->pos, "SEM13", dica_conversao(ctx_retorno, t),
                         "a função retorna %s, mas 'retorne' entrega %s", tipo_nome(ctx_retorno),
                         tipo_nome(t));
            }
        } else if (s->valor) {
            valor(s->valor);
            erro(s->valor->pos, "SEM13", "para retornar valor declare o tipo: funcao f(): inteiro",
                 "'retorne' com valor não é permitido em '%s'", ctx_nome);
        }
        return true;
    }
    return false;
}

static bool bloco(Bloco *b) {
    bool retorna = false;
    for (int i = 0; i < b->n; i++) {
        if (retorna) {
            erro(b->itens[i]->pos, "SEM15", "remova as instruções depois de 'retorne'",
                 "código inalcançável: esta instrução vem depois de um 'retorne'");
            break;
        }
        retorna = instrucao(b->itens[i]);
    }
    return retorna;
}

/* ----------------------------- itens de topo ----------------------------- */
static void contexto(const char *nome, bool funcao, Tipo ret, bool cancelavel) {
    ctx_nome = nome;
    ctx_funcao = funcao;
    ctx_retorno = ret;
    ctx_cancelavel = cancelavel;
}

static void declarar_params(const Param *p, int n) {
    for (int i = 0; i < n; i++) declarar(p[i].nome, p[i].tipo, false, false, p[i].pos);
}

static bool nome_comando_valido(const char *s) {
    if (!*s) return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-'))
            return false;
    return true;
}

bool analisar_semantica(Programa *p) {
    prog = p;
    ok = true;
    nsimb = 0;
    nivel = 0;
    char nome_ctx[160];

    /* 1) assinaturas das funções (permite chamar antes de declarar) */
    for (int i = 0; i < p->nfuncoes; i++) {
        Funcao *f = p->funcoes[i];
        if (nativa_por_nome(f->nome) >= 0)
            erro(f->pos, "SEM18", "escolha outro nome", "'%s' é uma função nativa e não pode ser redefinida",
                 f->nome);
        for (int j = 0; j < i; j++)
            if (strcmp(p->funcoes[j]->nome, f->nome) == 0)
                erro(f->pos, "SEM18", NULL, "função '%s' já foi definida na linha %d", f->nome,
                     p->funcoes[j]->pos.linha);
    }

    /* 2) variáveis globais, na ordem em que aparecem */
    contexto("escopo global", false, T_VAZIO, false);
    for (int i = 0; i < p->nglobais; i++) instrucao(p->globais[i]);

    /* 3) corpos de funções, eventos, comandos e temporizadores */
    for (int i = 0; i < p->nfuncoes; i++) {
        Funcao *f = p->funcoes[i];
        snprintf(nome_ctx, sizeof nome_ctx, "funcao %s", f->nome);
        contexto(nome_ctx, true, f->retorno, false);
        abrir_escopo();
        declarar_params(f->params, f->nparams);
        bool retorna = bloco(&f->corpo);
        fechar_escopo();
        if (f->retorno != T_VAZIO && !retorna)
            erro(f->pos, "SEM14", "garanta um 'retorne' em todos os caminhos (inclusive no 'senao')",
                 "a função '%s' pode terminar sem retornar um valor %s", f->nome, tipo_nome(f->retorno));
    }

    for (int i = 0; i < p->neventos; i++) {
        Evento *e = p->eventos[i];
        e->tipo = evento_por_nome(e->nome);
        if (e->tipo == EV_DESCONHECIDO) {
            const char *nomes[EV_QTD];
            for (int k = 0; k < EV_QTD; k++) nomes[k] = EVENTOS[k].nome;
            erro(e->pos_nome, "SEM09",
                 sugestao(e->nome, nomes, EV_QTD,
                          "eventos: entrar, sair, conversar, quebrar_bloco, colocar_bloco, morrer"),
                 "evento desconhecido '%s'", e->nome);
            continue;
        }
        for (int j = 0; j < i; j++)
            if (p->eventos[j]->tipo == e->tipo)
                erro(e->pos, "SEM18", "junte o código em um único bloco 'quando'",
                     "o evento '%s' já foi tratado na linha %d", e->nome, p->eventos[j]->pos.linha);
        const InfoEvento *info = &EVENTOS[e->tipo];
        snprintf(nome_ctx, sizeof nome_ctx, "quando %s", e->nome);
        contexto(nome_ctx, false, T_VAZIO, info->cancelavel);
        abrir_escopo();
        declarar("jogador", T_JOGADOR, true, true, e->pos);
        if (info->tem_bloco) declarar("bloco", T_BLOCO, true, true, e->pos);
        if (info->tem_mensagem) declarar("mensagem", T_TEXTO, true, true, e->pos);
        abrir_escopo();
        bloco(&e->corpo);
        fechar_escopo();
        fechar_escopo();
    }

    for (int i = 0; i < p->ncomandos; i++) {
        Comando *c = p->comandos[i];
        if (!nome_comando_valido(c->nome))
            erro(c->pos_nome, "SEM19", "use letras minúsculas, dígitos, '_' ou '-', sem espaços",
                 "nome de comando inválido: \"%s\"", c->nome);
        for (int j = 0; j < i; j++)
            if (strcmp(p->comandos[j]->nome, c->nome) == 0)
                erro(c->pos_nome, "SEM18", NULL, "o comando '/%s' já foi definido na linha %d",
                     c->nome, p->comandos[j]->pos.linha);
        for (int k = 0; k < c->nparams; k++)
            if (c->params[k].tipo == T_JOGADOR || c->params[k].tipo == T_BLOCO)
                erro(c->params[k].pos, "SEM19", "use inteiro, decimal, texto ou logico",
                     "parâmetro de comando não pode ser do tipo %s", tipo_nome(c->params[k].tipo));
        snprintf(nome_ctx, sizeof nome_ctx, "comando /%s", c->nome);
        contexto(nome_ctx, false, T_VAZIO, false);
        abrir_escopo();
        declarar("jogador", T_JOGADOR, true, true, c->pos);
        declarar_params(c->params, c->nparams);
        abrir_escopo();
        bloco(&c->corpo);
        fechar_escopo();
        fechar_escopo();
    }

    for (int i = 0; i < p->ntimers; i++) {
        Temporizador *t = p->timers[i];
        contexto("a_cada", false, T_VAZIO, false);
        Tipo ti = valor(t->intervalo);
        if (ti != T_ERRO && ti != T_INTEIRO)
            erro(t->intervalo->pos, "SEM03", NULL, "o intervalo de 'a_cada' deve ser inteiro, mas é %s",
                 tipo_nome(ti));
        else if (t->intervalo->k == EX_INTEIRO && t->intervalo->vi <= 0)
            erro(t->intervalo->pos, "SEM19", NULL, "o intervalo de 'a_cada' deve ser maior que zero");
        abrir_escopo();
        bloco(&t->corpo);
        fechar_escopo();
    }
    return ok;
}
