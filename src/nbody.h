#ifndef NBODY_H
#define NBODY_H

#include <stddef.h>

#define NBODY_GRAVITATIONAL_CONSTANT 1.0
#define NBODY_CACHE_LINE_SIZE 64

typedef struct {
    double mass;
    double x;
    double y;
    double vx;
    double vy;
    double reserved[3];
} Body;

_Static_assert(sizeof(Body) == NBODY_CACHE_LINE_SIZE,
               "Corpo deve ocupar exatamente uma linha de cache");

typedef struct {
    int n;
    int n_steps;
    double dt;
    Body *bodies;
} System;

void swap_pointers(Body **a, Body **b);
int read_system(const char *path, System *system);
int write_system(const char *path, const System *system);
void print_system(const System *system);

#endif
