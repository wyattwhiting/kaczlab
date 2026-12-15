/* KaczLab core: BORK, RK and TARK stepping, history and checkpoints. */
#ifndef KACZLAB_CORE_SIM_H
#define KACZLAB_CORE_SIM_H

#include "core/problem.h"

/* ------------------------------------------------------------------ simulation */
typedef struct {
    double xb[MAXN], xr[MAXN], xt[MAXN];
    bool has_xt;
    double k;
    int i;                            /* row of the latest step, -1 if none */
} Snap;

typedef struct {
    long k;
    double *xb, *xr, *acc, g;
    long nacc;
} Checkpoint;

enum { H_BORK, H_RK, H_TARK, H_BOUND, H_ALPHA, H_RES, H_RES_RK, H_RES_TARK, H_N };
typedef struct {
    const Problem *P;
    long k;
    double g, kinv2;
    double xb[MAXN], xr[MAXN], acc[MAXN];
    long nacc;
    int last_i;
    double last_alpha;                /* NAN if none */
    double prev[MAXN], proj[MAXN];
    bool has_prev;
    /* history at fixed checkpoints (every step to 2000, then every 0.2%) */
    long *hk; double *hv[H_N]; int hn, hcap;
    long next_cp;
    Checkpoint *cp; int ncp, cpcap;
} Sim;

void sim_init(Sim *S, const Problem *P);
void sim_free(Sim *S);
void sim_reset(Sim *S);
void sim_step(Sim *S);
void sim_goto(Sim *S, long target);
void sim_snapshot(const Sim *S, Snap *out);
double sim_alpha_next(const Sim *S);

#endif
