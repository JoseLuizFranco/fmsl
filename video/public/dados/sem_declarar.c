static void declarar(const char *nome, Tipo tipo, bool constante, bool contexto, Posicao pos) {
    Simbolo *s = buscar(nome);
    if (s) {
        if (s->contexto)
            erro(pos, "SEM02", "escolha outro nome", "'%s' já é uma variável de contexto de '%s'",
                 nome, ctx_nome);
        else if (s->nivel == nivel)
            erro(pos, "SEM02", "use outro nome ou remova 'var' para apenas atribuir",
                 "declaração duplicada: '%s' já foi declarada na linha %d", nome, s->pos.linha);
        else
            erro(pos, "SEM02", "FMSL não permite esconder variáveis: escolha outro nome",
                 "'%s' já foi declarada na linha %d (escopo externo)", nome, s->pos.linha);
        return;
    }
    Simbolo novo = { nome, tipo, constante, contexto, pos, nivel };
    VEC_PUSH(tabela, nsimb, capsimb, novo);
}
