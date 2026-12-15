/* Random numbers and the small dense linear algebra the visualizer needs. */
#include "core/linalg.h"

/* ------------------------------------------------------------------ random numbers */
uint64_t mix64(uint64_t z)
{
    z += 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

void rng_seed(Rng *r, uint64_t seed, uint64_t stream)
{
    uint64_t z = seed * 0x2545f4914f6cdd1dULL ^ (stream + 0x632be59bd9b4e019ULL);
    for (int i = 0; i < 4; i++) { z = mix64(z); r->s[i] = z; }
    r->has_spare = 0;
}

static inline uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

static uint64_t rng_next(Rng *r)
{
    uint64_t *s = r->s;
    uint64_t res = rotl(s[1] * 5, 7) * 9, t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3]; s[2] ^= t; s[3] = rotl(s[3], 45);
    return res;
}

double rng_u01(Rng *r) { return ((rng_next(r) >> 11) + 0.5) * 0x1.0p-53; }

double rng_norm(Rng *r)
{
    if (r->has_spare) { r->has_spare = 0; return r->spare; }
    double u, v, s;
    do { u = 2 * rng_u01(r) - 1; v = 2 * rng_u01(r) - 1; s = u * u + v * v; } while (s >= 1 || s == 0);
    double f = sqrt(-2 * log(s) / s);
    r->spare = v * f; r->has_spare = 1;
    return u * f;
}

/* Random orthogonal matrix: Gram-Schmidt on a Gaussian matrix (columns). */
void orthonormal_random(Rng *r, int n, double *Q)
{
    for (int i = 0; i < n * n; i++) Q[i] = rng_norm(r);
    for (int j = 0; j < n; j++) {
        for (int pass = 0; pass < 2; pass++)
            for (int p = 0; p < j; p++) {
                double d = 0;
                for (int i = 0; i < n; i++) d += Q[i * n + p] * Q[i * n + j];
                for (int i = 0; i < n; i++) Q[i * n + j] -= d * Q[i * n + p];
            }
        double nr = 0;
        for (int i = 0; i < n; i++) nr += sq(Q[i * n + j]);
        nr = sqrt(nr);
        for (int i = 0; i < n; i++) Q[i * n + j] /= nr;
    }
}

/* One-sided Jacobi SVD of A (m x n, m >= n, row-major): A = U diag(s) V^T, s descending. */
int svd_jacobi(int m, int n, const double *A, double *U, double *s, double *V)
{
    double *W = malloc(sizeof(double) * m * n);
    memcpy(W, A, sizeof(double) * m * n);
    for (int i = 0; i < n * n; i++) V[i] = 0;
    for (int i = 0; i < n; i++) V[i * n + i] = 1;
    int sweep;
    for (sweep = 0; sweep < 60; sweep++) {
        double off = 0;
        for (int p = 0; p < n - 1; p++)
            for (int q = p + 1; q < n; q++) {
                double a = 0, b = 0, g = 0;
                for (int i = 0; i < m; i++) {
                    double wp = W[i * n + p], wq = W[i * n + q];
                    a += wp * wp; b += wq * wq; g += wp * wq;
                }
                if (fabs(g) <= 1e-15 * sqrt(a * b) || g == 0) continue;
                off = fmax(off, fabs(g) / sqrt(a * b));
                double zeta = (b - a) / (2 * g);
                double t = (zeta >= 0 ? 1.0 : -1.0) / (fabs(zeta) + sqrt(1 + zeta * zeta));
                double c = 1 / sqrt(1 + t * t), sn = c * t;
                for (int i = 0; i < m; i++) {
                    double wp = W[i * n + p], wq = W[i * n + q];
                    W[i * n + p] = c * wp - sn * wq;
                    W[i * n + q] = sn * wp + c * wq;
                }
                for (int i = 0; i < n; i++) {
                    double vp = V[i * n + p], vq = V[i * n + q];
                    V[i * n + p] = c * vp - sn * vq;
                    V[i * n + q] = sn * vp + c * vq;
                }
            }
        if (off < 1e-14) break;
    }
    for (int j = 0; j < n; j++) {
        double nr = 0;
        for (int i = 0; i < m; i++) nr += sq(W[i * n + j]);
        s[j] = sqrt(nr);
    }
    /* sort descending (selection sort; n is small) */
    for (int j = 0; j < n; j++) {
        int best = j;
        for (int q = j + 1; q < n; q++) if (s[q] > s[best]) best = q;
        if (best != j) {
            double t = s[j]; s[j] = s[best]; s[best] = t;
            for (int i = 0; i < m; i++) { t = W[i * n + j]; W[i * n + j] = W[i * n + best]; W[i * n + best] = t; }
            for (int i = 0; i < n; i++) { t = V[i * n + j]; V[i * n + j] = V[i * n + best]; V[i * n + best] = t; }
        }
    }
    for (int j = 0; j < n; j++) {
        double inv = s[j] > 0 ? 1 / s[j] : 0;
        for (int i = 0; i < m; i++) U[i * n + j] = W[i * n + j] * inv;
    }
    free(W);
    return sweep;
}
