/*
 * codegen_java.h - resultado final #2: tradução FMSL -> Java (JVM / Paper).
 */
#ifndef FM_CODEGEN_JAVA_H
#define FM_CODEGEN_JAVA_H

#include "ast.h"

/* Gera, no diretório 'saida':
 *   <Classe>.java        o script traduzido (roda no simulador e no Paper)
 *   <Classe>Plugin.java  classe principal do plugin Paper
 *   plugin.yml           descritor do plugin Paper
 * 'origem' é o nome do arquivo .fm (usado no cabeçalho). */
bool gerar_java(const Programa *prog, const char *origem, const char *saida);

/* Nome da classe Java derivado do nome do plugin. */
char *java_nome_classe(const char *nome_plugin);

#endif
