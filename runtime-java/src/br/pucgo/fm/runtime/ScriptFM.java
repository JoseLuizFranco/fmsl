package br.pucgo.fm.runtime;

import java.util.ArrayList;
import java.util.Collection;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Classe base de todo plugin FMSL traduzido para Java.
 *
 * O código gerado pelo fmc estende esta classe, registra seus eventos,
 * comandos e temporizadores em iniciar() e chama as funções nativas
 * (enviar, anunciar, curar...) que estão definidas aqui com o MESMO nome
 * usado na linguagem. O "hospedeiro" (simulador de console ou servidor
 * Paper) fornece o Servidor e dispara os eventos.
 */
public abstract class ScriptFM {

    @FunctionalInterface
    public interface ManipuladorJogador { void executar(Jogador jogador, Evento evento); }

    @FunctionalInterface
    public interface ManipuladorBloco { void executar(Jogador jogador, Bloco bloco, Evento evento); }

    @FunctionalInterface
    public interface ManipuladorConversa { void executar(Jogador jogador, String mensagem, Evento evento); }

    @FunctionalInterface
    public interface ManipuladorComando { void executar(Jogador jogador, Object[] argumentos); }

    /** Comando registrado (/nome arg1 arg2...). */
    public record ComandoFM(String nome, String descricao, String permissao, String[] parametros,
                            TipoArgumento[] tipos, ManipuladorComando acao) {
        public String uso() {
            StringBuilder sb = new StringBuilder("/").append(nome);
            for (int i = 0; i < parametros.length; i++)
                sb.append(" <").append(parametros[i]).append(':').append(tipos[i].nomeFm()).append('>');
            return sb.toString();
        }
    }

    /** Temporizador registrado com 'a_cada N segundos'. */
    public record TemporizadorFM(long intervaloSegundos, Runnable acao) { }

    private final String nome;
    private final String versao;
    private final String autor;
    private Servidor servidor;
    private ManipuladorJogador entrar, sair, morrer;
    private ManipuladorConversa conversar;
    private ManipuladorBloco quebrarBloco, colocarBloco;
    private final Map<String, ComandoFM> comandos = new LinkedHashMap<>();
    private final List<TemporizadorFM> temporizadores = new ArrayList<>();

    protected ScriptFM(String nome, String versao, String autor) {
        this.nome = nome;
        this.versao = versao;
        this.autor = autor;
    }

    public final String nome() { return nome; }
    public final String versao() { return versao; }
    public final String autor() { return autor; }

    /** Chamado pelo hospedeiro: inicializa variáveis globais e registros. */
    public final void habilitar(Servidor servidor) {
        this.servidor = servidor;
        iniciar();
    }

    /** Implementado pelo código gerado. */
    protected abstract void iniciar();

    // ------------------------------------------------ registro (código gerado)
    protected final void aoEntrar(ManipuladorJogador m) { entrar = m; }
    protected final void aoSair(ManipuladorJogador m) { sair = m; }
    protected final void aoMorrer(ManipuladorJogador m) { morrer = m; }
    protected final void aoConversar(ManipuladorConversa m) { conversar = m; }
    protected final void aoQuebrarBloco(ManipuladorBloco m) { quebrarBloco = m; }
    protected final void aoColocarBloco(ManipuladorBloco m) { colocarBloco = m; }

    protected final void registrarComando(String nome, String descricao, String permissao,
                                          String[] parametros, TipoArgumento[] tipos,
                                          ManipuladorComando acao) {
        comandos.put(nome, new ComandoFM(nome, descricao, permissao, parametros, tipos, acao));
    }

    protected final void aCada(long segundos, Runnable acao) {
        if (segundos <= 0)
            throw new ErroExecucaoFM("EXE03", "o intervalo de 'a_cada' deve ser maior que zero");
        temporizadores.add(new TemporizadorFM(segundos, acao));
    }

    // ------------------------------------------------ disparo (hospedeiro)
    public void dispararEntrar(Jogador j, Evento e) { if (entrar != null) entrar.executar(j, e); }
    public void dispararSair(Jogador j, Evento e) { if (sair != null) sair.executar(j, e); }
    public void dispararMorrer(Jogador j, Evento e) { if (morrer != null) morrer.executar(j, e); }
    public void dispararConversar(Jogador j, String msg, Evento e) {
        if (conversar != null) conversar.executar(j, msg, e);
    }
    public void dispararQuebrarBloco(Jogador j, Bloco b, Evento e) {
        if (quebrarBloco != null) quebrarBloco.executar(j, b, e);
    }
    public void dispararColocarBloco(Jogador j, Bloco b, Evento e) {
        if (colocarBloco != null) colocarBloco.executar(j, b, e);
    }

    public boolean temConversar() { return conversar != null; }
    public Collection<ComandoFM> comandos() { return Collections.unmodifiableCollection(comandos.values()); }
    public List<TemporizadorFM> temporizadores() { return Collections.unmodifiableList(temporizadores); }

    /** Executa um comando digitado: verifica permissão e converte os argumentos. */
    public void executarComando(Jogador j, String nome, String[] args) {
        ComandoFM c = comandos.get(nome);
        if (c == null) {
            j.enviar("comando desconhecido: /" + nome);
            return;
        }
        if (c.permissao() != null && !j.temPermissao(c.permissao())) {
            j.enviar("você não tem permissão para usar /" + nome);
            return;
        }
        Object[] valores = new Object[c.parametros().length];
        boolean ok = args.length == valores.length;
        for (int i = 0; ok && i < args.length; i++) {
            valores[i] = c.tipos()[i].converter(args[i]);
            ok = valores[i] != null;
        }
        if (!ok) {
            j.enviar("uso correto: " + c.uso());
            return;
        }
        c.acao().executar(j, valores);
    }

    // ------------------------------------------------ funções nativas da FMSL
    protected final void enviar(Jogador j, String mensagem) { j.enviar(mensagem); }
    protected final void anunciar(String mensagem) { servidor.anunciar(mensagem); }
    protected final void escrever(String mensagem) { servidor.escrever(mensagem); }
    protected final void curar(Jogador j) { j.curar(); }
    protected final void dar_item(Jogador j, String item, long quantidade) { j.darItem(item, quantidade); }
    protected final void teleportar(Jogador j, double x, double y, double z) { j.teleportar(x, y, z); }
    protected final void tocar_som(Jogador j, String som) { j.tocarSom(som); }
    protected final boolean tem_permissao(Jogador j, String permissao) { return j.temPermissao(permissao); }
    protected final long jogadores_online() { return servidor.jogadoresOnline(); }
    protected final long tamanho(String t) { return t.codePointCount(0, t.length()); }
}
