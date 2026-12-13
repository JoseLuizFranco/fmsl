static bool compativel(Tipo destino, Tipo origem) {
    if (destino == T_ERRO || origem == T_ERRO) return true;
    return destino == origem || (destino == T_DECIMAL && origem == T_INTEIRO);
}
