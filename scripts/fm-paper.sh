#!/usr/bin/env bash
# Gera um plugin Paper (.jar instalável) a partir de um programa FMSL.
#   uso: scripts/fm-paper.sh programa.fm
# Resultado: build/paper/<Classe>.jar  -> copie para a pasta plugins/ do servidor.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
FONTE="$(realpath --relative-to="$RAIZ" "$1")"
cd "$RAIZ"                                   # caminhos relativos à raiz do projeto
FMC=./build/fmc
LIB=runtime-java/paper/lib
NOME="$(basename "$FONTE" .fm)"
TMP="build/paper/$NOME"

[ -x "$FMC" ] || make -s

# Dependências de compilação (API do Paper 1.21.11 e bibliotecas que ela expõe)
MC=https://repo1.maven.org/maven2
PM=https://repo.papermc.io/repository/maven-public
PAPER_DIR="$PM/io/papermc/paper/paper-api/1.21.11-R0.1-SNAPSHOT"
mkdir -p "$LIB"
if ! ls "$LIB"/paper-api-*.jar >/dev/null 2>&1; then   # snapshot: descobre o arquivo mais recente
  SNAP="$(curl -sfL "$PAPER_DIR/maven-metadata.xml" | grep -m1 -o '<value>[^<]*</value>' | sed 's/<[^>]*>//g')"
  echo "  baixando paper-api-$SNAP.jar" >&2
  curl -sfL -o "$LIB/paper-api-$SNAP.jar" "$PAPER_DIR/paper-api-$SNAP.jar"
fi
DEPS=(
  "$MC/net/kyori/adventure-api/4.26.1/adventure-api-4.26.1.jar"
  "$MC/net/kyori/adventure-key/4.26.1/adventure-key-4.26.1.jar"
  "$MC/net/kyori/adventure-text-serializer-plain/4.26.1/adventure-text-serializer-plain-4.26.1.jar"
  "$MC/net/kyori/adventure-text-serializer-commons/4.26.1/adventure-text-serializer-commons-4.26.1.jar"
  "$MC/net/kyori/examination-api/1.3.0/examination-api-1.3.0.jar"
  "$MC/net/kyori/option/1.1.0/option-1.1.0.jar"
  "$MC/com/google/guava/guava/33.3.1-jre/guava-33.3.1-jre.jar"
  "$MC/org/jspecify/jspecify/1.0.0/jspecify-1.0.0.jar"
  "$MC/org/jetbrains/annotations/26.0.1/annotations-26.0.1.jar"
  "$PM/net/md-5/bungeecord-chat/1.21-R0.2-deprecated+build.21/bungeecord-chat-1.21-R0.2-deprecated+build.21.jar"
)
for url in "${DEPS[@]}"; do
  arq="$LIB/$(basename "$url")"
  [ -f "$arq" ] || { echo "  baixando $(basename "$url")" >&2; curl -sfL -o "$arq" "$url"; }
done

rm -rf "$TMP" && mkdir -p "$TMP/gen" "$TMP/classes"
"$FMC" --java "$TMP/gen" "$FONTE" >&2
CLASSE="$(basename "$(ls "$TMP"/gen/*Plugin.java)" Plugin.java)"

javac -encoding UTF-8 -proc:none -nowarn --release 21 -d "$TMP/classes" \
    -cp "$(ls "$LIB"/*.jar | tr '\n' ':')" \
    $(find runtime-java/src/br/pucgo/fm/runtime runtime-java/paper/src -name '*.java') \
    "$TMP"/gen/*.java 2>&1 | grep -v '^Note:' >&2 || true
cp "$TMP/gen/plugin.yml" "$TMP/classes/"
jar --create --file "build/paper/$CLASSE.jar" -C "$TMP/classes" .
echo "plugin Paper gerado: build/paper/$CLASSE.jar" >&2
