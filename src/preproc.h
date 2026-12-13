/*
 * preproc.h - Passo 1: pré-processamento do código-fonte FMSL.
 */
#ifndef FM_PREPROC_H
#define FM_PREPROC_H

#include "common.h"

/* Para cada linha do texto limpo guardamos de onde ela veio:
 * arquivo, linha original e a coluna original de cada caractere.
 * Assim os erros das fases seguintes apontam para o código ORIGINAL. */
typedef struct {
    const char *arquivo;
    int linha;
    int *colunas;
    int ncolunas;
} LinhaOrigem;

typedef struct {
    const char *principal;  /* arquivo de entrada (para erros em arquivo vazio) */
    Buffer texto;           /* código limpo: linhas separadas por '\n' */
    LinhaOrigem *linhas;
    int nlinhas, caplinhas;
} FontePreprocessada;

bool preprocessar(const char *caminho, FontePreprocessada *saida);
Posicao fonte_posicao(const FontePreprocessada *f, int linha, int coluna);
void fonte_imprimir(const FontePreprocessada *f, FILE *out);

#endif
