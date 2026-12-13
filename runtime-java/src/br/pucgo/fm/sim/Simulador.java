package br.pucgo.fm.sim;

import br.pucgo.fm.runtime.Bloco;
import br.pucgo.fm.runtime.ErroExecucaoFM;
import br.pucgo.fm.runtime.Evento;
import br.pucgo.fm.runtime.FM;
import br.pucgo.fm.runtime.Jogador;
import br.pucgo.fm.runtime.ScriptFM;
import br.pucgo.fm.runtime.Servidor;

import java.io.FileOutputStream;
import java.io.FileDescriptor;
import java.io.IOException;
import java.io.PrintStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Simulador de servidor Minecraft para a JVM.
 *
 * Executa uma classe gerada pelo fmc (FMSL -> Java) seguindo um arquivo de
 * cenário (.cen). A saída é idêntica à do interpretador em C, o que permite
 * verificar que a tradução preserva a semântica do programa.
 *
 * uso: java -cp <classes> br.pucgo.fm.sim.Simulador fm.gerado.Classe [cenario.cen]
 */
public final class Simulador {

    private static final PrintStream OUT =
            new PrintStream(new FileOutputStream(FileDescriptor.out), true, StandardCharsets.UTF_8);

    private final Map<String, JogadorSim> jogadores = new LinkedHashMap<>();
    private final ScriptFM script;
    private long relogio;

    private Simulador(ScriptFM script) {
        this.script = script;
    }

    // ------------------------------------------------------------ mundo simulado
    private final class JogadorSim implements Jogador {
        final String nome;
        double vida = 20.0;
        long nivel;
        double x, y = 64.0, z;
        boolean online;
        final List<String> permissoes = new ArrayList<>();

        JogadorSim(String nome) { this.nome = nome; }

        public String nome() { return nome; }
        public double vida() { return vida; }
        public void definirVida(double v) {
            vida = Math.max(0, Math.min(20, v));
            OUT.println("[ação] vida de " + nome + " definida para " + FM.txt(vida));
        }
        public long nivel() { return nivel; }
        public void definirNivel(long n) {
            nivel = Math.max(0, n);
            OUT.println("[ação] nível de " + nome + " definido para " + nivel);
        }
        public String mundo() { return "world"; }
        public double x() { return x; }
        public double y() { return y; }
        public double z() { return z; }
        public void enviar(String m) { OUT.println("[para " + nome + "] " + FM.semCores(m)); }
        public void curar() {
            vida = 20.0;
            OUT.println("[ação] " + nome + " foi curado (vida: 20.0)");
        }
        public void darItem(String item, long q) { OUT.println("[ação] " + nome + " recebeu " + q + "x " + item); }
        public void teleportar(double nx, double ny, double nz) {
            x = nx;
            y = ny;
            z = nz;
            OUT.println("[ação] " + nome + " foi teleportado para (" + FM.txt(x) + ", " + FM.txt(y) + ", "
                    + FM.txt(z) + ")");
        }
        public void tocarSom(String som) { OUT.println("[som] " + nome + " ouviu " + som); }
        public boolean temPermissao(String p) { return permissoes.contains(p) || permissoes.contains("*"); }
    }

    private record BlocoSim(String tipo, long x, long y, long z) implements Bloco { }

    private final Servidor servidor = new Servidor() {
        public void anunciar(String m) { OUT.println("[anúncio] " + FM.semCores(m)); }
        public void escrever(String m) { OUT.println("[console] " + FM.semCores(m)); }
        public long jogadoresOnline() { return jogadores.values().stream().filter(j -> j.online).count(); }
    };

    private static Evento evento() {
        return new Evento(() -> OUT.println("[evento cancelado]"));
    }

    // ------------------------------------------------------------ cenário
    private JogadorSim jogador(String nome, boolean criar) {
        JogadorSim j = jogadores.get(nome);
        if (j == null && criar) {
            j = new JogadorSim(nome);
            jogadores.put(nome, j);
        }
        return j;
    }

    private static void erroCenario(int linha, String msg) {
        OUT.println("!! cenário linha " + linha + ": " + msg);
    }

    private JogadorSim onlineOuErro(String nome, int linha) {
        JogadorSim j = jogador(nome, false);
        if (j == null || !j.online) {
            erroCenario(linha, "jogador não está online: " + nome);
            return null;
        }
        return j;
    }

    private static String resto(String linha, int k) {
        String s = linha;
        for (int i = 0; i < k; i++) s = s.replaceFirst("^[ \\t]*[^ \\t]+", "");
        return s.replaceFirst("^[ \\t]+", "");
    }

    private static Long inteiro(String s) {
        return s.matches("[+-]?\\d+") ? Long.parseLong(s) : null;
    }

    private void avancarTempo(long segundos) {
        for (long s = 0; s < segundos; s++) {
            relogio++;
            for (ScriptFM.TemporizadorFM t : script.temporizadores())
                if (relogio % t.intervaloSegundos() == 0) t.acao().run();
        }
    }

    private void executarCenario(List<String> linhas) {
        int nl = 0;
        for (String bruta : linhas) {
            nl++;
            String linha = bruta.replaceAll("[\\r \\t]+$", "").replaceFirst("^[ \\t]+", "");
            if (linha.isEmpty() || linha.startsWith("#")) continue;
            String[] w = linha.split("[ \\t]+");
            int n = w.length;
            String cmd = w[0];
            JogadorSim j;

            if (cmd.equals("entrar") && n == 2) {
                j = jogador(w[1], true);
                if (j.online) erroCenario(nl, "jogador já está online: " + w[1]);
                else {
                    j.online = true;
                    OUT.println(">> " + j.nome + " entrou no servidor");
                    script.dispararEntrar(j, Evento.naoCancelavel());
                }
            } else if (cmd.equals("sair") && n == 2) {
                if ((j = onlineOuErro(w[1], nl)) != null) {
                    OUT.println(">> " + j.nome + " saiu do servidor");
                    script.dispararSair(j, Evento.naoCancelavel());
                    j.online = false;
                }
            } else if (cmd.equals("morrer") && n == 2) {
                if ((j = onlineOuErro(w[1], nl)) != null) {
                    OUT.println(">> " + j.nome + " morreu");
                    script.dispararMorrer(j, Evento.naoCancelavel());
                }
            } else if (cmd.equals("conversar") && n >= 3) {
                if ((j = onlineOuErro(w[1], nl)) != null) {
                    String msg = resto(linha, 2);
                    OUT.println(">> <" + j.nome + "> " + msg);
                    script.dispararConversar(j, msg, evento());
                }
            } else if ((cmd.equals("quebrar") || cmd.equals("colocar")) && n == 6) {
                Long x = inteiro(w[3]), y = inteiro(w[4]), z = inteiro(w[5]);
                if (x == null || y == null || z == null) erroCenario(nl, "coordenadas inválidas");
                else if ((j = onlineOuErro(w[1], nl)) != null) {
                    boolean quebrar = cmd.equals("quebrar");
                    BlocoSim b = new BlocoSim(w[2], x, y, z);
                    OUT.println(">> " + j.nome + (quebrar ? " quebrou " : " colocou ") + b.tipo() + " em (" + x
                            + ", " + y + ", " + z + ")");
                    if (quebrar) script.dispararQuebrarBloco(j, b, evento());
                    else script.dispararColocarBloco(j, b, evento());
                }
            } else if (cmd.equals("comando") && n >= 3) {
                if ((j = onlineOuErro(w[1], nl)) != null) {
                    String nome = w[2].startsWith("/") ? w[2].substring(1) : w[2];
                    String[] args = Arrays.copyOfRange(w, 3, n);
                    OUT.println(">> " + j.nome + " executou /" + nome + (args.length > 0 ? " " + String.join(" ", args) : ""));
                    script.executarComando(j, nome, args);
                }
            } else if (cmd.equals("permissao") && n == 3) {
                j = jogador(w[1], true);
                j.permissoes.add(w[2]);
                OUT.println(">> " + j.nome + " recebeu a permissão " + w[2]);
            } else if (cmd.equals("esperar") && n == 2) {
                Long s = inteiro(w[1]);
                if (s == null || s < 0) erroCenario(nl, "tempo inválido: " + w[1]);
                else {
                    OUT.println(">> passam " + s + " segundos");
                    avancarTempo(s);
                }
            } else {
                erroCenario(nl, "instrução de cenário inválida: " + linha);
            }
        }
    }

    // ------------------------------------------------------------ main
    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.err.println("uso: Simulador <classe gerada> [cenario.cen]");
            System.exit(2);
        }
        ScriptFM script = (ScriptFM) Class.forName(args[0]).getDeclaredConstructor().newInstance();
        List<String> linhas = List.of();
        if (args.length > 1) {
            try {
                linhas = Files.readAllLines(Path.of(args[1]), StandardCharsets.UTF_8);
            } catch (IOException e) {
                System.err.println("não foi possível abrir o cenário '" + args[1] + "'");
                System.exit(4);
            }
        }
        Simulador sim = new Simulador(script);
        try {
            OUT.println("== Plugin " + script.nome() + (script.versao() != null ? " v" + script.versao() : "")
                    + " habilitado ==");
            script.habilitar(sim.servidor);
            sim.executarCenario(linhas);
            OUT.println("== Plugin " + script.nome() + " desabilitado ==");
        } catch (ErroExecucaoFM e) {
            OUT.flush();
            System.err.println("erro de execução [" + e.codigo() + "]: " + e.getMessage());
            System.exit(3);
        }
    }
}
