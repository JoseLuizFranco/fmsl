static void disparar(TipoEvento tipo, JogadorSim *j, BlocoSim *b, const char *msg) {
    for (int i = 0; i < P->neventos; i++) {
        Evento *ev = P->eventos[i];
        if (ev->tipo != tipo) continue;
        bool canc = false;
        int base_salva = base, n_salvo = nvars;
        base = nvars;
        cancelado = &canc;
        Valor vj = {0};
        vj.t = T_JOGADOR;
        vj.j = j;
        definir("jogador", vj);
        if (b) { Valor vb = {0}; vb.t = T_BLOCO; vb.bl = b; definir("bloco", vb); }
        if (msg) definir("mensagem", v_txt(msg));
        executar_bloco(&ev->corpo);
        nvars = n_salvo;
        base = base_salva;
        cancelado = NULL;
        return;
    }
}
