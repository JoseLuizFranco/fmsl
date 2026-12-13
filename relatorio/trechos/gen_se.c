    case ST_SE: {
        const Stmt *atual = s;
        linha("if (%s) {", expr_str(atual->cond));
        for (;;) {
            recuo++;
            bloco(&atual->corpo);
            recuo--;
            if (atual->senao_se) {
                atual = atual->senao.itens[0];
                linha("} else if (%s) {", expr_str(atual->cond));
                continue;
            }
            if (atual->senao.n) {
                linha("} else {");
                recuo++;
                bloco(&atual->senao);
                recuo--;
            }
            break;
        }
        linha("}");
        break;
