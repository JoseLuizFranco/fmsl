/*
 * ast.h - Árvore Sintática Abstrata (AST) da FMSL e tabelas da linguagem
 *         (eventos, funções nativas e propriedades) compartilhadas entre o
 *         analisador semântico, o interpretador e o gerador de Java.
 */
#ifndef FM_AST_H
#define FM_AST_H

#include "common.h"

typedef enum {
    T_ERRO,      /* tipo "venenoso": evita erros em cascata */
    T_VAZIO,     /* função sem retorno */
    T_INTEIRO, T_DECIMAL, T_TEXTO, T_LOGICO,
    T_JOGADOR, T_BLOCO
} Tipo;

typedef enum {
    OP_SOMA, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_IGUAL, OP_DIF, OP_MENOR, OP_MENOR_IG, OP_MAIOR, OP_MAIOR_IG,
    OP_E, OP_OU, OP_NAO, OP_NEG
} Operador;

typedef struct Expr Expr;
typedef struct Stmt Stmt;
typedef struct Funcao Funcao;

typedef struct {
    Stmt **itens;
    int n, cap;
} Bloco;

/* ------------------------------ expressões ------------------------------ */
typedef enum {
    EX_INTEIRO, EX_DECIMAL, EX_TEXTO, EX_LOGICO,
    EX_VAR,        /* nome                     */
    EX_PROP,       /* a.nome   (ex.: jogador.vida) */
    EX_CHAMADA,    /* nome(args)               */
    EX_BINARIA,    /* a op b                   */
    EX_UNARIA      /* op a                     */
} TipoExpr;

struct Expr {
    TipoExpr k;
    Posicao pos;
    Tipo tipo;              /* preenchido pelo analisador semântico */
    long long vi;
    double vd;
    char *vs;
    bool vb;
    char *nome;
    Operador op;
    Expr *a, *b;
    Expr **args;
    int nargs, capargs;
    int nativa;             /* índice em NATIVAS ou -1 */
    Funcao *fn;             /* função do usuário chamada */
    int prop;               /* índice em PROPRIEDADES (EX_PROP) */
};

/* ------------------------------ instruções ------------------------------ */
typedef enum {
    ST_DECL,       /* var/const nome: tipo = valor          */
    ST_ATRIB,      /* alvo = valor                          */
    ST_CHAMADA,    /* nome(args)                            */
    ST_SE,         /* se cond entao ... senao ... fim       */
    ST_ENQUANTO,   /* enquanto cond faca ... fim            */
    ST_REPITA,     /* repita valor vezes ... fim            */
    ST_PARA,       /* para nome de valor ate cond faca ...  */
    ST_RETORNE     /* retorne [valor]                       */
} TipoStmt;

struct Stmt {
    TipoStmt k;
    Posicao pos;
    bool constante;
    char *nome;
    Tipo tipo_decl;
    Expr *alvo;
    Expr *valor;
    Expr *cond;
    Bloco corpo, senao;
    bool senao_se;          /* 'senao se' encadeado */
};

/* --------------------------- itens de topo --------------------------- */
typedef struct {
    char *nome;
    Tipo tipo;
    Posicao pos;
} Param;

struct Funcao {
    char *nome;
    Param *params;
    int nparams, capparams;
    Tipo retorno;
    Bloco corpo;
    Posicao pos;
};

typedef enum {
    EV_ENTRAR, EV_SAIR, EV_CONVERSAR, EV_QUEBRAR_BLOCO, EV_COLOCAR_BLOCO,
    EV_MORRER, EV_QTD, EV_DESCONHECIDO = -1
} TipoEvento;

typedef struct {
    char *nome;
    TipoEvento tipo;
    Bloco corpo;
    Posicao pos, pos_nome;
} Evento;

typedef struct {
    char *nome, *descricao, *permissao;
    Param *params;
    int nparams, capparams;
    Bloco corpo;
    Posicao pos, pos_nome;
} Comando;

typedef struct {
    Expr *intervalo;
    Bloco corpo;
    Posicao pos;
} Temporizador;

typedef struct {
    char *nome, *versao, *autor;
    Posicao pos;
    Stmt **globais;            int nglobais, capglobais;
    Funcao **funcoes;          int nfuncoes, capfuncoes;
    Evento **eventos;          int neventos, capeventos;
    Comando **comandos;        int ncomandos, capcomandos;
    Temporizador **timers;     int ntimers, captimers;
} Programa;

/* ------------------------- tabelas da linguagem ------------------------- */
typedef struct {
    const char *nome;
    TipoEvento tipo;
    bool cancelavel;
    bool tem_bloco;        /* contexto possui a variável 'bloco'    */
    bool tem_mensagem;     /* contexto possui a variável 'mensagem' */
    const char *descricao;
} InfoEvento;
extern const InfoEvento EVENTOS[EV_QTD];
TipoEvento evento_por_nome(const char *nome);

enum {
    NAT_ENVIAR, NAT_ANUNCIAR, NAT_ESCREVER, NAT_CURAR, NAT_DAR_ITEM,
    NAT_TELEPORTAR, NAT_TOCAR_SOM, NAT_CANCELAR_EVENTO, NAT_TEM_PERMISSAO,
    NAT_JOGADORES_ONLINE, NAT_TAMANHO, NAT_QTD
};
typedef struct {
    const char *nome;
    Tipo retorno;
    int nparams;
    Tipo params[4];
    const char *assinatura;
} InfoNativa;
extern const InfoNativa NATIVAS[NAT_QTD];
int nativa_por_nome(const char *nome);

enum {
    PR_J_NOME, PR_J_VIDA, PR_J_NIVEL, PR_J_MUNDO, PR_J_X, PR_J_Y, PR_J_Z,
    PR_B_TIPO, PR_B_X, PR_B_Y, PR_B_Z, PR_QTD
};
typedef struct {
    Tipo dono;
    const char *nome;
    Tipo tipo;
    bool gravavel;
    const char *java_ler;      /* método Java de leitura  */
    const char *java_gravar;   /* método Java de escrita (ou NULL) */
} InfoPropriedade;
extern const InfoPropriedade PROPRIEDADES[PR_QTD];
int propriedade_por_nome(Tipo dono, const char *nome);

/* ------------------------------ utilidades ------------------------------ */
const char *tipo_nome(Tipo t);
const char *op_texto(Operador op);
Expr *expr_nova(TipoExpr k, Posicao pos);
Stmt *stmt_novo(TipoStmt k, Posicao pos);
void ast_imprimir(const Programa *p, FILE *out);

#endif
