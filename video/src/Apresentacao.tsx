import React from "react";
import { AbsoluteFill, Audio, Sequence, staticFile, useCurrentFrame, useVideoConfig } from "remotion";
import roteiro from "./roteiro.json";
import { cor, fonte } from "./tema";
import { Codigo, Terminal } from "./componentes/Paineis";
import { Conclusao, Fundo, Gramatica, Logo, opacidadeCena, Pipeline, Titulo, Topicos } from "./componentes/Visuais";
import type { Linguagem } from "./componentes/destaque";

export const FPS = 30;

type Legenda = { texto: string; inicio: number; fim: number };
type Fala = { locutor: string; nome: string; texto: string; audio: string; inicio: number; duracao: number; legendas: Legenda[] };
// eslint-disable-next-line @typescript-eslint/no-explicit-any
type Cena = { id: string; visual: any; falas: Fala[]; duracao: number };

const CENAS = roteiro.cenas as Cena[];

// Em qual fase do compilador cada cena se encaixa (indicador no topo)
const FASE_DA_CENA: Record<string, number> = {
  pre: 0, lexico: 1, lexico_erros: 1, glc: 2, parser: 2, ast: 2, erro_sintatico: 2,
  semantica_conceito: 3, semantica_impl: 3, semantica_demo: 3, execucao: 4, java: 5, jvm: 5,
};
const FASES = ["Pré-processamento", "Léxico", "Sintático", "Semântico", "Interpretador", "JVM"];

const TITULOS: Record<string, string> = {
  exemplo1: "A linguagem FMSL — exemplo",
  exemplo2: "A linguagem FMSL — comandos e temporizadores",
  arquitetura: "Arquitetura do compilador fmc",
  java: "Resultado final 2 — Tradução para Java",
  conclusao: "Conclusão",
};

const Cabecalho: React.FC<{ cena: Cena }> = ({ cena }) => {
  const fase = FASE_DA_CENA[cena.id];
  const titulo = cena.visual.titulo && cena.visual.tipo !== "codigo" ? cena.visual.titulo : TITULOS[cena.id];
  return (
    <div style={{ position: "absolute", left: 60, right: 60, top: 26, height: 64, display: "flex",
      alignItems: "center", fontFamily: fonte.sans }}>
      <Logo tamanho={56} />
      <div style={{ marginLeft: 20, fontSize: 36, fontWeight: 700, color: cor.texto }}>{titulo}</div>
      <div style={{ marginLeft: "auto", display: "flex", gap: 8 }}>
        {FASES.map((f, k) => (
          <div key={f} style={{ fontSize: 17, padding: "6px 12px", borderRadius: 20,
            color: k === fase ? "#0d1117" : cor.suave, fontWeight: k === fase ? 700 : 400,
            background: k === fase ? (k >= 4 ? cor.verde : cor.azul) : "rgba(255,255,255,0.05)" }}>
            {f}
          </div>
        ))}
      </div>
    </div>
  );
};

const Legendas: React.FC<{ cena: Cena }> = ({ cena }) => {
  const frame = useCurrentFrame();
  const t = frame / FPS;
  for (const f of cena.falas) {
    for (const l of f.legendas) {
      if (t >= l.inicio && t < l.fim + 0.25) {
        const c = f.locutor === "jose" ? cor.jose : cor.gabriel;
        return (
          <div style={{ position: "absolute", left: 0, right: 0, bottom: 38, display: "flex", justifyContent: "center" }}>
            <div style={{ maxWidth: 1640, background: "rgba(0,0,0,0.78)", borderRadius: 14, padding: "14px 28px",
              fontFamily: fonte.sans, fontSize: 36, lineHeight: 1.35, color: "white", textAlign: "center",
              borderTop: `3px solid ${c}` }}>
              <span style={{ color: c, fontWeight: 700, fontSize: 26, marginRight: 14, verticalAlign: "2px" }}>
                {f.nome}
              </span>
              {l.texto}
            </div>
          </div>
        );
      }
    }
  }
  return null;
};

const Visual: React.FC<{ cena: Cena; duracao: number }> = ({ cena, duracao }) => {
  const v = cena.visual;
  const area: React.CSSProperties = { position: "absolute", left: 60, right: 60, top: 112, bottom: 170 };
  const altura = 1080 - 112 - 170;
  switch (v.tipo) {
    case "titulo":
      return <Titulo />;
    case "topicos":
      return <Topicos itens={v.itens} duracao={duracao} />;
    case "pipeline":
      return <Pipeline duracao={duracao} />;
    case "conclusao":
      return <Conclusao duracao={duracao} />;
    case "gramatica": {
      const meio = Math.round((cena.falas[1]?.inicio ?? 999) * FPS);
      return <Gramatica duracao={duracao} meio={meio} />;
    }
    case "codigo":
      return (
        <Codigo arquivo={v.arquivo} lang={v.lang as Linguagem} titulo={v.titulo} linhas={v.linhas}
          destaques={v.destaques} duracao={duracao} tamanho={23}
          visiveis={Math.floor((altura - 80) / (23 * 1.5))} style={area} />
      );
    case "terminal":
      return (
        <Terminal comando={v.comando} arquivo={v.arquivo} duracao={duracao} tamanho={21}
          visiveis={Math.floor((altura - 80) / (21 * 1.45))} largura={1800} style={area} />
      );
    case "dividido":
      return (
        <div style={{ ...area, display: "flex", gap: 24 }}>
          <Codigo arquivo={v.codigo.arquivo} lang={v.codigo.lang as Linguagem} titulo={v.codigo.titulo}
            destaques={v.codigo.destaques} duracao={duracao} tamanho={18}
            visiveis={Math.floor((altura - 80) / 27)} style={{ width: 830, flexShrink: 0 }} />
          <Terminal comando={v.terminal.comando} arquivo={v.terminal.arquivo} duracao={duracao} tamanho={16}
            visiveis={Math.floor((altura - 80) / (16 * 1.45))} largura={946} style={{ flex: 1 }} />
        </div>
      );
    case "dois_codigos":
      return (
        <div style={{ ...area, display: "flex", gap: 24 }}>
          {[v.a, v.b].map((c: { arquivo: string; lang: string; titulo: string }) => (
            <Codigo key={c.arquivo} arquivo={c.arquivo} lang={c.lang as Linguagem} titulo={c.titulo}
              duracao={duracao} tamanho={17.5} visiveis={30} style={{ flex: 1 }} />
          ))}
        </div>
      );
    default:
      return null;
  }
};

const CenaView: React.FC<{ cena: Cena }> = ({ cena }) => {
  const frame = useCurrentFrame();
  const duracao = Math.round(cena.duracao * FPS);
  return (
    <AbsoluteFill style={{ opacity: opacidadeCena(frame, duracao) }}>
      {cena.visual.tipo !== "titulo" && <Cabecalho cena={cena} />}
      <Visual cena={cena} duracao={duracao} />
      <Legendas cena={cena} />
      {cena.falas.map((f, k) => (
        <Sequence key={k} from={Math.round(f.inicio * FPS)} layout="none">
          <Audio src={staticFile(f.audio)} />
        </Sequence>
      ))}
    </AbsoluteFill>
  );
};

const Progresso: React.FC = () => {
  const frame = useCurrentFrame();
  const { durationInFrames } = useVideoConfig();
  return (
    <div style={{ position: "absolute", left: 0, bottom: 0, height: 6,
      width: `${(100 * frame) / durationInFrames}%`, background: `linear-gradient(90deg, ${cor.azul}, ${cor.verde})` }} />
  );
};

export const Apresentacao: React.FC = () => {
  let inicio = 0;
  return (
    <AbsoluteFill style={{ background: cor.fundo }}>
      <Fundo />
      {CENAS.map((c) => {
        const de = inicio;
        const dur = Math.round(c.duracao * FPS);
        inicio += dur;
        return (
          <Sequence key={c.id} from={de} durationInFrames={dur} name={c.id}>
            <CenaView cena={c} />
          </Sequence>
        );
      })}
      <Progresso />
    </AbsoluteFill>
  );
};
