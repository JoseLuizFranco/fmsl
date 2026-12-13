# Tokens da FMSL

O analisador léxico (`src/lexer.c`) classifica cada lexema em um token.
Use `fmc --tokens arquivo.fm` para ver a lista gerada para um programa.

| Categoria          | Token(s)                                   | Lexemas / padrão |
|--------------------|--------------------------------------------|------------------|
| PALAVRA_RESERVADA  | PLUGIN VERSAO AUTOR VAR CONST FUNCAO RETORNE QUANDO COMANDO DESCRICAO PERMISSAO A_CADA SEGUNDOS | `plugin versao autor var const funcao retorne quando comando descricao permissao a_cada segundos` |
| PALAVRA_RESERVADA  | SE ENTAO SENAO ENQUANTO FACA REPITA VEZES PARA DE ATE FIM | `se entao senao enquanto faca repita vezes para de ate fim` |
| TIPO               | T_INTEIRO T_DECIMAL T_TEXTO T_LOGICO T_JOGADOR T_BLOCO | `inteiro decimal texto logico Jogador Bloco` |
| OP_LOGICO          | E OU NAO                                   | `e ou nao` |
| LITERAL_LOGICO     | VERDADEIRO FALSO                           | `verdadeiro falso` |
| IDENTIFICADOR      | IDENT                                      | `[A-Za-z_À-ú][A-Za-z0-9_À-ú]*` que não seja palavra reservada |
| NUMERO             | NUM_INTEIRO                                | `[0-9]+` |
| NUMERO             | NUM_DECIMAL                                | `[0-9]+ '.' [0-9]+` |
| LITERAL_TEXTO      | TEXTO                                      | `"` qualquer caractere exceto `"` e quebra de linha, com escapes `\n \t \" \\` `"` |
| OP_ARITMETICO      | MAIS MENOS MULT DIVIDIDO RESTO             | `+ - * / %` |
| OP_RELACIONAL      | IGUAL DIFERENTE MENOR MENOR_IGUAL MAIOR MAIOR_IGUAL | `== != < <= > >=` |
| ATRIBUICAO         | ATRIBUICAO                                 | `=` |
| DELIMITADOR        | ABRE_PAR FECHA_PAR VIRGULA DOIS_PONTOS PONTO | `( ) , : .` |
| FIM_ARQUIVO        | FIM_ARQUIVO                                | fim da entrada |

Palavras reservadas com acento são aceitas como sinônimos:
`versão função descrição permissão então senão faça até não lógico`.

## Comentários e espaços (tratados no pré-processamento)

- `# ...` comentário de linha;
- `/* ... */` comentário de bloco (pode ocupar várias linhas);
- espaços, tabulações e linhas em branco não geram tokens.

## Erros léxicos

| Código | Situação | Exemplo |
|--------|----------|---------|
| LEX01 | caractere que não pertence ao alfabeto | `@ $ ; & { }` |
| LEX02 | texto sem aspas de fechamento na mesma linha | `"Bem-vindo` |
| LEX03 | número malformado ou fora do intervalo | `3.14.15`, `2vidas`, `12.` |
| LEX04 | sequência de escape inválida em texto | `"a\qb"` |

O analisador **não para no primeiro erro**: reporta todos os caracteres
inválidos e só então interrompe a compilação.
