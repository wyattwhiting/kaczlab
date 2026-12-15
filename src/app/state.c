/* Application state and the animation clock: tweens, spring mode, pending jumps, the trail,
   gliding plot limits and the staged-step overlay. */
#include "app/app.h"

/* ------------------------------------------------------------------ state (shared ones declared in app.h) */
Args A;
Problem P;
Sim S;
static bool have_problem;
Panel dom[MAXPANELS], cod[MAXPANELS];
int ndom, ncod;
Show show;
static unsigned seed = 1;
int cs, start_far;
int speed_idx = SPEED_ONE;
bool playing, interactive = true, quit_req;
static double since_update, accum, rot_f = 1.0;
Tween tw;
static Overlay guide;
bool spring_on;
static bool sp_has[3];
static double sp_x[3][MAXN], sp_v[3][MAXN];
static struct { long j; bool phased; } pend[64];
static int npend;
double trail[TRAIL_N][MAXN];
int ntrail;
double glim[5];
static bool glim_set;
char cap_d[200], cap_c[200];
bool menu_open;
int menu_hover = -1;
int drag_panel = -1;
bool slider_drag;
Vector2 mouse, mouse_prev;
long ff_target = -1, ff_k0;     /* big jumps are computed over several frames */
static Snap ff_start;
int hover_row = -1;             /* row of A under the cursor */
char jbuf[24] = "1000";         /* the "jump n steps" field */
bool jfocus, jfresh;
double jerr, frame_dt;
Layout L;
Rectangle brect[NB];
Rectangle slider_r;

double mult(void) { return SPEEDS[speed_idx]; }

/* ------------------------------------------------------------------ trail */
static void trail_reset(const double *x)
{
    memcpy(trail[0], x, sizeof(double) * P.n);
    ntrail = 1;
}

static void trail_push(const double *x)
{
    if (ntrail == TRAIL_N) { memmove(trail[0], trail[1], sizeof(trail[0]) * (TRAIL_N - 1)); ntrail--; }
    memcpy(trail[ntrail++], x, sizeof(double) * P.n);
}

/* ------------------------------------------------------------------ display state */
void current(Snap *st)
{
    int n = P.n;
    if (spring_on) {
        memcpy(st->xb, sp_x[0], sizeof(double) * n);
        memcpy(st->xr, sp_x[1], sizeof(double) * n);
        st->has_xt = sp_has[2];
        if (st->has_xt) memcpy(st->xt, sp_x[2], sizeof(double) * n);
        st->k = (double)S.k;
        st->i = S.last_i;
        return;
    }
    double u = tw.t / tw.T;
    if (tw.phased) u = (u - ST_MOVE[0]) / (ST_MOVE[1] - ST_MOVE[0]);
    u = ease(u);
    const Snap *a = &tw.a, *b = &tw.b;
    for (int j = 0; j < n; j++) {
        st->xb[j] = a->xb[j] + u * (b->xb[j] - a->xb[j]);
        st->xr[j] = a->xr[j] + u * (b->xr[j] - a->xr[j]);
    }
    st->has_xt = b->has_xt;
    if (b->has_xt) {
        if (!a->has_xt) memcpy(st->xt, b->xt, sizeof(double) * n);
        else for (int j = 0; j < n; j++) st->xt[j] = a->xt[j] + u * (b->xt[j] - a->xt[j]);
    }
    st->k = a->k + u * (b->k - a->k);
    st->i = b->i;
}

static void graph_limits(double dt);

void replay(void)
{
    sim_reset(&S);
    Snap s;
    sim_snapshot(&S, &s);
    tw.a = tw.b = s;
    tw.t = tw.T = 1.0;
    tw.phased = false;
    guide.on = false;
    spring_on = false;
    rot_f = 1.0;
    trail_reset(S.xb);
    since_update = accum = 0;
    npend = 0;
    for (int i = 0; i < ndom; i++) panel_reset_view(&dom[i], &s);
    for (int i = 0; i < ncod; i++) panel_reset_view(&cod[i], &s);
    ff_target = -1;
    glim_set = false;
    graph_limits(0);
}

void new_problem(bool keep_seed)
{
    if (!keep_seed) seed++;
    if (have_problem) { sim_free(&S); problem_free(&P); }
    problem_build(&P, cs, seed, start_far, &A.po);
    have_problem = true;
    sim_init(&S, &P);
    ndom = P.ndom; ncod = P.ncod;
    for (int i = 0; i < ndom; i++) panel_init(&dom[i], &P.dom[i], &P, true);
    for (int i = 0; i < ncod; i++) panel_init(&cod[i], &P.cod[i], &P, false);
    replay();
}

void play(void) { playing = true; since_update = 1e9; }
void pause_(void) { playing = false; }

void jump(long j, bool phased)
{
    if (playing) pause_();
    if (npend < 64) { pend[npend].j = j; pend[npend].phased = phased; npend++; }
}

void toggle_start(void)
{
    start_far = !start_far;
    bool was = playing;
    new_problem(true);
    playing = was;
}

void set_case(int c)
{
    cs = c;
    seed = 1;
    bool was = playing;
    new_problem(true);
    playing = was;
}

static void move(long j, double T, bool phased)
{
    Snap start;
    current(&start);
    long target = S.k + j;
    if (target < 0) target = 0;
    if (target > A.max_steps) target = A.max_steps;
    if (target == S.k) return;
    if (target - S.k > 2000000) {             /* big jump: computed over several frames */
        ff_start = start; ff_target = target; ff_k0 = S.k;
        tw.a = tw.b = start; tw.t = tw.T = 1.0; tw.phased = false; guide.on = false;
        return;
    }
    sim_goto(&S, target);
    if (j > 0) trail_push(S.xb); else trail_reset(S.xb);
    guide.on = false;
    if (j > 0 && S.has_prev) {
        guide.on = true;
        memcpy(guide.prev, S.prev, sizeof(double) * P.n);
        memcpy(guide.proj, S.proj, sizeof(double) * P.n);
        memcpy(guide.a, P.A + (size_t)S.last_i * P.n, sizeof(double) * P.n);
        guide.nsteps = j;
    }
    tw.a = start;
    sim_snapshot(&S, &tw.b);
    tw.t = 0; tw.T = T; tw.phased = phased;
    for (int i = 0; i < ndom; i++) { dom[i].has_turn = false; dom[i].has_focus = false; }
    for (int i = 0; i < ncod; i++) { cod[i].has_turn = false; cod[i].has_focus = false; }
    if (phased && guide.on) {
        double w[3];
        if (rot_f > 0.5) {                   /* each 3-D panel turns to show the step */
            for (int i = 0; i < ndom; i++) { panel_step_dir(&dom[i], guide.a, w); panel_plan_turn(&dom[i], w); }
            for (int i = 0; i < ncod; i++) { panel_step_dir(&cod[i], guide.a, w); panel_plan_turn(&cod[i], w); }
        }
        for (int i = 0; i < ndom; i++) {     /* zoom in if the step would be too small to see */
            double p0[3], p1[3], d = 0;
            panel_coords(&dom[i], guide.prev, p0);
            panel_coords(&dom[i], guide.proj, p1);
            for (int q = 0; q < 3; q++) d += sq(p1[q] - p0[q]);
            d = sqrt(d);
            if (d > 1e-14 && d < 0.35 * dom[i].r) {
                dom[i].has_focus = true;
                for (int q = 0; q < 3; q++) dom[i].fc[q] = 0.5 * (p0[q] + p1[q]);
                dom[i].fr = fmax(0.9 * d, 1e-14);
            }
        }
    }
}

static void spring_state(Snap *s) { current(s); }

static void leave_spring(double glide)
{
    if (!spring_on) return;
    Snap s;
    spring_state(&s);
    spring_on = false;
    tw.a = s;
    sim_snapshot(&S, &tw.b);
    tw.t = 0; tw.T = glide; tw.phased = false;
    guide.on = false;
}

static void spring_step(double dt)
{
    Snap tgt;
    sim_snapshot(&S, &tgt);
    const double *tx[3] = { tgt.xb, tgt.xr, tgt.has_xt ? tgt.xt : NULL };
    int nsub = (int)fmax(1, ceil(dt / 0.02));
    double h = dt / nsub, w = SPRING_W, z = SPRING_Z;
    for (int key = 0; key < 3; key++) {
        if (!tx[key]) continue;
        if (!sp_has[key]) {
            memcpy(sp_x[key], tx[key], sizeof(double) * P.n);
            memset(sp_v[key], 0, sizeof(double) * P.n);
            sp_has[key] = true;
        }
        for (int s = 0; s < nsub; s++)
            for (int j = 0; j < P.n; j++) {
                sp_v[key][j] += h * (w * w * (tx[key][j] - sp_x[key][j]) - 2 * z * w * sp_v[key][j]);
                sp_x[key][j] += h * sp_v[key][j];
            }
    }
}

void tick(double dt)
{
    frame_dt = dt;
    tw.t = fmin(tw.t + dt, tw.T);
    bool done = tw.t >= tw.T;
    if (ff_target >= 0) {
        long step = ff_target - S.k;
        if (step > 3000000) step = 3000000;
        sim_goto(&S, S.k + step);
        if (S.k >= ff_target) {
            ff_target = -1;
            trail_reset(S.xb);
            tw.a = ff_start;
            sim_snapshot(&S, &tw.b);
            tw.t = 0; tw.T = 1.0; tw.phased = false;
            guide.on = false;
        }
    } else if (npend && (done || spring_on)) {
        leave_spring(0.01);
        long j = pend[0].j;
        bool ph = pend[0].phased;
        memmove(pend, pend + 1, sizeof(pend[0]) * (npend - 1));
        npend--;
        move(j, ph ? PHASED_T : (labs(j) == 1 ? 0.8 : 1.0), ph);
        since_update = 0;
    } else if (playing && S.k < A.max_steps) {
        double m = mult();
        since_update += dt;
        if (m >= SPRING_FROM) {
            if (!spring_on) {
                Snap s;
                current(&s);
                memcpy(sp_x[0], s.xb, sizeof(double) * P.n);
                memcpy(sp_x[1], s.xr, sizeof(double) * P.n);
                memset(sp_v, 0, sizeof sp_v);
                sp_has[0] = sp_has[1] = true;
                sp_has[2] = s.has_xt;
                if (s.has_xt) memcpy(sp_x[2], s.xt, sizeof(double) * P.n);
                spring_on = true;
            }
            if (since_update >= SPRING_PULSE) {
                accum += m / PULSE_1X * fmin(since_update, 0.5);
                long n = (long)(accum + 1e-9);
                if (n > A.max_steps - S.k) n = A.max_steps - S.k;
                accum -= floor(accum + 1e-9);
                since_update = 0;
                if (n > 0) {
                    sim_goto(&S, S.k + n);
                    trail_push(S.xb);
                    guide.on = false;
                }
            }
            spring_step(dt);
        } else {
            leave_spring(0.5);
            double pulse = fmax(PULSE_1X / m, MIN_PULSE);
            if (since_update >= pulse && (done || since_update > 5)) {
                accum += m / PULSE_1X * fmin(since_update, pulse);
                long n = (long)(accum + 1e-9);
                if (n > A.max_steps - S.k) n = A.max_steps - S.k;
                accum -= floor(accum + 1e-9);
                since_update = 0;
                if (n > 0) move(n, pulse, m <= STAGED_MAX && n == 1);
            }
        }
    } else if (spring_on) leave_spring(0.5);

    Snap st;
    current(&st);
    double u = tw.t / tw.T;
    bool turning = tw.phased && u < ST_TURN[1];
    /* cameras come to rest once the observable residual has (nearly) reached its floor */
    double s_res = sqrt(fmax(problem_res2(&P, st.xb) - P.r2, 0.0) / P.r2);
    double f_t = clampd((s_res - 0.05) / 0.25, 0.0, 1.0);
    rot_f += (1.0 - exp(-dt / 1.5)) * (f_t - rot_f);
    for (int side = 0; side < 2; side++) {
        Panel *ps = side ? cod : dom;
        int np = side ? ncod : ndom;
        for (int i = 0; i < np; i++) {
            Panel *pn = &ps[i];
            panel_follow(pn, &st, dt);
            if (pn->dim != 3 || drag_panel == side * 100 + i) continue;
            if (turning && pn->has_turn) panel_apply_turn(pn, u, ST_TURN[0], ST_TURN[1]);
            else if (show.rotate) pn->az += 9.0 * rot_f * dt;
        }
    }
    graph_limits(dt);
}

/* index of the last history entry with k <= kd */
int hist_upto(long kd)
{
    int lo = 0, hi = S.hn - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (S.hk[mid] <= kd) lo = mid; else hi = mid - 1;
    }
    return lo + 1;
}

static void graph_limits(double dt)
{
    long kd = S.k;
    int j = hist_upto(kd);
    double vmin = INFINITY, vmax = -INFINITY, rmin = P.r2, rmax = P.r2;
    int keys[4] = { H_BORK, H_BOUND, show.rk ? H_RK : -1, show.tark ? H_TARK : -1 };
    int rkeys[3] = { H_RES, show.rk ? H_RES_RK : -1, show.tark ? H_RES_TARK : -1 };
    for (int i = 0; i < j; i++) {
        for (int q = 0; q < 4; q++) {
            if (keys[q] < 0) continue;
            double v = S.hv[keys[q]][i];
            if (isfinite(v) && v > 0) { vmin = fmin(vmin, v); vmax = fmax(vmax, v); }
        }
        for (int q = 0; q < 3; q++) {
            if (rkeys[q] < 0) continue;
            double v = S.hv[rkeys[q]][i];
            if (isfinite(v) && v > 0) { rmin = fmin(rmin, v); rmax = fmax(rmax, v); }
        }
    }
    double tgt[5];
    tgt[0] = ceil(log10((double)kd * 1.15 + 9));
    tgt[1] = isfinite(vmin) ? floor(log10(vmin)) : -1;
    tgt[2] = isfinite(vmax) ? ceil(log10(vmax)) : 1;
    if (tgt[2] <= tgt[1]) tgt[2] = tgt[1] + 1;
    tgt[3] = floor(4 * log10(rmin * 0.97)) / 4;
    tgt[4] = ceil(4 * log10(rmax * 1.03)) / 4;
    if (tgt[4] <= tgt[3]) tgt[4] = tgt[3] + 0.25;
    if (!glim_set) { memcpy(glim, tgt, sizeof glim); glim_set = true; }
    else for (int i = 0; i < 5; i++) glim[i] += (1.0 - exp(-dt / 0.35)) * (tgt[i] - glim[i]);
}

/* ------------------------------------------------------------------ overlay */
void compute_overlay(Overlay *ov)
{
    cap_d[0] = cap_c[0] = 0;
    ov->on = false;
    if (!guide.on) return;
    double u = tw.t / tw.T;
#define RAMP(a, b) ((float)clampd((u - (a)) / ((b) - (a)), 0.0, 1.0))
    *ov = guide;
    ov->plane = ov->span = ov->ring = ov->halo = ov->seg = ov->mini = 0;
    if (tw.phased) {
        float out = 1.0f - RAMP(ST_OUT[0], ST_OUT[1]);
        ov->plane = RAMP(ST_PLANE[0], ST_PLANE[1]) * out;
        ov->span = RAMP(ST_SPAN[0], ST_SPAN[1]) * out;
        ov->ring = ov->span;
        ov->halo = RAMP(ST_MOVE[0], ST_MOVE[0] + 0.05) * out;
        if (tw.T >= 2.0) {                                   /* captions only when slow enough to read */
            if (u < ST_PLANE[0]) snprintf(cap_d, sizeof cap_d, "row $i_k = %d$ is chosen", S.last_i + 1);
            else if (u < ST_SPAN[0]) snprintf(cap_d, sizeof cap_d, "its hyperplane  $a_{i}^{\\top} x = b_{i}$");
            else if (u < ST_MOVE[0]) snprintf(cap_d, sizeof cap_d, "project onto it, along $a_i$");
            else if (u < ST_OUT[0]) {
                char num[64];
                tex_num(num, sizeof num, isfinite(S.last_alpha) ? S.last_alpha : sim_alpha_next(&S), 3);
                snprintf(cap_d, sizeof cap_d, "$x_k$ moves $\\alpha_k = %s$ of the way", num);
                snprintf(cap_c, sizeof cap_c, "$Ax_k$ moves too: what we observe");
            }
        }
        ov->on = true;
    } else if (guide.nsteps == 1) {
        float on = RAMP(0.0, 0.12) * (1.0f - RAMP(0.75, 1.0));
        ov->seg = ov->mini = on;
        ov->on = true;
    }
#undef RAMP
}
