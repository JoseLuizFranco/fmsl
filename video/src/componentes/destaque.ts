// Realce de sintaxe simples (um "analisador léxico" em TypeScript!) para
// FMSL, C e Java. Divide cada linha em pedaços coloridos.
import { cor } from "../tema";

export type Linguagem = "fm" | "c" | "java";
export type Pedaco = { t: string; c: string };

const PALAVRAS: Record<Linguagem, Set<string>> = {
  fm: new Set(
    ("plugin versao autor var const funcao retorne quando comando descricao permissao a_cada " +
      "segundos se entao senao enquanto faca repita vezes para de ate fim e ou nao incluir").split(" ")
  ),
  c: new Set(
    ("if else while for do switch case default break continue return static const void int char " +
      "bool long double size_t struct typedef enum unsigned true false NULL sizeof").split(" ")
  ),
  java: new Set(
    ("package import public private protected final class extends implements void long double " +
      "boolean return if else while for new this super null true false static abstract").split(" ")
  ),
};

const TIPOS: Record<Linguagem, Set<string>> = {
  fm: new Set("inteiro decimal texto logico Jogador Bloco".split(" ")),
  c: new Set("Posicao Simbolo Tipo Stmt Expr Parser Lexer Bloco Token LinhaAtual Operador".split(" ")),
  java: new Set("String Jogador Bloco Evento ScriptFM TipoArgumento Object Long FM Override".split(" ")),
};

const ESPECIAIS: Record<Linguagem, Set<string>> = {
  fm: new Set(
    ("enviar anunciar escrever curar dar_item teleportar tocar_som cancelar_evento tem_permissao " +
      "jogadores_online tamanho jogador bloco mensagem verdadeiro falso").split(" ")
  ),
  c: new Set(),
  java: new Set(),
};

export function realcar(linha: string, lang: Linguagem, emComentario: { v: boolean }): Pedaco[] {
  const out: Pedaco[] = [];
  let i = 0;
  const push = (t: string, c: string) => t && out.push({ t, c });
  while (i < linha.length) {
    if (emComentario.v) {
      const fim = linha.indexOf("*/", i);
      if (fim < 0) { push(linha.slice(i), cor.suave); return out; }
      push(linha.slice(i, fim + 2), cor.suave);
      i = fim + 2;
      emComentario.v = false;
      continue;
    }
    const resto = linha.slice(i);
    if ((lang === "fm" && resto[0] === "#") || ((lang !== "fm") && resto.startsWith("//"))) {
      push(resto, cor.suave);
      return out;
    }
    if (resto.startsWith("/*")) { emComentario.v = true; continue; }
    if (resto[0] === '"' || (lang !== "fm" && resto[0] === "'")) {
      const q = resto[0];
      let j = 1;
      while (j < resto.length && resto[j] !== q) j += resto[j] === "\\" ? 2 : 1;
      push(resto.slice(0, j + 1), cor.string);
      i += j + 1;
      continue;
    }
    const num = /^\d+(\.\d+)?L?/.exec(resto);
    if (num) { push(num[0], cor.ciano); i += num[0].length; continue; }
    const id = /^[A-Za-z_À-ſ][\wÀ-ſ]*/.exec(resto);
    if (id) {
      const w = id[0];
      let c = cor.texto;
      if (PALAVRAS[lang].has(w)) c = cor.vermelho;
      else if (TIPOS[lang].has(w)) c = cor.laranja;
      else if (ESPECIAIS[lang].has(w)) c = cor.roxo;
      else if (/^[A-Z][A-Z0-9_]+$/.test(w)) c = cor.ciano;
      else if (resto[w.length] === "(") c = cor.azul;
      push(w, c);
      i += w.length;
      continue;
    }
    if (lang === "java" && resto[0] === "@") { push("@", cor.amarelo); i++; continue; }
    push(resto[0], /[=+\-*/%<>!&|]/.test(resto[0]) ? cor.vermelho : cor.texto);
    i++;
  }
  return out;
}

// Cor de uma linha de saída de terminal
export function corSaida(l: string): string {
  if (/^erro /.test(l)) return cor.vermelho;
  if (/^\s+dica:/.test(l)) return cor.ciano;
  if (/^\s+\|\s+\^/.test(l)) return cor.vermelho;
  if (/\[ok\]/.test(l) || /^Resultado: .* 0 falharam/.test(l) || /: ok/.test(l) || / ok \(/.test(l)) return cor.verde;
  if (/FALHOU|INVÁLIDO|\[FALHA\]/.test(l)) return cor.vermelho;
  if (/^>>/.test(l)) return cor.amarelo;
  if (/^==/.test(l)) return cor.azul;
  if (/^\[anúncio\]/.test(l)) return cor.roxo;
  if (/^\[ação\]|^\[som\]/.test(l)) return cor.laranja;
  if (/^\[evento cancelado\]/.test(l)) return cor.vermelho;
  if (/^\[console\]/.test(l)) return cor.suave;
  if (/^\s+gerado:|^\s+compilado|^Traduzindo/.test(l)) return cor.suave;
  if (/^│|^├|^Programa/.test(l)) return cor.ciano;
  return cor.texto;
}
