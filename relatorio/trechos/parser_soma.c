static Expr *soma(Parser *p) {
    Expr *e = termo(p);
    for (;;) {
        Operador op;
        if (eh(p, TK_MAIS)) op = OP_SOMA;
        else if (eh(p, TK_MENOS)) op = OP_SUB;
        else return e;
        Posicao pos = avancar(p)->pos;
        e = binaria(op, e, termo(p), pos);
    }
}
