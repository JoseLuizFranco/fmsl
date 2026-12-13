# FMSL — especificação compacta para LLMs

> Cole este arquivo no contexto de um assistente de IA para que ele escreva
> plugins FMSL corretos. Depois valide com `fmc --json arquivo.fm`: cada erro
> sai como uma linha JSON (`fase`, `codigo`, `linha`, `coluna`, `mensagem`,
> `dica`) que pode ser devolvida ao modelo para correção automática.

## Por que "LLM-first"

1. **Uma forma para cada coisa**: só existe um jeito de declarar, de abrir e
   de fechar blocos (`... fim`). Não há chaves, `;` ou indentação significativa.
2. **Tipos explícitos** em toda declaração: o modelo não precisa adivinhar.
3. **Palavras em português** no lugar de símbolos (`e`, `ou`, `nao`).
4. **Erros com código estável e dica de correção**, também em JSON.
5. **Vocabulário pequeno e fechado**: 6 eventos, 11 funções nativas e
   11 propriedades — fácil de caber no contexto.

## Estrutura

```
plugin "Nome" versao "1.0" autor "Autor"     # obrigatório, primeira linha útil
incluir "outro.fm"                           # opcional (pré-processador)

var nome: tipo = valor                       # variável global
const NOME: tipo = valor                     # constante global

funcao nome(p1: tipo, p2: tipo): tipo_retorno
    ...
    retorne valor
fim

quando EVENTO
    ...
fim

comando "nome" (p1: tipo) descricao "..." permissao "no.de.permissao"
    ...
fim

a_cada 60 segundos
    ...
fim
```

## Tipos
`inteiro` `decimal` `texto` `logico` `Jogador` `Bloco`

## Instruções (somente dentro de funcao/quando/comando/a_cada)
```
var x: inteiro = 0
x = x + 1
jogador.vida = 10.0
se cond entao ... senao se cond entao ... senao ... fim
enquanto cond faca ... fim
repita 3 vezes ... fim
para i de 1 ate 10 faca ... fim
retorne valor
funcao_ou_nativa(args)
```

## Eventos e variáveis de contexto
| evento | variáveis | cancelável |
|--------|-----------|-----------|
| entrar | jogador | não |
| sair | jogador | não |
| morrer | jogador | não |
| conversar | jogador, mensagem: texto | sim |
| quebrar_bloco | jogador, bloco | sim |
| colocar_bloco | jogador, bloco | sim |

Em `comando`, existe `jogador` (quem digitou) e os parâmetros declarados.
Em `a_cada` e `funcao` NÃO existe `jogador` (passe-o como parâmetro `Jogador`).

## Funções nativas
```
enviar(jogador: Jogador, mensagem: texto)
anunciar(mensagem: texto)
escrever(mensagem: texto)                       # console do servidor
curar(jogador: Jogador)
dar_item(jogador: Jogador, item: texto, quantidade: inteiro)   # item: "DIAMOND"
teleportar(jogador: Jogador, x: decimal, y: decimal, z: decimal)
tocar_som(jogador: Jogador, som: texto)         # som: "ENTITY_PLAYER_LEVELUP"
cancelar_evento()                               # só em eventos canceláveis
tem_permissao(jogador: Jogador, permissao: texto): logico
jogadores_online(): inteiro
tamanho(t: texto): inteiro
```

## Propriedades
`jogador.nome` (texto) · `jogador.vida` (decimal, gravável 0..20) ·
`jogador.nivel` (inteiro, gravável) · `jogador.mundo` (texto) ·
`jogador.x/y/z` (decimal) · `bloco.tipo` (texto) · `bloco.x/y/z` (inteiro)

## Regras que mais causam erro
- Todo bloco termina com `fim`; `senao se` não leva `fim` próprio.
- `=` atribui, `==` compara. Lógica: `e`, `ou`, `nao` (nunca `&&`, `||`, `!`).
- Texto + número concatena: `"Nível " + jogador.nivel`. Texto + Jogador é erro: use `jogador.nome`.
- `decimal` não vira `inteiro` automaticamente.
- Não redeclare nomes já visíveis; não escreva nada depois de `retorne`.
- Cores: `&a` (verde), `&c` (vermelho), `&e` (amarelo) dentro dos textos.
