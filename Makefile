CC := gcc
MPICC := mpicc
CFLAGS := -std=c11 -O2 -Wall -Wextra -Wpedantic
OPENMP_FLAGS := -fopenmp
PROFILE_FLAGS := -pg -fno-inline -fno-ipa-sra

BIN_DIR := bin
SEQUENTIAL := $(BIN_DIR)/sequencial
PARALLEL := $(BIN_DIR)/paralelo
PROFILED := $(BIN_DIR)/sequencial-gprof

N ?= 128
STEPS ?= 100
DT ?= 0.001
INPUT ?= entradas/exemplo.txt
NP ?= 2
OMP_THREADS ?= 2

.PHONY: all run-sequential run-hybrid generate-inputs validate experiments profile-sequential clean

all: $(SEQUENTIAL) $(PARALLEL)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(SEQUENTIAL): src/sequencial.c src/nbody.h src/nbody_io.c | $(BIN_DIR)
	$(CC) $(CFLAGS) src/sequencial.c src/nbody_io.c -o $@ -lm

$(PARALLEL): src/paralelo.c src/nbody.h src/nbody_io.c | $(BIN_DIR)
	$(MPICC) $(CFLAGS) $(OPENMP_FLAGS) src/paralelo.c src/nbody_io.c -o $@ -lm

$(PROFILED): src/sequencial.c src/nbody.h src/nbody_io.c | $(BIN_DIR)
	$(CC) $(CFLAGS) $(PROFILE_FLAGS) src/sequencial.c src/nbody_io.c -o $@ -lm

run-sequential: $(SEQUENTIAL)
	$(SEQUENTIAL) $(INPUT)

run-hybrid: $(PARALLEL)
	OMP_NUM_THREADS=$(OMP_THREADS) mpirun --allow-run-as-root --oversubscribe -np $(NP) $(PARALLEL) $(INPUT)

generate-inputs:
	python3 scripts/gerar_entradas.py

validate: $(SEQUENTIAL) $(PARALLEL)
	bash scripts/validar_equivalencia.sh

experiments: $(SEQUENTIAL) $(PARALLEL)
	bash scripts/executar_experimentos.sh

profile-sequential: $(PROFILED)
	mkdir -p resultados/perfil
	OMITIR_SAIDA=1 $(PROFILED) entradas/perfil-512.txt
	gprof $(PROFILED) gmon.out > resultados/perfil/gprof.txt
	rm -f gmon.out

clean:
	rm -rf $(BIN_DIR) gmon.out resultados/perfil
