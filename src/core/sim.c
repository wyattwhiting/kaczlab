/* BORK, plain RK and tail-averaged RK, all driven by the problem's fixed row order.

   The history used by the plots is recorded at fixed checkpoints (every step up to 2000, then
   every 0.2%), so a drawn curve never changes. Full states are saved every 256 steps and
   thinned with age, so the run can be stepped backwards exactly at any time. */
#include "core/sim.h"

static long cp_rule(long k) { return k < 2000 ? k + 1 : (long)fmax(k + 1, floor(k * 1.002)); }

void sim_init(Sim *S, const Problem *P)
{
    memset(S, 0, sizeof *S);
    S->P = P;
    S->kinv2 = 1.0 / sq(P->kappa);
    S->hcap = 4096;
    S->hk = malloc(sizeof(long) * S->hcap);
    for (int h = 0; h < H_N; h++) S->hv[h] = malloc(sizeof(double) * S->hcap);
    S->cpcap = 256;
    S->cp = calloc(S->cpcap, sizeof(Checkpoint));
    sim_reset(S);
}

static void cp_free(Checkpoint *c) { free(c->xb); free(c->xr); free(c->acc); c->xb = c->xr = c->acc = NULL; }

void sim_free(Sim *S)
{
    free(S->hk);
    for (int h = 0; h < H_N; h++) free(S->hv[h]);
    for (int i = 0; i < S->ncp; i++) cp_free(&S->cp[i]);
    free(S->cp);
    memset(S, 0, sizeof *S);
}

static void hist_push(Sim *S, long k, const double *v)
{
    if (S->hn == S->hcap) {
        S->hcap *= 2;
        S->hk = realloc(S->hk, sizeof(long) * S->hcap);
        for (int h = 0; h < H_N; h++) S->hv[h] = realloc(S->hv[h], sizeof(double) * S->hcap);
    }
    S->hk[S->hn] = k;
    for (int h = 0; h < H_N; h++) S->hv[h][S->hn] = v[h];
    S->hn++;
}

static void record(Sim *S, double alpha)
{
    const Problem *P = S->P;
    double v[H_N], xt[MAXN];
    v[H_BORK] = problem_err2(P, S->xb);
    v[H_RK] = problem_err2(P, S->xr);
    v[H_BOUND] = S->g * P->lam2;
    v[H_ALPHA] = alpha;
    v[H_RES] = problem_res2(P, S->xb);
    v[H_RES_RK] = problem_res2(P, S->xr);
    if (S->nacc) {
        for (int j = 0; j < P->n; j++) xt[j] = S->acc[j] / S->nacc;
        v[H_TARK] = problem_err2(P, xt);
        v[H_RES_TARK] = problem_res2(P, xt);
    } else v[H_TARK] = v[H_RES_TARK] = NAN;
    hist_push(S, S->k, v);
}

static void cp_save(Sim *S)
{
    int n = S->P->n;
    if (S->ncp && S->cp[S->ncp - 1].k >= S->k) return;
    if (S->ncp == S->cpcap) { S->cpcap *= 2; S->cp = realloc(S->cp, sizeof(Checkpoint) * S->cpcap); }
    Checkpoint *c = &S->cp[S->ncp++];
    c->k = S->k; c->g = S->g; c->nacc = S->nacc;
    c->xb = malloc(sizeof(double) * n); memcpy(c->xb, S->xb, sizeof(double) * n);
    c->xr = malloc(sizeof(double) * n); memcpy(c->xr, S->xr, sizeof(double) * n);
    c->acc = malloc(sizeof(double) * n); memcpy(c->acc, S->acc, sizeof(double) * n);
    if (S->ncp > 3000) {                       /* thin old checkpoints: replay stays short */
        int w = 0;
        for (int i = 0; i < S->ncp; i++) {
            long k = S->cp[i].k, age = S->k - k;
            bool keep = k == 0 || i == S->ncp - 1 || (k % 65536 == 0) ||
                        (age < (1L << 22) && k % 4096 == 0) || (age < (1L << 18));
            if (keep) S->cp[w++] = S->cp[i];
            else cp_free(&S->cp[i]);
        }
        S->ncp = w;
    }
}

void sim_reset(Sim *S)
{
    const Problem *P = S->P;
    int n = P->n;
    S->k = 0;
    S->g = P->gamma0;
    memcpy(S->xb, P->x0, sizeof(double) * n);
    memcpy(S->xr, P->x0, sizeof(double) * n);
    memset(S->acc, 0, sizeof(double) * n);
    S->nacc = 0;
    S->last_i = -1;
    S->last_alpha = NAN;
    S->has_prev = false;
    S->hn = 0;
    for (int i = 0; i < S->ncp; i++) cp_free(&S->cp[i]);
    S->ncp = 0;
    record(S, NAN);
    S->next_cp = 1;
    cp_save(S);
}

double sim_alpha_next(const Sim *S)
{
    double t = S->kinv2 * S->g;
    return t / (t + 1.0);
}

void sim_step(Sim *S)
{
    const Problem *P = S->P;
    int n = P->n;
    double alpha = sim_alpha_next(S);
    int i = problem_row(P, S->k);
    const double *a = P->A + (size_t)i * n;
    double nn = P->n2[i], bi = P->b[i], d = bi, dr = bi;
    for (int j = 0; j < n; j++) { d -= a[j] * S->xb[j]; dr -= a[j] * S->xr[j]; }
    double c = d / nn, cr = dr / nn;
    memcpy(S->prev, S->xb, sizeof(double) * n);
    for (int j = 0; j < n; j++) {
        S->proj[j] = S->xb[j] + c * a[j];
        S->xb[j] += alpha * c * a[j];
    }
    S->has_prev = true;
    if (S->k >= P->t_burn) {
        for (int j = 0; j < n; j++) S->acc[j] += S->xr[j];
        S->nacc++;
    }
    for (int j = 0; j < n; j++) S->xr[j] += cr * a[j];
    S->g *= 1.0 - S->kinv2 * alpha;
    S->last_i = i;
    S->last_alpha = alpha;
    S->k++;
    if (S->k == S->next_cp) {
        record(S, alpha);
        S->next_cp = cp_rule(S->k);
    }
    if (S->k % 256 == 0) cp_save(S);
}

void sim_goto(Sim *S, long target)
{
    if (target < 0) target = 0;
    if (target < S->k) {
        int lo = 0, hi = S->ncp - 1;
        while (lo < hi) {                         /* last checkpoint with k <= target */
            int mid = (lo + hi + 1) / 2;
            if (S->cp[mid].k <= target) lo = mid; else hi = mid - 1;
        }
        Checkpoint *c = &S->cp[lo];
        int n = S->P->n;
        memcpy(S->xb, c->xb, sizeof(double) * n);
        memcpy(S->xr, c->xr, sizeof(double) * n);
        memcpy(S->acc, c->acc, sizeof(double) * n);
        S->nacc = c->nacc; S->g = c->g; S->k = c->k;
        for (int i = lo + 1; i < S->ncp; i++) cp_free(&S->cp[i]);
        S->ncp = lo + 1;
        while (S->hn > 1 && S->hk[S->hn - 1] > S->k) S->hn--;
        S->next_cp = cp_rule(S->hk[S->hn - 1]);
        S->last_i = S->k > 0 ? problem_row(S->P, S->k - 1) : -1;
        S->has_prev = false;
        S->last_alpha = NAN;
    }
    while (S->k < target) sim_step(S);
}

void sim_snapshot(const Sim *S, Snap *o)
{
    int n = S->P->n;
    memcpy(o->xb, S->xb, sizeof(double) * n);
    memcpy(o->xr, S->xr, sizeof(double) * n);
    o->has_xt = S->nacc > 0;
    if (o->has_xt) for (int j = 0; j < n; j++) o->xt[j] = S->acc[j] / S->nacc;
    o->k = (double)S->k;
    o->i = S->last_i;
}
