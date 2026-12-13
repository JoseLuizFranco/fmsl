package br.pucgo.fm.runtime;

/** Erro de execução de um script FMSL (ex.: EXE01 divisão por zero). */
public final class ErroExecucaoFM extends RuntimeException {
    private final String codigo;

    public ErroExecucaoFM(String codigo, String mensagem) {
        super(mensagem);
        this.codigo = codigo;
    }

    public String codigo() {
        return codigo;
    }
}
