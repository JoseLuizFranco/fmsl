import React from "react";
import { AbsoluteFill, interpolate, spring, useCurrentFrame, useVideoConfig } from "remotion";
import { cor, fonte } from "../tema";
import { Janela, texto } from "./Paineis";

const aparecer = (frame: number, fps: number, atraso: number) =>
  spring({ frame: frame - atraso, fps, config: { damping: 200 }, durationInFrames: 22 });

// Logotipo ".fm" em blocos, com cara de Minecraft
export const Logo: React.FC<{ tamanho: number }> = ({ tamanho }) => (
  <div
    style={{
      width: tamanho,
      height: tamanho,
      borderRadius: tamanho * 0.12,
      background: `linear-gradient(180deg, ${cor.verdeMine} 0 28%, #8b5a2b 28% 100%)`,
      boxShadow: `inset 0 -${tamanho * 0.06}px 0 rgba(0,0,0,0.3), 0 10px 30px rgba(0,0,0,0.4)`,
      display: "flex",
      alignItems: "center",
      justifyContent: "center",
      fontFamily: fonte.mono,
      fontWeight: 700,
      fontSize: tamanho * 0.36,
      color: "white",
      textShadow: "3px 3px 0 rgba(0,0,0,0.45)",
    }}
  >
    .fm
  </div>
);

// Fundo com grade sutil
export const Fundo: React.FC = () => (
  <AbsoluteFill
    style={{
      background: `radial-gradient(1200px 700px at 15% 10%, #13233a 0%, ${cor.fundo} 60%)`,
    }}
  >
    <AbsoluteFill
      style={{
        backgroundImage:
          "linear-gradient(rgba(255,255,255,0.025) 1px, transparent 1px), linear-gradient(90deg, rgba(255,255,255,0.025) 1px, transparent 1px)",
        backgroundSize: "48px 48px",
      }}
    />
  </AbsoluteFill>
);

// ------------------------------------------------------------------ abertura
export const Titulo: React.FC = () => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const a = (d: number) => aparecer(frame, fps, d);
  return (
    <AbsoluteFill style={{ alignItems: "center", justifyContent: "center", fontFamily: fonte.sans, paddingBottom: 150 }}>
      <div style={{ transform: `scale(${0.6 + 0.4 * a(0)})`, opacity: a(0) }}>
        <Logo tamanho={210} />
      </div>
      <div style={{ marginTop: 44, fontSize: 84, fontWeight: 800, color: cor.texto, opacity: a(8),
        transform: `translateY(${(1 - a(8)) * 30}px)` }}>
        FMSL
      </div>
      <div style={{ fontSize: 40, color: cor.azul, marginTop: 6, opacity: a(14) }}>
        Franco-Magela Scripting Language
      </div>
      <div style={{ fontSize: 28, color: cor.suave, marginTop: 22, opacity: a(20), textAlign: "center", maxWidth: 1500 }}>
        Uma linguagem em português para plugins de servidores Minecraft — e o seu compilador, escrito em C
      </div>
      <div style={{ display: "flex", gap: 40, marginTop: 60, opacity: a(30) }}>
        {[["José Luiz Albino Caetano Franco", cor.jose], ["Gabriel Magela", cor.gabriel]].map(([n, c]) => (
          <div key={n} style={{ fontSize: 30, color: cor.texto, padding: "14px 30px", borderRadius: 12,
            border: `2px solid ${c}`, background: "rgba(255,255,255,0.03)" }}>
            {n}
          </div>
        ))}
      </div>
      <div style={{ fontSize: 26, color: cor.suave, marginTop: 40, opacity: a(38) }}>
        Trabalho Final de Compiladores · PUC Goiás · 2026
      </div>
    </AbsoluteFill>
  );
};

// ------------------------------------------------------------------ tópicos
export const Topicos: React.FC<{ itens: string[]; duracao: number }> = ({ itens, duracao }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const passo = (duracao * 0.7) / itens.length;
  return (
    <div style={{ position: "absolute", left: 160, right: 160, top: 210, fontFamily: fonte.sans }}>
      {itens.map((it, k) => {
        const p = aparecer(frame, fps, 8 + k * passo);
        return (
          <div key={k} style={{ display: "flex", alignItems: "center", gap: 28, marginBottom: 34, opacity: p,
            transform: `translateX(${(1 - p) * -40}px)` }}>
            <div style={{ width: 54, height: 54, borderRadius: 10, background: k % 2 ? cor.azul : cor.verdeMine,
              color: "white", fontSize: 30, fontWeight: 800, display: "flex", alignItems: "center",
              justifyContent: "center", flexShrink: 0 }}>
              {k + 1}
            </div>
            <div style={{ fontSize: 42, color: cor.texto }}>{it}</div>
          </div>
        );
      })}
    </div>
  );
};

// ------------------------------------------------------------------ pipeline
const FASES: [string, string, string][] = [
  ["arquivo.fm", "código-fonte", cor.suave],
  ["Pré-processador", "preproc.c", cor.azul],
  ["Léxico", "lexer.c → tokens", cor.azul],
  ["Sintático", "parser.c → AST", cor.azul],
  ["Semântico", "semantic.c → tipos", cor.azul],
];

export const Pipeline: React.FC<{ duracao: number }> = ({ duracao }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const caixa = (titulo: string, sub: string, c: string, p: number, extra?: React.CSSProperties) => (
    <div style={{ width: 310, height: 150, borderRadius: 16, border: `3px solid ${c}`, background: cor.painel,
      display: "flex", flexDirection: "column", alignItems: "center", justifyContent: "center",
      opacity: p, transform: `scale(${0.85 + 0.15 * p})`, boxShadow: "0 12px 30px rgba(0,0,0,0.35)", ...extra }}>
      <div style={{ fontSize: 34, fontWeight: 700, color: cor.texto }}>{titulo}</div>
      <div style={{ fontSize: 22, color: cor.suave, marginTop: 8, fontFamily: fonte.mono }}>{sub}</div>
    </div>
  );
  const seta = (p: number) => (
    <div style={{ fontSize: 50, color: cor.azul, opacity: p, margin: "0 8px" }}>➜</div>
  );
  const passo = (duracao * 0.45) / 7;
  const p = (k: number) => aparecer(frame, fps, 6 + k * passo);
  return (
    <div style={{ position: "absolute", left: 0, right: 0, top: 180, fontFamily: fonte.sans,
      display: "flex", flexDirection: "column", alignItems: "center" }}>
      <div style={{ display: "flex", alignItems: "center" }}>
        {FASES.map(([t, s, c], k) => (
          <React.Fragment key={t}>
            {k > 0 && seta(p(k))}
            {caixa(t, s, c, p(k))}
          </React.Fragment>
        ))}
      </div>
      <div style={{ fontSize: 50, color: cor.verde, opacity: p(5), marginTop: 30 }}>⬇</div>
      <div style={{ display: "flex", gap: 120, marginTop: 20 }}>
        {caixa("Interpretador", "interp.c · servidor simulado", cor.verde, p(5), { width: 520 })}
        {caixa("Gerador Java", "codegen_java.c → JVM / Paper", cor.verde, p(6), { width: 520 })}
      </div>
      <div style={{ fontSize: 28, color: cor.suave, marginTop: 50, opacity: p(7) }}>
        Cada fase só executa se a anterior terminou sem erros
      </div>
    </div>
  );
};

// ------------------------------------------------------------------ gramática
export const Gramatica: React.FC<{ duracao: number; meio: number }> = ({ duracao, meio }) => {
  const frame = useCurrentFrame();
  const linhas = texto("gramatica.txt").split("\n");
  const corte = linhas.findIndex((l) => l.startsWith("32 "));
  const colunas = [linhas.slice(0, corte), linhas.slice(corte)];
  // 1ª fala: níveis de precedência (32–45); 2ª fala: fatoração (22–24)
  const faixa: [number, number] = frame < meio ? [32, 45] : [22, 24];
  let num = 0;
  const destaque = (l: string) => {
    const m = /^\s*(\d+) /.exec(l);
    if (m) num = parseInt(m[1], 10);
    return frame > 20 && frame < duracao - 5 && num >= faixa[0] && num <= faixa[1];
  };
  return (
    <div style={{ position: "absolute", left: 60, right: 60, top: 112, bottom: 150, display: "flex", gap: 24 }}>
      {colunas.map((col, i) => (
        <Janela key={i} style={{ flex: i === 0 ? 1.25 : 1 }} titulo={i === 0 ? "docs/gramatica.md — produções 1–31" : "produções 32–48 (expressões)"}>
          <div style={{ padding: "14px 10px", fontFamily: fonte.mono, fontSize: 15 }}>
            {col.map((l, k) => {
              const d = destaque(l);
              return (
                <div key={k} style={{ whiteSpace: "pre", height: 21, lineHeight: "21px", overflow: "hidden",
                  color: d ? cor.texto : "#9aa4b1", background: d ? "rgba(63,185,80,0.16)" : "transparent",
                  borderLeft: `4px solid ${d ? cor.verde : "transparent"}`, paddingLeft: 8 }}>
                  {l.replace(/^(\s*\d+ )(<[^>]+>)/, "$1$2")}
                </div>
              );
            })}
          </div>
        </Janela>
      ))}
    </div>
  );
};

// ------------------------------------------------------------------ conclusão
export const Conclusao: React.FC<{ duracao: number }> = ({ duracao }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const itens = [
    "Pré-processamento com mapa de posições e incluir",
    "Analisador léxico com lista de tokens e erros com dicas",
    "GLC LL(1) com 48 produções e parser descendente recursivo",
    "Analisador semântico: escopos e tipos (19 regras)",
    "Interpretador com servidor Minecraft simulado",
    "Tradução para Java: JVM e plugin Paper",
    "36 testes automatizados — todos passando",
  ];
  const passo = (duracao * 0.45) / itens.length;
  const fim = aparecer(frame, fps, duracao * 0.62);
  return (
    <div style={{ position: "absolute", left: 160, right: 160, top: 150, fontFamily: fonte.sans }}>
      {itens.map((it, k) => {
        const p = aparecer(frame, fps, 6 + k * passo);
        return (
          <div key={k} style={{ display: "flex", alignItems: "center", gap: 22, marginBottom: 20, opacity: p }}>
            <div style={{ fontSize: 40, color: cor.verde }}>✔</div>
            <div style={{ fontSize: 38, color: cor.texto }}>{it}</div>
          </div>
        );
      })}
      <div style={{ marginTop: 40, display: "flex", alignItems: "center", gap: 30, opacity: fim }}>
        <Logo tamanho={90} />
        <div style={{ fontSize: 52, fontWeight: 800, color: cor.texto }}>Obrigado!</div>
        <div style={{ fontSize: 28, color: cor.suave }}>José Luiz A. C. Franco · Gabriel Magela</div>
      </div>
    </div>
  );
};

export const opacidadeCena = (frame: number, duracao: number) =>
  interpolate(frame, [0, 10, duracao - 8, duracao], [0, 1, 1, 0], {
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
  });
