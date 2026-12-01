#include "nbody.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void swap_pointers(Body **a, Body **b)
{
    Body *tmp = *a;
    *a = *b;
    *b = tmp;
}

int read_system(const char *path, System *system)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        fprintf(stderr, "Nao foi possivel abrir a entrada %s.\n", path);
        return -1;
    }

    char line[512];
    if (fgets(line, sizeof(line), file) == NULL
        || sscanf(line, "%d", &system->n) != 1
        || system->n < 1) {
        fprintf(stderr, "N invalido.\n");
        fclose(file);
        return -1;
    }

    if (fgets(line, sizeof(line), file) == NULL
        || sscanf(line, "%d", &system->n_steps) != 1
        || system->n_steps < 0) {
        fprintf(stderr, "N_STEPS invalido.\n");
        fclose(file);
        return -1;
    }

    if (fgets(line, sizeof(line), file) == NULL
        || sscanf(line, "%lf", &system->dt) != 1
        || system->dt < 0.0) {
        fprintf(stderr, "dt invalido.\n");
        fclose(file);
        return -1;
    }

    system->bodies = aligned_alloc(NBODY_CACHE_LINE_SIZE,
                                   (size_t)system->n * sizeof(Body));
    if (system->bodies == NULL) {
        fprintf(stderr, "Nao foi possivel alocar os corpos.\n");
        fclose(file);
        return -1;
    }

    for (int i = 0; i < system->n; ++i) {
        if (fgets(line, sizeof(line), file) == NULL) {
            fprintf(stderr, "Entrada incompleta: faltou o corpo %d.\n", i);
            free(system->bodies);
            system->bodies = NULL;
            fclose(file);
            return -1;
        }

        double mass, x, y, vx, vy;
        char extra;
        if (sscanf(line, "%lf %lf %lf %lf %lf %c",
                   &mass, &x, &y, &vx, &vy, &extra) != 5
            || mass <= 0.0
            || !isfinite(mass) || !isfinite(x) || !isfinite(y)
            || !isfinite(vx) || !isfinite(vy)) {
            fprintf(stderr, "Linha invalida para o corpo %d.\n", i);
            free(system->bodies);
            system->bodies = NULL;
            fclose(file);
            return -1;
        }

        system->bodies[i] = (Body){mass, x, y, vx, vy, {0.0, 0.0, 0.0}};
    }

    fclose(file);
    return 0;
}

int write_system(const char *path, const System *system)
{
    FILE *file = path == NULL ? stdout : fopen(path, "w");
    if (file == NULL) {
        fprintf(stderr, "Nao foi possivel abrir a saida %s.\n", path);
        return -1;
    }

    fprintf(file, "%d\n%d\n%.17g\n", system->n, system->n_steps, system->dt);
    for (int i = 0; i < system->n; ++i) {
        fprintf(file, "%.17g %.17g %.17g %.17g %.17g\n",
                system->bodies[i].mass,
                system->bodies[i].x,
                system->bodies[i].y,
                system->bodies[i].vx,
                system->bodies[i].vy);
    }

    if (path != NULL && fclose(file) != 0) {
        fprintf(stderr, "Nao foi possivel fechar a saida %s.\n", path);
        return -1;
    }
    return 0;
}

void print_system(const System *system)
{
    (void)write_system(NULL, system);
}
