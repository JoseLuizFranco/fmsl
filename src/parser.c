/*
 * parser.c - Passo 3A: analisador sintático DESCENDENTE RECURSIVO (LL(1)).
 *
 * Cada não-terminal da gramática (GLC) vira uma função C com o mesmo nome.
 * A decisão de qual produção usar é tomada olhando apenas o token atual
 * (às vezes o seguinte), sem retrocesso. O resultado é a AST do programa.
 *
 * Gramática (EBNF resumida; a versão completa está em docs/gramatica.md):
 *
 *   programa      -> cabecalho { item } FIM_ARQUIVO
 *   cabecalho     -> 'plugin' TEXTO [ 'versao' TEXTO ] [ 'autor' TEXTO ]
 *   item          -> declaracao | funcao | evento | comando | temporizador
 *   declaracao    -> ( 'var' | 'const' ) IDENT ':' tipo '=' expressao
 *   funcao        -> 'funcao' IDENT '(' [ params ] ')' [ ':' tipo ] bloco 'fim'
 *   evento        -> 'quando' IDENT bloco 'fim'
 *   comando       -> 'comando' TEXTO [ '(' params ')' ] [ 'descricao' TEXTO ]
 *                    [ 'permissao' TEXTO ] bloco 'fim'
 *   temporizador  -> 'a_cada' expressao 'segundos' bloco 'fim'
 *   bloco         -> { instrucao }
 *   instrucao     -> declaracao | atribuicao | chamada | se | enquanto
 *                  | repita | para | retorne
 *   se            -> 'se' expressao 'entao' bloco
 *                    [ 'senao' ( se_encadeado | bloco 'fim' ) ] ...
 *   expressao     -> ou ;  ou -> e { 'ou' e } ;  e -> negacao { 'e' negacao }
 *   negacao       -> 'nao' negacao | comparacao
 *   comparacao    -> soma [ OP_REL soma ]
 *   soma          -> termo { ('+'|'-') termo }
 *   termo         -> unario { ('*'|'/'|'%') unario }
 *   unario        -> '-' unario | primario
 *   primario      -> literal | IDENT [ '(' [args] ')' ] { '.' IDENT } | '(' expressao ')'
 *
 * Tratamento de erro: no primeiro erro sintático o analisador emite uma
 * mensagem "esperado X, encontrado Y" (com dica) e interrompe (longjmp).
 */
#include "parser.h"

#include <setjmp.h>
#include <string.h>

typedef struct {
    const ListaTokens *tokens;
    int i;
    jmp_buf erro;
} Parser;

/* ------------------------------ utilidades ------------------------------ */
static const Token *atual(Parser *p) { return &p->tokens->itens[p->i]; }
static const Token *espiar(Parser *p, int k) {
    int j = p->i + k;
    if (j >= p->tokens->n) j = p->tokens->n - 1;
    return &p->tokens->itens[j];
}
static bool eh(Parser *p, TipoToken t) { return atual(p)->tipo == t; }
static const Token *avancar(Parser *p) {
    const Token *t = atual(p);
    if (t->tipo != TK_FIM_ARQUIVO) p->i++;
    return t;
}
static bool aceitar(Parser *p, TipoToken t) {
    if (!eh(p, t)) return false;
    avancar(p);
    return true;
}

/* Descrição amigável de um token para mensagens de erro */
static const char *descrever(const Token *t, char *buf, size_t n) {
    switch (t->tipo) {
    case TK_FIM_ARQUIVO: snprintf(buf, n, "o fim do arquivo"); break;
    case TK_IDENT: snprintf(buf, n, "o identificador '%s'", t->lexema); break;
    case TK_INTEIRO: case TK_DECIMAL: snprintf(buf, n, "o número %s", t->lexema); break;
    case TK_TEXTO: snprintf(buf, n, "o texto %s", t->lexema); break;
    default: snprintf(buf, n, "'%s'", t->lexema); break;
    }
    return buf;
}

static const char *simbolo(TipoToken t) {
    switch (t) {
    case TK_IDENT: return "um identificador";
    case TK_TEXTO: return "um texto entre aspas";
    case TK_ABRE_PAR: return "'('";
    case TK_FECHA_PAR: return "')'";
    case TK_DOIS_PONTOS: return "':'";
    case TK_ATRIBUICAO: return "'='";
    case TK_VIRGULA: return "','";
    case TK_ENTAO: return "'entao'";
    case TK_FACA: return "'faca'";
    case TK_VEZES: return "'vezes'";
    case TK_DE: return "'de'";
    case TK_ATE: return "'ate'";
    case TK_SEGUNDOS: return "'segundos'";
    case TK_FIM: return "'fim'";
    case TK_PLUGIN: return "'plugin'";
    default: return token_nome(t);
    }
}

static _Noreturn void erro_em(Parser *p, const Token *t, const char *dica,
                              const char *fmt, const char *a, const char *b) {
    diag_erro(FASE_SINTATICA, t->pos, "SIN01", dica, fmt, a, b);
    longjmp(p->erro, 1);
}

static _Noreturn void erro_esperado(Parser *p, const char *esperado, const char *dica) {
    char buf[160];
    erro_em(p, atual(p), dica, "esperado %s, mas foi encontrado %s", esperado,
            descrever(atual(p), buf, sizeof buf));
}

static const Token *esperar(Parser *p, TipoToken t, const char *dica) {
    if (!eh(p, t)) erro_esperado(p, simbolo(t), dica);
    return avancar(p);
}

/* Fecha um bloco com 'fim', citando onde o bloco foi aberto. */
static void fechar(Parser *p, const char *construcao, Posicao abertura) {
    if (aceitar(p, TK_FIM)) return;
    char buf[160], esp[160], dica[200];
    snprintf(esp, sizeof esp, "'fim' para fechar '%s' (aberto na linha %d)", construcao,
             abertura.linha);
    snprintf(dica, sizeof dica, "todo '%s' precisa terminar com 'fim'", construcao);
    erro_em(p, atual(p), dica, "esperado %s, mas foi encontrado %s", esp,
            descrever(atual(p), buf, sizeof buf));
}

/* ------------------------------ expressões ------------------------------ */
static Expr *expressao(Parser *p);

static Expr *binaria(Operador op, Expr *a, Expr *b, Posicao pos) {
    Expr *e = expr_nova(EX_BINARIA, pos);
    e->op = op;
    e->a = a;
    e->b = b;
    return e;
}

static void argumentos(Parser *p, Expr *chamada) {
    esperar(p, TK_ABRE_PAR, NULL);
    if (!eh(p, TK_FECHA_PAR)) {
        do {
            Expr *arg = expressao(p);
            VEC_PUSH(chamada->args, chamada->nargs, chamada->capargs, arg);
        } while (aceitar(p, TK_VIRGULA));
    }
    esperar(p, TK_FECHA_PAR, "separe os argumentos com ',' e feche com ')'");
}

/* primario -> literal | IDENT [ '(' args ')' ] { '.' IDENT } | '(' expressao ')' */
static Expr *primario(Parser *p) {
    const Token *t = atual(p);
    Expr *e;
    switch (t->tipo) {
    case TK_INTEIRO:
        e = expr_nova(EX_INTEIRO, t->pos); e->vi = t->inteiro; avancar(p); return e;
    case TK_DECIMAL:
        e = expr_nova(EX_DECIMAL, t->pos); e->vd = t->decimal; avancar(p); return e;
    case TK_TEXTO:
        e = expr_nova(EX_TEXTO, t->pos); e->vs = t->texto; avancar(p); return e;
    case TK_VERDADEIRO: case TK_FALSO:
        e = expr_nova(EX_LOGICO, t->pos); e->vb = t->tipo == TK_VERDADEIRO; avancar(p); return e;
    case TK_ABRE_PAR:
        avancar(p);
        e = expressao(p);
        esperar(p, TK_FECHA_PAR, "verifique se todo '(' tem um ')' correspondente");
        return e;
    case TK_IDENT:
        avancar(p);
        if (eh(p, TK_ABRE_PAR)) {
            e = expr_nova(EX_CHAMADA, t->pos);
            e->nome = t->lexema;
            argumentos(p, e);
        } else {
            e = expr_nova(EX_VAR, t->pos);
            e->nome = t->lexema;
        }
        while (eh(p, TK_PONTO)) {
            const Token *ponto = avancar(p);
            const Token *nome = esperar(p, TK_IDENT, "após '.' escreva o nome da propriedade, ex.: jogador.nome");
            Expr *pr = expr_nova(EX_PROP, ponto->pos);
            pr->a = e;
            pr->nome = nome->lexema;
            e = pr;
        }
        return e;
    default:
        erro_esperado(p, "uma expressão (número, texto, variável, chamada ou '(')", NULL);
    }
}

/* unario -> '-' unario | primario */
static Expr *unario(Parser *p) {
    if (eh(p, TK_MENOS)) {
        Posicao pos = avancar(p)->pos;
        Expr *e = expr_nova(EX_UNARIA, pos);
        e->op = OP_NEG;
        e->a = unario(p);
        return e;
    }
    return primario(p);
}

/* termo -> unario { ('*' | '/' | '%') unario } */
static Expr *termo(Parser *p) {
    Expr *e = unario(p);
    for (;;) {
        Operador op;
        if (eh(p, TK_ASTERISCO)) op = OP_MUL;
        else if (eh(p, TK_BARRA)) op = OP_DIV;
        else if (eh(p, TK_PORCENTO)) op = OP_MOD;
        else return e;
        Posicao pos = avancar(p)->pos;
        e = binaria(op, e, unario(p), pos);
    }
}

/* soma -> termo { ('+' | '-') termo } */
static Expr *soma(Parser *p) {
    Expr *e = termo(p);
    for (;;) {
        Operador op;
        if (eh(p, TK_MAIS)) op = OP_SOMA;
        else if (eh(p, TK_MENOS)) op = OP_SUB;
        else return e;
        Posicao pos = avancar(p)->pos;
        e = binaria(op, e, termo(p), pos);
    }
}

static bool op_relacional(TipoToken t, Operador *op) {
    switch (t) {
    case TK_IGUAL: *op = OP_IGUAL; return true;
    case TK_DIFERENTE: *op = OP_DIF; return true;
    case TK_MENOR: *op = OP_MENOR; return true;
    case TK_MENOR_IGUAL: *op = OP_MENOR_IG; return true;
    case TK_MAIOR: *op = OP_MAIOR; return true;
    case TK_MAIOR_IGUAL: *op = OP_MAIOR_IG; return true;
    default: return false;
    }
}

/* comparacao -> soma [ OP_REL soma ]   (não associativa) */
static Expr *comparacao(Parser *p) {
    Expr *e = soma(p);
    Operador op;
    if (op_relacional(atual(p)->tipo, &op)) {
        Posicao pos = avancar(p)->pos;
        e = binaria(op, e, soma(p), pos);
        if (op_relacional(atual(p)->tipo, &op))
            erro_em(p, atual(p), "escreva, por exemplo: a < b e b < c",
                    "comparações não podem ser encadeadas%s%s", "", "");
    }
    return e;
}

/* negacao -> 'nao' negacao | comparacao */
static Expr *negacao(Parser *p) {
    if (eh(p, TK_NAO)) {
        Posicao pos = avancar(p)->pos;
        Expr *e = expr_nova(EX_UNARIA, pos);
        e->op = OP_NAO;
        e->a = negacao(p);
        return e;
    }
    return comparacao(p);
}

/* e -> negacao { 'e' negacao } */
static Expr *conjuncao(Parser *p) {
    Expr *e = negacao(p);
    while (eh(p, TK_E)) {
        Posicao pos = avancar(p)->pos;
        e = binaria(OP_E, e, negacao(p), pos);
    }
    return e;
}

/* expressao -> e { 'ou' e } */
static Expr *expressao(Parser *p) {
    Expr *e = conjuncao(p);
    while (eh(p, TK_OU)) {
        Posicao pos = avancar(p)->pos;
        e = binaria(OP_OU, e, conjuncao(p), pos);
    }
    return e;
}

/* ------------------------------ instruções ------------------------------ */
static void bloco(Parser *p, Bloco *b, const char *construcao, Posicao abertura);

static Tipo tipo(Parser *p) {
    switch (atual(p)->tipo) {
    case TK_T_INTEIRO: avancar(p); return T_INTEIRO;
    case TK_T_DECIMAL: avancar(p); return T_DECIMAL;
    case TK_T_TEXTO:   avancar(p); return T_TEXTO;
    case TK_T_LOGICO:  avancar(p); return T_LOGICO;
    case TK_T_JOGADOR: avancar(p); return T_JOGADOR;
    case TK_T_BLOCO:   avancar(p); return T_BLOCO;
    default:
        erro_esperado(p, "um tipo (inteiro, decimal, texto, logico, Jogador ou Bloco)", NULL);
    }
}

/* declaracao -> ('var' | 'const') IDENT ':' tipo '=' expressao */
static Stmt *declaracao(Parser *p) {
    const Token *kw = avancar(p);
    Stmt *s = stmt_novo(ST_DECL, kw->pos);
    s->constante = kw->tipo == TK_CONST;
    s->nome = esperar(p, TK_IDENT, "exemplo: var pontos: inteiro = 0")->lexema;
    esperar(p, TK_DOIS_PONTOS, "toda variável declara seu tipo: var nome: tipo = valor");
    s->tipo_decl = tipo(p);
    esperar(p, TK_ATRIBUICAO, "toda variável precisa de um valor inicial: var nome: tipo = valor");
    s->valor = expressao(p);
    return s;
}

/* se -> 'se' expr 'entao' bloco [ 'senao' ( se | bloco ) ] 'fim' */
static Stmt *se(Parser *p, Posicao abertura) {
    Stmt *s = stmt_novo(ST_SE, avancar(p)->pos);
    s->cond = expressao(p);
    esperar(p, TK_ENTAO, "a sintaxe é: se condicao entao ... fim");
    bloco(p, &s->corpo, "se", abertura);
    if (aceitar(p, TK_SENAO)) {
        if (eh(p, TK_SE)) {                    /* senao se ... (um único 'fim') */
            s->senao_se = true;
            Stmt *encadeado = se(p, abertura);
            VEC_PUSH(s->senao.itens, s->senao.n, s->senao.cap, encadeado);
            return s;
        }
        bloco(p, &s->senao, "se", abertura);
    }
    fechar(p, "se", abertura);
    return s;
}

static Stmt *instrucao(Parser *p) {
    const Token *t = atual(p);
    Stmt *s;
    switch (t->tipo) {
    case TK_VAR: case TK_CONST:
        return declaracao(p);
    case TK_SE:
        return se(p, t->pos);
    case TK_ENQUANTO:
        s = stmt_novo(ST_ENQUANTO, avancar(p)->pos);
        s->cond = expressao(p);
        esperar(p, TK_FACA, "a sintaxe é: enquanto condicao faca ... fim");
        bloco(p, &s->corpo, "enquanto", s->pos);
        fechar(p, "enquanto", s->pos);
        return s;
    case TK_REPITA:
        s = stmt_novo(ST_REPITA, avancar(p)->pos);
        s->valor = expressao(p);
        esperar(p, TK_VEZES, "a sintaxe é: repita 3 vezes ... fim");
        bloco(p, &s->corpo, "repita", s->pos);
        fechar(p, "repita", s->pos);
        return s;
    case TK_PARA:
        s = stmt_novo(ST_PARA, avancar(p)->pos);
        s->nome = esperar(p, TK_IDENT, "a sintaxe é: para i de 1 ate 10 faca ... fim")->lexema;
        esperar(p, TK_DE, "a sintaxe é: para i de 1 ate 10 faca ... fim");
        s->valor = expressao(p);
        esperar(p, TK_ATE, "a sintaxe é: para i de 1 ate 10 faca ... fim");
        s->cond = expressao(p);
        esperar(p, TK_FACA, "a sintaxe é: para i de 1 ate 10 faca ... fim");
        bloco(p, &s->corpo, "para", s->pos);
        fechar(p, "para", s->pos);
        return s;
    case TK_RETORNE:
        s = stmt_novo(ST_RETORNE, avancar(p)->pos);
        switch (atual(p)->tipo) {      /* FIRST(expressao) */
        case TK_INTEIRO: case TK_DECIMAL: case TK_TEXTO: case TK_VERDADEIRO:
        case TK_FALSO: case TK_IDENT: case TK_ABRE_PAR: case TK_MENOS: case TK_NAO:
            s->valor = expressao(p);
            break;
        default:
            break;
        }
        return s;
    case TK_IDENT: {
        if (espiar(p, 1)->tipo == TK_ABRE_PAR) {
            Expr *e = primario(p);                  /* chamada como instrução */
            if (e->k != EX_CHAMADA)
                erro_esperado(p, "'=' para atribuir um valor à propriedade", NULL);
            s = stmt_novo(ST_CHAMADA, t->pos);
            s->valor = e;
            return s;
        }
        Expr *alvo = primario(p);                   /* IDENT ou IDENT.prop */
        if (eh(p, TK_IGUAL))
            erro_esperado(p, "'='", "para ATRIBUIR use '='; '==' serve para COMPARAR");
        const Token *igual = esperar(p, TK_ATRIBUICAO,
                                     "após um nome espera-se '=' (atribuição) ou '(' (chamada)");
        s = stmt_novo(ST_ATRIB, igual->pos);
        s->alvo = alvo;
        s->valor = expressao(p);
        return s;
    }
    default:
        erro_esperado(p, "uma instrução (var, se, enquanto, repita, para, retorne, "
                         "atribuição ou chamada)", NULL);
    }
}

/* bloco -> { instrucao }   termina em 'fim', 'senao' ou fim de arquivo */
static void bloco(Parser *p, Bloco *b, const char *construcao, Posicao abertura) {
    for (;;) {
        switch (atual(p)->tipo) {
        case TK_FIM: case TK_SENAO: case TK_FIM_ARQUIVO:
            return;
        case TK_QUANDO: case TK_COMANDO: case TK_FUNCAO: case TK_A_CADA: case TK_PLUGIN:
            fechar(p, construcao, abertura);    /* esqueceu o 'fim' */
            return;
        default: {
            Stmt *s = instrucao(p);
            VEC_PUSH(b->itens, b->n, b->cap, s);
        }
        }
    }
}

/* ---------------------------- itens de topo ---------------------------- */
static void parametros(Parser *p, Param **v, int *n, int *cap) {
    if (eh(p, TK_FECHA_PAR)) return;
    do {
        Param prm;
        const Token *nome = esperar(p, TK_IDENT, "parâmetros são escritos como nome: tipo");
        prm.nome = nome->lexema;
        prm.pos = nome->pos;
        esperar(p, TK_DOIS_PONTOS, "parâmetros são escritos como nome: tipo");
        prm.tipo = tipo(p);
        VEC_PUSH(*v, *n, *cap, prm);
    } while (aceitar(p, TK_VIRGULA));
}

static Funcao *funcao(Parser *p) {
    Funcao *f = xcalloc(1, sizeof *f);
    f->pos = avancar(p)->pos;
    f->nome = esperar(p, TK_IDENT, "exemplo: funcao dobro(n: inteiro): inteiro")->lexema;
    esperar(p, TK_ABRE_PAR, "toda função tem parênteses, mesmo sem parâmetros: funcao f()");
    parametros(p, &f->params, &f->nparams, &f->capparams);
    esperar(p, TK_FECHA_PAR, NULL);
    f->retorno = aceitar(p, TK_DOIS_PONTOS) ? tipo(p) : T_VAZIO;
    bloco(p, &f->corpo, "funcao", f->pos);
    fechar(p, "funcao", f->pos);
    return f;
}

static Evento *evento(Parser *p) {
    Evento *e = xcalloc(1, sizeof *e);
    e->pos = avancar(p)->pos;
    const Token *nome = esperar(p, TK_IDENT,
        "eventos: entrar, sair, conversar, quebrar_bloco, colocar_bloco, morrer");
    e->nome = nome->lexema;
    e->pos_nome = nome->pos;
    bloco(p, &e->corpo, "quando", e->pos);
    fechar(p, "quando", e->pos);
    return e;
}

static Comando *comando(Parser *p) {
    Comando *c = xcalloc(1, sizeof *c);
    c->pos = avancar(p)->pos;
    const Token *nome = esperar(p, TK_TEXTO, "o nome do comando vem entre aspas: comando \"curar\"");
    c->nome = nome->texto;
    c->pos_nome = nome->pos;
    if (aceitar(p, TK_ABRE_PAR)) {
        parametros(p, &c->params, &c->nparams, &c->capparams);
        esperar(p, TK_FECHA_PAR, NULL);
    }
    if (aceitar(p, TK_DESCRICAO)) c->descricao = esperar(p, TK_TEXTO, NULL)->texto;
    if (aceitar(p, TK_PERMISSAO)) c->permissao = esperar(p, TK_TEXTO, NULL)->texto;
    bloco(p, &c->corpo, "comando", c->pos);
    fechar(p, "comando", c->pos);
    return c;
}

static Temporizador *temporizador(Parser *p) {
    Temporizador *t = xcalloc(1, sizeof *t);
    t->pos = avancar(p)->pos;
    t->intervalo = expressao(p);
    esperar(p, TK_SEGUNDOS, "a sintaxe é: a_cada 60 segundos ... fim");
    bloco(p, &t->corpo, "a_cada", t->pos);
    fechar(p, "a_cada", t->pos);
    return t;
}

static void programa(Parser *p, Programa *prog) {
    prog->pos = atual(p)->pos;
    esperar(p, TK_PLUGIN, "todo arquivo .fm começa com: plugin \"NomeDoPlugin\"");
    prog->nome = esperar(p, TK_TEXTO, "o nome do plugin vem entre aspas")->texto;
    if (aceitar(p, TK_VERSAO)) prog->versao = esperar(p, TK_TEXTO, NULL)->texto;
    if (aceitar(p, TK_AUTOR)) prog->autor = esperar(p, TK_TEXTO, NULL)->texto;

    while (!eh(p, TK_FIM_ARQUIVO)) {
        switch (atual(p)->tipo) {
        case TK_VAR: case TK_CONST: {
            Stmt *s = declaracao(p);
            VEC_PUSH(prog->globais, prog->nglobais, prog->capglobais, s);
            break;
        }
        case TK_FUNCAO: {
            Funcao *f = funcao(p);
            VEC_PUSH(prog->funcoes, prog->nfuncoes, prog->capfuncoes, f);
            break;
        }
        case TK_QUANDO: {
            Evento *e = evento(p);
            VEC_PUSH(prog->eventos, prog->neventos, prog->capeventos, e);
            break;
        }
        case TK_COMANDO: {
            Comando *c = comando(p);
            VEC_PUSH(prog->comandos, prog->ncomandos, prog->capcomandos, c);
            break;
        }
        case TK_A_CADA: {
            Temporizador *t = temporizador(p);
            VEC_PUSH(prog->timers, prog->ntimers, prog->captimers, t);
            break;
        }
        case TK_FIM:
            erro_esperado(p, "uma declaração de topo (var, const, funcao, quando, comando ou a_cada)",
                          "há um 'fim' sobrando: confira se cada bloco tem exatamente um 'fim'");
        default:
            erro_esperado(p, "uma declaração de topo (var, const, funcao, quando, comando ou a_cada)",
                          "instruções só podem aparecer dentro de 'quando', 'comando', "
                          "'funcao' ou 'a_cada'");
        }
    }
}

bool analisar_sintatico(const ListaTokens *tokens, Programa *saida) {
    Parser p;
    p.tokens = tokens;
    p.i = 0;
    memset(saida, 0, sizeof *saida);
    if (setjmp(p.erro)) return false;
    programa(&p, saida);
    return true;
}
