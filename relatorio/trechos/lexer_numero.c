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
