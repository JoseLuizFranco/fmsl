/*
 * ast.c - construtores da AST, tabelas da linguagem e impressão da árvore.
 */
#include "ast.h"

#include <string.h>

/* ----------------------------- eventos ----------------------------- */
const InfoEvento EVENTOS[EV_QTD] = {
    /* nome            tipo              cancel bloco  msg    descrição */
    {"entrar",        EV_ENTRAR,        false, false, false, "jogador entra no servidor"},
    {"sair",          EV_SAIR,          false, false, false, "jogador sai do servidor"},
    {"conversar",     EV_CONVERSAR,     true,  false, true,  "jogador envia mensagem no chat"},
    {"quebrar_bloco", EV_QUEBRAR_BLOCO, true,  true,  false, "jogador quebra um bloco"},
    {"colocar_bloco", EV_COLOCAR_BLOCO, true,  true,  false, "jogador coloca um bloco"},
    {"morrer",        EV_MORRER,        false, false, false, "jogador morre"},
};

TipoEvento evento_por_nome(const char *nome) {
    for (int i = 0; i < EV_QTD; i++)
        if (strcmp(EVENTOS[i].nome, nome) == 0) return EVENTOS[i].tipo;
    return EV_DESCONHECIDO;
}

/* ------------------------- funções nativas ------------------------- */
const InfoNativa NATIVAS[NAT_QTD] = {
    {"enviar",           T_VAZIO,   2, {T_JOGADOR, T_TEXTO},  "enviar(jogador: Jogador, mensagem: texto)"},
    {"anunciar",         T_VAZIO,   1, {T_TEXTO},             "anunciar(mensagem: texto)"},
    {"escrever",         T_VAZIO,   1, {T_TEXTO},             "escrever(mensagem: texto)"},
    {"curar",            T_VAZIO,   1, {T_JOGADOR},           "curar(jogador: Jogador)"},
    {"dar_item",         T_VAZIO,   3, {T_JOGADOR, T_TEXTO, T_INTEIRO},
                                                  "dar_item(jogador: Jogador, item: texto, quantidade: inteiro)"},
    {"teleportar",       T_VAZIO,   4, {T_JOGADOR, T_DECIMAL, T_DECIMAL, T_DECIMAL},
                                                  "teleportar(jogador: Jogador, x: decimal, y: decimal, z: decimal)"},
    {"tocar_som",        T_VAZIO,   2, {T_JOGADOR, T_TEXTO},  "tocar_som(jogador: Jogador, som: texto)"},
    {"cancelar_evento",  T_VAZIO,   0, {0},                   "cancelar_evento()"},
    {"tem_permissao",    T_LOGICO,  2, {T_JOGADOR, T_TEXTO},  "tem_permissao(jogador: Jogador, permissao: texto): logico"},
    {"jogadores_online", T_INTEIRO, 0, {0},                   "jogadores_online(): inteiro"},
    {"tamanho",          T_INTEIRO, 1, {T_TEXTO},             "tamanho(t: texto): inteiro"},
};

int nativa_por_nome(const char *nome) {
    for (int i = 0; i < NAT_QTD; i++)
        if (strcmp(NATIVAS[i].nome, nome) == 0) return i;
    return -1;
}

/* --------------------------- propriedades --------------------------- */
const InfoPropriedade PROPRIEDADES[PR_QTD] = {
    {T_JOGADOR, "nome",  T_TEXTO,   false, "nome",  NULL},
    {T_JOGADOR, "vida",  T_DECIMAL, true,  "vida",  "definirVida"},
    {T_JOGADOR, "nivel", T_INTEIRO, true,  "nivel", "definirNivel"},
    {T_JOGADOR, "mundo", T_TEXTO,   false, "mundo", NULL},
    {T_JOGADOR, "x",     T_DECIMAL, false, "x",     NULL},
    {T_JOGADOR, "y",     T_DECIMAL, false, "y",     NULL},
    {T_JOGADOR, "z",     T_DECIMAL, false, "z",     NULL},
    {T_BLOCO,   "tipo",  T_TEXTO,   false, "tipo",  NULL},
    {T_BLOCO,   "x",     T_INTEIRO, false, "x",     NULL},
    {T_BLOCO,   "y",     T_INTEIRO, false, "y",     NULL},
    {T_BLOCO,   "z",     T_INTEIRO, false, "z",     NULL},
};

int propriedade_por_nome(Tipo dono, const char *nome) {
    for (int i = 0; i < PR_QTD; i++)
        if (PROPRIEDADES[i].dono == dono && strcmp(PROPRIEDADES[i].nome, nome) == 0) return i;
    return -1;
}

/* ------------------------------ utilidades ------------------------------ */
const char *tipo_nome(Tipo t) {
    switch (t) {
    case T_ERRO: return "<erro>";
    case T_VAZIO: return "vazio";
    case T_INTEIRO: return "inteiro";
    case T_DECIMAL: return "decimal";
    case T_TEXTO: return "texto";
    case T_LOGICO: return "logico";
    case T_JOGADOR: return "Jogador";
    case T_BLOCO: return "Bloco";
    }
    return "?";
}

const char *op_texto(Operador op) {
    static const char *t[] = { "+", "-", "*", "/", "%", "==", "!=", "<", "<=", ">", ">=",
                               "e", "ou", "nao", "-" };
    return t[op];
}

Expr *expr_nova(TipoExpr k, Posicao pos) {
    Expr *e = xcalloc(1, sizeof *e);
    e->k = k;
    e->pos = pos;
    e->nativa = -1;
    e->prop = -1;
    return e;
}

Stmt *stmt_novo(TipoStmt k, Posicao pos) {
    Stmt *s = xcalloc(1, sizeof *s);
    s->k = k;
    s->pos = pos;
    return s;
}

/* ------------------------ impressão da árvore ------------------------ */
static void recuo(FILE *out, int n) {
    for (int i = 0; i < n; i++) fputs("│  ", out);
}

static void expr_imprimir(const Expr *e, FILE *out, int nivel);

static void args_imprimir(Expr **args, int n, FILE *out, int nivel) {
    for (int i = 0; i < n; i++) expr_imprimir(args[i], out, nivel);
}

static void expr_imprimir(const Expr *e, FILE *out, int nivel) {
    recuo(out, nivel);
    switch (e->k) {
    case EX_INTEIRO: fprintf(out, "├─ Inteiro %lld\n", e->vi); break;
    case EX_DECIMAL: fprintf(out, "├─ Decimal %g\n", e->vd); break;
    case EX_TEXTO:   fprintf(out, "├─ Texto \"%s\"\n", e->vs); break;
    case EX_LOGICO:  fprintf(out, "├─ Logico %s\n", e->vb ? "verdadeiro" : "falso"); break;
    case EX_VAR:     fprintf(out, "├─ Variavel %s\n", e->nome); break;
    case EX_PROP:
        fprintf(out, "├─ Propriedade .%s\n", e->nome);
        expr_imprimir(e->a, out, nivel + 1);
        break;
    case EX_CHAMADA:
        fprintf(out, "├─ Chamada %s(%d argumento%s)\n", e->nome, e->nargs, e->nargs == 1 ? "" : "s");
        args_imprimir(e->args, e->nargs, out, nivel + 1);
        break;
    case EX_BINARIA:
        fprintf(out, "├─ Binaria '%s'\n", op_texto(e->op));
        expr_imprimir(e->a, out, nivel + 1);
        expr_imprimir(e->b, out, nivel + 1);
        break;
    case EX_UNARIA:
        fprintf(out, "├─ Unaria '%s'\n", op_texto(e->op));
        expr_imprimir(e->a, out, nivel + 1);
        break;
    }
}

static void bloco_imprimir(const Bloco *b, FILE *out, int nivel);

static void stmt_imprimir(const Stmt *s, FILE *out, int nivel) {
    recuo(out, nivel);
    switch (s->k) {
    case ST_DECL:
        fprintf(out, "├─ %s %s: %s\n", s->constante ? "Const" : "Var", s->nome,
                tipo_nome(s->tipo_decl));
        expr_imprimir(s->valor, out, nivel + 1);
        break;
    case ST_ATRIB:
        fprintf(out, "├─ Atribuicao\n");
        expr_imprimir(s->alvo, out, nivel + 1);
        expr_imprimir(s->valor, out, nivel + 1);
        break;
    case ST_CHAMADA:
        fprintf(out, "├─ Instrucao de chamada\n");
        expr_imprimir(s->valor, out, nivel + 1);
        break;
    case ST_SE:
        fprintf(out, "├─ Se\n");
        expr_imprimir(s->cond, out, nivel + 1);
        recuo(out, nivel + 1); fprintf(out, "├─ Entao\n");
        bloco_imprimir(&s->corpo, out, nivel + 2);
        if (s->senao.n) {
            recuo(out, nivel + 1); fprintf(out, "├─ Senao\n");
            bloco_imprimir(&s->senao, out, nivel + 2);
        }
        break;
    case ST_ENQUANTO:
        fprintf(out, "├─ Enquanto\n");
        expr_imprimir(s->cond, out, nivel + 1);
        bloco_imprimir(&s->corpo, out, nivel + 1);
        break;
    case ST_REPITA:
        fprintf(out, "├─ Repita (vezes)\n");
        expr_imprimir(s->valor, out, nivel + 1);
        bloco_imprimir(&s->corpo, out, nivel + 1);
        break;
    case ST_PARA:
        fprintf(out, "├─ Para %s\n", s->nome);
        expr_imprimir(s->valor, out, nivel + 1);
        expr_imprimir(s->cond, out, nivel + 1);
        bloco_imprimir(&s->corpo, out, nivel + 1);
        break;
    case ST_RETORNE:
        fprintf(out, "├─ Retorne\n");
        if (s->valor) expr_imprimir(s->valor, out, nivel + 1);
        break;
    }
}

static void bloco_imprimir(const Bloco *b, FILE *out, int nivel) {
    for (int i = 0; i < b->n; i++) stmt_imprimir(b->itens[i], out, nivel);
}

static void params_imprimir(const Param *p, int n, FILE *out) {
    for (int i = 0; i < n; i++)
        fprintf(out, "%s%s: %s", i ? ", " : "", p[i].nome, tipo_nome(p[i].tipo));
}

void ast_imprimir(const Programa *p, FILE *out) {
    fprintf(out, "Programa (plugin \"%s\"", p->nome);
    if (p->versao) fprintf(out, ", versao \"%s\"", p->versao);
    if (p->autor) fprintf(out, ", autor \"%s\"", p->autor);
    fprintf(out, ")\n");
    for (int i = 0; i < p->nglobais; i++) stmt_imprimir(p->globais[i], out, 0);
    for (int i = 0; i < p->nfuncoes; i++) {
        const Funcao *f = p->funcoes[i];
        fprintf(out, "├─ Funcao %s(", f->nome);
        params_imprimir(f->params, f->nparams, out);
        fprintf(out, "): %s\n", tipo_nome(f->retorno));
        bloco_imprimir(&f->corpo, out, 1);
    }
    for (int i = 0; i < p->neventos; i++) {
        fprintf(out, "├─ Quando %s\n", p->eventos[i]->nome);
        bloco_imprimir(&p->eventos[i]->corpo, out, 1);
    }
    for (int i = 0; i < p->ncomandos; i++) {
        const Comando *c = p->comandos[i];
        fprintf(out, "├─ Comando /%s(", c->nome);
        params_imprimir(c->params, c->nparams, out);
        fprintf(out, ")%s%s\n", c->permissao ? " permissao " : "", c->permissao ? c->permissao : "");
        bloco_imprimir(&c->corpo, out, 1);
    }
    for (int i = 0; i < p->ntimers; i++) {
        fprintf(out, "├─ A cada (segundos)\n");
        expr_imprimir(p->timers[i]->intervalo, out, 1);
        bloco_imprimir(&p->timers[i]->corpo, out, 1);
    }
}
