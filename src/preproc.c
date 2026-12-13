/*
 * preproc.c - Passo 1: pré-processamento.
 *
 * Responsabilidades (respeitando as regras da própria FMSL):
 *   1. Ler o arquivo-fonte do disco.
 *   2. Remover comentários de linha (# até o fim da linha) e de bloco
 *      (de barra-asterisco até asterisco-barra, podendo ocupar várias linhas).
 *      Um # ou barra-asterisco dentro de um texto "..." NÃO inicia comentário.
 *   3. Normalizar espaços: tabulações e espaços repetidos viram um único
 *      espaço; espaços no início/fim da linha e linhas vazias são removidos.
 *      Espaços dentro de textos "..." são preservados.
 *   4. Normalizar quebras de linha (CRLF do Windows -> LF).
 *   5. Diretiva  incluir "outro.fm" : insere o conteúdo (já limpo) de outro
 *      arquivo, com detecção de inclusão circular.
 *   6. Manter um mapa de posições (linha/coluna originais) para que as fases
 *      seguintes reportem erros no lugar certo do arquivo original.
 *
 * Implementado como um autômato de estados: NORMAL, EM_TEXTO, EM_COMENTARIO.
 */
#include "preproc.h"

#include <stdlib.h>
#include <string.h>

#define MAX_INCLUSAO 16

static const char *pilha_inclusao[MAX_INCLUSAO];
static int npilha;

/* Linha em construção: texto limpo + coluna original de cada caractere */
typedef struct {
    Buffer texto;
    int *colunas;
    int ncol, capcol;
    int linha_original;
} LinhaAtual;

static void linha_iniciar(LinhaAtual *l, int linha) {
    buf_init(&l->texto);
    l->colunas = NULL;
    l->ncol = l->capcol = 0;
    l->linha_original = linha;
}

static void linha_adicionar(LinhaAtual *l, char c, int coluna) {
    buf_putc(&l->texto, c);
    VEC_PUSH(l->colunas, l->ncol, l->capcol, coluna);
}

static bool ultimo_eh_espaco(const LinhaAtual *l) {
    return l->texto.tam > 0 && l->texto.dados[l->texto.tam - 1] == ' ';
}

static bool processar_arquivo(const char *caminho, FontePreprocessada *saida,
                              Posicao origem);

/* Reconhece a diretiva:  incluir "arquivo.fm"   (linha inteira) */
static char *diretiva_incluir(const char *linha) {
    if (strncmp(linha, "incluir ", 8) != 0) return NULL;
    const char *p = linha + 8;
    if (*p != '"') return NULL;
    const char *fim = strchr(p + 1, '"');
    if (!fim || fim[1] != '\0') return NULL;
    return xstrndup(p + 1, (size_t)(fim - p - 1));
}

static char *resolver_caminho(const char *base, const char *relativo) {
    if (relativo[0] == '/') return xstrdup(relativo);
    const char *barra = strrchr(base, '/');
    if (!barra) return xstrdup(relativo);
    Buffer b;
    buf_init(&b);
    buf_putn(&b, base, (size_t)(barra - base + 1));
    buf_puts(&b, relativo);
    return b.dados;
}

/* Fecha a linha atual: remove espaço final, descarta se vazia,
 * trata 'incluir' ou anexa ao resultado. */
static bool linha_finalizar(LinhaAtual *l, const char *arquivo,
                            FontePreprocessada *saida) {
    bool ok = true;
    if (ultimo_eh_espaco(l)) {
        l->texto.dados[--l->texto.tam] = '\0';
        l->ncol--;
    }
    if (l->texto.tam == 0) {
        free(l->texto.dados);
        free(l->colunas);
        return true;
    }
    char *incluido = diretiva_incluir(l->texto.dados);
    if (incluido) {
        Posicao pos = { arquivo, l->linha_original, l->colunas[0] };
        char *caminho = resolver_caminho(arquivo, incluido);
        ok = processar_arquivo(caminho, saida, pos);
        free(incluido);
        free(l->texto.dados);
        free(l->colunas);
        return ok;
    }
    buf_putn(&saida->texto, l->texto.dados, l->texto.tam);
    buf_putc(&saida->texto, '\n');
    LinhaOrigem o = { arquivo, l->linha_original, l->colunas, l->ncol };
    VEC_PUSH(saida->linhas, saida->nlinhas, saida->caplinhas, o);
    free(l->texto.dados);
    return true;
}

static bool processar_arquivo(const char *caminho, FontePreprocessada *saida,
                              Posicao origem) {
    for (int i = 0; i < npilha; i++) {
        if (strcmp(pilha_inclusao[i], caminho) == 0) {
            diag_erro(FASE_PRE, origem, "PRE03",
                      "remova a inclusão que forma o ciclo",
                      "inclusão circular do arquivo '%s'", caminho);
            return false;
        }
    }
    if (npilha >= MAX_INCLUSAO) {
        diag_erro(FASE_PRE, origem, "PRE03", NULL,
                  "inclusões aninhadas demais (máximo %d)", MAX_INCLUSAO);
        return false;
    }
    char *fonte = ler_arquivo(caminho);
    if (!fonte) {
        diag_erro(FASE_PRE, origem, "PRE02",
                  "verifique o nome e o caminho do arquivo",
                  "não foi possível abrir o arquivo '%s'", caminho);
        return false;
    }
    diag_registrar_fonte(caminho, fonte);
    pilha_inclusao[npilha++] = caminho;

    enum { NORMAL, EM_TEXTO, EM_COMENTARIO } estado = NORMAL;
    Posicao inicio_comentario = { caminho, 0, 0 };
    bool ok = true;
    int linha = 1, coluna = 1;
    LinhaAtual atual;
    linha_iniciar(&atual, linha);

    for (size_t i = 0; fonte[i]; i++) {
        char c = fonte[i];
        char prox = fonte[i + 1];

        if (c == '\r') continue;                     /* CRLF -> LF */
        if (c == '\n') {
            if (estado == EM_TEXTO) estado = NORMAL; /* léxico acusará texto aberto */
            ok &= linha_finalizar(&atual, caminho, saida);
            linha++;
            coluna = 1;
            linha_iniciar(&atual, linha);
            continue;
        }

        switch (estado) {
        case EM_COMENTARIO:                          /* dentro de um comentário de bloco */
            if (c == '*' && prox == '/') {
                estado = NORMAL;
                i++;
                coluna++;
                if (atual.texto.tam > 0 && !ultimo_eh_espaco(&atual))
                    linha_adicionar(&atual, ' ', coluna - 1);
            }
            break;

        case EM_TEXTO:                               /* dentro de "..." */
            linha_adicionar(&atual, c, coluna);
            if (c == '\\' && prox && prox != '\n' && prox != '\r') {
                linha_adicionar(&atual, prox, coluna + 1);
                i++;
                coluna++;
            } else if (c == '"') {
                estado = NORMAL;
            }
            break;

        case NORMAL:
            if (c == '"') {
                estado = EM_TEXTO;
                linha_adicionar(&atual, c, coluna);
            } else if (c == '#') {                   /* comentário de linha */
                while (fonte[i + 1] && fonte[i + 1] != '\n') i++;
            } else if (c == '/' && prox == '*') {    /* comentário de bloco */
                estado = EM_COMENTARIO;
                inicio_comentario.linha = linha;
                inicio_comentario.coluna = coluna;
                i++;
                coluna++;
            } else if (c == ' ' || c == '\t' || c == '\f' || c == '\v') {
                if (atual.texto.tam > 0 && !ultimo_eh_espaco(&atual))
                    linha_adicionar(&atual, ' ', coluna);
            } else {
                linha_adicionar(&atual, c, coluna);
            }
            break;
        }
        if (((unsigned char)c & 0xC0) != 0x80) coluna++;   /* conta caracteres, não bytes UTF-8 */
    }
    ok &= linha_finalizar(&atual, caminho, saida);

    if (estado == EM_COMENTARIO) {
        diag_erro(FASE_PRE, inicio_comentario, "PRE01",
                  "feche o comentário de bloco com '*/'",
                  "comentário de bloco '/*' não foi fechado");
        ok = false;
    }
    npilha--;
    return ok;
}

bool preprocessar(const char *caminho, FontePreprocessada *saida) {
    buf_init(&saida->texto);
    saida->principal = caminho;
    saida->linhas = NULL;
    saida->nlinhas = saida->caplinhas = 0;
    Posicao origem = { caminho, 0, 0 };
    return processar_arquivo(caminho, saida, origem);
}

/* Converte (linha, coluna) do texto limpo para a posição original. */
Posicao fonte_posicao(const FontePreprocessada *f, int linha, int coluna) {
    Posicao p = { f->principal, 1, 1 };
    if (f->nlinhas == 0) return p;
    if (linha < 1) linha = 1;
    if (linha > f->nlinhas) {                    /* fim de arquivo */
        const LinhaOrigem *u = &f->linhas[f->nlinhas - 1];
        p.arquivo = u->arquivo;
        p.linha = u->linha;
        p.coluna = u->ncolunas ? u->colunas[u->ncolunas - 1] + 1 : 1;
        return p;
    }
    const LinhaOrigem *o = &f->linhas[linha - 1];
    p.arquivo = o->arquivo;
    p.linha = o->linha;
    if (coluna >= 1 && coluna <= o->ncolunas) p.coluna = o->colunas[coluna - 1];
    else p.coluna = o->ncolunas ? o->colunas[o->ncolunas - 1] + 1 : 1;
    return p;
}

void fonte_imprimir(const FontePreprocessada *f, FILE *out) {
    fprintf(out, "=== Código após o pré-processamento (%d linhas úteis) ===\n",
            f->nlinhas);
    const char *p = f->texto.dados;
    for (int i = 0; i < f->nlinhas; i++) {
        const char *fim = strchr(p, '\n');
        const char *nome = strrchr(f->linhas[i].arquivo, '/');
        nome = nome ? nome + 1 : f->linhas[i].arquivo;
        fprintf(out, "%3d  [%s:%d]  %.*s\n", i + 1, nome, f->linhas[i].linha,
                (int)(fim - p), p);
        p = fim + 1;
    }
}
