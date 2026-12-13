package br.pucgo.fm.runtime;

/** Operações globais do servidor usadas pelas funções nativas da FMSL. */
public interface Servidor {
    void anunciar(String mensagem);
    void escrever(String mensagem);
    long jogadoresOnline();
}
