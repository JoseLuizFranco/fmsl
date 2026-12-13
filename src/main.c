/*
 * main.c - fmc: compilador da FMSL (Franco-Magela Scripting Language).
 *
 * Pipeline:
 *   arquivo.fm -> [pré-processador] -> texto limpo -> [léxico] -> tokens
 *              -> [sintático] -> AST -> [semântico] -> AST anotada
 *              -> [interpretador]  (executa em um servidor simulado)
 *              -> [gerador Java]   (traduz para a JVM / plugin Paper)
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "codegen_java.h"
#include "common.h"
#include "interp.h"
#include "lexer.h"
#include "parser.h"
#include "preproc.h"
#include "semantic.h"

#define VERSAO_FMC "1.0.0"

static void ajuda(void) {
    printf(
        "fmc %s - compilador da FMSL (Franco-Magela Scripting Language)\n\n"
        "uso: fmc [modo] arquivo.fm [opções]\n\n"
        "modos:\n"
        "  --pre                 mostra o código após o pré-processamento (Passo 1)\n"
        "  --tokens              mostra a lista de tokens reconhecidos     (Passo 2)\n"
        "  --ast                 mostra a árvore sintática abstrata        (Passo 3A)\n"
        "  --verificar           executa todas as análises (padrão)        (Passo 3B)\n"
        "  --executar [cen.cen]  interpreta o plugin em um servidor simulado\n"
        "  --java <dir>          traduz para Java (JVM / plugin Paper)\n\n"
        "opções:\n"
        "  --json                erros em JSON (uma linha por erro; útil para LLMs)\n"
        "  --sem-cores           não usa cores ANSI nas mensagens\n"
        "  --ajuda               mostra esta ajuda\n\n"
        "códigos de saída: 0 ok | 1 erro de compilação | 2 uso incorreto | 3 erro de execução\n",
        VERSAO_FMC);
}

typedef enum { M_PRE, M_TOKENS, M_AST, M_VERIFICAR, M_EXECUTAR, M_JAVA } Modo;

int main(int argc, char **argv) {
    Modo modo = M_VERIFICAR;
    const char *arquivo = NULL, *cenario = NULL, *dir_java = NULL;
    bool json = false, cores = isatty(2);

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--pre") == 0) modo = M_PRE;
        else if (strcmp(a, "--tokens") == 0) modo = M_TOKENS;
        else if (strcmp(a, "--ast") == 0) modo = M_AST;
        else if (strcmp(a, "--verificar") == 0) modo = M_VERIFICAR;
        else if (strcmp(a, "--executar") == 0) modo = M_EXECUTAR;
        else if (strcmp(a, "--java") == 0) {
            modo = M_JAVA;
            if (i + 1 >= argc) { fprintf(stderr, "fmc: --java exige um diretório\n"); return 2; }
            dir_java = argv[++i];
        } else if (strcmp(a, "--json") == 0) json = true;
        else if (strcmp(a, "--sem-cores") == 0) cores = false;
        else if (strcmp(a, "--ajuda") == 0 || strcmp(a, "-h") == 0) { ajuda(); return 0; }
        else if (a[0] == '-') { fprintf(stderr, "fmc: opção desconhecida '%s'\n", a); return 2; }
        else if (!arquivo) arquivo = a;
        else if (modo == M_EXECUTAR && !cenario) cenario = a;
        else { fprintf(stderr, "fmc: argumento inesperado '%s'\n", a); return 2; }
    }
    if (!arquivo) { ajuda(); return 2; }
    diag_configurar(json, cores);
    setvbuf(stdout, NULL, _IOLBF, 0);   /* status e erros saem na ordem certa */
    bool relatorio = modo == M_VERIFICAR;

    /* Passo 1 - pré-processamento */
    FontePreprocessada fonte;
    bool ok = preprocessar(arquivo, &fonte);
    if (relatorio) printf("[1/4] pré-processamento ... %s (%d linhas úteis)\n", ok ? "ok" : "FALHOU", fonte.nlinhas);
    if (!ok) return 1;
    if (modo == M_PRE) { fonte_imprimir(&fonte, stdout); return 0; }

    /* Passo 2 - análise léxica */
    ListaTokens tokens;
    ok = analisar_lexico(&fonte, &tokens);
    if (relatorio) printf("[2/4] análise léxica ...... %s (%d tokens)\n", ok ? "ok" : "FALHOU", tokens.n);
    if (modo == M_TOKENS) { tokens_imprimir(&tokens, stdout); return ok ? 0 : 1; }
    if (!ok) return 1;

    /* Passo 3A - análise sintática */
    Programa prog;
    ok = analisar_sintatico(&tokens, &prog);
    if (relatorio) {
        printf("[3/4] análise sintática ... %s", ok ? "ok" : "FALHOU\n");
        if (ok)
            printf(" (%d globais, %d funções, %d eventos, %d comandos, %d temporizadores)\n",
                   prog.nglobais, prog.nfuncoes, prog.neventos, prog.ncomandos, prog.ntimers);
    }
    if (!ok) return 1;
    if (modo == M_AST) { ast_imprimir(&prog, stdout); return 0; }

    /* Passo 3B - análise semântica */
    ok = analisar_semantica(&prog);
    if (relatorio) printf("[4/4] análise semântica ... %s\n", ok ? "ok" : "FALHOU");
    if (!ok) {
        if (relatorio) printf("Programa INVÁLIDO: %d erro(s).\n", diag_erros());
        return 1;
    }

    switch (modo) {
    case M_VERIFICAR:
        printf("Programa válido: plugin \"%s\" pronto para executar ou traduzir.\n", prog.nome);
        return 0;
    case M_EXECUTAR:
        fflush(stdout);
        return interpretar(&prog, cenario);
    case M_JAVA:
        printf("Traduzindo \"%s\" para Java (JVM)...\n", prog.nome);
        return gerar_java(&prog, arquivo, dir_java) ? 0 : 1;
    default:
        return 0;
    }
}
