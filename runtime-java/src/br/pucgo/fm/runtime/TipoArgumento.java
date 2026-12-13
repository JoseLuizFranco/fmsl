package br.pucgo.fm.runtime;

/** Tipos aceitos como parâmetros de comandos (/comando arg1 arg2). */
public enum TipoArgumento {
    INTEIRO("inteiro"), DECIMAL("decimal"), TEXTO("texto"), LOGICO("logico");

    private final String nomeFm;

    TipoArgumento(String nomeFm) {
        this.nomeFm = nomeFm;
    }

    public String nomeFm() {
        return nomeFm;
    }

    /** Converte o texto digitado; devolve null se for inválido. */
    public Object converter(String s) {
        try {
            switch (this) {
                case INTEIRO:
                    return s.matches("[+-]?\\d+") ? Long.parseLong(s) : null;
                case DECIMAL:
                    return s.matches("[+-]?(\\d+\\.?\\d*|\\.\\d+)([eE][+-]?\\d+)?") ? Double.parseDouble(s) : null;
                case LOGICO:
                    return s.equals("verdadeiro") ? Boolean.TRUE : s.equals("falso") ? Boolean.FALSE : null;
                default:
                    return s;
            }
        } catch (NumberFormatException e) {
            return null;
        }
    }
}
