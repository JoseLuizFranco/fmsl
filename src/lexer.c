/*
 * lexer.c - Passo 2: analisador léxico.
 *
 * Lê o texto produzido pelo pré-processador caractere a caractere e agrupa
 * os caracteres em LEXEMAS, classificando cada um em um TOKEN.
 * Funciona como um autômato finito: o primeiro caractere decide o "ramo"
 * (letra -> identificador/palavra reservada, dígito -> número, aspas -> texto,
 * símbolo -> operador/delimitador) e o laço consome o maior lexema possível
 * (regra do "maior casamento" / maximal munch: '<=' vence '<').
 *
 * Erros léxicos detectados (a análise CONTINUA para reportar todos):
 *   LEX01 caractere inválido   LEX02 texto não terminado
 *   LEX03 número malformado    LEX04 escape inválido em texto
 */
#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* ------------ tabela de palavras reservadas (com e sem acento) ------------ */
typedef struct { const char *palavra; TipoToken tipo; } Reservada;

static const Reservada reservadas[] = {
    {"plugin", TK_PLUGIN},       {"versao", TK_VERSAO},     {"versão", TK_VERSAO},
    {"autor", TK_AUTOR},         {"var", TK_VAR},           {"const", TK_CONST},
    {"funcao", TK_FUNCAO},       {"função", TK_FUNCAO},     {"retorne", TK_RETORNE},
    {"quando", TK_QUANDO},       {"comando", TK_COMANDO},   {"descricao", TK_DESCRICAO},
    {"descrição", TK_DESCRICAO}, {"permissao", TK_PERMISSAO}, {"permissão", TK_PERMISSAO},
    {"a_cada", TK_A_CADA},       {"segundos", TK_SEGUNDOS}, {"se", TK_SE},
    {"entao", TK_ENTAO},         {"então", TK_ENTAO},       {"senao", TK_SENAO},
    {"senão", TK_SENAO},         {"enquanto", TK_ENQUANTO}, {"faca", TK_FACA},
    {"faça", TK_FACA},           {"repita", TK_REPITA},     {"vezes", TK_VEZES},
    {"para", TK_PARA},           {"de", TK_DE},             {"ate", TK_ATE},
    {"até", TK_ATE},             {"fim", TK_FIM},           {"e", TK_E},
    {"ou", TK_OU},               {"nao", TK_NAO},           {"não", TK_NAO},
    {"verdadeiro", TK_VERDADEIRO}, {"falso", TK_FALSO},     {"inteiro", TK_T_INTEIRO},
    {"decimal", TK_T_DECIMAL},   {"texto", TK_T_TEXTO},     {"logico", TK_T_LOGICO},
    {"lógico", TK_T_LOGICO},     {"Jogador", TK_T_JOGADOR}, {"Bloco", TK_T_BLOCO},
};

static const char *nomes[TK_QTD] = {
    [TK_FIM_ARQUIVO] = "FIM_ARQUIVO", [TK_IDENT] = "IDENT", [TK_INTEIRO] = "NUM_INTEIRO",
    [TK_DECIMAL] = "NUM_DECIMAL", [TK_TEXTO] = "TEXTO", [TK_PLUGIN] = "PLUGIN",
    [TK_VERSAO] = "VERSAO", [TK_AUTOR] = "AUTOR", [TK_VAR] = "VAR", [TK_CONST] = "CONST",
    [TK_FUNCAO] = "FUNCAO", [TK_RETORNE] = "RETORNE", [TK_QUANDO] = "QUANDO",
    [TK_COMANDO] = "COMANDO", [TK_DESCRICAO] = "DESCRICAO", [TK_PERMISSAO] = "PERMISSAO",
    [TK_A_CADA] = "A_CADA", [TK_SEGUNDOS] = "SEGUNDOS", [TK_SE] = "SE",
    [TK_ENTAO] = "ENTAO", [TK_SENAO] = "SENAO", [TK_ENQUANTO] = "ENQUANTO",
    [TK_FACA] = "FACA", [TK_REPITA] = "REPITA", [TK_VEZES] = "VEZES", [TK_PARA] = "PARA",
    [TK_DE] = "DE", [TK_ATE] = "ATE", [TK_FIM] = "FIM", [TK_E] = "E", [TK_OU] = "OU",
    [TK_NAO] = "NAO", [TK_VERDADEIRO] = "VERDADEIRO", [TK_FALSO] = "FALSO",
    [TK_T_INTEIRO] = "T_INTEIRO", [TK_T_DECIMAL] = "T_DECIMAL", [TK_T_TEXTO] = "T_TEXTO",
    [TK_T_LOGICO] = "T_LOGICO", [TK_T_JOGADOR] = "T_JOGADOR", [TK_T_BLOCO] = "T_BLOCO",
    [TK_MAIS] = "MAIS", [TK_MENOS] = "MENOS", [TK_ASTERISCO] = "MULT",
    [TK_BARRA] = "DIVIDIDO", [TK_PORCENTO] = "RESTO", [TK_IGUAL] = "IGUAL",
    [TK_DIFERENTE] = "DIFERENTE", [TK_MENOR] = "MENOR", [TK_MENOR_IGUAL] = "MENOR_IGUAL",
    [TK_MAIOR] = "MAIOR", [TK_MAIOR_IGUAL] = "MAIOR_IGUAL", [TK_ATRIBUICAO] = "ATRIBUICAO",
    [TK_ABRE_PAR] = "ABRE_PAR", [TK_FECHA_PAR] = "FECHA_PAR", [TK_VIRGULA] = "VIRGULA",
    [TK_DOIS_PONTOS] = "DOIS_PONTOS", [TK_PONTO] = "PONTO",
};

const char *token_nome(TipoToken t) { return (t >= 0 && t < TK_QTD) ? nomes[t] : "?"; }

const char *token_categoria(TipoToken t) {
    switch (t) {
    case TK_FIM_ARQUIVO: return "FIM_ARQUIVO";
    case TK_IDENT: return "IDENTIFICADOR";
    case TK_INTEIRO: case TK_DECIMAL: return "NUMERO";
    case TK_TEXTO: return "LITERAL_TEXTO";
    case TK_VERDADEIRO: case TK_FALSO: return "LITERAL_LOGICO";
    case TK_E: case TK_OU: case TK_NAO: return "OP_LOGICO";
    case TK_T_INTEIRO: case TK_T_DECIMAL: case TK_T_TEXTO:
    case TK_T_LOGICO: case TK_T_JOGADOR: case TK_T_BLOCO: return "TIPO";
    case TK_MAIS: case TK_MENOS: case TK_ASTERISCO: case TK_BARRA:
    case TK_PORCENTO: return "OP_ARITMETICO";
    case TK_IGUAL: case TK_DIFERENTE: case TK_MENOR: case TK_MENOR_IGUAL:
    case TK_MAIOR: case TK_MAIOR_IGUAL: return "OP_RELACIONAL";
    case TK_ATRIBUICAO: return "ATRIBUICAO";
    case TK_ABRE_PAR: case TK_FECHA_PAR: case TK_VIRGULA:
    case TK_DOIS_PONTOS: case TK_PONTO: return "DELIMITADOR";
    default: return "PALAVRA_RESERVADA";
    }
}

/* ------------------------- estado do analisador ------------------------- */
typedef struct {
    const FontePreprocessada *fonte;
    const char *p;        /* próximo caractere a ler */
    int linha, coluna;    /* posição no texto pré-processado */
    ListaTokens *saida;
    bool ok;
} Lexer;

static Posicao posicao(Lexer *lx, int linha, int coluna) {
    return fonte_posicao(lx->fonte, linha, coluna);
}

static char avancar(Lexer *lx) {
    char c = *lx->p++;
    if (c == '\n') { lx->linha++; lx->coluna = 1; }
    else lx->coluna++;
    return c;
}

static bool eh_inicio_ident(unsigned char c) {
    return isalpha(c) || c == '_' || c >= 0x80;   /* >= 0x80: letras acentuadas UTF-8 */
}
static bool eh_ident(unsigned char c) { return eh_inicio_ident(c) || isdigit(c); }

static void emitir(Lexer *lx, TipoToken tipo, const char *ini, size_t n, Posicao pos) {
    Token t = {0};
    t.tipo = tipo;
    t.lexema = xstrndup(ini, n);
    t.pos = pos;
    VEC_PUSH(lx->saida->itens, lx->saida->n, lx->saida->cap, t);
}

static void erro(Lexer *lx, Posicao pos, const char *cod, const char *dica,
                 const char *fmt, const char *arg) {
    diag_erro(FASE_LEXICA, pos, cod, dica, fmt, arg);
    lx->ok = false;
}

/* identificador ou palavra reservada */
static void ler_identificador(Lexer *lx, Posicao pos) {
    const char *ini = lx->p;
    while (eh_ident((unsigned char)*lx->p)) avancar(lx);
    size_t n = (size_t)(lx->p - ini);
    TipoToken tipo = TK_IDENT;
    for (size_t i = 0; i < sizeof reservadas / sizeof reservadas[0]; i++) {
        if (strlen(reservadas[i].palavra) == n && strncmp(reservadas[i].palavra, ini, n) == 0) {
            tipo = reservadas[i].tipo;
            break;
        }
    }
    emitir(lx, tipo, ini, n, pos);
}

/* NUM_INTEIRO: dígito+     NUM_DECIMAL: dígito+ '.' dígito+ */
static void ler_numero(Lexer *lx, Posicao pos) {
    const char *ini = lx->p;
    bool decimal = false, malformado = false;
    while (isdigit((unsigned char)*lx->p)) avancar(lx);
    if (*lx->p == '.') {
        decimal = true;
        avancar(lx);
        if (!isdigit((unsigned char)*lx->p)) malformado = true;
        while (isdigit((unsigned char)*lx->p)) avancar(lx);
    }
    /* "12abc", "3.4.5": consome o resto do lexema inválido */
    while (eh_ident((unsigned char)*lx->p) ||
           (*lx->p == '.' && isdigit((unsigned char)lx->p[1]))) {
        malformado = true;
        avancar(lx);
    }
    size_t n = (size_t)(lx->p - ini);
    if (malformado) {
        char *lex = xstrndup(ini, n);
        erro(lx, pos, "LEX03",
             "números decimais usam ponto e dígitos dos dois lados (ex.: 2.5); "
             "identificadores não podem começar com dígito",
             "número malformado '%s'", lex);
        free(lex);
        return;
    }
    emitir(lx, decimal ? TK_DECIMAL : TK_INTEIRO, ini, n, pos);
    Token *t = &lx->saida->itens[lx->saida->n - 1];
    errno = 0;
    if (decimal) t->decimal = strtod(t->lexema, NULL);
    else t->inteiro = strtoll(t->lexema, NULL, 10);
    if (errno == ERANGE) {
        lx->saida->n--;
        erro(lx, pos, "LEX03", NULL, "número '%s' fora do intervalo permitido", t->lexema);
    }
}

/* TEXTO: '"' ( caractere | '\' escape )* '"'   (não pode quebrar linha) */
static void ler_texto(Lexer *lx, Posicao pos) {
    const char *ini = lx->p;
    avancar(lx);                                  /* aspas de abertura */
    Buffer valor;
    buf_init(&valor);
    while (*lx->p && *lx->p != '"' && *lx->p != '\n') {
        char c = avancar(lx);
        if (c == '\\') {
            Posicao pesc = posicao(lx, lx->linha, lx->coluna - 1);
            char e = *lx->p ? avancar(lx) : '\0';
            switch (e) {
            case 'n': buf_putc(&valor, '\n'); break;
            case 't': buf_putc(&valor, '\t'); break;
            case '"': buf_putc(&valor, '"'); break;
            case '\\': buf_putc(&valor, '\\'); break;
            default: {
                char s[3] = { '\\', e, '\0' };
                erro(lx, pesc, "LEX04", "escapes válidos: \\n \\t \\\" \\\\",
                     "sequência de escape inválida '%s'", s);
            }
            }
        } else {
            buf_putc(&valor, c);
        }
    }
    if (*lx->p != '"') {
        erro(lx, pos, "LEX02", "feche o texto com aspas (\") na mesma linha",
             "texto não terminado%s", "");
        free(valor.dados);
        return;
    }
    avancar(lx);                                  /* aspas de fechamento */
    emitir(lx, TK_TEXTO, ini, (size_t)(lx->p - ini), pos);
    lx->saida->itens[lx->saida->n - 1].texto = valor.dados;
}

/* Operadores e delimitadores (maior casamento: "==" antes de "=") */
static bool ler_simbolo(Lexer *lx, Posicao pos) {
    const char *ini = lx->p;
    char c = lx->p[0], d = lx->p[1];
    TipoToken tipo;
    int tam = 1;
    switch (c) {
    case '+': tipo = TK_MAIS; break;
    case '-': tipo = TK_MENOS; break;
    case '*': tipo = TK_ASTERISCO; break;
    case '/': tipo = TK_BARRA; break;
    case '%': tipo = TK_PORCENTO; break;
    case '(': tipo = TK_ABRE_PAR; break;
    case ')': tipo = TK_FECHA_PAR; break;
    case ',': tipo = TK_VIRGULA; break;
    case ':': tipo = TK_DOIS_PONTOS; break;
    case '.': tipo = TK_PONTO; break;
    case '=': if (d == '=') { tipo = TK_IGUAL; tam = 2; } else tipo = TK_ATRIBUICAO; break;
    case '<': if (d == '=') { tipo = TK_MENOR_IGUAL; tam = 2; } else tipo = TK_MENOR; break;
    case '>': if (d == '=') { tipo = TK_MAIOR_IGUAL; tam = 2; } else tipo = TK_MAIOR; break;
    case '!':
        if (d == '=') { tipo = TK_DIFERENTE; tam = 2; break; }
        /* fallthrough */
    default:
        return false;
    }
    for (int i = 0; i < tam; i++) avancar(lx);
    emitir(lx, tipo, ini, (size_t)tam, pos);
    return true;
}

/* Dicas para símbolos que iniciantes (e LLMs treinados em outras
 * linguagens) costumam digitar por engano. */
static const char *dica_simbolo(char c, char d) {
    switch (c) {
    case '!': return "para negar use a palavra 'nao'; para diferença use '!='";
    case '&': return d == '&' ? "em FMSL o 'E' lógico é a palavra 'e'" : NULL;
    case '|': return d == '|' ? "em FMSL o 'OU' lógico é a palavra 'ou'" : NULL;
    case ';': return "FMSL não usa ';' - cada comando termina sozinho";
    case '{': case '}': return "blocos em FMSL terminam com a palavra 'fim'";
    case '[': case ']': return "FMSL não possui colchetes";
    case '\'': return "textos usam aspas duplas: \"exemplo\"";
    default: return NULL;
    }
}

bool analisar_lexico(const FontePreprocessada *f, ListaTokens *saida) {
    Lexer lx = { f, f->texto.dados, 1, 1, saida, true };
    saida->itens = NULL;
    saida->n = saida->cap = 0;

    while (*lx.p) {
        unsigned char c = (unsigned char)*lx.p;
        if (c == ' ' || c == '\n') { avancar(&lx); continue; }
        Posicao pos = posicao(&lx, lx.linha, lx.coluna);

        if (eh_inicio_ident(c))      ler_identificador(&lx, pos);
        else if (isdigit(c))         ler_numero(&lx, pos);
        else if (c == '"')           ler_texto(&lx, pos);
        else if (!ler_simbolo(&lx, pos)) {
            char s[2] = { (char)c, '\0' };
            erro(&lx, pos, "LEX01", dica_simbolo((char)c, lx.p[1]),
                 "caractere inválido '%s'", s);
            avancar(&lx);
            if ((c == '&' || c == '|') && (unsigned char)*lx.p == c) avancar(&lx);
        }
    }
    Token fim = {0};
    fim.tipo = TK_FIM_ARQUIVO;
    fim.lexema = xstrdup("<fim>");
    fim.pos = posicao(&lx, f->nlinhas + 1, 1);
    VEC_PUSH(saida->itens, saida->n, saida->cap, fim);
    return lx.ok;
}

void tokens_imprimir(const ListaTokens *l, FILE *out) {
    fprintf(out, "%-5s %-9s %-18s %-13s %s\n", "#", "LIN:COL", "CATEGORIA", "TOKEN", "LEXEMA");
    fprintf(out, "----- --------- ------------------ ------------- ----------------\n");
    for (int i = 0; i < l->n; i++) {
        const Token *t = &l->itens[i];
        char lc[32];
        snprintf(lc, sizeof lc, "%d:%d", t->pos.linha, t->pos.coluna);
        fprintf(out, "%-5d %-9s %-18s %-13s %s\n", i + 1, lc, token_categoria(t->tipo),
                token_nome(t->tipo), t->lexema);
    }
    fprintf(out, "Total: %d tokens\n", l->n);
}
