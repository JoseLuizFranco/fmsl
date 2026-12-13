package br.pucgo.fm.runtime;

/** Jogador visto pelo script FMSL. Implementado pelo simulador e pelo adaptador Paper. */
public interface Jogador {
    String nome();
    double vida();
    void definirVida(double vida);
    long nivel();
    void definirNivel(long nivel);
    String mundo();
    double x();
    double y();
    double z();

    void enviar(String mensagem);
    void curar();
    void darItem(String item, long quantidade);
    void teleportar(double x, double y, double z);
    void tocarSom(String som);
    boolean temPermissao(String permissao);
}
