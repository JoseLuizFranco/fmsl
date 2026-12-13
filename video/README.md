# Vídeo de apresentação (React + Remotion)

O vídeo é um projeto React renderizado com [Remotion](https://www.remotion.dev).
A narração é gerada com o sintetizador de voz neural local **Piper**
(vozes `pt_BR-faber-medium` para José Luiz e `pt_BR-cadu-medium` para Gabriel).

## Arquivos

| Caminho | Conteúdo |
|---|---|
| `ferramentas/roteiro.py` | roteiro: cenas, o que aparece na tela e a fala de cada integrante |
| `ferramentas/gerar_narracao.py` | sintetiza os áudios, mede durações, gera legendas e `src/roteiro.json` |
| `public/dados/` | trechos de código e **saídas reais** do `fmc` mostrados nos terminais |
| `src/` | componentes React (terminal, editor com realce de sintaxe, diagramas, legendas) |
| `out/apresentacao.mp4` | vídeo final (1920×1080, 30 fps, legendas embutidas) |
| `out/legendas.srt`, `out/legendas.vtt` | legendas separadas |
| `out/transcricao.txt` | transcrição completa com marcação de tempo e locutor |

## Como gerar novamente

```bash
cd video
npm install
python3 -m venv .venv && .venv/bin/pip install piper-tts
# baixe as vozes pt_BR-faber-medium e pt_BR-cadu-medium (.onnx e .onnx.json) para vozes/
PIPER=.venv/bin/piper python3 ferramentas/gerar_narracao.py
npm run estudio       # pré-visualização interativa no navegador
npm run renderizar    # gera out/apresentacao.mp4
```

### Usando as vozes reais dos integrantes

Grave cada fala lendo o texto de `out/transcricao.txt` e salve em
`gravacoes/<cena>_<n>.wav` (ex.: `gravacoes/abertura_0.wav`; os nomes estão no
campo `audio` de `src/roteiro.json`; aceita qualquer formato que o ffmpeg leia,
desde que mantenha a extensão `.wav`). Ao rodar `gerar_narracao.py` de novo, as
gravações substituem a voz sintética, e os tempos das cenas, as legendas e a
transcrição são recalculados automaticamente. Depois, `npm run renderizar`.
