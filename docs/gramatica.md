# Gramática Livre de Contexto da FMSL

A FMSL é descrita por uma GLC **G = (V, Σ, P, S)** em que:

- **S** = `<programa>` (símbolo inicial);
- **Σ** (terminais) = os tokens produzidos pelo analisador léxico (ver `tokens.md`);
- **V** (não terminais) = os nomes entre `< >` abaixo;
- **P** = as produções listadas.

A gramática foi escrita para análise **descendente recursiva LL(1)**:

- **sem recursão à esquerda**: as listas e os operadores binários usam
  produções `_resto` (recursão à direita), que no código viram laços `while`;
- **fatorada à esquerda**: a instrução que começa com `IDENT` decide entre
  chamada `(`…`)` e atribuição `=` olhando apenas o próximo token;
- a **precedência** dos operadores é codificada pelos níveis
  `expr → e → neg → comparacao → soma → termo → unario → primario`
  (do menos para o mais prioritário).

## Produções

```
 1  <programa>      ::= <cabecalho> <itens> FIM_ARQUIVO
 2  <cabecalho>     ::= 'plugin' TEXTO <versao_opc> <autor_opc>
 3  <versao_opc>    ::= 'versao' TEXTO | ε
 4  <autor_opc>     ::= 'autor' TEXTO | ε
 5  <itens>         ::= <item> <itens> | ε
 6  <item>          ::= <declaracao> | <funcao> | <evento> | <comando> | <temporizador>

 7  <declaracao>    ::= <modificador> IDENT ':' <tipo> '=' <expr>
 8  <modificador>   ::= 'var' | 'const'
 9  <tipo>          ::= 'inteiro' | 'decimal' | 'texto' | 'logico' | 'Jogador' | 'Bloco'

10  <funcao>        ::= 'funcao' IDENT '(' <params_opc> ')' <retorno_opc> <bloco> 'fim'
11  <retorno_opc>   ::= ':' <tipo> | ε
12  <params_opc>    ::= <param> <params_resto> | ε
13  <params_resto>  ::= ',' <param> <params_resto> | ε
14  <param>         ::= IDENT ':' <tipo>

15  <evento>        ::= 'quando' IDENT <bloco> 'fim'
16  <comando>       ::= 'comando' TEXTO <cmd_params> <descricao_opc> <permissao_opc> <bloco> 'fim'
17  <cmd_params>    ::= '(' <params_opc> ')' | ε
18  <descricao_opc> ::= 'descricao' TEXTO | ε
19  <permissao_opc> ::= 'permissao' TEXTO | ε
20  <temporizador>  ::= 'a_cada' <expr> 'segundos' <bloco> 'fim'

21  <bloco>         ::= <instrucao> <bloco> | ε
22  <instrucao>     ::= <declaracao> | <se> | <enquanto> | <repita> | <para>
                      | <retorne> | IDENT <resto_ident>
23  <resto_ident>   ::= '(' <args_opc> ')'                 (chamada)
                      | <acessos> '=' <expr>               (atribuição)
24  <acessos>       ::= '.' IDENT <acessos> | ε

25  <se>            ::= 'se' <expr> 'entao' <bloco> <senao>
26  <senao>         ::= 'senao' <senao_resto> | 'fim'
27  <senao_resto>   ::= <se> | <bloco> 'fim'
28  <enquanto>      ::= 'enquanto' <expr> 'faca' <bloco> 'fim'
29  <repita>        ::= 'repita' <expr> 'vezes' <bloco> 'fim'
30  <para>          ::= 'para' IDENT 'de' <expr> 'ate' <expr> 'faca' <bloco> 'fim'
31  <retorne>       ::= 'retorne' <expr> | 'retorne'

32  <expr>          ::= <e> <ou_resto>
33  <ou_resto>      ::= 'ou' <e> <ou_resto> | ε
34  <e>             ::= <neg> <e_resto>
35  <e_resto>       ::= 'e' <neg> <e_resto> | ε
36  <neg>           ::= 'nao' <neg> | <comparacao>
37  <comparacao>    ::= <soma> <comp_resto>
38  <comp_resto>    ::= <op_rel> <soma> | ε
39  <op_rel>        ::= '==' | '!=' | '<' | '<=' | '>' | '>='
40  <soma>          ::= <termo> <soma_resto>
41  <soma_resto>    ::= '+' <termo> <soma_resto> | '-' <termo> <soma_resto> | ε
42  <termo>         ::= <unario> <termo_resto>
43  <termo_resto>   ::= '*' <unario> <termo_resto> | '/' <unario> <termo_resto>
                      | '%' <unario> <termo_resto> | ε
44  <unario>        ::= '-' <unario> | <primario>
45  <primario>      ::= NUM_INTEIRO | NUM_DECIMAL | TEXTO | 'verdadeiro' | 'falso'
                      | '(' <expr> ')' | IDENT <chamada_opc> <acessos>
46  <chamada_opc>   ::= '(' <args_opc> ')' | ε
47  <args_opc>      ::= <expr> <args_resto> | ε
48  <args_resto>    ::= ',' <expr> <args_resto> | ε
```

## Observações

- **Comparações não associativas** (produção 38): `a < b < c` é rejeitado com
  a dica "escreva a < b e b < c".
- **`senao se`** (produção 27): o `se` encadeado reaproveita o `fim` do `se`
  externo, por isso uma cadeia `se … senao se … senao … fim` tem um único `fim`.
- **`retorne`** (produção 31): se o próximo token pertence a FIRST(`<expr>`),
  o analisador consome a expressão (escolha gulosa, como no "else pendurado").
  A regra semântica SEM15 garante que `retorne` é a última instrução do bloco.
- **Quebras de linha não são significativas**: nenhuma instrução começa com
  um token que possa continuar uma expressão, então a gramática dispensa `;`.

## Conjuntos FIRST principais

| Não terminal  | FIRST |
|---------------|-------|
| `<item>`      | `var const funcao quando comando a_cada` |
| `<instrucao>` | `var const se enquanto repita para retorne IDENT` |
| `<expr>`      | `nao - ( NUM_INTEIRO NUM_DECIMAL TEXTO verdadeiro falso IDENT` |
| `<senao>`     | `senao fim` |

Como os FIRST das alternativas de cada não terminal são disjuntos, o
analisador escolhe a produção olhando um único token (LL(1)).

## Exemplo de derivação (mais à esquerda)

Para `se visitas == 1 entao curar(jogador) fim`:

```
<se> ⇒ 'se' <expr> 'entao' <bloco> <senao>
     ⇒ 'se' <e> <ou_resto> 'entao' <bloco> <senao>
     ⇒* 'se' <soma> <comp_resto> 'entao' <bloco> <senao>
     ⇒* 'se' IDENT(visitas) '==' <soma> 'entao' <bloco> <senao>
     ⇒* 'se' IDENT '==' NUM_INTEIRO(1) 'entao' <instrucao> <bloco> <senao>
     ⇒  'se' IDENT '==' NUM_INTEIRO 'entao' IDENT(curar) <resto_ident> <bloco> <senao>
     ⇒  'se' IDENT '==' NUM_INTEIRO 'entao' IDENT '(' <args_opc> ')' <bloco> <senao>
     ⇒* 'se' IDENT '==' NUM_INTEIRO 'entao' IDENT '(' IDENT(jogador) ')' ε 'fim'
```
