/*
 * common.c - implementação das utilidades e do sistema de diagnósticos.
 *
 * Todo erro do compilador passa por diag_erro(), que imprime:
 *   - a fase (léxica, sintática, ...), um código estável (ex.: SEM03),
 *   - arquivo:linha:coluna no código ORIGINAL,
 *   - o trecho da linha com um marcador '^' e uma dica de correção.
 * No modo --json a mesma informação sai em JSON (uma linha por erro),
 * pensado para ferramentas e LLMs que corrigem código automaticamente.
 */
#include "common.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ======================= memória ======================= */
void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "fmc: memória insuficiente\n"); exit(70); }
    return p;
}
void *xcalloc(size_t n, size_t tam) {
    void *p = calloc(n ? n : 1, tam ? tam : 1);
    if (!p) { fprintf(stderr, "fmc: memória insuficiente\n"); exit(70); }
    return p;
}
void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) { fprintf(stderr, "fmc: memória insuficiente\n"); exit(70); }
    return q;
}
char *xstrdup(const char *s) { return xstrndup(s, strlen(s)); }
char *xstrndup(const char *s, size_t n) {
    char *r = xmalloc(n + 1);
    memcpy(r, s, n);
    r[n] = '\0';
    return r;
}

/* ======================= buffer ======================= */
void buf_init(Buffer *b) {
    b->cap = 64;
    b->tam = 0;
    b->dados = xmalloc(b->cap);
    b->dados[0] = '\0';
}
static void buf_reservar(Buffer *b, size_t extra) {
    if (b->tam + extra + 1 > b->cap) {
        while (b->tam + extra + 1 > b->cap) b->cap *= 2;
        b->dados = xrealloc(b->dados, b->cap);
    }
}
void buf_putc(Buffer *b, char c) {
    buf_reservar(b, 1);
    b->dados[b->tam++] = c;
    b->dados[b->tam] = '\0';
}
void buf_putn(Buffer *b, const char *s, size_t n) {
    buf_reservar(b, n);
    memcpy(b->dados + b->tam, s, n);
    b->tam += n;
    b->dados[b->tam] = '\0';
}
void buf_puts(Buffer *b, const char *s) { buf_putn(b, s, strlen(s)); }
void buf_printf(Buffer *b, const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    buf_reservar(b, (size_t)n);
    vsnprintf(b->dados + b->tam, (size_t)n + 1, fmt, ap2);
    va_end(ap2);
    b->tam += (size_t)n;
}

char *ler_arquivo(const char *caminho) {
    FILE *f = fopen(caminho, "rb");
    if (!f) return NULL;
    Buffer b;
    buf_init(&b);
    char tmp[4096];
    size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) buf_putn(&b, tmp, n);
    fclose(f);
    return b.dados;
}

/* ======================= diagnósticos ======================= */
typedef struct { const char *arquivo; const char *texto; } FonteRegistrada;

static FonteRegistrada *fontes;
static int nfontes, capfontes;
static int total_erros;
static bool modo_json;
static bool usar_cores;

void diag_configurar(bool json, bool cores) {
    modo_json = json;
    usar_cores = cores && !json;
}

void diag_registrar_fonte(const char *arquivo, const char *texto) {
    FonteRegistrada f = { arquivo, texto };
    VEC_PUSH(fontes, nfontes, capfontes, f);
}

int diag_erros(void) { return total_erros; }

static const char *nome_fase(Fase f) {
    switch (f) {
    case FASE_PRE:       return "de pré-processamento";
    case FASE_LEXICA:    return "léxico";
    case FASE_SINTATICA: return "sintático";
    case FASE_SEMANTICA: return "semântico";
    case FASE_EXECUCAO:  return "de execução";
    }
    return "?";
}
static const char *chave_fase(Fase f) {
    switch (f) {
    case FASE_PRE:       return "preprocessamento";
    case FASE_LEXICA:    return "lexica";
    case FASE_SINTATICA: return "sintatica";
    case FASE_SEMANTICA: return "semantica";
    case FASE_EXECUCAO:  return "execucao";
    }
    return "?";
}

/* Localiza a linha 'n' do arquivo original para mostrar no erro. */
static bool linha_fonte(const char *arquivo, int n, const char **ini, int *tam) {
    if (!arquivo || n < 1) return false;
    for (int i = nfontes - 1; i >= 0; i--) {
        if (strcmp(fontes[i].arquivo, arquivo) != 0) continue;
        const char *p = fontes[i].texto;
        for (int l = 1; l < n; l++) {
            p = strchr(p, '\n');
            if (!p) return false;
            p++;
        }
        const char *fim = p;
        while (*fim && *fim != '\n' && *fim != '\r') fim++;
        *ini = p;
        *tam = (int)(fim - p);
        return true;
    }
    return false;
}

static void json_string(FILE *out, const char *s) {
    fputc('"', out);
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', out); fputc(c, out); }
        else if (c == '\n') fputs("\\n", out);
        else if (c == '\t') fputs("\\t", out);
        else if (c < 0x20) fprintf(out, "\\u%04x", c);
        else fputc(c, out);
    }
    fputc('"', out);
}

void diag_erro(Fase fase, Posicao pos, const char *codigo, const char *dica,
               const char *fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    total_erros++;

    if (modo_json) {
        fprintf(stderr, "{\"fase\":");
        json_string(stderr, chave_fase(fase));
        fprintf(stderr, ",\"codigo\":");
        json_string(stderr, codigo);
        fprintf(stderr, ",\"arquivo\":");
        json_string(stderr, pos.arquivo ? pos.arquivo : "");
        fprintf(stderr, ",\"linha\":%d,\"coluna\":%d,\"mensagem\":", pos.linha, pos.coluna);
        json_string(stderr, msg);
        fprintf(stderr, ",\"dica\":");
        json_string(stderr, dica ? dica : "");
        fprintf(stderr, "}\n");
        return;
    }

    const char *vermelho = usar_cores ? "\033[1;31m" : "";
    const char *ciano = usar_cores ? "\033[36m" : "";
    const char *negrito = usar_cores ? "\033[1m" : "";
    const char *reset = usar_cores ? "\033[0m" : "";

    fprintf(stderr, "%serro %s [%s]%s %s%s:%d:%d:%s %s\n", vermelho, nome_fase(fase),
            codigo, reset, negrito, pos.arquivo ? pos.arquivo : "?", pos.linha,
            pos.coluna, reset, msg);

    const char *ini;
    int tam;
    if (linha_fonte(pos.arquivo, pos.linha, &ini, &tam)) {
        fprintf(stderr, "  %4d | %.*s\n", pos.linha, tam, ini);
        /* a coluna conta caracteres UTF-8; tabulações são preservadas
         * para que o marcador ^ fique exatamente sob o erro */
        fprintf(stderr, "       | ");
        int caracteres = 0;
        for (int i = 0; i < tam && caracteres < pos.coluna - 1; i++) {
            unsigned char c = (unsigned char)ini[i];
            if ((c & 0xC0) == 0x80) continue;
            fputc(c == '\t' ? '\t' : ' ', stderr);
            caracteres++;
        }
        fprintf(stderr, "%s^%s\n", vermelho, reset);
    }
    if (dica) fprintf(stderr, "  %sdica:%s %s\n", ciano, reset, dica);
}
