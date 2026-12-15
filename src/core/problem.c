/* Test problems (the "problem" menu) and everything derived from them. */
#include "core/problem.h"
#include "core/linalg.h"

const Case CASES[] = {
    { "standard", "Gaussian rows", "unequal row lengths, moderate noise",
      10, 120, GEN_GAUSS, 0.25, 3.0, 1.0, 0.0, "Gaussian rows" },
    { "well", "Well-conditioned", "singular values bunched: fast, near-exponential decay",
      10, 120, GEN_GAUSS, 0.25, 1.15, 1.0, 0.0, "Well-conditioned" },
    { "ill", "Ill-conditioned (slow)", "$\\sigma_{\\max}/\\sigma_{\\min} = 25$: large $\\kappa$, slow convergence",
      10, 120, GEN_GAUSS, 0.25, 25.0, 1.0, 0.0, "Ill-conditioned" },
    { "heavy", "A few heavy rows", "6 rows are 10x longer: they hold most of $\\|A\\|_F^2$ and are picked most",
      10, 120, GEN_HEAVY, 0.25, 3.0, 1.0, 0.0, "Heavy rows" },
    { "coherent", "Nearly parallel rows", "hyperplanes meet at shallow angles: projections zig-zag slowly",
      10, 120, GEN_COHERENT, 0.25, 1.0, 1.0, 0.0, "Parallel rows" },
    { "consistent", "Nearly consistent", "tiny noise: $\\alpha_k \\approx 1$ (BORK = RK) for long, then decays",
      10, 120, GEN_GAUSS, 2e-4, 3.0, 1.0, 0.0, "Nearly consistent" },
    { "noisy", "Very noisy", "large residual $r^*$: $\\alpha_k$ drops early, RK stalls high",
      10, 120, GEN_GAUSS, 2.0, 3.0, 1.0, 0.0, "Very noisy" },
    { "misspecified", "Misspecified parameters", "$\\kappa = 1.1\\,\\kappa(A)$, $\\gamma_0 = 10^3\\gamma^*$ (paper, Fig. 6)",
      10, 120, GEN_GAUSS, 0.25, 3.0, 1.1, 3.0, "Misspecified" },
    { "poly", "Polynomial fit", "Chebyshev basis at equispaced points (paper, Sec. 2.2)",
      8, 200, GEN_CHEB, 0.2, 1.0, 1.0, 0.0, "Polynomial fit" },
    { "fourier", "Fourier fit, irregular samples", "random sample points, equal row norms (paper, Sec. 2.4)",
      7, 200, GEN_FOURIER, 0.2, 1.0, 1.0, 0.0, "Fourier, irregular" },
    { "two", "Two unknowns", "the classic Kaczmarz picture in the plane",
      2, 30, GEN_GAUSS, 0.25, 3.0, 1.0, 0.0, "Two unknowns" },
    { "many", "Many unknowns", "40 unknowns: the 18 slowest directions are drawn per side",
      40, 300, GEN_GAUSS, 0.25, 3.0, 1.0, 0.0, "Many unknowns" },
};
const int NCASES = (int)(sizeof(CASES) / sizeof(CASES[0]));

static int partition(int d, int *sizes)
{
    if (d <= 3) { sizes[0] = d; return 1; }
    int k3 = d / 3, r = d % 3, twos = r == 0 ? 0 : (r == 1 ? 2 : 1), c = 0;
    if (r == 1) k3 -= 1;
    for (int i = 0; i < k3; i++) sizes[c++] = 3;
    for (int i = 0; i < twos; i++) sizes[c++] = 2;
    return c;
}

static void gen_gauss(Problem *P, Rng *rng, int n, int m, double spread)
{
    double d[MAXN], Q[MAXN * MAXN], g[MAXN], ms = 0;
    for (int j = 0; j < n; j++) {
        d[j] = n > 1 ? pow(1.0 / spread, (double)j / (n - 1)) : 1.0;
        ms += d[j] * d[j];
    }
    ms = sqrt(ms / n);
    for (int j = 0; j < n; j++) d[j] /= ms;
    orthonormal_random(rng, n, Q);
    for (int i = 0; i < m; i++) {
        for (int l = 0; l < n; l++) g[l] = rng_norm(rng) * d[l];
        for (int j = 0; j < n; j++) {
            double v = 0;
            for (int l = 0; l < n; l++) v += g[l] * Q[j * n + l];
            P->A[i * n + j] = v;
        }
    }
    for (int i = 0; i < m; i++) {
        double f = 0.5 + rng_u01(rng);               /* unequal row lengths */
        for (int j = 0; j < n; j++) P->A[i * n + j] *= f;
    }
}

static void gauss_rhs(Problem *P, Rng *rng, double noise)
{
    int n = P->n, m = P->m;
    double xt[MAXN];
    for (int j = 0; j < n; j++) xt[j] = rng_norm(rng);
    for (int i = 0; i < m; i++) {
        double v = 0, rn = 0;
        for (int j = 0; j < n; j++) { v += P->A[i * n + j] * xt[j]; rn += sq(P->A[i * n + j]); }
        P->b[i] = v + noise * sqrt(rn) * rng_norm(rng) / sqrt((double)n);
    }
}

void problem_build(Problem *P, int cs, unsigned seed, int start_far, const ProblemOpts *o)
{
    const Case *C = &CASES[cs];
    memset(P, 0, sizeof *P);
    int n = C->n, m = C->m;
    double noise = C->noise, spread = C->spread;
    if (o->n_set) n = o->n;
    if (o->m_set) m = o->m;
    if (o->noise_set) noise = o->noise;
    if (o->spread_set) spread = o->spread;
    if (C->gen == GEN_FOURIER) n = 2 * ((n - 1) / 2) + 1;   /* 1 + 2 * degree */
    if (n < 2) n = 2;
    if (n > MAXN) n = MAXN;
    if (m <= n) m = n + 1;
    P->n = n; P->m = m; P->cs = cs; P->seed = seed; P->start_far = start_far;
    P->A = calloc((size_t)m * n, sizeof(double));
    P->b = calloc(m, sizeof(double));
    P->n2 = calloc(m, sizeof(double));
    P->rown = calloc(m, sizeof(double));
    P->U = calloc((size_t)m * n, sizeof(double));
    P->alias_p = calloc(m, sizeof(double));
    P->alias_j = calloc(m, sizeof(int));
    Rng rng;
    rng_seed(&rng, seed, 1000 + cs);

    switch (C->gen) {
    case GEN_GAUSS:
        gen_gauss(P, &rng, n, m, spread);
        gauss_rhs(P, &rng, noise);
        break;
    case GEN_HEAVY: {
        gen_gauss(P, &rng, n, m, spread);
        int heavy = 6;
        for (int h = 0; h < heavy; h++) {
            int i = (int)(rng_u01(&rng) * m);
            for (int j = 0; j < n; j++) P->A[i * n + j] *= 10.0;
        }
        gauss_rhs(P, &rng, noise);
        break;
    }
    case GEN_COHERENT: {
        double c[MAXN], nr = 0;
        for (int j = 0; j < n; j++) { c[j] = rng_norm(&rng); nr += c[j] * c[j]; }
        nr = sqrt(nr);
        for (int i = 0; i < m; i++) {
            double f = (0.5 + rng_u01(&rng)) * (rng_u01(&rng) < 0.5 ? -1 : 1);
            for (int j = 0; j < n; j++)
                P->A[i * n + j] = f * (c[j] / nr * sqrt((double)n) + 0.25 * rng_norm(&rng));
        }
        gauss_rhs(P, &rng, noise);
        break;
    }
    case GEN_CHEB:
        for (int i = 0; i < m; i++) {
            double u = -1.0 + 2.0 * i / (m - 1), t0 = 1, t1 = u;
            for (int j = 0; j < n; j++) {
                double t = j == 0 ? t0 : (j == 1 ? t1 : 0);
                if (j >= 2) { t = 2 * u * t1 - t0; t0 = t1; t1 = t; }
                P->A[i * n + j] = t;
            }
            P->b[i] = sin(M_PI * u) * exp(-2 * u) + cos(4 * M_PI * u) + noise * rng_norm(&rng);
        }
        break;
    case GEN_FOURIER: {
        int deg = (n - 1) / 2;
        for (int i = 0; i < m; i++) {
            double u = rng_u01(&rng);
            P->A[i * n] = 1.0;
            for (int j = 1; j <= deg; j++) {
                P->A[i * n + j] = sqrt(2.0) * cos(2 * M_PI * j * u);
                P->A[i * n + deg + j] = sqrt(2.0) * sin(2 * M_PI * j * u);
            }
            double c3 = cos(6 * M_PI * u);
            P->b[i] = exp(sin(2 * M_PI * u)) + c3 * c3 * c3 / 2 + fabs(sin(M_PI * u)) + noise * rng_norm(&rng);
        }
        break;
    }
    }

    /* SVD, least-squares solution, residual */
    svd_jacobi(m, n, P->A, P->U, P->s, P->V);
    double ub[MAXN];
    for (int j = 0; j < n; j++) {
        double v = 0;
        for (int i = 0; i < m; i++) v += P->U[i * n + j] * P->b[i];
        ub[j] = v;
    }
    for (int j = 0; j < n; j++) {
        double v = 0;
        for (int l = 0; l < n; l++) v += P->V[j * n + l] * ub[l] / P->s[l];
        P->x_star[j] = v;
    }
    for (int l = 0; l < n; l++)
        for (int j = 0; j < n; j++) P->SVt[l * n + j] = P->s[l] * P->V[j * n + l];
    P->xs2 = 0;
    for (int j = 0; j < n; j++) P->xs2 += sq(P->x_star[j]);
    if (start_far) {
        Rng r2;
        rng_seed(&r2, seed, 7);
        double u[MAXN], nu = 0;
        for (int j = 0; j < n; j++) { u[j] = rng_norm(&r2); nu += u[j] * u[j]; }
        nu = sqrt(nu);
        for (int j = 0; j < n; j++) P->x0[j] = P->x_star[j] + o->far * sqrt(P->xs2) * u[j] / nu;
    }
    P->fro2 = 0; P->r2 = 0; P->vA = 0; P->vb = 0; P->rown_max = 0;
    for (int i = 0; i < m; i++) {
        double rn = 0, ax = 0;
        for (int j = 0; j < n; j++) {
            rn += sq(P->A[i * n + j]);
            ax += P->A[i * n + j] * P->x_star[j];
            P->vA = fmax(P->vA, fabs(P->A[i * n + j]));
        }
        P->n2[i] = rn; P->rown[i] = sqrt(rn); P->fro2 += rn;
        P->rown_max = fmax(P->rown_max, P->rown[i]);
        P->r2 += sq(P->b[i] - ax);
        P->vb = fmax(P->vb, fabs(P->b[i]));
    }
    P->r2 = fmax(P->r2, 1e-300);
    /* Vose alias table for P(i) = ||a_i||^2 / ||A||_F^2 */
    {
        double *pr = malloc(sizeof(double) * m);
        int *small = malloc(sizeof(int) * m), *large = malloc(sizeof(int) * m), ns = 0, nl = 0;
        for (int i = 0; i < m; i++) {
            pr[i] = P->n2[i] / P->fro2 * m;
            if (pr[i] < 1) small[ns++] = i; else large[nl++] = i;
        }
        while (ns && nl) {
            int s = small[--ns], l = large[--nl];
            P->alias_p[s] = pr[s]; P->alias_j[s] = l;
            pr[l] = pr[l] + pr[s] - 1;
            if (pr[l] < 1) small[ns++] = l; else large[nl++] = l;
        }
        while (nl) { int l = large[--nl]; P->alias_p[l] = 1; P->alias_j[l] = l; }
        while (ns) { int s = small[--ns]; P->alias_p[s] = 1; P->alias_j[s] = s; }
        free(pr); free(small); free(large);
    }
    P->kappa_A = sqrt(P->fro2) / P->s[n - 1];
    double ks = o->ks_set ? o->kappa_scale : C->kappa_scale, gl = o->gl_set ? o->gamma_log10 : C->gamma_log10;
    P->kappa = ks * P->kappa_A;
    P->gamma_star = problem_err2(P, P->x0) * P->fro2 / P->r2;
    P->gamma0 = P->gamma_star * pow(10.0, gl);
    P->lam2 = P->r2 / P->fro2;
    double k2 = P->kappa * P->kappa;
    P->t_burn = (long)fmax(1.0, ceil(k2 * log(fmax(P->gamma0 / k2, M_E))));
    P->bound_valid = ks >= 1.0 && gl >= 0.0;
    P->tau = o->tol * sqrt(P->xs2) / sqrt((double)n);
    P->K_eps = (k2 - 1) * log(0.5 * P->gamma0 / k2);          /* critical boundary, eps = 1/2 */
    P->horizon = P->r2 / sq(P->s[n - 1]);                       /* RK horizon ||A^+||^2 ||r*||^2 */

    /* domain: right singular vectors; cull to the smallest sigma (where the error lingers) */
    int md = o->max_dims < 2 ? 2 : o->max_dims;
    int dom_idx[MAXN], nd = 0;
    if (n <= md) { for (int j = 0; j < n; j++) dom_idx[nd++] = j; }
    else { for (int j = n - md; j < n; j++) dom_idx[nd++] = j; }   /* s is descending */
    P->dom_shown = nd;
    int sizes[MAXPANELS * 2], nb = partition(nd, sizes), pos = 0;
    P->ndom = 0;
    for (int bi = 0; bi < nb && P->ndom < MAXPANELS; bi++) {
        Block *B = &P->dom[P->ndom++];
        B->dim = sizes[bi];
        for (int q = 0; q < B->dim; q++) {
            int j = dom_idx[pos++];
            B->idx[q] = j;
            snprintf(B->names[q], sizeof B->names[q], "v_{%d}", j + 1);
            for (int l = 0; l < n; l++) B->B[q][l] = P->V[l * n + j];
        }
    }
    /* codomain: r-hat plus left singular vectors; cull to where b is largest */
    int cod_idx[MAXN], nc = 0;
    if (n + 1 <= md) { for (int j = 0; j < n; j++) cod_idx[nc++] = j; }
    else {
        int used[MAXN] = { 0 };
        for (int c = 0; c < md - 1; c++) {
            int best = -1;
            for (int j = 0; j < n; j++) if (!used[j] && (best < 0 || fabs(ub[j]) > fabs(ub[best]))) best = j;
            used[best] = 1;
        }
        for (int j = 0; j < n; j++) if (used[j]) cod_idx[nc++] = j;
    }
    P->cod_shown = nc + 1;
    nb = partition(nc + 1, sizes);
    pos = 0;
    P->ncod = 0;
    for (int bi = 0; bi < nb && P->ncod < MAXPANELS; bi++) {
        Block *B = &P->cod[P->ncod++];
        B->dim = sizes[bi];
        B->has_rhat = (pos == 0);
        for (int q = 0; q < B->dim; q++) {
            int e = pos + q;                           /* 0 is r-hat */
            int dst = B->has_rhat ? (q == 0 ? B->dim - 1 : q - 1) : q;   /* r-hat last: vertical */
            if (e == 0) {
                snprintf(B->names[dst], sizeof B->names[dst], "\\hat{r}");
                for (int l = 0; l < n; l++) B->MA[dst][l] = 0;
                B->cb[dst] = sqrt(P->r2);
                B->idx[dst] = -1;
            } else {
                int j = cod_idx[e - 1];
                snprintf(B->names[dst], sizeof B->names[dst], "u_{%d}", j + 1);
                for (int l = 0; l < n; l++) B->MA[dst][l] = P->s[j] * P->V[l * n + j];
                B->cb[dst] = ub[j];
                B->idx[dst] = j;
            }
        }
        pos += B->dim;
    }
}

void problem_free(Problem *P)
{
    free(P->A); free(P->b); free(P->n2); free(P->rown); free(P->U); free(P->alias_p); free(P->alias_j);
    memset(P, 0, sizeof *P);
}

int problem_row(const Problem *P, long k)
{
    uint64_t h = mix64(((uint64_t)P->seed * 0x9e3779b97f4a7c15ULL) ^ mix64((uint64_t)k + 0x51ed27ULL * (P->cs + 1)));
    double u = (double)(h >> 11) * 0x1.0p-53 * P->m;
    int j = (int)u;
    if (j >= P->m) j = P->m - 1;
    return (u - j) < P->alias_p[j] ? j : P->alias_j[j];
}

double problem_err2(const Problem *P, const double *x)
{
    double e = 0;
    for (int j = 0; j < P->n; j++) e += sq(x[j] - P->x_star[j]);
    return e;
}

double problem_res2(const Problem *P, const double *x)
{
    int n = P->n;
    double e[MAXN], r = 0;
    for (int j = 0; j < n; j++) e[j] = x[j] - P->x_star[j];
    for (int l = 0; l < n; l++) {
        double v = 0;
        for (int j = 0; j < n; j++) v += P->SVt[l * n + j] * e[j];
        r += v * v;
    }
    return P->r2 + r;
}
