/*
 * lexer.h - Passo 2: analisador léxico da FMSL.
 */
#ifndef FM_LEXER_H
#define FM_LEXER_H

#include "common.h"
#include "preproc.h"

typedef enum {
    TK_FIM_ARQUIVO,
    /* identificadores e literais */
    TK_IDENT, TK_INTEIRO, TK_DECIMAL, TK_TEXTO,
    /* palavras reservadas: estrutura do plugin */
    TK_PLUGIN, TK_VERSAO, TK_AUTOR, TK_VAR, TK_CONST, TK_FUNCAO, TK_RETORNE,
    TK_QUANDO, TK_COMANDO, TK_DESCRICAO, TK_PERMISSAO, TK_A_CADA, TK_SEGUNDOS,
    /* palavras reservadas: controle de fluxo */
    TK_SE, TK_ENTAO, TK_SENAO, TK_ENQUANTO, TK_FACA, TK_REPITA, TK_VEZES,
    TK_PARA, TK_DE, TK_ATE, TK_FIM,
    /* operadores lógicos (palavras) e literais lógicos */
    TK_E, TK_OU, TK_NAO, TK_VERDADEIRO, TK_FALSO,
    /* nomes de tipos */
    TK_T_INTEIRO, TK_T_DECIMAL, TK_T_TEXTO, TK_T_LOGICO, TK_T_JOGADOR, TK_T_BLOCO,
    /* operadores aritméticos */
    TK_MAIS, TK_MENOS, TK_ASTERISCO, TK_BARRA, TK_PORCENTO,
    /* operadores relacionais */
    TK_IGUAL, TK_DIFERENTE, TK_MENOR, TK_MENOR_IGUAL, TK_MAIOR, TK_MAIOR_IGUAL,
    /* atribuição */
    TK_ATRIBUICAO,
    /* delimitadores */
    TK_ABRE_PAR, TK_FECHA_PAR, TK_VIRGULA, TK_DOIS_PONTOS, TK_PONTO,
    TK_QTD
} TipoToken;

typedef struct {
    TipoToken tipo;
    char *lexema;        /* texto exatamente como apareceu no código */
    char *texto;         /* TK_TEXTO: conteúdo já com escapes resolvidos */
    long long inteiro;   /* TK_INTEIRO */
    double decimal;      /* TK_DECIMAL */
    Posicao pos;         /* posição no arquivo original */
} Token;

typedef struct {
    Token *itens;
    int n, cap;
} ListaTokens;

bool analisar_lexico(const FontePreprocessada *f, ListaTokens *saida);
const char *token_nome(TipoToken t);
const char *token_categoria(TipoToken t);
void tokens_imprimir(const ListaTokens *l, FILE *out);

#endif
