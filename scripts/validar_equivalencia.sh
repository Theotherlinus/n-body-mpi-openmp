#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

python3 "$ROOT/scripts/gerar_entradas.py"

comparisons=0
for input in "$ROOT"/entradas/*.txt; do
    n=$(sed -n '1p' "$input")
    for np in 1 2 4; do
        if ((np > n)); then continue; fi
        "$ROOT/bin/sequencial" "$input" > "$TMP/seq.txt" 2>/dev/null
        OMP_NUM_THREADS=4 mpirun --allow-run-as-root --oversubscribe \
            -np "$np" "$ROOT/bin/paralelo" "$input" \
            > "$TMP/par.txt" 2>/dev/null
        if ! cmp -s "$TMP/seq.txt" "$TMP/par.txt"; then
            echo "Saida divergente: $(basename "$input"), np=$np" >&2
            diff -u "$TMP/seq.txt" "$TMP/par.txt" | sed -n '1,100p' >&2
            exit 1
        fi
        ((comparisons += 1))
    done
done

echo "Validacao funcional concluida: $comparisons comparacoes identicas."
