package br.pucgo.fm.paper;

import br.pucgo.fm.runtime.Bloco;
import br.pucgo.fm.runtime.ErroExecucaoFM;
import br.pucgo.fm.runtime.Evento;
import br.pucgo.fm.runtime.FM;
import br.pucgo.fm.runtime.Jogador;
import br.pucgo.fm.runtime.ScriptFM;
import br.pucgo.fm.runtime.Servidor;
import io.papermc.paper.event.player.AsyncChatEvent;
import net.kyori.adventure.text.serializer.plain.PlainTextComponentSerializer;
import org.bukkit.Bukkit;
import org.bukkit.Location;
import org.bukkit.Material;
import org.bukkit.Sound;
import org.bukkit.block.Block;
import org.bukkit.command.PluginCommand;
import org.bukkit.entity.Player;
import org.bukkit.event.EventHandler;
import org.bukkit.event.Listener;
import org.bukkit.event.block.BlockBreakEvent;
import org.bukkit.event.block.BlockPlaceEvent;
import org.bukkit.event.entity.PlayerDeathEvent;
import org.bukkit.event.player.PlayerJoinEvent;
import org.bukkit.event.player.PlayerQuitEvent;
import org.bukkit.inventory.ItemStack;
import org.bukkit.plugin.java.JavaPlugin;

import java.util.concurrent.TimeUnit;
import java.util.logging.Level;

/**
 * Ponte entre o código gerado pelo fmc e a API do servidor Paper.
 *
 * Cada plugin FMSL traduzido possui uma classe XxxPlugin que estende esta
 * e apenas informa qual ScriptFM criar. Aqui os eventos do Bukkit/Paper são
 * convertidos nos eventos da FMSL, os comandos do plugin.yml são ligados aos
 * comandos do script e os temporizadores viram tarefas do agendador.
 */
public abstract class FmPaperPlugin extends JavaPlugin implements Listener {

    private ScriptFM script;

    /** Implementado pela classe gerada (ex.: BoasVindasPlugin). */
    protected abstract ScriptFM criarScript();

    @Override
    public void onEnable() {
        script = criarScript();
        script.habilitar(new ServidorPaper());
        getServer().getPluginManager().registerEvents(this, this);

        for (ScriptFM.ComandoFM c : script.comandos()) {
            PluginCommand pc = getCommand(c.nome());
            if (pc == null) {
                getLogger().warning("comando /" + c.nome() + " ausente no plugin.yml");
                continue;
            }
            pc.setExecutor((remetente, cmd, rotulo, args) -> {
                if (!(remetente instanceof Player p)) {
                    remetente.sendMessage("Apenas jogadores podem usar este comando.");
                    return true;
                }
                protegido(() -> script.executarComando(new JogadorPaper(p), c.nome(), args));
                return true;
            });
        }
        for (ScriptFM.TemporizadorFM t : script.temporizadores()) {
            long ticks = t.intervaloSegundos() * 20L;          // 20 ticks = 1 segundo
            getServer().getScheduler().runTaskTimer(this, () -> protegido(t.acao()), ticks, ticks);
        }
        getLogger().info("Plugin FMSL '" + script.nome() + "' habilitado");
    }

    /** Erros de execução do script não derrubam o servidor: são registrados no log. */
    private void protegido(Runnable acao) {
        try {
            acao.run();
        } catch (ErroExecucaoFM e) {
            getLogger().log(Level.SEVERE, "erro de execução [" + e.codigo() + "]: " + e.getMessage());
        }
    }

    // ------------------------------------------------------------ eventos
    @EventHandler
    public void aoEntrar(PlayerJoinEvent e) {
        protegido(() -> script.dispararEntrar(new JogadorPaper(e.getPlayer()), Evento.naoCancelavel()));
    }

    @EventHandler
    public void aoSair(PlayerQuitEvent e) {
        protegido(() -> script.dispararSair(new JogadorPaper(e.getPlayer()), Evento.naoCancelavel()));
    }

    @EventHandler
    public void aoMorrer(PlayerDeathEvent e) {
        protegido(() -> script.dispararMorrer(new JogadorPaper(e.getEntity()), Evento.naoCancelavel()));
    }

    @EventHandler
    public void aoQuebrarBloco(BlockBreakEvent e) {
        protegido(() -> script.dispararQuebrarBloco(new JogadorPaper(e.getPlayer()), new BlocoPaper(e.getBlock()),
                new Evento(() -> e.setCancelled(true))));
    }

    @EventHandler
    public void aoColocarBloco(BlockPlaceEvent e) {
        protegido(() -> script.dispararColocarBloco(new JogadorPaper(e.getPlayer()), new BlocoPaper(e.getBlockPlaced()),
                new Evento(() -> e.setCancelled(true))));
    }

    /** O chat do Paper é assíncrono: o script roda na thread principal e a resposta é aguardada. */
    @EventHandler
    public void aoConversar(AsyncChatEvent e) {
        if (!script.temConversar()) return;
        String msg = PlainTextComponentSerializer.plainText().serialize(e.message());
        Player p = e.getPlayer();
        try {
            boolean cancelar = Bukkit.getScheduler().callSyncMethod(this, () -> {
                Evento ev = new Evento(() -> { });
                protegido(() -> script.dispararConversar(new JogadorPaper(p), msg, ev));
                return ev.cancelado();
            }).get(2, TimeUnit.SECONDS);
            if (cancelar) e.setCancelled(true);
        } catch (Exception ex) {
            getLogger().warning("evento de chat não processado: " + ex.getMessage());
        }
    }

    // ------------------------------------------------------------ adaptadores
    private final class ServidorPaper implements Servidor {
        @Override public void anunciar(String m) { Bukkit.broadcastMessage(FM.cores(m)); }
        @Override public void escrever(String m) { getLogger().info(FM.semCores(m)); }
        @Override public long jogadoresOnline() { return Bukkit.getOnlinePlayers().size(); }
    }

    private record BlocoPaper(Block b) implements Bloco {
        @Override public String tipo() { return b.getType().name(); }
        @Override public long x() { return b.getX(); }
        @Override public long y() { return b.getY(); }
        @Override public long z() { return b.getZ(); }
    }

    private final class JogadorPaper implements Jogador {
        private final Player p;

        JogadorPaper(Player p) { this.p = p; }

        @Override public String nome() { return p.getName(); }
        @Override public double vida() { return p.getHealth(); }
        @Override public void definirVida(double v) { p.setHealth(Math.max(0, Math.min(20, v))); }
        @Override public long nivel() { return p.getLevel(); }
        @Override public void definirNivel(long n) { p.setLevel((int) Math.max(0, Math.min(Integer.MAX_VALUE, n))); }
        @Override public String mundo() { return p.getWorld().getName(); }
        @Override public double x() { return p.getLocation().getX(); }
        @Override public double y() { return p.getLocation().getY(); }
        @Override public double z() { return p.getLocation().getZ(); }
        @Override public void enviar(String m) { p.sendMessage(FM.cores(m)); }
        @Override public boolean temPermissao(String perm) { return p.hasPermission(perm); }

        @Override
        public void curar() {
            p.setHealth(20.0);
            p.setFoodLevel(20);
        }

        @Override
        public void darItem(String item, long quantidade) {
            Material m = Material.matchMaterial(item);
            if (m == null || !m.isItem()) {
                getLogger().warning("item desconhecido: " + item);
                return;
            }
            p.getInventory().addItem(new ItemStack(m, (int) Math.max(1, Math.min(m.getMaxStackSize(), quantidade))));
        }

        @Override
        public void teleportar(double x, double y, double z) {
            p.teleport(new Location(p.getWorld(), x, y, z));
        }

        @Override
        public void tocarSom(String som) {
            try {   // Sound.ENTITY_PLAYER_LEVELUP etc. (campo estático em todas as versões da API)
                Sound s = (Sound) Sound.class.getField(som).get(null);
                p.playSound(p.getLocation(), s, 1f, 1f);
            } catch (ReflectiveOperationException e) {
                getLogger().warning("som desconhecido: " + som);
            }
        }
    }
}
