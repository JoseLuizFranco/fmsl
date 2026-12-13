"""
Roteiro do vídeo de apresentação da FMSL.

Cada cena tem um VISUAL (o que aparece na tela) e uma lista de FALAS
(quem fala e o texto). O texto escrito aqui é exatamente o que aparece nas
legendas e na transcrição; a pronúncia para o sintetizador de voz é ajustada
pelo dicionário PRONUNCIA em gerar_narracao.py.

Locutores: "jose" (José Luiz Albino Caetano Franco) e "gabriel" (Gabriel Magela).
"""

CENAS = [
    {
        "id": "abertura",
        "visual": {"tipo": "titulo"},
        "falas": [
            ("jose", "Olá. Somos José Luiz Albino Caetano Franco e Gabriel Magela, e este é o trabalho final "
                     "da disciplina de Compiladores da PUC Goiás. Vamos apresentar a FMSL, a Franco-Magela "
                     "Scripting Language, e o compilador que construímos para ela, escrito em C."),
        ],
    },
    {
        "id": "finalidade",
        "visual": {"tipo": "topicos", "titulo": "Finalidade da linguagem", "itens": [
            "Linguagem de domínio específico com sintaxe em português",
            "Plugins para servidores Minecraft (plataforma Paper)",
            "Legível para programadores iniciantes",
            "LLM-first: uma forma por construção, tipos explícitos",
            "Erros com código estável, dica de correção e saída JSON",
        ]},
        "falas": [
            ("gabriel", "A FMSL é uma linguagem de domínio específico, com sintaxe em português, para escrever "
                        "plugins de servidores Minecraft baseados na plataforma Paper. Hoje, um plugin exige Java, "
                        "orientação a objetos, anotações e arquivos de configuração, o que afasta iniciantes. "
                        "Na FMSL, um plugin completo cabe em poucas linhas."),
            ("gabriel", "Ela também foi pensada para ser gerada por modelos de linguagem: existe uma única forma "
                        "de escrever cada construção, os tipos são explícitos, e os erros têm códigos estáveis, "
                        "dicas de correção e saída em JSON."),
        ],
    },
    {
        "id": "exemplo1",
        "visual": {"tipo": "codigo", "arquivo": "boas_vindas.fm", "lang": "fm", "titulo": "exemplos/validos/boas_vindas.fm",
                   "linhas": [6, 32], "destaques": [[6, 6], [8, 8], [10, 12], [16, 18], [20, 29]]},
        "falas": [
            ("jose", "Este é o nosso exemplo principal. A primeira linha declara o plugin, com versão e autor. "
                     "Em seguida, a diretiva incluir traz constantes de cor de outro arquivo. Depois vêm as "
                     "variáveis globais, sempre com tipo explícito, e uma função que monta a saudação."),
            ("jose", "O bloco quando entrar trata o evento de entrada de um jogador, e a variável de contexto "
                     "jogador fica disponível automaticamente. Usamos se, senão se, e funções nativas como enviar, "
                     "anunciar e dar_item. Todo bloco termina com a palavra fim."),
        ],
    },
    {
        "id": "exemplo2",
        "visual": {"tipo": "codigo", "arquivo": "boas_vindas.fm", "lang": "fm", "titulo": "exemplos/validos/boas_vindas.fm",
                   "linhas": [42, 64], "destaques": [[51, 60], [62, 64]]},
        "falas": [
            ("jose", "Os comandos digitados pelos jogadores são declarados com a palavra comando e podem receber "
                     "parâmetros tipados, como o n inteiro da contagem regressiva, que usa um laço para. "
                     "Já o bloco a_cada 60 segundos define uma tarefa periódica."),
        ],
    },
    {
        "id": "arquitetura",
        "visual": {"tipo": "pipeline"},
        "falas": [
            ("gabriel", "O compilador fmc é organizado em fases, cada uma em um módulo C. O pré-processador limpa o "
                        "código; o analisador léxico produz tokens; o analisador sintático constrói a árvore "
                        "sintática abstrata; e o analisador semântico verifica tipos e escopos e anota a árvore."),
            ("gabriel", "A partir daí há dois resultados finais: um interpretador, que executa o plugin em um "
                        "servidor simulado, e um gerador de código Java, que leva o programa para a máquina "
                        "virtual Java. Cada fase só é executada se a anterior não encontrou erros."),
        ],
    },
    {
        "id": "pre",
        "visual": {"tipo": "dividido", "titulo": "Passo 1 — Pré-processamento",
                   "codigo": {"arquivo": "pre_normal.c", "lang": "c", "titulo": "src/preproc.c"},
                   "terminal": {"comando": "./build/fmc --pre exemplos/validos/boas_vindas.fm", "arquivo": "pre.txt"}},
        "falas": [
            ("jose", "O passo um é o pré-processamento, no arquivo preproc.c. Ele é um autômato de três estados: "
                     "normal, dentro de texto e dentro de comentário. No estado normal, o caractere cerquilha "
                     "descarta o resto da linha, e barra asterisco abre um comentário de bloco. Dentro de aspas "
                     "nada disso vale, então uma cerquilha em uma mensagem é preservada."),
            ("jose", "Espaços repetidos viram um só, linhas vazias são removidas e a diretiva incluir insere "
                     "outro arquivo. O ponto mais importante é o mapa de posições: para cada caractere limpo "
                     "guardamos o arquivo, a linha e a coluna originais. Na saída do modo --pre, cada linha "
                     "indica sua origem, inclusive as que vieram do arquivo cores.fm."),
        ],
    },
    {
        "id": "lexico",
        "visual": {"tipo": "dividido", "titulo": "Passo 2 — Analisador léxico",
                   "codigo": {"arquivo": "lexer_laco.c", "lang": "c", "titulo": "src/lexer.c"},
                   "terminal": {"comando": "./build/fmc --tokens exemplos/validos/ola.fm", "arquivo": "tokens.txt"}},
        "falas": [
            ("gabriel", "O passo dois é o analisador léxico. O laço principal funciona como um autômato finito: "
                        "o primeiro caractere decide o ramo. Letra leva a identificador ou palavra reservada, "
                        "dígito leva a número, aspas levam a texto, e os demais símbolos a operadores e delimitadores."),
            ("gabriel", "Aplicamos a regra do maior casamento: menor ou igual é um único token. Depois de ler um "
                        "identificador, consultamos a tabela de palavras reservadas, que também aceita as formas "
                        "com acento, como então e função. À direita está a lista de tokens do programa ola.fm, "
                        "com linha, coluna, categoria, token e lexema."),
        ],
    },
    {
        "id": "lexico_erros",
        "visual": {"tipo": "terminal", "titulo": "Erros léxicos",
                   "comando": "./build/fmc --tokens exemplos/invalidos/lexico_caracteres_invalidos.fm",
                   "arquivo": "erro_lexico.txt"},
        "falas": [
            ("gabriel", "Os erros léxicos não interrompem a análise na primeira ocorrência: todos são relatados. "
                        "Ponto e vírgula, e comercial duplo e cifrão são caracteres inválidos na FMSL, e cada "
                        "mensagem traz a posição exata, o trecho da linha com um marcador e uma dica de correção. "
                        "A arroba dentro do texto não gera erro, porque está entre aspas."),
        ],
    },
    {
        "id": "glc",
        "visual": {"tipo": "gramatica", "titulo": "Passo 3A — Gramática livre de contexto (LL(1))"},
        "falas": [
            ("jose", "O passo três começa pela gramática livre de contexto, com 48 produções. Ela não tem "
                     "recursão à esquerda: listas e operadores usam produções de resto, recursivas à direita. "
                     "A precedência dos operadores é definida pelos níveis: ou, e, não, comparação, soma, "
                     "termo, unário e primário."),
            ("jose", "A instrução que começa por identificador foi fatorada à esquerda: o próximo token decide "
                     "entre chamada e atribuição. Como os conjuntos FIRST das alternativas são disjuntos, "
                     "a gramática é LL(1)."),
        ],
    },
    {
        "id": "parser",
        "visual": {"tipo": "dois_codigos", "titulo": "Analisador descendente recursivo",
                   "a": {"arquivo": "parser_soma.c", "lang": "c", "titulo": "soma -> termo { (+|-) termo }"},
                   "b": {"arquivo": "parser_se.c", "lang": "c", "titulo": "se -> 'se' expr 'entao' bloco senao"}},
        "falas": [
            ("jose", "O analisador sintático é descendente recursivo: cada não terminal virou uma função C. "
                     "Na função soma, a recursão à direita da produção soma_resto virou um laço while, que "
                     "constrói a árvore com associatividade à esquerda. A função se implementa o se, o senão "
                     "e o senão se, em que o se encadeado reaproveita o fim do se externo."),
        ],
    },
    {
        "id": "ast",
        "visual": {"tipo": "terminal", "titulo": "Árvore sintática abstrata",
                   "comando": "./build/fmc --ast exemplos/validos/ola.fm", "arquivo": "ast.txt"},
        "falas": [
            ("jose", "O resultado é a árvore sintática abstrata, que podemos imprimir com o modo --ast. "
                     "Veja que a concatenação do texto Olá com o nome do jogador e com a exclamação foi "
                     "agrupada à esquerda, como a gramática determina."),
        ],
    },
    {
        "id": "erro_sintatico",
        "visual": {"tipo": "dividido", "titulo": "Erro sintático",
                   "codigo": {"arquivo": "sintatico_falta_fim.fm", "lang": "fm", "titulo": "sintatico_falta_fim.fm"},
                   "terminal": {"comando": "./build/fmc exemplos/invalidos/sintatico_falta_fim.fm",
                                "arquivo": "erro_sintatico.txt"}},
        "falas": [
            ("gabriel", "Agora uma entrada sintaticamente inválida. O se da linha sete não foi fechado; então o "
                        "fim da linha nove fecha o se, e o quando fica aberto. Ao encontrar a palavra comando, "
                        "o analisador relata: esperado fim para fechar quando, aberto na linha seis."),
            ("gabriel", "O analisador sintático para no primeiro erro, sempre no formato esperado isto, mas foi "
                        "encontrado aquilo, acompanhado de uma dica."),
        ],
    },
    {
        "id": "semantica_conceito",
        "visual": {"tipo": "dividido", "titulo": "Passo 3B — Erro sintático × erro semântico",
                   "codigo": {"arquivo": "semantico_tipo_incompativel.fm", "lang": "fm",
                              "titulo": "semantico_tipo_incompativel.fm", "destaques": [[9, 9]]},
                   "terminal": {"comando": "./build/fmc exemplos/invalidos/semantico_tipo_incompativel.fm",
                                "arquivo": "erro_semantico.txt"}},
        "falas": [
            ("gabriel", "O passo três B é o analisador semântico. A diferença para o erro sintático é central: "
                        "um erro sintático é uma sequência de tokens que a gramática não gera. Um erro semântico "
                        "está gramaticalmente correto, mas viola uma regra de significado."),
            ("gabriel", "Neste programa, pontos igual a dez, entre aspas, é uma atribuição válida pela produção 23. "
                        "Por isso o pré-processamento, a análise léxica e a análise sintática passam. Mas pontos "
                        "foi declarada como inteiro e recebe um texto, e a análise semântica rejeita o programa "
                        "com o erro SEM03."),
        ],
    },
    {
        "id": "semantica_impl",
        "visual": {"tipo": "dois_codigos", "titulo": "Tabela de símbolos e tipos",
                   "a": {"arquivo": "sem_declarar.c", "lang": "c", "titulo": "src/semantic.c — declarar()"},
                   "b": {"arquivo": "sem_compativel.c", "lang": "c", "titulo": "src/semantic.c — compativel()"}},
        "falas": [
            ("jose", "A implementação usa uma tabela de símbolos em forma de pilha, com nível de escopo. Abrir "
                     "um bloco aumenta o nível; fechá-lo remove os símbolos daquele nível. As duas regras "
                     "principais são a declaração antes do uso, sem duplicidade, e a compatibilidade de tipos: "
                     "um valor é aceito se tiver o mesmo tipo do destino, ou se for inteiro indo para decimal."),
            ("jose", "Ao todo verificamos 19 regras, como condição lógica no se, propriedade somente leitura e "
                     "cancelamento de evento apenas em eventos canceláveis."),
        ],
    },
    {
        "id": "semantica_demo",
        "visual": {"tipo": "terminal", "titulo": "Vários erros semânticos",
                   "comando": "./build/fmc exemplos/invalidos/semantico_varios_erros.fm",
                   "arquivo": "varios_erros.txt"},
        "falas": [
            ("jose", "Diferente do sintático, o semântico continua após um erro e relata todos. Para evitar "
                     "erros em cascata, uma expressão com erro recebe um tipo especial, compatível com tudo. "
                     "E, para nomes desconhecidos, sugerimos o mais parecido, usando a distância de Levenshtein: "
                     "você quis dizer enviar?"),
        ],
    },
    {
        "id": "execucao",
        "visual": {"tipo": "terminal", "titulo": "Resultado final 1 — Interpretador",
                   "comando": "./build/fmc --executar exemplos/validos/boas_vindas.fm exemplos/cenarios/boas_vindas.cen",
                   "arquivo": "executar.txt"},
        "falas": [
            ("gabriel", "Com o programa validado, vem o resultado final. O interpretador percorre a árvore anotada "
                        "e executa o plugin em um servidor simulado, guiado por um arquivo de cenário: jogadores "
                        "entram, conversam, executam comandos e o relógio avança."),
            ("gabriel", "Na saída vemos o contador de visitas, o anúncio do primeiro jogador, a mensagem ajuda "
                        "sendo cancelada, a contagem regressiva com o laço para, a mensagem de uso quando o "
                        "argumento não é inteiro, e o temporizador disparando aos 60 segundos."),
        ],
    },
    {
        "id": "java",
        "visual": {"tipo": "codigo", "arquivo": "BoasVindas.java", "lang": "java",
                   "titulo": "build/java/bv/BoasVindas.java (gerado pelo fmc)", "linhas": [7, 66]},
        "falas": [
            ("jose", "O segundo resultado é a tradução para a JVM. O gerador transforma a árvore em uma classe "
                     "Java que estende ScriptFM. Variáveis globais viram campos, funções viram métodos, eventos "
                     "e comandos são registrados no método iniciar, e o se vira if e else."),
            ("jose", "Funções auxiliares garantem a mesma formatação de decimais e o mesmo tratamento de divisão "
                     "por zero do interpretador."),
        ],
    },
    {
        "id": "jvm",
        "visual": {"tipo": "terminal", "titulo": "Resultado final 2 — Execução na JVM",
                   "comando": "./scripts/fm-jvm.sh exemplos/validos/boas_vindas.fm exemplos/cenarios/boas_vindas.cen",
                   "arquivo": "jvm.txt"},
        "falas": [
            ("jose", "O script fm-jvm traduz, compila com javac e executa o bytecode na máquina virtual Java, "
                     "com um simulador que lê os mesmos cenários. A saída é idêntica, linha a linha, à do "
                     "interpretador em C."),
            ("jose", "O mesmo código gerado, junto com um adaptador para a API do Paper e o plugin.yml gerado, "
                     "é empacotado em um arquivo jar instalável em servidores Paper."),
        ],
    },
    {
        "id": "testes",
        "visual": {"tipo": "terminal", "titulo": "Testes automatizados",
                   "comando": "make testes", "arquivo": "testes.txt"},
        "falas": [
            ("gabriel", "Para garantir tudo isso, criamos 36 testes automatizados: programas válidos passando por "
                        "todas as fases, saídas do interpretador comparadas com um gabarito, 24 programas "
                        "inválidos que precisam falhar com o código de erro esperado, e a equivalência entre o "
                        "interpretador e a JVM. Todos passam."),
            ("gabriel", "Também executamos o compilador com os sanitizadores de memória do GCC e com entradas "
                        "aleatórias, sem falhas."),
        ],
    },
    {
        "id": "conclusao",
        "visual": {"tipo": "conclusao"},
        "falas": [
            ("gabriel", "Em resumo, a FMSL integra pré-processamento, análise léxica, sintática e semântica, com "
                        "mensagens de erro claras, e vai além da validação: ela interpreta e traduz para a JVM."),
            ("jose", "Como trabalhos futuros, pretendemos adicionar listas, recuperação de erros sintáticos e um "
                     "servidor de linguagem para editores. Obrigado pela atenção."),
        ],
    },
]
