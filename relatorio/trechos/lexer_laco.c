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
