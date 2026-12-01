# N-corpos com MPI + OpenMP

Implementação híbrida em C da simulação de N corpos. A versão
sequencial serve de referência; a versão híbrida combina decomposição por
rangos de MPI com decomposição OpenMP dentro de cada processo.

## Requisitos

- GCC
- Open MPI
- Make
- Python 3

Ubuntu/Debian:

```bash
sudo apt install build-essential libopenmpi-dev openmpi-bin gprof
```

## Entrada e saída

```text
N
N_STEPS
dt
massa pos_x pos_y vel_x vel_y
...
```

O arquivo final usa exatamente o mesmo formato. A constante gravitacional
utilizada é G = 1. Corpos com posição coincidente não produzem contribuição,
evitando uma divisão por zero.

## Compilação e execução

```bash
make
make run-sequential INPUT=entradas/exemplo.txt
make run-hybrid NP=4 OMP_THREADS=4 INPUT=entradas/exemplo.txt
```

`NP` é a quantidade de processos MPI e `OMP_THREADS` é o limite de threads
OpenMP por processo. Cada processo recebe um bloco contíguo e balanceado,
enquanto `schedule(static)` divide esse bloco entre suas threads. O processo
de rank zero também participa do cálculo.

## Estrutura

- `src/sequencial.c`: referência sequencial.
- `src/paralelo.c`: implementação MPI + OpenMP.
- `src/nbody.h` e `src/nbody_io.c`: estrutura, entrada e saída comuns.
- `scripts/gerar_entradas.py`: gera entradas reproducíveis.
- `scripts/validar_equivalencia.sh`: compara os estados finais.
- `scripts/executar_experimentos.sh`: gera CSV e resumo Markdown.

## Técnica de paralelização

A decomposição de dados é estática: os corpos são divididos em `NP`
intervalos balanceados. Antes de cada passo, `MPI_Allgatherv` entrega a todos
os processos a posição e velocidade completas do sistema. Em seguida, cada
processo calcula as forças dos seus corpos com OpenMP. O deslocamento e a
atualização da velocidade são efetuados na mesma faixa local.

Cada `Body` ocupa exatamente uma linha de cache de 64 bytes. Threads distintas
atualizam corpos distintos e não há acumuladores compartilhados, assim não
há false sharing relevante. A ordem das iterações sobre cada corpo é
preservada entre as versões. MPI usa blocos de tamanhos distintos por meio de
contagens e deslocamentos de `MPI_Allgatherv`.

## Resultados e computador usado

Os experimentos registrados foram executados localmente na máquina usada para
desenvolver o projeto, não em runner remoto. A configuração durante a coleta:

- Intel Core i5-11300H (11ª geração, 3,10 GHz), 4 núcleos físicos e 8 threads
  lógicas;
- 11,5 GiB de RAM visíveis ao sistema e 8 MiB de cache L3;
- Ubuntu 24.04.4 LTS, kernel Linux 6.17.0-35-generic, x86_64;
- GCC 13.3.0 e Open MPI 4.1.6.

Os CSVs separados estão em `resultados/sequencial/execucoes.csv` e
`resultados/hibrido/execucoes.csv`; `resultados/experimentos.csv` reúne ambos.
O resumo de médias e speedup está em `resultados/resumo.md`. Algumas execuções
curtas apresentam variação e a máquina pode estar sujeita a contenção; os
valores descrevem esta coleta local, não uma garantia de desempenho geral.

## Verificação

```bash
make validate
make experiments REPS=3
make profile-sequential
```
