/* KaczLab core: random numbers and small dense linear algebra. */
#ifndef KACZLAB_CORE_LINALG_H
#define KACZLAB_CORE_LINALG_H

#include "core/util.h"

/* ------------------------------------------------------------------ linear algebra */
typedef struct { uint64_t s[4]; int has_spare; double spare; } Rng;
void rng_seed(Rng *r, uint64_t seed, uint64_t stream);
double rng_u01(Rng *r);
double rng_norm(Rng *r);
uint64_t mix64(uint64_t z);
void orthonormal_random(Rng *r, int n, double *Q);                 /* n x n, row-major */
int svd_jacobi(int m, int n, const double *A, double *U, double *s, double *V);  /* U m x n, V n x n */

#endif
