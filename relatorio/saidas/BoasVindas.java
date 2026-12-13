// Gerado automaticamente pelo compilador FMSL (fmc) a partir de 'boas_vindas.fm'.
// Não edite este arquivo: altere o código .fm e traduza novamente.
package fm.gerado;

import br.pucgo.fm.runtime.*;

public final class BoasVindas extends ScriptFM {

    // ----- variáveis globais -----
    private String VERDE; // const
    private String AMARELO; // const
    private String VERMELHO; // const
    private long visitas;
    private String SAUDACAO; // const
    private double VIDA_MAXIMA; // const

    public BoasVindas() {
        super("BoasVindas", "1.0", "Franco & Magela");
    }

    @Override
    protected void iniciar() {
        VERDE = "&a";
        AMARELO = "&e";
        VERMELHO = "&c";
        visitas = 0L;
        SAUDACAO = "Bem-vindo ao servidor";
        VIDA_MAXIMA = 20.0;
        aoEntrar(this::quandoEntrar);
        aoSair(this::quandoSair);
        aoConversar(this::quandoConversar);
        registrarComando("curar", "Restaura toda a sua vida", null,
                new String[] {}, new TipoArgumento[] {}, this::comando_curar);
        registrarComando("contagem", "Faz uma contagem regressiva", null,
                new String[] {"n"}, new TipoArgumento[] {TipoArgumento.INTEIRO}, this::comando_contagem);
        aCada(60L, this::temporizador_1);
    }

    // funcao saudar  (linha 16)
    private String fn_saudar(String nome, long numero) {
        return ((((VERDE + SAUDACAO) + ", ") + nome) + "! Você é o visitante #") + FM.txt(numero);
    }

    // quando entrar  (linha 20): jogador entra no servidor
    private void quandoEntrar(Jogador jogador, Evento evento__) {
        visitas = visitas + 1L;
        enviar(jogador, fn_saudar(jogador.nome(), visitas));
        if (visitas == 1L) {
            anunciar(jogador.nome() + " foi o primeiro a chegar hoje!");
            dar_item(jogador, "DIAMOND", 1L);
        } else if (FM.mod(visitas, 10L) == 0L) {
            anunciar(("Visita especial número " + FM.txt(visitas)) + "!");
        }
    }

    // quando sair  (linha 31): jogador sai do servidor
    private void quandoSair(Jogador jogador, Evento evento__) {
        escrever((jogador.nome() + " saiu. Jogadores restantes: ") + FM.txt(jogadores_online() - 1L));
    }

    // quando conversar  (linha 35): jogador envia mensagem no chat
    private void quandoConversar(Jogador jogador, String mensagem, Evento evento__) {
        if (FM.igual(mensagem, "ajuda")) {
            enviar(jogador, AMARELO + "Comandos: /curar e /contagem <n>");
            evento__.cancelar();
        }
    }

    // comando "/curar"  (linha 42)
    private void comando_curar(Jogador jogador, Object[] args__) {
        if (jogador.vida() < VIDA_MAXIMA) {
            curar(jogador);
            tocar_som(jogador, "ENTITY_PLAYER_LEVELUP");
        } else {
            enviar(jogador, "Sua vida já está cheia.");
        }
    }

    // comando "/contagem"  (linha 51)
    private void comando_contagem(Jogador jogador, Object[] args__) {
        long n = (Long) args__[0];
        if (n > 10L) {
            enviar(jogador, VERMELHO + "O máximo é 10.");
            return;
        }
        for (long i = 0L, fim1__ = n - 1L; i <= fim1__; i++) {
            enviar(jogador, ("" + FM.txt(n - i)) + "...");
        }
        enviar(jogador, VERDE + "Já!");
    }

    // a_cada ... segundos  (linha 62)
    private void temporizador_1() {
        anunciar("Total de visitas até agora: " + FM.txt(visitas));
    }
}
