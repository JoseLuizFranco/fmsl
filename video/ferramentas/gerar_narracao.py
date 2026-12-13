#!/usr/bin/env python3
"""
Gera a narração (Piper TTS), as legendas (SRT/VTT), a transcrição e o
arquivo src/roteiro.json consumido pelo vídeo em React (Remotion).

Requisitos:
    pip install piper-tts
    vozes em video/vozes/  (pt_BR-faber-medium e pt_BR-cadu-medium, de
    https://huggingface.co/rhasspy/piper-voices)

uso: python3 ferramentas/gerar_narracao.py      (executar dentro de video/)
"""
import json
import os
import re
import subprocess
import sys
import wave
from concurrent.futures import ThreadPoolExecutor

AQUI = os.path.dirname(os.path.abspath(__file__))
VIDEO = os.path.dirname(AQUI)
sys.path.insert(0, AQUI)
from roteiro import CENAS  # noqa: E402

PIPER = os.environ.get("PIPER", "piper")
VOZES = {
    "jose": os.path.join(VIDEO, "vozes", "pt_BR-faber-medium.onnx"),
    "gabriel": os.path.join(VIDEO, "vozes", "pt_BR-cadu-medium.onnx"),
}
NOMES = {"jose": "José Luiz", "gabriel": "Gabriel Magela"}
VELOCIDADE = {"jose": "1.0", "gabriel": "1.03"}   # length_scale (< 1 = mais rápido)

INICIO_CENA = 1.0      # segundos de silêncio no início de cada cena
ENTRE_FALAS = 0.8      # pausa entre falas
FIM_CENA = 1.6         # silêncio ao fim da cena

# Ajustes de pronúncia (apenas para a voz; legendas mantêm a grafia correta)
PRONUNCIA = [
    (r"Franco-Magela Scripting Language", "Franco Magela Scríptin Lénguech"),
    (r"plugin\.yml", "plâguin ponto iâmel"),
    (r"\bFMSL\b", "éfe ême ésse éle"),
    (r"\bfmc\b", "éfe ême cê"),
    (r"fm-jvm", "éfe ême jota vê ême"),
    (r"\bJVM\b", "jota vê ême"),
    (r"\bLL\(1\)", "éle éle um"),
    (r"\bSEM03\b", "sem zero três"),
    (r"\bPaper\b", "Pêiper"),
    (r"\bplugins\b", "plâguins"),
    (r"\bplugin\b", "plâguin"),
    (r"Minecraft", "Máinicraft"),
    (r"--pre\b", "traço traço pré"),
    (r"--ast\b", "traço traço á ésse tê"),
    (r"preproc\.c", "pré próc ponto cê"),
    (r"cores\.fm", "cores ponto éfe ême"),
    (r"ola\.fm", "olá ponto éfe ême"),
    (r"\bC\b", "cê"),
    (r"\bjavac\b", "java cê"),
    (r"\bbytecode\b", "báiti côudi"),
    (r"\bJSON\b", "jêisson"),
    (r"dar_item", "dar ítem"),
    (r"soma_resto", "soma resto"),
    (r"a_cada", "a cada"),
    (r"\bwhile\b", "uáiou"),
    (r"\belse\b", "élse"),
    (r"\bScriptFM\b", "Scrípt éfe ême"),
    (r"\bAPI\b", "a pê í"),
    (r"\bGCC\b", "gê cê cê"),
    (r"\bFIRST\b", "férst"),
    (r"Levenshtein", "Lêvenstáin"),
    (r"\bPUC\b", "Púqui"),
    (r"\bjar\b", "djar"),
    (r"\bLanguage\b", "Lénguech"),
]


def para_voz(texto):
    for padrao, troca in PRONUNCIA:
        texto = re.sub(padrao, troca, texto)
    return texto


def sintetizar(tarefa):
    locutor, texto, destino = tarefa
    # gravação real do integrante, se existir, substitui a voz sintética
    gravada = os.path.join(VIDEO, "gravacoes", os.path.basename(destino))
    if os.path.exists(gravada):
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", gravada, "-ac", "1", "-ar", "22050", destino],
                       check=True)
        with wave.open(destino) as w:
            return w.getnframes() / w.getframerate()
    subprocess.run(
        [PIPER, "-m", VOZES[locutor], "-f", destino, "--length-scale", VELOCIDADE[locutor],
         "--sentence-silence", "0.35"],
        input=para_voz(texto).encode("utf-8"), check=True,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    with wave.open(destino) as w:
        return w.getnframes() / w.getframerate()


def blocos_legenda(texto, max_car=84):
    """Divide a fala em blocos curtos para as legendas (no máximo 2 linhas)."""
    frases = re.split(r"(?<=[.!?:;])\s+", texto.strip())
    blocos = []
    for frase in frases:
        palavras = frase.split()
        atual = ""
        for p in palavras:
            if len(atual) + len(p) + 1 > max_car and atual:
                blocos.append(atual)
                atual = p
            else:
                atual = (atual + " " + p).strip()
        if atual:
            blocos.append(atual)
    # junta blocos muito curtos (ex.: "Olá.") ao vizinho
    juntos = []
    for b in blocos:
        if juntos and (len(b) < 20 or len(juntos[-1]) < 20) and len(juntos[-1]) + len(b) < max_car + 24:
            juntos[-1] += " " + b
        else:
            juntos.append(b)
    return juntos


def tempo_srt(s):
    ms = int(round(s * 1000))
    h, ms = divmod(ms, 3600000)
    m, ms = divmod(ms, 60000)
    seg, ms = divmod(ms, 1000)
    return f"{h:02d}:{m:02d}:{seg:02d},{ms:03d}"


def main():
    pasta_audio = os.path.join(VIDEO, "public", "audio")
    os.makedirs(pasta_audio, exist_ok=True)
    os.makedirs(os.path.join(VIDEO, "out"), exist_ok=True)

    tarefas = []
    for c in CENAS:
        for i, (locutor, texto) in enumerate(c["falas"]):
            tarefas.append((locutor, texto, os.path.join(pasta_audio, f"{c['id']}_{i}.wav")))
    with ThreadPoolExecutor(max_workers=8) as ex:
        duracoes = list(ex.map(sintetizar, tarefas))

    k = 0
    t_global = 0.0
    cenas_json, srt, vtt, transcricao = [], [], ["WEBVTT", ""], []
    n_leg = 0
    for c in CENAS:
        t = INICIO_CENA
        falas = []
        for i, (locutor, texto) in enumerate(c["falas"]):
            dur = duracoes[k]
            k += 1
            blocos = blocos_legenda(texto)
            total = sum(len(b) for b in blocos)
            legendas, ini = [], t
            for b in blocos:
                fim = ini + dur * len(b) / total
                legendas.append({"texto": b, "inicio": round(ini, 3), "fim": round(fim, 3)})
                n_leg += 1
                srt += [str(n_leg), f"{tempo_srt(t_global + ini)} --> {tempo_srt(t_global + fim)}",
                        f"[{NOMES[locutor]}] {b}" if b is blocos[0] else b, ""]
                vtt += [f"{tempo_srt(t_global + ini).replace(',', '.')} --> "
                        f"{tempo_srt(t_global + fim).replace(',', '.')}", f"<v {NOMES[locutor]}>{b}", ""]
                ini = fim
            transcricao.append(f"[{tempo_srt(t_global + t)[:8]}] {NOMES[locutor]}: {texto}")
            falas.append({"locutor": locutor, "nome": NOMES[locutor], "texto": texto,
                          "audio": f"audio/{c['id']}_{i}.wav", "inicio": round(t, 3),
                          "duracao": round(dur, 3), "legendas": legendas})
            t += dur + ENTRE_FALAS
        duracao = t - ENTRE_FALAS + FIM_CENA
        cenas_json.append({"id": c["id"], "visual": c["visual"], "falas": falas,
                           "duracao": round(duracao, 3)})
        t_global += duracao

    with open(os.path.join(VIDEO, "src", "roteiro.json"), "w", encoding="utf-8") as f:
        json.dump({"cenas": cenas_json, "duracaoTotal": round(t_global, 3)}, f, ensure_ascii=False, indent=1)
    with open(os.path.join(VIDEO, "out", "legendas.srt"), "w", encoding="utf-8") as f:
        f.write("\n".join(srt))
    with open(os.path.join(VIDEO, "out", "legendas.vtt"), "w", encoding="utf-8") as f:
        f.write("\n".join(vtt))
    with open(os.path.join(VIDEO, "out", "transcricao.txt"), "w", encoding="utf-8") as f:
        f.write("Transcrição — Apresentação da FMSL (Franco-Magela Scripting Language)\n")
        f.write("José Luiz Albino Caetano Franco e Gabriel Magela — Compiladores, PUC Goiás\n\n")
        f.write("\n\n".join(transcricao) + "\n")
    # transcrição em LaTeX, incluída como apêndice no relatório
    def tex(x):
        for a, b in [("\\", "\\textbackslash{}"), ("&", "\\&"), ("%", "\\%"), ("$", "\\$"),
                     ("#", "\\#"), ("_", "\\_"), ("{", "\\{"), ("}", "\\}")]:
            x = x.replace(a, b)
        return x.replace("--", "-{}-")
    linhas_tex = ["% Gerado por video/ferramentas/gerar_narracao.py — não edite à mão", "\\begin{description}"]
    for item in transcricao:
        tempo, resto = item[4:9], item[11:]
        nome, fala = resto.split(": ", 1)
        linhas_tex.append(f"  \\item[{tempo} — {tex(nome)}:] {tex(fala)}")
    linhas_tex.append("\\end{description}")
    with open(os.path.join(os.path.dirname(VIDEO), "relatorio", "transcricao.tex"), "w", encoding="utf-8") as f:
        f.write("\n".join(linhas_tex) + "\n")

    # textos de código e saídas reais exibidos no vídeo
    pasta_dados = os.path.join(VIDEO, "public", "dados")
    dados = {}
    for nome in sorted(os.listdir(pasta_dados)):
        with open(os.path.join(pasta_dados, nome), encoding="utf-8") as f:
            dados[nome] = f.read().rstrip("\n")
    with open(os.path.join(VIDEO, "src", "dados.json"), "w", encoding="utf-8") as f:
        json.dump(dados, f, ensure_ascii=False)

    m, s = divmod(int(t_global), 60)
    print(f"{len(tarefas)} falas sintetizadas; duração total {m} min {s} s; {n_leg} legendas")


if __name__ == "__main__":
    main()
