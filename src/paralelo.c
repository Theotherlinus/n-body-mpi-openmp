#include "nbody.h"

#include <mpi.h>
#include <omp.h>

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static MPI_Datatype create_body_type(void)
{
    MPI_Datatype base_type;
    MPI_Datatype resized_type;
    MPI_Datatype raw_fields[5];
    int block_lengths[5] = {1, 1, 1, 1, 1};
    MPI_Aint offsets[5];
    MPI_Aint lb, extent;

    offsets[0] = offsetof(Body, mass);
    offsets[1] = offsetof(Body, x);
    offsets[2] = offsetof(Body, y);
    offsets[3] = offsetof(Body, vx);
    offsets[4] = offsetof(Body, vy);
    for (int i = 0; i < 5; ++i) raw_fields[i] = MPI_DOUBLE;

    MPI_Type_create_struct(5, block_lengths, offsets, raw_fields, &base_type);
    MPI_Type_get_extent(base_type, &lb, &extent);
    MPI_Type_create_resized(base_type, 0, sizeof(Body), &resized_type);
    MPI_Type_commit(&resized_type);
    MPI_Type_free(&base_type);
    return resized_type;
}

static void abort_with_message(int rank, const char *message)
{
    fprintf(stderr, "Rank %d: %s\n", rank, message);
    MPI_Abort(MPI_COMM_WORLD, EXIT_FAILURE);
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int rank, ranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &ranks);

    if (argc != 2) {
        if (rank == 0) fprintf(stderr, "Uso: %s <entrada>\n", argv[0]);
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    System system = {0};
    if (rank == 0) {
        if (read_system(argv[1], &system) != 0) {
            int failure = 1;
            MPI_Bcast(&failure, 1, MPI_INT, 0, MPI_COMM_WORLD);
            MPI_Finalize();
            return EXIT_FAILURE;
        }
    }

    int failure = rank == 0 ? 0 : 0;
    MPI_Bcast(&failure, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (failure != 0) return EXIT_FAILURE;

    int metadata[2] = {system.n, system.n_steps};
    MPI_Bcast(metadata, 2, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&system.dt, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    system.n = metadata[0];
    system.n_steps = metadata[1];

    if (ranks > system.n) {
        abort_with_message(rank,
                           "A quantidade de processos excede o numero de corpos.");
    }

    MPI_Datatype body_type = create_body_type();

    if (rank != 0) {
        system.bodies = aligned_alloc(NBODY_CACHE_LINE_SIZE,
                                      (size_t)system.n * sizeof(Body));
        if (system.bodies == NULL) {
            abort_with_message(rank, "Nao foi possivel alocar os corpos.");
        }
    }
    MPI_Bcast(system.bodies, system.n, body_type, 0, MPI_COMM_WORLD);

    Body *gathered = aligned_alloc(NBODY_CACHE_LINE_SIZE,
                                   (size_t)system.n * sizeof(Body));
    if (gathered == NULL) {
        abort_with_message(rank, "Nao foi possivel alocar o buffer coletivo.");
    }

    int *counts = malloc((size_t)ranks * sizeof(*counts));
    int *displacements = malloc((size_t)ranks * sizeof(*displacements));
    if (counts == NULL || displacements == NULL) {
        abort_with_message(rank, "Nao foi possivel alocar a distribuicao.");
    }

    int base = system.n / ranks;
    int remainder = system.n % ranks;
    int displacement = 0;
    for (int r = 0; r < ranks; ++r) {
        counts[r] = base + (r < remainder ? 1 : 0);
        displacements[r] = displacement;
        displacement += counts[r];
    }

    int start = displacements[rank];
    int local_count = counts[rank];
    int local_threads = omp_get_max_threads();
    if (local_threads > local_count) local_threads = local_count;
    if (local_threads < 1) local_threads = 1;
    omp_set_dynamic(0);

    double start_time = MPI_Wtime();
    for (int step = 0; step < system.n_steps; ++step) {
        MPI_Allgatherv(
            system.bodies + start,
            local_count,
            body_type,
            gathered,
            counts,
            displacements,
            body_type,
            MPI_COMM_WORLD
        );

        #pragma omp parallel num_threads(local_threads)
        {
            #pragma omp for schedule(static)
            for (int i = start; i < start + local_count; ++i) {
                double fx = 0.0;
                double fy = 0.0;
                for (int j = 0; j < system.n; ++j) {
                    if (i == j) continue;
                    double dx = gathered[j].x - gathered[i].x;
                    double dy = gathered[j].y - gathered[i].y;
                    double r2 = dx * dx + dy * dy;
                    if (r2 == 0.0) continue;
                    double inv_r3 = 1.0 / (r2 * sqrt(r2));
                    fx += NBODY_GRAVITATIONAL_CONSTANT
                        * gathered[j].mass * dx * inv_r3;
                    fy += NBODY_GRAVITATIONAL_CONSTANT
                        * gathered[j].mass * dy * inv_r3;
                }
                gathered[i].vx += fx * system.dt;
                gathered[i].vy += fy * system.dt;
            }
        }

        #pragma omp parallel num_threads(local_threads)
        {
            #pragma omp for schedule(static)
            for (int i = start; i < start + local_count; ++i) {
                gathered[i].x += gathered[i].vx * system.dt;
                gathered[i].y += gathered[i].vy * system.dt;
            }
        }

        swap_pointers(&system.bodies, &gathered);
    }
    double elapsed = MPI_Wtime() - start_time;

    MPI_Allgatherv(
        system.bodies + start,
        local_count,
        body_type,
        gathered,
        counts,
        displacements,
        body_type,
        MPI_COMM_WORLD
    );
    swap_pointers(&system.bodies, &gathered);

    if (rank == 0) {
        print_system(&system);
        fprintf(stderr,
                "Tempo hibrido: %.9f segundos | processos=%d | threads-processo=%d\n",
                elapsed, ranks, omp_get_max_threads());
    }

    MPI_Type_free(&body_type);
    free(counts);
    free(displacements);
    free(gathered);
    free(system.bodies);
    MPI_Finalize();
    return EXIT_SUCCESS;
}
