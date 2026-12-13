package br.pucgo.fm.runtime;

/** Evento em andamento. cancelar_evento() em FMSL vira evento.cancelar(). */
public final class Evento {
    private final Runnable aoCancelar;
    private boolean cancelado;

    public Evento(Runnable aoCancelar) {
        this.aoCancelar = aoCancelar;
    }

    public static Evento naoCancelavel() {
        return new Evento(() -> { });
    }

    public void cancelar() {
        cancelado = true;
        aoCancelar.run();
    }

    public boolean cancelado() {
        return cancelado;
    }
}
