/*
 * codegen_java.c - Tradutor FMSL -> Java (geração de código para a JVM).
 *
 * Cada construção da AST é mapeada para Java:
 *   inteiro -> long      decimal -> double     texto -> String
 *   logico  -> boolean   Jogador -> Jogador    Bloco -> Bloco
 *   var global          -> campo da classe
 *   funcao f            -> método privado fn_f
 *   quando entrar       -> método quandoEntrar(...) registrado com aoEntrar(...)
 *   comando "x"         -> método comando_x(...) registrado com registrarComando(...)
 *   a_cada N segundos   -> método temporizador_K() registrado com aCada(N, ...)
 *   se/enquanto/para    -> if/while/for
 *   repita N vezes      -> for com contador oculto
 *   a + b (texto)       -> FM.txt(a) + FM.txt(b)  (mesma formatação do interpretador)
 *
 * A classe gerada estende br.pucgo.fm.runtime.ScriptFM e NÃO depende do
 * Paper diretamente: o mesmo código roda no simulador de console (JVM pura)
 * e no servidor Paper, por meio de um adaptador (FmPaperPlugin).
 */
#include "codegen_java.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static Buffer out;
static int recuo;
static int contador_temp;

static void linha(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void linha(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[4096];
    vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (tmp[0])                                   /* linha vazia não leva recuo */
        for (int i = 0; i < recuo; i++) buf_puts(&out, "    ");
    buf_puts(&out, tmp);
    buf_putc(&out, '\n');
}

/* ------------------------------ nomes ------------------------------ */
static const char *reservadas_java[] = {
    "abstract", "assert", "boolean", "break", "byte", "case", "catch", "char", "class",
    "continue", "default", "do", "double", "else", "enum", "extends", "final", "finally",
    "float", "for", "goto", "if", "implements", "import", "instanceof", "int", "interface",
    "long", "native", "new", "null", "package", "private", "protected", "public", "return",
    "short", "static", "strictfp", "super", "switch", "synchronized", "this", "throw",
    "throws", "transient", "true", "false", "try", "void", "volatile", "while", "yield",
    "record", "var", "FM", "Evento", "String", "Object", "Long", "Double", "Boolean",
    "TipoArgumento", "Math", "System", NULL
};

static const char *id(const char *nome) {
    for (int i = 0; reservadas_java[i]; i++)
        if (strcmp(reservadas_java[i], nome) == 0) {
            Buffer b;
            buf_init(&b);
            buf_printf(&b, "%s_", nome);
            return b.dados;
        }
    return nome;
}

/* Translitera acentos comuns (UTF-8 de 2 bytes iniciados por 0xC3). */
static char sem_acento(unsigned char c2) {
    static const char *mapa = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    if (c2 >= 0x80 && c2 <= 0xBF) return mapa[c2 - 0x80];
    return '_';
}

/* "boas vindas!" -> "BoasVindas"   |   "ProteçãoSpawn" -> "ProtecaoSpawn" */
char *java_nome_classe(const char *nome) {
    Buffer b;
    buf_init(&b);
    bool maiuscula = true;
    for (const unsigned char *p = (const unsigned char *)nome; *p; p++) {
        char c;
        if (*p == 0xC3 && p[1]) c = sem_acento(*++p);
        else if (*p >= 0x80) continue;
        else c = (char)*p;
        if (!isalnum((unsigned char)c)) { maiuscula = true; continue; }
        if (b.tam == 0 && isdigit((unsigned char)c)) buf_puts(&b, "Plugin");
        buf_putc(&b, maiuscula ? (char)toupper((unsigned char)c) : c);
        maiuscula = false;
    }
    if (b.tam == 0) buf_puts(&b, "PluginFM");
    return b.dados;
}

static char *camel(const char *prefixo, const char *nome) {   /* quebrar_bloco -> QuebrarBloco */
    Buffer b;
    buf_init(&b);
    buf_puts(&b, prefixo);
    bool maiuscula = true;
    for (const char *p = nome; *p; p++) {
        if (*p == '_' || *p == '-') { maiuscula = true; continue; }
        buf_putc(&b, maiuscula ? (char)toupper((unsigned char)*p) : *p);
        maiuscula = false;
    }
    return b.dados;
}

static char *nome_metodo_comando(const char *nome) {
    Buffer b;
    buf_init(&b);
    buf_puts(&b, "comando_");
    for (const char *p = nome; *p; p++) buf_putc(&b, isalnum((unsigned char)*p) ? *p : '_');
    return b.dados;
}

static const char *tipo_java(Tipo t) {
    switch (t) {
    case T_INTEIRO: return "long";
    case T_DECIMAL: return "double";
    case T_TEXTO: return "String";
    case T_LOGICO: return "boolean";
    case T_JOGADOR: return "Jogador";
    case T_BLOCO: return "Bloco";
    default: return "void";
    }
}

static const char *tipo_argumento(Tipo t) {
    switch (t) {
    case T_INTEIRO: return "TipoArgumento.INTEIRO";
    case T_DECIMAL: return "TipoArgumento.DECIMAL";
    case T_LOGICO: return "TipoArgumento.LOGICO";
    default: return "TipoArgumento.TEXTO";
    }
}

static const char *caixa(Tipo t) {
    switch (t) {
    case T_INTEIRO: return "Long";
    case T_DECIMAL: return "Double";
    case T_LOGICO: return "Boolean";
    default: return "String";
    }
}

/* ------------------------------ expressões ------------------------------ */
static void literal_texto(Buffer *b, const char *s) {
    buf_putc(b, '"');
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"') buf_puts(b, "\\\"");
        else if (c == '\\') buf_puts(b, "\\\\");
        else if (c == '\n') buf_puts(b, "\\n");
        else if (c == '\t') buf_puts(b, "\\t");
        else if (c < 0x20) buf_printf(b, "\\u%04x", c);
        else buf_putc(b, (char)c);
    }
    buf_putc(b, '"');
}

static void literal_decimal(Buffer *b, double d) {
    char tmp[64];
    for (int prec = 15; prec <= 17; prec++) {        /* menor forma que preserva o valor */
        snprintf(tmp, sizeof tmp, "%.*g", prec, d);
        if (strtod(tmp, NULL) == d) break;
    }
    if (!strpbrk(tmp, ".eEn")) strcat(tmp, ".0");
    buf_puts(b, tmp);
}

static void expr(Buffer *b, const Expr *e);
static char *expr_str(const Expr *e);

static void como_texto(Buffer *b, const Expr *e) {
    if (e->tipo == T_TEXTO) { expr(b, e); return; }
    buf_puts(b, "FM.txt(");
    buf_puts(b, expr_str(e));
    buf_puts(b, ")");
}

static void expr(Buffer *b, const Expr *e) {
    switch (e->k) {
    case EX_INTEIRO: buf_printf(b, "%lldL", e->vi); break;
    case EX_DECIMAL: literal_decimal(b, e->vd); break;
    case EX_TEXTO: literal_texto(b, e->vs); break;
    case EX_LOGICO: buf_puts(b, e->vb ? "true" : "false"); break;
    case EX_VAR: buf_puts(b, id(e->nome)); break;
    case EX_PROP:
        expr(b, e->a);
        buf_printf(b, ".%s()", PROPRIEDADES[e->prop].java_ler);
        break;
    case EX_CHAMADA:
        if (e->nativa == NAT_CANCELAR_EVENTO) { buf_puts(b, "evento__.cancelar()"); break; }
        if (e->fn) buf_printf(b, "fn_%s(", e->nome);
        else buf_printf(b, "%s(", e->nome);
        for (int i = 0; i < e->nargs; i++) {
            if (i) buf_puts(b, ", ");
            buf_puts(b, expr_str(e->args[i]));
        }
        buf_puts(b, ")");
        break;
    case EX_UNARIA:
        buf_puts(b, e->op == OP_NAO ? "(!" : "(-");
        expr(b, e->a);
        buf_puts(b, ")");
        break;
    case EX_BINARIA:
        if (e->op == OP_SOMA && e->tipo == T_TEXTO) {
            buf_puts(b, "(");
            como_texto(b, e->a);
            buf_puts(b, " + ");
            como_texto(b, e->b);
            buf_puts(b, ")");
        } else if (e->op == OP_DIV || e->op == OP_MOD) {
            buf_puts(b, e->op == OP_DIV ? "FM.div(" : "FM.mod(");
            expr(b, e->a);
            buf_puts(b, ", ");
            expr(b, e->b);
            buf_puts(b, ")");
        } else if ((e->op == OP_IGUAL || e->op == OP_DIF) && e->a->tipo == T_TEXTO) {
            buf_puts(b, e->op == OP_IGUAL ? "FM.igual(" : "!FM.igual(");
            expr(b, e->a);
            buf_puts(b, ", ");
            expr(b, e->b);
            buf_puts(b, ")");
        } else {
            const char *op;
            switch (e->op) {
            case OP_E: op = "&&"; break;
            case OP_OU: op = "||"; break;
            default: op = op_texto(e->op); break;
            }
            buf_puts(b, "(");
            expr(b, e->a);
            buf_printf(b, " %s ", op);
            expr(b, e->b);
            buf_puts(b, ")");
        }
        break;
    }
}

/* Expressão "de topo" (condição, valor atribuído, argumento...): os
 * parênteses externos que expr() coloca em operações são dispensáveis. */
static char *expr_str(const Expr *e) {
    Buffer b;
    buf_init(&b);
    expr(&b, e);
    if ((e->k == EX_BINARIA || e->k == EX_UNARIA) && b.dados[0] == '(') {
        b.dados[b.tam - 1] = '\0';
        return b.dados + 1;
    }
    return b.dados;
}

/* expressão sem variáveis/chamadas: 'while (true)' exigiria cuidado com
 * a regra de "código inalcançável" do Java */
static bool constante(const Expr *e) {
    if (!e) return true;
    if (e->k == EX_VAR || e->k == EX_PROP || e->k == EX_CHAMADA) return false;
    return constante(e->a) && constante(e->b);
}

/* ------------------------------ instruções ------------------------------ */
static void bloco(const Bloco *b);

static void instrucao(const Stmt *s) {
    char *v;
    switch (s->k) {
    case ST_DECL:
        v = expr_str(s->valor);
        linha("%s%s %s = %s;", s->constante ? "final " : "", tipo_java(s->tipo_decl), id(s->nome), v);
        break;
    case ST_ATRIB:
        v = expr_str(s->valor);
        if (s->alvo->k == EX_VAR) {
            linha("%s = %s;", id(s->alvo->nome), v);
        } else {
            char *obj = expr_str(s->alvo->a);
            linha("%s.%s(%s);", obj, PROPRIEDADES[s->alvo->prop].java_gravar, v);
        }
        break;
    case ST_CHAMADA:
        linha("%s;", expr_str(s->valor));
        break;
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
    }
    case ST_ENQUANTO:
        if (constante(s->cond)) {
            linha("while (true) {");
            recuo++;
            linha("if (!(%s)) break;", expr_str(s->cond));
        } else {
            linha("while (%s) {", expr_str(s->cond));
            recuo++;
        }
        bloco(&s->corpo);
        recuo--;
        linha("}");
        break;
    case ST_REPITA: {
        int k = ++contador_temp;
        linha("for (long r%d__ = 0, n%d__ = %s; r%d__ < n%d__; r%d__++) {", k, k, expr_str(s->valor),
              k, k, k);
        recuo++;
        bloco(&s->corpo);
        recuo--;
        linha("}");
        break;
    }
    case ST_PARA: {
        int k = ++contador_temp;
        const char *i = id(s->nome);
        linha("for (long %s = %s, fim%d__ = %s; %s <= fim%d__; %s++) {", i, expr_str(s->valor), k,
              expr_str(s->cond), i, k, i);
        recuo++;
        bloco(&s->corpo);
        recuo--;
        linha("}");
        break;
    }
    case ST_RETORNE:
        if (s->valor) linha("return %s;", expr_str(s->valor));
        else linha("return;");
        break;
    }
}

static void bloco(const Bloco *b) {
    for (int i = 0; i < b->n; i++) instrucao(b->itens[i]);
}

/* ------------------------------ arquivos ------------------------------ */
static bool gravar(const char *dir, const char *nome, const char *conteudo) {
    Buffer caminho;
    buf_init(&caminho);
    buf_printf(&caminho, "%s/%s", dir, nome);
    FILE *f = fopen(caminho.dados, "w");
    if (!f) {
        fprintf(stderr, "fmc: não foi possível escrever '%s'\n", caminho.dados);
        return false;
    }
    fputs(conteudo, f);
    fclose(f);
    printf("  gerado: %s\n", caminho.dados);
    return true;
}

static void yaml_texto(Buffer *b, const char *s) {
    buf_putc(b, '"');
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') buf_putc(b, '\\');
        buf_putc(b, *s);
    }
    buf_putc(b, '"');
}

static void parametros_java(Buffer *b, const Param *p, int n) {
    for (int i = 0; i < n; i++)
        buf_printf(b, "%s%s %s", i ? ", " : "", tipo_java(p[i].tipo), id(p[i].nome));
}

bool gerar_java(const Programa *p, const char *origem, const char *dir) {
    char *classe = java_nome_classe(p->nome);
    buf_init(&out);
    recuo = 0;
    contador_temp = 0;
    mkdir(dir, 0755);

    const char *nome_origem = strrchr(origem, '/');
    nome_origem = nome_origem ? nome_origem + 1 : origem;
    linha("// Gerado automaticamente pelo compilador FMSL (fmc) a partir de '%s'.", nome_origem);
    linha("// Não edite este arquivo: altere o código .fm e traduza novamente.");
    linha("package fm.gerado;");
    linha("%s", "");
    linha("import br.pucgo.fm.runtime.*;");
    linha("%s", "");
    linha("public final class %s extends ScriptFM {", classe);
    recuo++;

    if (p->nglobais) {
        linha("%s", "");
        linha("// ----- variáveis globais -----");
        for (int i = 0; i < p->nglobais; i++) {
            const Stmt *g = p->globais[i];
            linha("private %s %s;%s", tipo_java(g->tipo_decl), id(g->nome), g->constante ? " // const" : "");
        }
    }

    linha("%s", "");
    Buffer cab;
    buf_init(&cab);
    buf_printf(&cab, "super(");
    literal_texto(&cab, p->nome);
    buf_puts(&cab, ", ");
    if (p->versao) literal_texto(&cab, p->versao); else buf_puts(&cab, "null");
    buf_puts(&cab, ", ");
    if (p->autor) literal_texto(&cab, p->autor); else buf_puts(&cab, "null");
    buf_puts(&cab, ");");
    linha("public %s() {", classe);
    recuo++;
    linha("%s", cab.dados);
    recuo--;
    linha("}");

    /* iniciar(): globais na ordem do código, depois registros */
    linha("%s", "");
    linha("@Override");
    linha("protected void iniciar() {");
    recuo++;
    for (int i = 0; i < p->nglobais; i++)
        linha("%s = %s;", id(p->globais[i]->nome), expr_str(p->globais[i]->valor));
    for (int i = 0; i < p->neventos; i++) {
        const Evento *e = p->eventos[i];
        linha("%s(this::%s);", camel("ao", e->nome), camel("quando", e->nome));
    }
    for (int i = 0; i < p->ncomandos; i++) {
        const Comando *c = p->comandos[i];
        Buffer b;
        buf_init(&b);
        buf_puts(&b, "registrarComando(");
        literal_texto(&b, c->nome);
        buf_puts(&b, ", ");
        if (c->descricao) literal_texto(&b, c->descricao); else buf_puts(&b, "null");
        buf_puts(&b, ", ");
        if (c->permissao) literal_texto(&b, c->permissao); else buf_puts(&b, "null");
        buf_puts(&b, ",\n");
        for (int k = 0; k < recuo + 2; k++) buf_puts(&b, "    ");
        buf_puts(&b, "new String[] {");
        for (int k = 0; k < c->nparams; k++) {
            if (k) buf_puts(&b, ", ");
            literal_texto(&b, c->params[k].nome);
        }
        buf_puts(&b, "}, new TipoArgumento[] {");
        for (int k = 0; k < c->nparams; k++) buf_printf(&b, "%s%s", k ? ", " : "", tipo_argumento(c->params[k].tipo));
        buf_printf(&b, "}, this::%s);", nome_metodo_comando(c->nome));
        linha("%s", b.dados);
    }
    for (int i = 0; i < p->ntimers; i++)
        linha("aCada(%s, this::temporizador_%d);", expr_str(p->timers[i]->intervalo), i + 1);
    recuo--;
    linha("}");

    for (int i = 0; i < p->nfuncoes; i++) {
        const Funcao *f = p->funcoes[i];
        Buffer ps;
        buf_init(&ps);
        parametros_java(&ps, f->params, f->nparams);
        linha("%s", "");
        linha("// funcao %s  (linha %d)", f->nome, f->pos.linha);
        linha("private %s fn_%s(%s) {", tipo_java(f->retorno), f->nome, ps.dados);
        recuo++;
        bloco(&f->corpo);
        recuo--;
        linha("}");
    }

    for (int i = 0; i < p->neventos; i++) {
        const Evento *e = p->eventos[i];
        const InfoEvento *info = &EVENTOS[e->tipo];
        linha("%s", "");
        linha("// quando %s  (linha %d): %s", e->nome, e->pos.linha, info->descricao);
        linha("private void %s(Jogador jogador%s, Evento evento__) {", camel("quando", e->nome),
              info->tem_bloco ? ", Bloco bloco" : info->tem_mensagem ? ", String mensagem" : "");
        recuo++;
        bloco(&e->corpo);
        recuo--;
        linha("}");
    }

    for (int i = 0; i < p->ncomandos; i++) {
        const Comando *c = p->comandos[i];
        linha("%s", "");
        linha("// comando \"/%s\"  (linha %d)", c->nome, c->pos.linha);
        linha("private void %s(Jogador jogador, Object[] args__) {", nome_metodo_comando(c->nome));
        recuo++;
        for (int k = 0; k < c->nparams; k++)
            linha("%s %s = (%s) args__[%d];", tipo_java(c->params[k].tipo), id(c->params[k].nome),
                  caixa(c->params[k].tipo), k);
        bloco(&c->corpo);
        recuo--;
        linha("}");
    }

    for (int i = 0; i < p->ntimers; i++) {
        linha("%s", "");
        linha("// a_cada ... segundos  (linha %d)", p->timers[i]->pos.linha);
        linha("private void temporizador_%d() {", i + 1);
        recuo++;
        bloco(&p->timers[i]->corpo);
        recuo--;
        linha("}");
    }
    recuo--;
    linha("}");

    Buffer nome_arq;
    buf_init(&nome_arq);
    buf_printf(&nome_arq, "%s.java", classe);
    bool ok = gravar(dir, nome_arq.dados, out.dados);

    /* classe principal do plugin Paper */
    Buffer plugin;
    buf_init(&plugin);
    buf_printf(&plugin,
               "// Gerado pelo fmc: ponto de entrada do plugin no servidor Paper.\n"
               "package fm.gerado;\n\n"
               "import br.pucgo.fm.paper.FmPaperPlugin;\n"
               "import br.pucgo.fm.runtime.ScriptFM;\n\n"
               "public final class %sPlugin extends FmPaperPlugin {\n"
               "    @Override\n"
               "    protected ScriptFM criarScript() {\n"
               "        return new %s();\n"
               "    }\n"
               "}\n", classe, classe);
    buf_init(&nome_arq);
    buf_printf(&nome_arq, "%sPlugin.java", classe);
    ok = ok && gravar(dir, nome_arq.dados, plugin.dados);

    /* plugin.yml */
    Buffer yml;
    buf_init(&yml);
    buf_puts(&yml, "# Gerado pelo fmc a partir do código FMSL\nname: ");
    buf_puts(&yml, classe);
    buf_puts(&yml, "\nversion: ");
    yaml_texto(&yml, p->versao ? p->versao : "1.0");
    buf_printf(&yml, "\nmain: fm.gerado.%sPlugin\napi-version: \"1.21\"\n", classe);
    if (p->autor) { buf_puts(&yml, "author: "); yaml_texto(&yml, p->autor); buf_puts(&yml, "\n"); }
    buf_puts(&yml, "description: \"Plugin escrito em FMSL (Franco-Magela Scripting Language)\"\n");
    if (p->ncomandos) {
        buf_puts(&yml, "commands:\n");
        for (int i = 0; i < p->ncomandos; i++) {
            const Comando *c = p->comandos[i];
            buf_printf(&yml, "  %s:\n    description: ", c->nome);
            yaml_texto(&yml, c->descricao ? c->descricao : c->nome);
            buf_printf(&yml, "\n    usage: \"/%s", c->nome);
            for (int k = 0; k < c->nparams; k++) buf_printf(&yml, " <%s>", c->params[k].nome);
            buf_puts(&yml, "\"\n");
            if (c->permissao) { buf_puts(&yml, "    permission: "); yaml_texto(&yml, c->permissao); buf_puts(&yml, "\n"); }
        }
    }
    ok = ok && gravar(dir, "plugin.yml", yml.dados);
    return ok;
}
