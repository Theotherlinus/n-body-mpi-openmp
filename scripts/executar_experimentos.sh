#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RESULTS="$ROOT/resultados"
CSV="$RESULTS/experimentos.csv"
SEQUENTIAL_CSV="$RESULTS/sequencial/execucoes.csv"
HYBRID_CSV="$RESULTS/hibrido/execucoes.csv"
REPS="${REPS:-5}"

mkdir -p "$RESULTS/sequencial" "$RESULTS/hibrido"
: > "$CSV"
for results_file in "$CSV" "$SEQUENTIAL_CSV" "$HYBRID_CSV"; do
    printf 'entrada,n,n_steps,dt,modo,processos,threads_por_processo,execucao,tempo_segundos\n' \
        > "$results_file"
done

python3 "$ROOT/scripts/gerar_entradas.py"

{
    cpu_info="$(LC_ALL=C lscpu)"
    cpu_model="$(printf '%s\n' "$cpu_info" | awk -F: '$1 == "Model name" {sub(/^[[:space:]]+/, "", $2); print $2; exit}')"
    sockets="$(printf '%s\n' "$cpu_info" | awk -F: '$1 == "Socket(s)" {gsub(/[[:space:]]/, "", $2); print $2; exit}')"
    cores="$(printf '%s\n' "$cpu_info" | awk -F: '$1 == "Core(s) per socket" {gsub(/[[:space:]]/, "", $2); print $2; exit}')"
    logical_cpus="$(printf '%s\n' "$cpu_info" | awk -F: '$1 == "CPU(s)" {gsub(/[[:space:]]/, "", $2); print $2; exit}')"
    l3_cache="$(printf '%s\n' "$cpu_info" | awk -F: '$1 == "L3 cache" {sub(/^[[:space:]]+/, "", $2); sub(/[[:space:]]+\(.*/, "", $2); print $2; exit}')"
    printf 'Data da coleta: %s\n' "$(date --iso-8601=seconds)"
    printf 'Computador: %s %s\n' "$(cat /sys/class/dmi/id/sys_vendor)" \
        "$(cat /sys/class/dmi/id/product_version)"
    printf 'Identificação do produto: %s\n' "$(cat /sys/class/dmi/id/product_name)"
    printf 'Processador: %s\n' "$cpu_model"
    printf 'Soquetes: %s | núcleos físicos por soquete: %s | processadores lógicos: %s\n' \
        "$sockets" "$cores" "$logical_cpus"
    printf 'Cache L3: %s\n' "$l3_cache"
    awk '/MemTotal/ {printf "Memória total reportada: %.1f GiB\n", $2/1024/1024}' /proc/meminfo
    . /etc/os-release
    printf 'Sistema operacional: %s %s\n' "$NAME" "$VERSION"
    printf 'Núcleo do sistema: Linux %s (%s)\n' "$(uname -r)" "$(uname -m)"
    printf 'Compilador: %s\n' "$(gcc --version | head -n 1)"
    printf 'MPI: %s\n' "$(mpirun --version | head -n 1)"
} > "$RESULTS/ambiente.txt"

inputs=(
    "$ROOT/entradas/pequena-32.txt"
    "$ROOT/entradas/media-128.txt"
    "$ROOT/entradas/grande-512.txt"
)

for input in "${inputs[@]}"; do
    n=$(sed -n '1p' "$input")
    steps=$(sed -n '2p' "$input")
    dt=$(sed -n '3p' "$input")
    name="$(basename "$input")"

    for rep in $(seq 1 "$REPS"); do
        output="$("$ROOT/bin/sequencial" "$input" 2>&1 >/dev/null)" || true
        time=$(printf '%s\n' "$output" | sed -n 's/.*: \([0-9.]*\) segundos/\1/p')
        row=$(printf '%s,%s,%s,%s,sequencial,1,1,%s,%s\n' \
            "$name" "$n" "$steps" "$dt" "$rep" "$time")
        printf '%s\n' "$row" >> "$CSV"
        printf '%s\n' "$row" >> "$SEQUENTIAL_CSV"
    done

    for np in 1 2 4; do
        if ((np > n)); then continue; fi
        for threads in 1 2 4; do
            total=$((np * threads))
            for rep in $(seq 1 "$REPS"); do
                output="$(OMP_NUM_THREADS="$threads" mpirun --allow-run-as-root --oversubscribe \
                    -np "$np" "$ROOT/bin/paralelo" "$input" 2>&1 >/dev/null)" || true
                time=$(printf '%s\n' "$output" | sed -n 's/.*: \([0-9.]*\) segundos.*/\1/p')
                row=$(printf '%s,%s,%s,%s,hibrido,%s,%s,%s,%s\n' \
                    "$name" "$n" "$steps" "$dt" "$np" "$threads" "$rep" "$time")
                printf '%s\n' "$row" >> "$CSV"
                printf '%s\n' "$row" >> "$HYBRID_CSV"
            done
        done
    done
done

python3 - "$CSV" "$RESULTS/resumo.md" <<'PY'
import csv
import statistics
import sys

csv_path, md_path = sys.argv[1:]
rows = list(csv.DictReader(open(csv_path, encoding="utf-8")))
groups = {}
for r in rows:
    key = (r["entrada"], r["modo"], r["processos"], r["threads_por_processo"])
    groups.setdefault(key, []).append(float(r["tempo_segundos"]))

baseline = {}
for r in rows:
    if r["modo"] == "sequencial":
        vals = [float(x["tempo_segundos"]) for x in rows
                if x["entrada"] == r["entrada"] and x["modo"] == "sequencial"]
        baseline[r["entrada"]] = statistics.fmean(vals)

with open(md_path, "w", encoding="utf-8") as f:
    f.write("# Resumo dos experimentos\n\n")
    f.write("| Entrada | Versão | Processos | Encadeamentos/processo | Tempo médio ± desvio-padrão (s) | Aceleração |\n")
    f.write("|---|---|---:|---:|---:|---:|\n")
    for key in sorted(groups):
        entrada, modo, np, threads = key
        mean = statistics.fmean(groups[key])
        deviation = statistics.stdev(groups[key]) if len(groups[key]) > 1 else 0.0
        speedup = baseline.get(entrada, mean) / mean
        version = "Sequencial" if modo == "sequencial" else "Híbrida"
        f.write(f"| {entrada} | {version} | {np} | {threads} | {mean:.6f} ± {deviation:.6f} | {speedup:.3f} |\n")
PY

echo "Experimentos registrados em $CSV"
