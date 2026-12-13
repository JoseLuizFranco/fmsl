/*
 * FMSL - Franco-Magela Scripting Language
 * common.h - utilidades compartilhadas por todas as fases do compilador:
 *            alocação segura, buffer de texto dinâmico e diagnósticos.
 */
#ifndef FM_COMMON_H
#define FM_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* Posição no código-fonte ORIGINAL (antes do pré-processamento). */
typedef struct {
    const char *arquivo;
    int linha;
    int coluna;
} Posicao;

/* ---------- Buffer de texto que cresce sob demanda ---------- */
typedef struct {
    char *dados;
    size_t tam;
    size_t cap;
} Buffer;

void buf_init(Buffer *b);
void buf_putc(Buffer *b, char c);
void buf_puts(Buffer *b, const char *s);
void buf_putn(Buffer *b, const char *s, size_t n);
void buf_printf(Buffer *b, const char *fmt, ...);

/* ---------- Alocação que aborta em caso de falta de memória ---------- */
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t tam);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* Vetor dinâmico genérico: VEC_PUSH(vetor, quantidade, capacidade, item) */
#define VEC_PUSH(arr, n, cap, item)                                   \
    do {                                                              \
        if ((n) >= (cap)) {                                           \
            (cap) = (cap) ? (cap) * 2 : 8;                            \
            (arr) = xrealloc((arr), sizeof(*(arr)) * (size_t)(cap));  \
        }                                                             \
        (arr)[(n)++] = (item);                                        \
    } while (0)

char *ler_arquivo(const char *caminho);

/* ---------- Diagnósticos (mensagens de erro) ---------- */
typedef enum {
    FASE_PRE,        /* pré-processamento  -> códigos PRE.. */
    FASE_LEXICA,     /* análise léxica      -> códigos LEX.. */
    FASE_SINTATICA,  /* análise sintática   -> códigos SIN.. */
    FASE_SEMANTICA,  /* análise semântica   -> códigos SEM.. */
    FASE_EXECUCAO    /* interpretação       -> códigos EXE.. */
} Fase;

void diag_configurar(bool json, bool cores);
void diag_registrar_fonte(const char *arquivo, const char *texto);
void diag_erro(Fase fase, Posicao pos, const char *codigo, const char *dica,
               const char *fmt, ...);
int  diag_erros(void);

#endif
