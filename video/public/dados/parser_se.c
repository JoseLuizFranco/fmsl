static Stmt *se(Parser *p, Posicao abertura) {
    Stmt *s = stmt_novo(ST_SE, avancar(p)->pos);
    s->cond = expressao(p);
    esperar(p, TK_ENTAO, "a sintaxe é: se condicao entao ... fim");
    bloco(p, &s->corpo, "se", abertura);
    if (aceitar(p, TK_SENAO)) {
        if (eh(p, TK_SE)) {                    /* senao se ... (um único 'fim') */
            s->senao_se = true;
            Stmt *encadeado = se(p, abertura);
            VEC_PUSH(s->senao.itens, s->senao.n, s->senao.cap, encadeado);
            return s;
        }
        bloco(p, &s->senao, "se", abertura);
    }
    fechar(p, "se", abertura);
    return s;
}
