/*
 * interp.h - resultado final #1: interpretador da FMSL com um servidor
 *            Minecraft simulado, guiado por um arquivo de cenário (.cen).
 */
#ifndef FM_INTERP_H
#define FM_INTERP_H

#include "ast.h"

/* Executa o plugin. 'cenario' pode ser NULL (apenas habilita/desabilita).
 * Retorna 0 em sucesso, 3 em erro de execução, 4 em erro no cenário. */
int interpretar(Programa *prog, const char *cenario);

#endif
