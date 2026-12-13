    case ST_ATRIB: {
        Tipo destino;
        const char *nome;
        if (s->alvo->k == EX_VAR) {
            nome = s->alvo->nome;
            Simbolo *sim = buscar(nome);
            if (!sim) {
                erro(s->alvo->pos, "SEM01", dica_variavel(nome), "variável '%s' não foi declarada", nome);
                destino = T_ERRO;
            } else {
                destino = sim->tipo;
                s->alvo->tipo = destino;
                if (sim->constante)
                    erro(s->alvo->pos, "SEM12", "declare com 'var' se o valor precisa mudar",
                         "'%s' é uma constante e não pode receber novo valor", nome);
                else if (sim->contexto)
                    erro(s->alvo->pos, "SEM12", NULL,
                         "'%s' é uma variável de contexto e não pode ser reatribuída", nome);
            }
        } else if (s->alvo->k == EX_PROP) {
            nome = s->alvo->nome;
            destino = expr(s->alvo);
            if (destino != T_ERRO && !PROPRIEDADES[s->alvo->prop].gravavel) {
                erro(s->alvo->pos, "SEM11", "propriedades alteráveis: jogador.vida e jogador.nivel",
                     "a propriedade '%s' é somente leitura", nome);
            }
        } else {
            erro(s->alvo->pos, "SEM03", NULL, "o lado esquerdo de '=' deve ser uma variável");
            return false;
        }
        Tipo t = valor(s->valor);
        if (!compativel(destino, t))
            erro(s->valor->pos, "SEM03", dica_conversao(destino, t),
                 "tipo incompatível: '%s' é %s, mas o valor atribuído é %s", nome,
                 tipo_nome(destino), tipo_nome(t));
        return false;
