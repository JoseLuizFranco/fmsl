# FMSL — Franco-Magela Scripting Language (`.fm`)

Trabalho final de **Compiladores** — PUC Goiás
**José Luiz Albino Caetano Franco** e **Gabriel Magela**

- 🎬 **Vídeo de apresentação:** [apresentacao.mp4](https://github.com/JoseLuizFranco/fmsl/releases/download/v1.0/apresentacao.mp4) (10min23s; legendas em [`video/out/legendas.srt`](video/out/legendas.srt), transcrição em [`video/out/transcricao.txt`](video/out/transcricao.txt))
- 📄 **Relatório:** [`relatorio/relatorio.pdf`](relatorio/relatorio.pdf)

FMSL é uma linguagem de script **em português**, simples e **"LLM-first"**,
para escrever **plugins de servidores Minecraft (Paper)**. O compilador `fmc`,
escrito em **C**, implementa todas as fases estudadas na disciplina e entrega
dois resultados finais:

1. **Interpretação**: executa o plugin em um servidor Minecraft simulado;
2. **Tradução para a JVM**: gera código Java que roda no simulador da JVM
   e é empacotado como plugin `.jar` instalável em servidores Paper.

```
arquivo.fm ─► pré-processador ─► léxico ─► sintático ─► semântico ─┬─► interpretador (C)
             (comentários,       (tokens)   (AST, GLC     (tipos,    │
              espaços, incluir)              LL(1))       escopos)   └─► gerador Java ─► JVM / Paper
```

## Exemplo

```
plugin "BoasVindas" versao "1.0" autor "Franco & Magela"

var visitas: inteiro = 0

quando entrar
    visitas = visitas + 1
    enviar(jogador, "Olá, " + jogador.nome + "! Você é o visitante #" + visitas)
    se visitas == 1 entao
        dar_item(jogador, "DIAMOND", 1)
    fim
fim

comando "curar" descricao "Restaura toda a sua vida"
    curar(jogador)
fim

a_cada 60 segundos
    anunciar("Total de visitas: " + visitas)
fim
```

## Compilação

Requisitos: `gcc` (C11) e `make`. Para a parte JVM: JDK 21+ (`javac`, `java`).

```bash
make                 # gera build/fmc
make testes          # executa a bateria de testes automatizados
```

## Uso

```bash
./build/fmc --pre       exemplos/validos/boas_vindas.fm   # Passo 1: código pré-processado
./build/fmc --tokens    exemplos/validos/ola.fm           # Passo 2: lista de tokens
./build/fmc --ast       exemplos/validos/ola.fm           # Passo 3A: árvore sintática
./build/fmc --verificar exemplos/validos/boas_vindas.fm   # Passo 3B: todas as análises
./build/fmc --executar  exemplos/validos/boas_vindas.fm exemplos/cenarios/boas_vindas.cen
./build/fmc --java build/java/bv exemplos/validos/boas_vindas.fm  # tradução para Java
./build/fmc --json exemplos/invalidos/semantico_varios_erros.fm   # erros em JSON (para LLMs)

./scripts/fm-jvm.sh   exemplos/validos/boas_vindas.fm exemplos/cenarios/boas_vindas.cen  # roda na JVM
./scripts/fm-paper.sh exemplos/validos/boas_vindas.fm  # gera build/paper/BoasVindas.jar (Paper 1.21)
```

Códigos de saída: `0` sucesso · `1` erro de compilação · `2` uso incorreto · `3` erro de execução.

## Estrutura

| Caminho | Conteúdo |
|---------|----------|
| `src/common.[ch]` | buffers, memória e diagnósticos (erros com trecho, `^` e dica) |
| `src/preproc.[ch]` | **Passo 1** — pré-processador e mapa de posições |
| `src/lexer.[ch]` | **Passo 2** — analisador léxico (autômato) |
| `src/parser.[ch]` | **Passo 3A** — analisador sintático descendente recursivo |
| `src/ast.[ch]` | árvore sintática + tabelas de eventos, nativas e propriedades |
| `src/semantic.[ch]` | **Passo 3B** — tabela de símbolos e verificação de tipos |
| `src/interp.[ch]` | interpretador + servidor simulado (cenários `.cen`) |
| `src/codegen_java.[ch]` | tradutor FMSL → Java |
| `runtime-java/src` | runtime Java (`ScriptFM`, `FM`, ...) e simulador da JVM |
| `runtime-java/paper` | adaptador para a API do Paper (`FmPaperPlugin`) |
| `exemplos/validos` | programas corretos (`ola`, `boas_vindas`, `protecao_spawn`, `economia`) |
| `exemplos/invalidos` | 24 programas com erros de cada fase (código esperado no cabeçalho) |
| `exemplos/cenarios` | cenários de execução do servidor simulado |
| `testes/` | `executar_testes.sh` e saídas esperadas |
| `docs/` | gramática, tokens, regras semânticas e especificação para LLMs |
| `relatorio/` | relatório acadêmico em LaTeX |
| `video/` | vídeo de apresentação (React/Remotion), narração e legendas |

## Testes

`make testes` executa 36 verificações:

1. os 4 programas válidos passam por todas as análises;
2. a saída do interpretador é igual ao gabarito em `testes/esperado/`;
3. os 24 programas inválidos falham **com o código de erro esperado**
   (PRE01–02, LEX01–03, SIN01, SEM01–SEM16);
4. **equivalência C × JVM**: o código Java gerado, compilado e executado na
   JVM produz exatamente a mesma saída que o interpretador em C.

## Cenários (`.cen`)

```
entrar Steve                     sair Steve            morrer Steve
conversar Steve olá a todos      permissao Steve fm.admin
quebrar Steve DIAMOND_ORE 10 12 -5                     colocar Steve TNT 0 64 0
comando Steve /contagem 3        esperar 60            # avança o relógio
```

## Documentação

- [`docs/gramatica.md`](docs/gramatica.md) — GLC completa (48 produções), FIRST e derivação
- [`docs/tokens.md`](docs/tokens.md) — tokens e erros léxicos
- [`docs/semantica.md`](docs/semantica.md) — regras semânticas e erro sintático × semântico
- [`docs/FMSL_PARA_LLMS.md`](docs/FMSL_PARA_LLMS.md) — especificação compacta para assistentes de IA
