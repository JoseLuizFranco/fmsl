# Análise semântica da FMSL

O analisador semântico (`src/semantic.c`) percorre a AST de um programa que
**já é sintaticamente correto** e verifica se ele **faz sentido**. Ele usa uma
**tabela de símbolos com escopos** (pilha de símbolos com nível de
aninhamento) e um **sistema de tipos estático**.

## Erro sintático × erro semântico

- **Erro sintático**: a sequência de tokens não pode ser gerada pela
  gramática. Ex.: `se x > 1 curar(jogador) fim` (falta `entao`).
- **Erro semântico**: a sequência é gerada pela gramática, mas viola uma
  regra de significado. Ex.: `pontos = "dez"` é uma atribuição perfeitamente
  válida pela produção `IDENT <acessos> '=' <expr>`, porém `pontos` foi
  declarada como `inteiro` e recebe um `texto`.

```
plugin "ErroDeTipo"
var pontos: inteiro = 0
quando entrar
    pontos = "dez"        # SINTATICAMENTE válido, SEMANTICAMENTE inválido
fim
```

```
erro semântico [SEM03] semantico_tipo_incompativel.fm:9:14: tipo incompatível:
'pontos' é inteiro, mas o valor atribuído é texto
```

## Regras principais

### Regra 1 — Declaração de variáveis (SEM01, SEM02)

- Toda variável precisa ser declarada (`var`/`const`) **antes** do uso.
- Não pode haver duas declarações com o mesmo nome visíveis ao mesmo tempo
  (nem esconder uma variável de escopo externo).
- `jogador`, `bloco` e `mensagem` são **variáveis de contexto**: existem
  apenas nos eventos/comandos correspondentes e são somente leitura.
- Para nomes desconhecidos o compilador sugere o mais parecido
  (distância de Levenshtein ≤ 2): *"você quis dizer 'contador'?"*.

### Regra 2 — Compatibilidade de tipos (SEM03, SEM04, SEM05)

| Operação | Operandos aceitos | Resultado |
|----------|-------------------|-----------|
| `+` | número + número | inteiro se ambos inteiros, senão decimal |
| `+` | texto + (texto, inteiro, decimal ou logico) | texto (concatenação) |
| `- * /` | número, número | inteiro ou decimal |
| `%` | inteiro, inteiro | inteiro |
| `< <= > >=` | número, número | logico |
| `== !=` | números, ou dois textos, ou dois logicos | logico |
| `e ou` | logico, logico | logico |
| `nao` | logico | logico |
| `-` (unário) | número | o mesmo tipo |

Atribuição `destino = valor` é válida se os tipos forem iguais ou se
`destino` for `decimal` e `valor` for `inteiro` (promoção sem perda).
O inverso (`decimal` → `inteiro`) é proibido.

Condições de `se` e `enquanto` precisam ser `logico`; a quantidade de
`repita`, os limites de `para` e o intervalo de `a_cada` precisam ser `inteiro`.

## Demais regras

| Código | Regra |
|--------|-------|
| SEM06 | chamada de função inexistente |
| SEM07 | número de argumentos diferente do número de parâmetros |
| SEM08 | tipo de argumento incompatível com o parâmetro |
| SEM09 | evento desconhecido em `quando` |
| SEM10 | propriedade inexistente (`jogador.idade`) |
| SEM11 | propriedade somente leitura (`jogador.nome = ...`) |
| SEM12 | atribuição a constante ou a variável de contexto |
| SEM13 | `retorne` com/sem valor no lugar errado, ou de tipo errado |
| SEM14 | função com tipo de retorno que pode terminar sem `retorne` |
| SEM15 | código inalcançável depois de `retorne` |
| SEM16 | `cancelar_evento()` fora de evento cancelável |
| SEM17 | função sem valor usada dentro de expressão |
| SEM18 | função, evento ou comando definido duas vezes |
| SEM19 | valor inválido (intervalo ≤ 0, nome de comando, parâmetro de comando) |

Diferente do analisador sintático (que para no primeiro erro), o semântico
**continua após um erro** e reporta todos. Para não gerar erros em cascata,
expressões com erro recebem o tipo especial `<erro>`, compatível com tudo.

## Anotação da AST

Além de validar, o semântico **anota** a árvore: o tipo de cada expressão, a
função (nativa ou do usuário) de cada chamada e a propriedade de cada acesso
`a.b`. O interpretador e o gerador de Java usam essas anotações — por exemplo,
`a + b` vira soma ou concatenação conforme o tipo calculado aqui.
