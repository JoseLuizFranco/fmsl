static void fechar(Parser *p, const char *construcao, Posicao abertura) {
    if (aceitar(p, TK_FIM)) return;
    char buf[160], esp[160], dica[200];
    snprintf(esp, sizeof esp, "'fim' para fechar '%s' (aberto na linha %d)", construcao,
             abertura.linha);
    snprintf(dica, sizeof dica, "todo '%s' precisa terminar com 'fim'", construcao);
    erro_em(p, atual(p), dica, "esperado %s, mas foi encontrado %s", esp,
            descrever(atual(p), buf, sizeof buf));
}
