import React from "react";
import { interpolate, useCurrentFrame, Easing } from "remotion";
import { cor, fonte } from "../tema";
import { corSaida, Linguagem, realcar } from "./destaque";
import dados from "../dados.json";

const DADOS = dados as Record<string, string>;

// Janela com barra de título (estilo editor/terminal)
export const Janela: React.FC<{
  titulo: string;
  icone?: string;
  style?: React.CSSProperties;
  children: React.ReactNode;
}> = ({ titulo, icone, style, children }) => (
  <div
    style={{
      background: cor.painel,
      border: `1px solid ${cor.borda}`,
      borderRadius: 14,
      overflow: "hidden",
      display: "flex",
      flexDirection: "column",
      boxShadow: "0 18px 50px rgba(0,0,0,0.45)",
      ...style,
    }}
  >
    <div
      style={{
        height: 46,
        background: cor.painel2,
        borderBottom: `1px solid ${cor.borda}`,
        display: "flex",
        alignItems: "center",
        padding: "0 18px",
        gap: 9,
        flexShrink: 0,
      }}
    >
      {["#ff5f56", "#ffbd2e", "#27c93f"].map((c) => (
        <div key={c} style={{ width: 13, height: 13, borderRadius: 7, background: c }} />
      ))}
      <div style={{ marginLeft: 14, color: cor.suave, fontFamily: fonte.mono, fontSize: 19 }}>
        {icone ? `${icone}  ` : ""}
        {titulo}
      </div>
    </div>
    <div style={{ flex: 1, position: "relative", overflow: "hidden" }}>{children}</div>
  </div>
);

// ------------------------------------------------------------------ código
export const Codigo: React.FC<{
  arquivo: string;
  lang: Linguagem;
  titulo: string;
  linhas?: [number, number];
  destaques?: [number, number][];
  duracao: number;          // em frames
  tamanho?: number;         // tamanho da fonte
  visiveis?: number;        // quantas linhas cabem
  style?: React.CSSProperties;
}> = ({ arquivo, lang, titulo, linhas, destaques = [], duracao, tamanho = 25, visiveis = 24, style }) => {
  const frame = useCurrentFrame();
  const todas = (DADOS[arquivo] ?? `(arquivo ${arquivo} não encontrado)`).split("\n");
  const [ini, fim] = linhas ?? [1, todas.length];
  const trecho = todas.slice(ini - 1, fim);
  const alturaLinha = tamanho * 1.5;

  // rolagem automática quando o trecho não cabe na janela
  const excesso = Math.max(0, trecho.length - visiveis);
  const rolagem = interpolate(frame, [duracao * 0.12, duracao * 0.85], [0, excesso * alturaLinha], {
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
    easing: Easing.inOut(Easing.cubic),
  });

  // destaques percorridos um a um ao longo da cena
  const fatia = destaques.length ? (duracao * 0.9) / destaques.length : 0;
  const atual = destaques.length ? Math.min(destaques.length - 1, Math.floor(frame / fatia)) : -1;

  const estado = { v: false };
  return (
    <Janela titulo={titulo} style={style}>
      <div style={{ position: "absolute", inset: 0, padding: "16px 0", transform: `translateY(${-rolagem}px)` }}>
        {trecho.map((l, k) => {
          const n = ini + k;
          const [a, b] = atual >= 0 ? destaques[atual] : [0, -1];
          const destacada = n >= a && n <= b;
          const pedacos = realcar(l, lang, estado);
          return (
            <div
              key={k}
              style={{
                display: "flex",
                height: alturaLinha,
                alignItems: "center",
                fontFamily: fonte.mono,
                fontSize: tamanho,
                whiteSpace: "pre",
                background: destacada ? "rgba(88,166,255,0.13)" : "transparent",
                borderLeft: `4px solid ${destacada ? cor.azul : "transparent"}`,
              }}
            >
              <span style={{ width: 62, textAlign: "right", paddingRight: 18, color: "#4b5563", flexShrink: 0 }}>
                {n}
              </span>
              {pedacos.map((p, j) => (
                <span key={j} style={{ color: p.c }}>
                  {p.t}
                </span>
              ))}
            </div>
          );
        })}
      </div>
    </Janela>
  );
};

// ------------------------------------------------------------------ terminal
export const Terminal: React.FC<{
  comando: string;
  arquivo: string;
  duracao: number;
  tamanho?: number;
  visiveis?: number;
  largura?: number;         // largura útil em px (para quebrar linhas longas)
  style?: React.CSSProperties;
}> = ({ comando, arquivo, duracao, tamanho = 22, visiveis = 26, largura = 1800, style }) => {
  const frame = useCurrentFrame();
  // quebra manual de linhas longas, preservando a cor da linha original
  const maxCar = Math.floor((largura - 48) / (0.602 * tamanho));
  const saida: { t: string; c: string }[] = [];
  for (const l of (DADOS[arquivo] ?? "").split("\n")) {
    const c = corSaida(l);
    if (l.length <= maxCar) { saida.push({ t: l, c }); continue; }
    saida.push({ t: l.slice(0, maxCar), c });
    for (let k = maxCar; k < l.length; k += maxCar - 4) saida.push({ t: "    " + l.slice(k, k + maxCar - 4), c });
  }
  const alturaLinha = tamanho * 1.45;

  // 1) digita o comando  2) revela a saída linha a linha
  const fimDigitacao = Math.min(40, duracao * 0.12);
  const letras = Math.round(interpolate(frame, [4, fimDigitacao], [0, comando.length], {
    extrapolateLeft: "clamp", extrapolateRight: "clamp",
  }));
  const reveladas = Math.floor(interpolate(frame, [fimDigitacao + 8, Math.max(fimDigitacao + 9, duracao * 0.62)],
    [0, saida.length], { extrapolateLeft: "clamp", extrapolateRight: "clamp" }));
  const total = 1 + reveladas;
  const rolagem = Math.max(0, total - visiveis) * alturaLinha;
  const cursor = Math.floor(frame / 15) % 2 === 0;

  return (
    <Janela titulo="bash — fmsl" icone="▶" style={style}>
      <div
        style={{
          position: "absolute",
          left: 22,
          right: 22,
          top: 14,
          fontFamily: fonte.mono,
          fontSize: tamanho,
          transform: `translateY(${-rolagem}px)`,
          transition: "none",
        }}
      >
        <div style={{ height: alturaLinha, whiteSpace: "pre", color: cor.texto }}>
          <span style={{ color: cor.verde }}>fmsl</span>
          <span style={{ color: cor.suave }}>$ </span>
          {comando.slice(0, letras)}
          {letras < comando.length && cursor ? <span style={{ background: cor.texto }}> </span> : null}
        </div>
        {saida.slice(0, reveladas).map((l, k) => (
          <div key={k} style={{ height: alturaLinha, whiteSpace: "pre", color: l.c, overflow: "hidden" }}>
            {l.t}
          </div>
        ))}
        {reveladas >= saida.length && cursor ? (
          <div style={{ height: alturaLinha, color: cor.texto }}>
            <span style={{ color: cor.verde }}>fmsl</span>
            <span style={{ color: cor.suave }}>$ </span>
            <span style={{ background: cor.texto }}> </span>
          </div>
        ) : null}
      </div>
    </Janela>
  );
};

export const texto = (arquivo: string) => DADOS[arquivo] ?? "";
