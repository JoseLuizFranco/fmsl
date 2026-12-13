/*
 * parser.h - Passo 3A: analisador sintático descendente recursivo.
 */
#ifndef FM_PARSER_H
#define FM_PARSER_H

#include "ast.h"
#include "lexer.h"

bool analisar_sintatico(const ListaTokens *tokens, Programa *saida);

#endif
