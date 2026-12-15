/* KaczLab core: test problems (the problem menu) and their derived quantities. */
#ifndef KACZLAB_CORE_PROBLEM_H
#define KACZLAB_CORE_PROBLEM_H

#include "core/util.h"

/* ------------------------------------------------------------------ problems */
enum { GEN_GAUSS, GEN_HEAVY, GEN_COHERENT, GEN_CHEB, GEN_FOURIER };
typedef struct {
    const char *key, *name, *desc;
    int n, m, gen;
    double noise, spread, kappa_scale, gamma_log10;
    const char *shrt;                 /* short name for the button */
} Case;
extern const Case CASES[];
extern const int NCASES;

typedef struct {
    int dim;
    int idx[3];
    char names[3][32];                /* TeX, without $ */
    double B[3][MAXN];                /* domain: rows are basis vectors v_i */
    double MA[3][MAXN];               /* codomain: rows of C^T A */
    double cb[3];                     /* codomain: entries of C^T b */
    int has_rhat;
} Block;

typedef struct {
    int n, m, cs, start_far;
    unsigned seed;
    double *A, *b, *n2, *rown, *U;    /* A m x n, U m x n */
    double s[MAXN], V[MAXN * MAXN];   /* V n x n (columns = right singular vectors) */
    double SVt[MAXN * MAXN];          /* diag(s) V^T: ||A e||^2 = ||SVt e||^2 */
    double x_star[MAXN], x0[MAXN];
    double xs2, r2, fro2, kappa_A, kappa, gamma_star, gamma0, lam2, tau, K_eps, horizon;
    long t_burn;
    bool bound_valid;
    double *alias_p; int *alias_j;    /* norm-squared row sampling */
    double vA, vb, rown_max;
    Block dom[MAXPANELS], cod[MAXPANELS];
    int ndom, ncod, dom_shown, cod_shown;
} Problem;

typedef struct {
    int n, m, max_dims;
    double noise, spread, kappa_scale, gamma_log10, tol, far;
    bool n_set, m_set, noise_set, spread_set, ks_set, gl_set;
} ProblemOpts;

void problem_build(Problem *P, int cs, unsigned seed, int start_far, const ProblemOpts *o);
void problem_free(Problem *P);
int problem_row(const Problem *P, long k);
double problem_res2(const Problem *P, const double *x);     /* ||b - A x||^2 */
double problem_err2(const Problem *P, const double *x);     /* ||x - x*||^2 */

#endif
