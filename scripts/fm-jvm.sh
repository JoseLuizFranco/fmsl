#!/usr/bin/env bash
# Traduz um plugin FMSL para Java, compila com javac e executa na JVM
# usando o simulador de servidor.
#   uso: scripts/fm-jvm.sh programa.fm [cenario.cen]
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
FONTE="$(realpath --relative-to="$RAIZ" "$1")"
CENARIO="${2:+$(realpath --relative-to="$RAIZ" "$2")}"
cd "$RAIZ"                                   # caminhos relativos à raiz do projeto
FMC=./build/fmc
SAIDA="build/java/$(basename "$FONTE" .fm)"

[ -x "$FMC" ] || make -s
rm -rf "$SAIDA" && mkdir -p "$SAIDA/classes"

# 1) FMSL -> Java  (o fmc também valida léxico, sintaxe e semântica)
"$FMC" --java "$SAIDA" "$FONTE" >&2
CLASSE="$(grep -m1 '^public final class' "$SAIDA"/*.java | grep -v 'Plugin extends FmPaperPlugin' | sed -E 's/.*class ([A-Za-z0-9_]+) .*/\1/' | head -1)"

# 2) Java -> bytecode da JVM (runtime + classe gerada; sem a ponte do Paper)
javac -encoding UTF-8 -nowarn -d "$SAIDA/classes" \
    $(find runtime-java/src -name '*.java') \
    $(ls "$SAIDA"/*.java | grep -v 'Plugin\.java$') >&2
echo "  compilado para bytecode: $SAIDA/classes/fm/gerado/$CLASSE.class" >&2

# 3) execução na JVM com o simulador de servidor
exec java -cp "$SAIDA/classes" br.pucgo.fm.sim.Simulador "fm.gerado.$CLASSE" $CENARIO
