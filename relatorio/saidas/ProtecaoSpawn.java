// Gerado automaticamente pelo compilador FMSL (fmc) a partir de 'protecao_spawn.fm'.
// Não edite este arquivo: altere o código .fm e traduza novamente.
package fm.gerado;

import br.pucgo.fm.runtime.*;

public final class ProtecaoSpawn extends ScriptFM {

    // ----- variáveis globais -----
    private long RAIO; // const
    private long bloqueios;

    public ProtecaoSpawn() {
        super("ProtecaoSpawn", "2.1", "Gabriel Magela");
    }

    @Override
    protected void iniciar() {
        RAIO = 50L;
        bloqueios = 0L;
        aoQuebrarBloco(this::quandoQuebrarBloco);
        aoColocarBloco(this::quandoColocarBloco);
        registrarComando("spawn", "Teleporta para o spawn", null,
                new String[] {}, new TipoArgumento[] {}, this::comando_spawn);
        registrarComando("bloqueios", "Mostra quantas ações foram bloqueadas", "spawn.admin",
                new String[] {}, new TipoArgumento[] {}, this::comando_bloqueios);
    }

    // funcao dentro_do_spawn  (linha 10)
    private boolean fn_dentro_do_spawn(long x, long z) {
        return (((x >= (-RAIO)) && (x <= RAIO)) && (z >= (-RAIO))) && (z <= RAIO);
    }

    // funcao pode_construir  (linha 14)
    private boolean fn_pode_construir(Jogador j) {
        return tem_permissao(j, "spawn.construir");
    }

    // quando quebrar_bloco  (linha 18): jogador quebra um bloco
    private void quandoQuebrarBloco(Jogador jogador, Bloco bloco, Evento evento__) {
        if (fn_dentro_do_spawn(bloco.x(), bloco.z()) && (!fn_pode_construir(jogador))) {
            evento__.cancelar();
            bloqueios = bloqueios + 1L;
            enviar(jogador, ("&cO spawn é protegido! (raio de " + FM.txt(RAIO)) + " blocos)");
        } else if (FM.igual(bloco.tipo(), "DIAMOND_ORE")) {
            anunciar(((((((jogador.nome() + " encontrou diamantes em ") + FM.txt(bloco.x())) + ", ") + FM.txt(bloco.y())) + ", ") + FM.txt(bloco.z())) + "!");
        }
    }

    // quando colocar_bloco  (linha 28): jogador coloca um bloco
    private void quandoColocarBloco(Jogador jogador, Bloco bloco, Evento evento__) {
        if (FM.igual(bloco.tipo(), "TNT")) {
            evento__.cancelar();
            enviar(jogador, "&cTNT não é permitida neste servidor.");
        }
    }

    // comando "/spawn"  (linha 35)
    private void comando_spawn(Jogador jogador, Object[] args__) {
        teleportar(jogador, 0.5, 64L, 0.5);
    }

    // comando "/bloqueios"  (linha 39)
    private void comando_bloqueios(Jogador jogador, Object[] args__) {
        enviar(jogador, "Ações bloqueadas até agora: " + FM.txt(bloqueios));
    }
}
