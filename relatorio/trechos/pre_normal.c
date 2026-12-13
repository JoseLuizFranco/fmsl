        case NORMAL:
            if (c == '"') {
                estado = EM_TEXTO;
                linha_adicionar(&atual, c, coluna);
            } else if (c == '#') {                   /* comentário de linha */
                while (fonte[i + 1] && fonte[i + 1] != '\n') i++;
            } else if (c == '/' && prox == '*') {    /* comentário de bloco */
                estado = EM_COMENTARIO;
                inicio_comentario.linha = linha;
                inicio_comentario.coluna = coluna;
                i++;
                coluna++;
            } else if (c == ' ' || c == '\t' || c == '\f' || c == '\v') {
                if (atual.texto.tam > 0 && !ultimo_eh_espaco(&atual))
                    linha_adicionar(&atual, ' ', coluna);
            } else {
                linha_adicionar(&atual, c, coluna);
            }
            break;
