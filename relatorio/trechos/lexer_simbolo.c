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
