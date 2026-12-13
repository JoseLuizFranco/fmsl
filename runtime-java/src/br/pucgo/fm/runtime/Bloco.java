package br.pucgo.fm.runtime;

/** Bloco do mundo envolvido em um evento (quebrar_bloco / colocar_bloco). */
public interface Bloco {
    String tipo();
    long x();
    long y();
    long z();
}
