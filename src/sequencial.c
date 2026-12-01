#define _POSIX_C_SOURCE 200809L

#include "nbody.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double current_time(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <entrada>\n", argv[0]);
        return EXIT_FAILURE;
    }

    System system = {0};
    if (read_system(argv[1], &system) != 0) {
        return EXIT_FAILURE;
    }

    double start = current_time();
    for (int step = 0; step < system.n_steps; ++step) {
        for (int i = 0; i < system.n; ++i) {
            double fx = 0.0;
            double fy = 0.0;
            for (int j = 0; j < system.n; ++j) {
                if (i == j) continue;
                double dx = system.bodies[j].x - system.bodies[i].x;
                double dy = system.bodies[j].y - system.bodies[i].y;
                double r2 = dx * dx + dy * dy;
                if (r2 == 0.0) continue;
                double inv_r3 = 1.0 / (r2 * sqrt(r2));
                fx += NBODY_GRAVITATIONAL_CONSTANT
                    * system.bodies[j].mass * dx * inv_r3;
                fy += NBODY_GRAVITATIONAL_CONSTANT
                    * system.bodies[j].mass * dy * inv_r3;
            }
            double ax = fx;
            double ay = fy;
            system.bodies[i].vx += ax * system.dt;
            system.bodies[i].vy += ay * system.dt;
        }
        for (int i = 0; i < system.n; ++i) {
            system.bodies[i].x += system.bodies[i].vx * system.dt;
            system.bodies[i].y += system.bodies[i].vy * system.dt;
        }
    }
    double elapsed = current_time() - start;

    print_system(&system);
    fprintf(stderr, "Tempo sequencial: %.9f segundos\n", elapsed);
    free(system.bodies);
    return EXIT_SUCCESS;
}
