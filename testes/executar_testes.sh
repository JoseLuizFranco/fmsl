#!/usr/bin/env bash
# Testes automatizados do compilador FMSL (fmc).
#   1. programas válidos passam por todas as análises
#   2. a execução no interpretador produz exatamente a saída esperada
#   3. programas inválidos falham com o código de erro esperado
#   4. a tradução para Java produz, na JVM, a MESMA saída do interpretador
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
cd "$RAIZ"
FMC=./build/fmc
[ -x "$FMC" ] || make -s
passou=0; falhou=0
VERDE=$'\033[32m'; VERM=$'\033[31m'; NORMAL=$'\033[0m'
[ -t 1 ] || { VERDE=""; VERM=""; NORMAL=""; }
ok()    { printf "  ${VERDE}[ok]${NORMAL}    %s\n" "$1"; passou=$((passou + 1)); }
falha() { printf "  ${VERM}[FALHA]${NORMAL} %s\n" "$1"; falhou=$((falhou + 1)); }

echo "== 1. Programas válidos: pré-processamento, léxico, sintático e semântico"
for f in exemplos/validos/*.fm; do
    if $FMC --verificar "$f" >/dev/null 2>&1; then ok "$f"; else falha "$f"; fi
done

echo "== 2. Interpretador: saída comparada com o gabarito (testes/esperado)"
for c in exemplos/cenarios/*.cen; do
    n=$(basename "$c" .cen)
    if diff <($FMC --executar "exemplos/validos/$n.fm" "$c" 2>&1) "testes/esperado/$n.saida" >/dev/null; then
        ok "$n.fm + $n.cen"
    else
        falha "$n.fm + $n.cen (saída diferente do gabarito)"
    fi
done

echo "== 3. Programas inválidos: devem ser rejeitados com o código de erro esperado"
for f in exemplos/invalidos/*.fm; do
    esperados=$(grep -m1 '^# ESPERADO:' "$f" | sed 's/^# ESPERADO://')
    saida=$($FMC --json "$f" 2>&1 >/dev/null); codigo=$?
    faltando=""
    for e in $esperados; do grep -q "\"codigo\":\"$e\"" <<<"$saida" || faltando="$faltando $e"; done
    if [ "$codigo" -eq 1 ] && [ -z "$faltando" ]; then ok "$(basename "$f") ->$esperados"
    else falha "$(basename "$f") (esperado:$esperados; saída $codigo; faltou:$faltando)"; fi
done

echo "== 4. Equivalência: interpretador C  x  código Java gerado rodando na JVM"
if command -v javac >/dev/null; then
    for c in exemplos/cenarios/*.cen; do
        n=$(basename "$c" .cen)
        if diff <($FMC --executar "exemplos/validos/$n.fm" "$c" 2>&1) \
                <(./scripts/fm-jvm.sh "exemplos/validos/$n.fm" "$c" 2>/dev/null) >/dev/null; then
            ok "$n: saídas idênticas"
        else
            falha "$n: saídas diferentes"
        fi
    done
else
    echo "  (javac não encontrado: etapa ignorada)"
fi

echo
echo "Resultado: $passou testes passaram, $falhou falharam."
[ "$falhou" -eq 0 ]
