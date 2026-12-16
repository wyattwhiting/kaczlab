/* Domain and codomain sub-plots: views that follow the iterate (plus the user's own zoom and
   pan), decade gridlines through the exact solution, perspective 3-D panels with a cylinder
   camera, clipping, hyperplanes, and all the vectors, guides and labels. */
#include "view/panel.h"

#define ZOOM_TAU 3.5      /* s: how slowly the view forgets a large excursion */
#define SHRINK_Q 0.12     /* apparent error size = A0 (1/3 + 2/3 (err/err0)^Q): slow, never below A0/3 */
#define CLIP 1.45         /* 3-D geometry is clipped to a box this many view-radii around the centre */
#define TURN_TILT 25.0    /* deg: after a hyperplane appears, look at it this far off edge-on */
#define EL_MAX 68.0       /* camera height limit on the cylinder (deg) */
#define PERSP_D 4.2       /* eye distance in view radii: clearly perspective */
#define PERSP_S 0.235     /* projected size of one view radius, in panel sides */
#define GRID_LO 1.0       /* coarser lines than one per view width are gone: fade to the next decade */
#define GRID_HI 22.0      /* zoomed out past this many lines per view: step up a decade */
#define GRID_FADE 0.7     /* s */

static const double DEG = M_PI / 180.0;

double ease(double u)
{
    u = clampd(u, 0.0, 1.0);
    return u < 0.5 ? 16 * pow(u, 5) : 1 - pow(-2 * u + 2, 5) / 2;
}

double nice_val(double v, int *mnt_out, int *e_out)
{
    v = fmax(v, 1e-300);
    int e = (int)floor(log10(v));
    int mnt = (int)lround(v / pow(10.0, e));
    if (mnt >= 10) { mnt = 1; e += 1; }
    if (mnt < 1) mnt = 1;
    if (mnt_out) *mnt_out = mnt;
    if (e_out) *e_out = e;
    return mnt * pow(10.0, e);
}

static double norm3(const double *v, int d) { double s = 0; for (int i = 0; i < d; i++) s += v[i] * v[i]; return sqrt(s); }
static double dot3(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static double dist3(const double *a, const double *b)
{
    return sqrt(sq(a[0] - b[0]) + sq(a[1] - b[1]) + sq(a[2] - b[2]));
}

void panel_coords(const Panel *pn, const double *x, double *out)
{
    int n = pn->P->n;
    out[0] = out[1] = out[2] = 0;
    for (int q = 0; q < pn->dim; q++) {
        const double *row = pn->dom ? pn->blk->B[q] : pn->blk->MA[q];
        double v = 0;
        for (int l = 0; l < n; l++) v += row[l] * x[l];
        out[q] = v;
    }
}

void panel_step_dir(const Panel *pn, const double *a, double *w) { panel_coords(pn, a, w); }

static void cb_of(const Panel *pn, double *cb)
{
    const Block *b = pn->blk;
    cb[0] = b->cb[0]; cb[1] = b->dim > 1 ? b->cb[1] : 0; cb[2] = b->dim > 2 ? b->cb[2] : 0;
}

void panel_init(Panel *pn, const Block *b, const Problem *P, bool dom)
{
    memset(pn, 0, sizeof *pn);
    pn->dom = dom; pn->blk = b; pn->P = P; pn->dim = b->dim;
    double t[3], cb[3];
    panel_coords(pn, P->x_star, pn->xs);
    panel_coords(pn, P->x0, t);
    if (dom) {
        pn->full_r = 1.15 * fmax(fmax(norm3(pn->xs, 3), norm3(t, 3)), 1e-9);
        memcpy(pn->ctr, pn->xs, sizeof pn->ctr);
        pn->A0 = 1.0 / 1.6;
    } else {
        cb_of(pn, cb);
        pn->full_r = 1.15 * fmax(fmax(fmax(norm3(cb, 3), norm3(t, 3)), norm3(pn->xs, 3)), 1e-9);
        pn->A0 = 1.0 / 1.8;
    }
    pn->r = pn->r0 = 1.0;
    pn->env = pn->env0 = 1.0;
    pn->line_alpha = 1.0;
    pn->az = -60.0; pn->el = 20.0;
    pn->uz = 1.0;
}

/* The residual square of a codomain panel: corners A x_k, b, b + w, A x_k + w (w keeps its
   orientation from frame to frame). */
static void square_poly(Panel *pn, const double *p0, const double *p1, double (*out)[3])
{
    double r[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, L = norm3(r, 3), w[3] = { 0, 0, 0 };
    if (L == 0) { for (int i = 0; i < 4; i++) memcpy(out[i], p0, sizeof(double) * 3); return; }
    if (pn->dim == 2) { w[0] = -r[1]; w[1] = r[0]; }
    else {
        bool ok = false;
        if (pn->has_wprev) {
            double d = dot3(pn->w_prev, r) / (L * L);
            for (int i = 0; i < 3; i++) w[i] = pn->w_prev[i] - d * r[i];
            ok = norm3(w, 3) >= 1e-6 * L;
        }
        if (!ok) {
            int k = 0;
            for (int i = 1; i < 3; i++) if (fabs(r[i]) < fabs(r[k])) k = i;
            double e[3] = { 0, 0, 0 };
            e[k] = 1;
            w[0] = r[1] * e[2] - r[2] * e[1]; w[1] = r[2] * e[0] - r[0] * e[2]; w[2] = r[0] * e[1] - r[1] * e[0];
        }
        double nw = norm3(w, 3);
        for (int i = 0; i < 3; i++) w[i] = w[i] / nw * L;
        memcpy(pn->w_prev, w, sizeof w);
        pn->has_wprev = true;
    }
    for (int i = 0; i < 3; i++) {
        out[0][i] = p0[i]; out[1][i] = p1[i]; out[2][i] = p1[i] + w[i]; out[3][i] = p0[i] + w[i];
    }
}

/* What the view must hold: domain, x_k around x*; codomain, the whole residual square. */
static double target(Panel *pn, const Snap *st, double *centre, double *must, int *nmust)
{
    double pb[3];
    panel_coords(pn, st->xb, pb);
    if (pn->dom) {
        memcpy(centre, pn->ctr, 3 * sizeof(double));
        memcpy(must, pb, 3 * sizeof(double));
        *nmust = 1;
        return dist3(pb, pn->xs);
    }
    double cb[3], sqp[4][3];
    cb_of(pn, cb);
    square_poly(pn, pb, cb, sqp);
    for (int i = 0; i < 3; i++) centre[i] = 0.25 * (sqp[0][i] + sqp[1][i] + sqp[2][i] + sqp[3][i]);
    memcpy(must, sqp, sizeof sqp);
    *nmust = 4;
    return dist3(sqp[0], centre);
}

double panel_measure(Panel *pn, const Snap *st)
{
    double c[3], must[4][3];
    int nm;
    return target(pn, st, c, &must[0][0], &nm);
}

void panel_reset_view(Panel *pn, const Snap *st)
{
    double c[3], must[4][3];
    int nm;
    double m = target(pn, st, c, &must[0][0], &nm);
    pn->env = pn->env0 = fmax(m, 1e-12);
    pn->r0 = pn->env0 / pn->A0;
    pn->r = pn->r0;
    memcpy(pn->c, c, sizeof pn->c);
    pn->has_wprev = false;
    pn->has_turn = false;
    pn->has_focus = false;
    pn->grid_init = false;
}

/* Follow the error: the view shrinks with it, but only slowly in apparent size (never below a
   third of the start), and it always holds what it must (x_k; the whole residual square). */
void panel_follow(Panel *pn, const Snap *st, double dt)
{
    double tc[3], must[4][3];
    int nm;
    double m = target(pn, st, tc, &must[0][0], &nm);
    double gap = log10(fmax(pn->env / fmax(m, 1e-300), 1.0));
    pn->env = fmax(m, pn->env * exp(-dt * (1.0 + 2.0 * gap) / ZOOM_TAU));
    double apparent = pn->A0 * (1.0 / 3 + 2.0 / 3 * pow(pn->env / pn->env0, SHRINK_Q));
    double tr = fmax(fmax(pn->env / apparent, 1.15 * m), 1e-12);
    double tau = tr > pn->r ? 0.25 : 1.0, a = 1 - exp(-dt / tau);
    pn->r = exp(log(pn->r) + a * (log(tr) - log(pn->r)));
    double ac = 1 - exp(-dt / 0.4);
    for (int q = 0; q < 3; q++) pn->c[q] += ac * (tc[q] - pn->c[q]);
    double need = 0;
    for (int k = 0; k < nm; k++) need = fmax(need, dist3(must[k], pn->c));
    pn->r = fmax(pn->r, 1.12 * need);                      /* keep it all in view */
}

static void perp_basis(const double *w, double *u1, double *u2)
{
    double wh[3] = { w[0], w[1], w[2] }, n = norm3(wh, 3);
    for (int i = 0; i < 3; i++) wh[i] /= n;
    int order[3] = { 0, 1, 2 };
    for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++)
        if (fabs(wh[order[j]]) < fabs(wh[order[i]])) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    double *out[2] = { u1, u2 };
    for (int k = 0; k < 2; k++) {
        double v[3] = { 0, 0, 0 };
        v[order[k]] = 1;
        double d = dot3(v, wh);
        for (int i = 0; i < 3; i++) v[i] -= d * wh[i];
        if (k == 1) { d = dot3(v, u1); for (int i = 0; i < 3; i++) v[i] -= d * u1[i]; }
        double nv = norm3(v, 3);
        for (int i = 0; i < 3; i++) out[k][i] = v[i] / nv;
    }
}

void panel_plan_turn(Panel *pn, const double *w)
{
    pn->has_turn = false;
    if (pn->dim != 3 || norm3(w, 3) < 1e-12) return;
    double el0 = pn->el * DEG, az0 = pn->az * DEG;
    double v[3] = { cos(el0) * cos(az0), cos(el0) * sin(az0), sin(el0) };
    double wh[3], nw = norm3(w, 3);
    for (int i = 0; i < 3; i++) wh[i] = w[i] / nw;
    double vw = dot3(v, wh), u[3];
    for (int i = 0; i < 3; i++) u[i] = v[i] - vw * wh[i];
    if (norm3(u, 3) < 1e-6) { double u2[3]; perp_basis(wh, u, u2); }
    double nu = norm3(u, 3);
    for (int i = 0; i < 3; i++) u[i] /= nu;
    double s = vw >= 0 ? 1 : -1, th = TURN_TILT * DEG, d[3];
    for (int i = 0; i < 3; i++) d[i] = cos(th) * u[i] + sin(th) * s * wh[i];
    double el1 = clampd(asin(clampd(d[2], -1, 1)) / DEG, -EL_MAX, EL_MAX);
    double az1 = atan2(d[1], d[0]) / DEG;
    double daz = fmod(az1 - pn->az + 540.0, 360.0) - 180.0;
    pn->t_az0 = pn->az; pn->t_el0 = pn->el; pn->t_az1 = pn->az + daz; pn->t_el1 = el1;
    pn->has_turn = true;
}

void panel_apply_turn(Panel *pn, double u, double w0, double w1)
{
    double f = ease((u - w0) / (w1 - w0));
    pn->az = pn->t_az0 + f * (pn->t_az1 - pn->t_az0);
    pn->el = pn->t_el0 + f * (pn->t_el1 - pn->t_el0);
}

void panel_drag(Panel *pn, float dx, float dy)
{
    /* turntable on a cylinder: sideways turns about the vertical axis, up/down moves the eye
       along the cylinder; the horizontal plane never tilts sideways */
    pn->az -= dx * 0.35;
    double h = tan(pn->el * DEG) + dy * 0.008;
    h = clampd(h, -tan(EL_MAX * DEG), tan(EL_MAX * DEG));
    pn->el = atan(h) / DEG;
    pn->has_turn = false;
}

/* screen offset (reference px, from the panel centre) -> data offset in the view plane */
static void screen_offset(const Panel *pn, float dx, float dy, double *d)
{
    double sx = dx / pn->S * pn->vr, sy = -dy / pn->S * pn->vr;
    if (pn->dim == 2) { d[0] = sx; d[1] = sy; d[2] = 0; return; }
    for (int i = 0; i < 3; i++) d[i] = sx * pn->right[i] + sy * pn->up[i];
}

void panel_user_zoom(Panel *pn, Vector2 m, float wheel)
{
    double f = pow(0.85, wheel);
    if (pn->uz * f < 1e-4 || pn->uz * f > 50) return;
    double d[3];
    screen_offset(pn, m.x - pn->cx, m.y - pn->cy, d);        /* keep the point under the cursor */
    for (int i = 0; i < 3; i++) pn->upan[i] += (1 - f) * d[i] / pn->r;
    pn->uz *= f;
}

void panel_user_pan(Panel *pn, float dx, float dy)
{
    double d[3];
    screen_offset(pn, dx, dy, d);
    for (int i = 0; i < 3; i++) pn->upan[i] -= d[i] / pn->r;
}

void panel_user_reset(Panel *pn)
{
    pn->uz = 1.0;
    pn->upan[0] = pn->upan[1] = pn->upan[2] = 0;
}

bool panel_user_moved(const Panel *pn)
{
    return fabs(pn->uz - 1.0) > 1e-9 || pn->upan[0] != 0 || pn->upan[1] != 0 || pn->upan[2] != 0;
}

/* ------------------------------------------------------------------ projection and clipping */
static Vector2 proj(const Panel *pn, const double *p)
{
    double q[3] = { 0, 0, 0 };
    for (int i = 0; i < pn->dim; i++) q[i] = (p[i] - pn->vc[i]) / pn->vr;
    if (pn->dim == 2) return (Vector2){ pn->cx + pn->S * (float)q[0], pn->cy - pn->S * (float)q[1] };
    double xs = dot3(q, pn->right), ys = dot3(q, pn->up), zs = dot3(q, pn->eye);
    double f = pn->D / fmax(pn->D - zs, 0.2);
    return (Vector2){ pn->cx + pn->S * (float)(xs * f), pn->cy - pn->S * (float)(ys * f) };
}

static bool clip_seg(const Panel *pn, const double *p0, const double *p1, double *a, double *b)
{
    if (pn->dim == 2) {
        /* 2-D: clip to a generous box so huge coordinates never reach the rasteriser */
        double lo[2] = { pn->vc[0] - 4 * pn->vr, pn->vc[1] - 4 * pn->vr }, hi[2] = { pn->vc[0] + 4 * pn->vr, pn->vc[1] + 4 * pn->vr };
        double d[2] = { p1[0] - p0[0], p1[1] - p0[1] }, t0 = 0, t1 = 1;
        for (int j = 0; j < 2; j++) {
            if (fabs(d[j]) < 1e-300) { if (p0[j] < lo[j] || p0[j] > hi[j]) return false; continue; }
            double ta = (lo[j] - p0[j]) / d[j], tb = (hi[j] - p0[j]) / d[j];
            if (ta > tb) { double t = ta; ta = tb; tb = t; }
            t0 = fmax(t0, ta); t1 = fmin(t1, tb);
            if (t0 > t1) return false;
        }
        a[0] = p0[0] + t0 * d[0]; a[1] = p0[1] + t0 * d[1]; a[2] = 0;
        b[0] = p0[0] + t1 * d[0]; b[1] = p0[1] + t1 * d[1]; b[2] = 0;
        return true;
    }
    double d[3], t0 = 0, t1 = 1;
    for (int j = 0; j < 3; j++) {
        d[j] = p1[j] - p0[j];
        if (fabs(d[j]) < 1e-300) {
            if (p0[j] < pn->lo[j] || p0[j] > pn->hi[j]) return false;
            continue;
        }
        double ta = (pn->lo[j] - p0[j]) / d[j], tb = (pn->hi[j] - p0[j]) / d[j];
        if (ta > tb) { double t = ta; ta = tb; tb = t; }
        t0 = fmax(t0, ta); t1 = fmin(t1, tb);
        if (t0 > t1) return false;
    }
    for (int j = 0; j < 3; j++) { a[j] = p0[j] + t0 * d[j]; b[j] = p0[j] + t1 * d[j]; }
    return true;
}

static bool inside(const Panel *pn, const double *p)
{
    for (int j = 0; j < pn->dim; j++) if (!isfinite(p[j])) return false;
    if (pn->dim == 2) {
        for (int j = 0; j < 2; j++) if (fabs(p[j] - pn->vc[j]) > 4 * pn->vr) return false;
        return true;
    }
    for (int j = 0; j < 3; j++) if (p[j] < pn->lo[j] || p[j] > pn->hi[j]) return false;
    return true;
}

static bool in_view(const Panel *pn, const double *p)
{
    for (int j = 0; j < pn->dim; j++) if (fabs(p[j] - pn->vc[j]) > pn->vr || !isfinite(p[j])) return false;
    return true;
}

static void seg3(const Panel *pn, const double *p0, const double *p1, float w, Color c)
{
    double a[3], b[3];
    if (clip_seg(pn, p0, p1, a, b)) dl_line_round(proj(pn, a), proj(pn, b), w, c);
}

static void dashed3(const Panel *pn, const double *p0, const double *p1, float w, Color c)
{
    double a[3], b[3];
    if (clip_seg(pn, p0, p1, a, b)) dl_dashed(proj(pn, a), proj(pn, b), w, 4 * PT, 3 * PT, c);
}

static int clip_poly(const Panel *pn, double (*in)[3], int n, double (*out)[3])
{
    double buf[2][24][3];
    int cnt = n;
    memcpy(buf[0], in, sizeof(double) * 3 * n);
    int cur = 0;
    for (int j = 0; j < pn->dim; j++)
        for (int side = 0; side < 2; side++) {
            double lo = pn->dim == 3 ? pn->lo[j] : pn->vc[j] - 4 * pn->vr, hi = pn->dim == 3 ? pn->hi[j] : pn->vc[j] + 4 * pn->vr;
            double bound = side ? hi : lo, sgn = side ? -1 : 1;
            int nc = 0;
            for (int i = 0; i < cnt && nc < 22; i++) {
                double *P = buf[cur][i], *Q = buf[cur][(i + 1) % cnt];
                bool inP = sgn * (P[j] - bound) >= 0, inQ = sgn * (Q[j] - bound) >= 0;
                if (inP) memcpy(buf[1 - cur][nc++], P, sizeof(double) * 3);
                if (inP != inQ) {
                    double t = (bound - P[j]) / (Q[j] - P[j]);
                    for (int k = 0; k < 3; k++) buf[1 - cur][nc][k] = P[k] + t * (Q[k] - P[k]);
                    nc++;
                }
            }
            cur = 1 - cur;
            cnt = nc;
            if (cnt < 3) return 0;
        }
    memcpy(out, buf[cur], sizeof(double) * 3 * cnt);
    return cnt;
}

static void poly3(const Panel *pn, double (*pts)[3], int n, Color fill, Color edge, float ew)
{
    double out[24][3];
    int m = clip_poly(pn, pts, n, out);
    if (m < 3) return;
    Vector2 v[24];
    for (int i = 0; i < m; i++) v[i] = proj(pn, out[i]);
    dl_poly(v, m, fill);
    if (ew > 0) dl_poly_outline(v, m, ew, edge);
}

/* a hyperplane in panel coordinates: through p, normal w (3-D: a clipped square; 2-D: a line) */
static void plane3(const Panel *pn, const double *p, const double *w, double R, Color fill, Color edge,
                   float ew, float lw2d)
{
    double nw = norm3(w, 3);
    if (!(nw > 1e-12)) return;
    if (pn->dim == 3) {
        double u1[3], u2[3], quad[4][3];
        perp_basis(w, u1, u2);
        const int sg[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
        for (int k = 0; k < 4; k++)
            for (int i = 0; i < 3; i++) quad[k][i] = p[i] + R * (sg[k][0] * u1[i] + sg[k][1] * u2[i]);
        poly3(pn, quad, 4, fill, edge, ew);
    } else {
        double u[3] = { -w[1] / nw, w[0] / nw, 0 };
        double a[3] = { p[0] - R * u[0], p[1] - R * u[1], 0 }, b[3] = { p[0] + R * u[0], p[1] + R * u[1], 0 }, c0[3], c1[3];
        if (clip_seg(pn, a, b, c0, c1)) dl_line(proj(pn, c0), proj(pn, c1), lw2d, edge);
    }
}

/* ------------------------------------------------------------------ labels */
static void label(const Panel *pn, const double *p, bool show, const char *tex, Color c, float dx, float dy)
{
    if (!show || !in_view(pn, p)) return;
    Vector2 s = proj(pn, p);
    text_draw(tex, s.x + dx * PT, s.y - dy * PT, 15 * PT, c, FACE_MATH, dx >= 0 ? AL_LEFT : AL_RIGHT,
              dy >= 0 ? VA_BOTTOM : VA_TOP);
}

static void vec(const Panel *pn, const double *tip, bool from_origin, float lw, float ms, Color c, int marker)
{
    double o[3] = { 0, 0, 0 };
    if (from_origin && lw > 0) seg3(pn, o, tip, lw * PT, fade(c, (float)pn->line_alpha));
    if (!inside(pn, tip)) return;
    Vector2 s = proj(pn, tip);
    float r = ms * 0.5f * PT;
    if (marker == 0) dl_dot(s, r, c, T.panel, 1.0f * PT);
    else if (marker == 1) dl_diamond(s, r * 1.05f, c, T.panel, 1.0f * PT);
    else dl_triangle_up(s, r * 1.15f, c, T.panel, 1.0f * PT);
}

/* ------------------------------------------------------------------ view */
static void set_view(Panel *pn, double focus_w, const double *cur)
{
    double c[3], r = pn->r;
    memcpy(c, pn->c, sizeof c);
    if (pn->has_focus && focus_w > 0) {
        for (int i = 0; i < 3; i++) c[i] += focus_w * (pn->fc[i] - c[i]);
        r = exp(log(r) + focus_w * (log(pn->fr) - log(r)));
        if (cur) {
            double mx = 0;
            for (int i = 0; i < pn->dim; i++) mx = fmax(mx, fabs(cur[i] - c[i]));
            r = fmax(r, 1.3 * mx);
        }
    }
    for (int i = 0; i < 3; i++) c[i] += pn->upan[i] * pn->r;      /* the user's pan and zoom */
    r *= pn->uz;
    memcpy(pn->vc, c, sizeof c);
    pn->vr = r;
    for (int i = 0; i < 3; i++) { pn->lo[i] = c[i] - CLIP * r; pn->hi[i] = c[i] + CLIP * r; }
    pn->line_alpha = clampd(2.0 * r / pn->r0, 0.2, 1.0);
    double el = pn->el * DEG, az = pn->az * DEG;
    pn->eye[0] = cos(el) * cos(az); pn->eye[1] = cos(el) * sin(az); pn->eye[2] = sin(el);
    pn->right[0] = -sin(az); pn->right[1] = cos(az); pn->right[2] = 0;
    pn->up[0] = -sin(el) * cos(az); pn->up[1] = -sin(el) * sin(az); pn->up[2] = cos(el);
    pn->D = PERSP_D;
    pn->cx = pn->rect.x + pn->rect.width * 0.5f;
    pn->cy = pn->rect.y + pn->rect.height * 0.5f;
    pn->S = pn->dim == 2 ? pn->rect.width * 0.5f : pn->rect.width * PERSP_S;
}

/* Gridlines sit at whole multiples of a power of ten from x* (or b). A finer decade
   fades in only once the current lines are more than a view apart (no longer perceptible). */
static void grid_update(Panel *pn, double dt)
{
    double span = 2 * pn->vr;
    if (!pn->grid_init) {
        pn->grid_e = pn->grid_from = (int)ceil(log10(span / 12.0));    /* 1.2 to 12 lines per view */
        pn->grid_t = 1;
        pn->grid_init = true;
    }
    int e = pn->grid_e;
    while (span / pow(10.0, e) < GRID_LO && e > -300) e--;
    while (span / pow(10.0, e) > GRID_HI && e < 300) e++;
    if (pn->grid_t >= 1 && e != pn->grid_e) { pn->grid_from = pn->grid_e; pn->grid_e = e; pn->grid_t = 0; }
    if (pn->grid_t < 1) pn->grid_t = fmin(1.0, pn->grid_t + dt / GRID_FADE);
}

/* Gridlines run through the exact solution (x* in the domain, b in the codomain), so they stay put
   relative to it however the view pans or zooms. In 3-D the walls they are drawn on sit one view
   radius from that anchor too, not from the moving view centre. */
static void grid_anchor(const Panel *pn, double *g)
{
    if (pn->dom) memcpy(g, pn->xs, 3 * sizeof(double));
    else cb_of(pn, g);
}

static double grid_first(double lo, double g, double sp) { return g + ceil((lo - g) / sp) * sp; }

static void grid_level(const Panel *pn, int e, float alpha)
{
    if (alpha <= 0.01f) return;
    double sp = pow(10.0, e), r = pn->vr, g[3];
    const double *c = pn->vc;
    if ((2 * r) / sp > 60) return;                       /* far too dense: invisible anyway */
    grid_anchor(pn, g);
    if (pn->dim == 3) {
        Color col = fade(RGB(0x3c3c3c), alpha);
        double lo[3], hi[3], wall[3];
        for (int j = 0; j < 3; j++) { lo[j] = c[j] - r; hi[j] = c[j] + r; wall[j] = pn->eye[j] > 0 ? g[j] - r : g[j] + r; }
        for (int j = 0; j < 3; j++)
            for (int a = 0; a < 3; a++) {
                if (a == j) continue;
                int b = 3 - j - a;
                for (double t = grid_first(lo[a], g[a], sp); t <= hi[a] + 1e-9 * sp; t += sp) {
                    double p0[3], p1[3];
                    p0[j] = wall[j]; p0[a] = t; p0[b] = lo[b];
                    memcpy(p1, p0, sizeof p1);
                    p1[b] = hi[b];
                    dl_line(proj(pn, p0), proj(pn, p1), 0.9f * PT, col);
                }
            }
    } else {
        Color col = fade(RGB(0x3e3e3e), alpha);
        for (int ax = 0; ax < 2; ax++)
            for (double t = grid_first(c[ax] - r, g[ax], sp); t <= c[ax] + r + 1e-9 * sp; t += sp) {
                double p0[3] = { 0, 0, 0 }, p1[3] = { 0, 0, 0 };
                p0[ax] = p1[ax] = t;
                p0[1 - ax] = c[1 - ax] - r; p1[1 - ax] = c[1 - ax] + r;
                dl_line(proj(pn, p0), proj(pn, p1), 1.0f * PT, col);
            }
    }
}

static void draw_grid(const Panel *pn)
{
    float t = (float)ease(pn->grid_t);
    if (t < 1) grid_level(pn, pn->grid_from, 1 - t);
    grid_level(pn, pn->grid_e, t);
    double L = 4 * pn->full_r;
    for (int j = 0; j < pn->dim; j++) {
        double a[3] = { 0, 0, 0 }, b[3] = { 0, 0, 0 };
        a[j] = -L; b[j] = L;
        seg3(pn, a, b, 1.3f * PT, T.axis);
    }
}

static void draw_overlay(const Panel *pn, const double *p_from, const double *p_to, const double *w,
                         float a_plane, float a_span, float a_ring, float a_seg, float a_mini)
{
    bool ok = w && norm3(w, 3) > 1e-9 && p_from;
    float a_pl = fmaxf(a_plane, a_mini);
    if (ok && a_pl > 0) {
        double dd[3];
        for (int i = 0; i < 3; i++) dd[i] = p_to[i] - p_from[i];
        double R = a_plane >= a_mini ? 4.0 * pn->vr : fmax(0.6 * norm3(dd, 3), 0.12 * pn->vr);
        float fa = (a_plane >= a_mini ? 0.13f : 0.22f) * a_pl;
        plane3(pn, p_to, w, R, fade(T.row, fa), fade(T.row, pn->dim == 3 ? 0.6f * a_pl : (a_plane >= a_mini ? 0.55f : 0.8f) * a_pl),
               1.2f * PT, 3.0f * PT);
    }
    if (ok && a_span > 0) {
        double nw = norm3(w, 3), R = 4.0 * pn->vr, a[3], b[3];
        for (int i = 0; i < 3; i++) { a[i] = p_from[i] - R * w[i] / nw; b[i] = p_from[i] + R * w[i] / nw; }
        dashed3(pn, a, b, 1.6f * PT, fade(T.row, a_span));
    } else if (ok && a_seg > 0) {
        seg3(pn, p_from, p_to, 1.6f * PT, fade(T.row, a_seg));
    }
    if (ok && a_ring > 0 && inside(pn, p_to)) dl_ring(proj(pn, p_to), 6.5f * PT, 2.2f * PT, fade(T.row, a_ring));
}

/* hyperplane of row i, drawn through the point x_ref would be projected to (as the step guides) */
static void row_plane(const Panel *pn, int i, const double *x_ref, Color fill, Color edge, float ew, float lw2d)
{
    const Problem *P = pn->P;
    const double *a = P->A + (size_t)i * P->n;
    double ax = 0, w[3], pr[3], pt[3];
    for (int j = 0; j < P->n; j++) ax += a[j] * x_ref[j];
    double c = (P->b[i] - ax) / P->n2[i];
    panel_step_dir(pn, a, w);
    panel_coords(pn, x_ref, pr);
    for (int q = 0; q < 3; q++) pt[q] = pr[q] + c * w[q];
    plane3(pn, pt, w, 4.0 * pn->vr, fill, edge, ew, lw2d);
}

static void reset_icon(Panel *pn)
{
    Rectangle r = { pn->rect.x + pn->rect.width - 34, pn->rect.y + 7, 27, 27 };
    pn->reset_r = r;
    Color fg = pn->reset_hover ? T.bork : RGB(0xe3e3e3);
    dl_rrect(r, 5, pn->reset_hover ? RGB(0x2b3a4c) : (Color){ 58, 58, 58, 235 });
    dl_rrect_lines(r, 5, 1.0f, pn->reset_hover ? T.bork : RGB(0x5a5a5a));
    Vector2 c = { r.x + r.width / 2, r.y + r.height / 2 };
    float R = 7.2f;
    DrawRing(c, R - 1.1f, R + 1.1f, 60, 350, 24, fg);                 /* counter-clockwise arrow */
    float a = 60 * (float)DEG;
    Vector2 tip = { c.x + R * cosf(a), c.y + R * sinf(a) };
    Vector2 t[3] = { { tip.x + 4.6f, tip.y - 1.0f }, { tip.x - 2.6f, tip.y - 4.4f }, { tip.x - 1.4f, tip.y + 4.2f } };
    dl_poly(t, 3, fg);
}

void panel_draw(Panel *pn, const Snap *st, const Show *show, double (*trail)[MAXN], int ntrail,
                const Overlay *ov, double focus_w, const PanelExtra *ex)
{
    double pb[3], pr[3], pt[3] = { 0, 0, 0 };
    panel_coords(pn, st->xb, pb);
    panel_coords(pn, st->xr, pr);
    if (st->has_xt) panel_coords(pn, st->xt, pt);
    set_view(pn, pn->dom ? focus_w : 0.0, pn->dom ? pb : NULL);
    grid_update(pn, ex ? ex->dt : 0.0);

    Rectangle R = pn->rect;
    dl_rect(R, T.panel);
    scissor_begin(R);
    draw_grid(pn);

    if (pn->dom) {
        const Problem *P = pn->P;
        if (ex && ex->all_planes) {                      /* every hyperplane, around x* */
            float k = ex->hover >= 0 ? 0.45f : 1.0f;
            for (int i = 0; i < P->m; i++) {
                if (i == ex->hover) continue;
                Color c = row_color(i);
                row_plane(pn, i, P->x_star, fade(c, 0.03f * k), fade(c, (pn->dim == 3 ? 0.14f : 0.42f) * k), 0.9f, 1.3f);
            }
        }
        if (ex && ex->hover >= 0) {                      /* ghost of the hovered row's hyperplane */
            Color c = row_color(ex->hover);
            row_plane(pn, ex->hover, ex->all_planes ? P->x_star : st->xb, fade(c, 0.16f), fade(c, 0.85f),
                      1.4f * PT, 2.6f * PT);
        }
        if (ov && ov->on) {
            double f[3], t[3], w[3];
            panel_coords(pn, ov->prev, f); panel_coords(pn, ov->proj, t); panel_step_dir(pn, ov->a, w);
            draw_overlay(pn, f, t, w, ov->plane, 0, 0, 0, ov->mini);
        }
        /* path of x_k: transparent at the oldest point of the stretch that stays in view,
           opaque at the newest */
        if (ntrail >= 2) {
            static double tp[1024][3];
            int N = ntrail > 1024 ? 1024 : ntrail, off = ntrail - N;
            for (int i = 0; i < N; i++) panel_coords(pn, trail[off + i], tp[i]);
            int j = N - 1;
            while (j > 0 && in_view(pn, tp[j - 1])) j--;
            int span = N - 1 - j;
            for (int i = j; i < N - 1; i++) {
                double a[3], b[3];
                if (!clip_seg(pn, tp[i], tp[i + 1], a, b)) continue;
                float al = 0.85f * (float)((i + 1 - j) / (double)span);
                if (al > 0.01f) dl_line_round(proj(pn, a), proj(pn, b), 1.6f * PT, fade(T.bork, al));
            }
        }
        if (ov && ov->on) {
            double f[3], t[3], w[3];
            panel_coords(pn, ov->prev, f); panel_coords(pn, ov->proj, t); panel_step_dir(pn, ov->a, w);
            draw_overlay(pn, f, t, w, 0, ov->span, 0, ov->seg, 0);
        }
        vec(pn, pn->xs, true, 2.8f, 10, T.opt, 0);
        if (show->rk) vec(pn, pr, false, 0, 9, T.rk, 1);
        if (show->tark && st->has_xt) vec(pn, pt, false, 0, 11, T.tark, 2);
        vec(pn, pb, true, 3.2f, 11, T.bork, 0);
        if (ov && ov->on) {
            double f[3], t[3], w[3];
            panel_coords(pn, ov->prev, f); panel_coords(pn, ov->proj, t); panel_step_dir(pn, ov->a, w);
            draw_overlay(pn, f, t, w, 0, 0, ov->ring, 0, 0);
        }
    } else {
        const Block *B = pn->blk;
        double cb[3];
        cb_of(pn, cb);
        if (B->has_rhat) {                       /* the slice of range(A) in this panel */
            double Rr = 3.0 * pn->vr;
            const double *c = pn->vc;
            if (pn->dim == 3) {
                double fl[4][3] = { { c[0] - Rr, c[1] - Rr, 0 }, { c[0] + Rr, c[1] - Rr, 0 },
                                    { c[0] + Rr, c[1] + Rr, 0 }, { c[0] - Rr, c[1] + Rr, 0 } };
                poly3(pn, fl, 4, fade(T.bork, 0.07f), fade(T.bork, 0.35f), 0.8f * PT);
            } else {
                double a[3] = { c[0] - Rr, 0, 0 }, b[3] = { c[0] + Rr, 0, 0 };
                seg3(pn, a, b, 5.0f * PT, fade(T.bork, 0.18f));
            }
        }
        double sqp[4][3];
        square_poly(pn, pb, cb, sqp);
        poly3(pn, sqp, 4, (Color){ 255, 92, 92, 66 }, T.res, 1.6f * PT);
        seg3(pn, pb, cb, 2.8f * PT, T.res);
        vec(pn, cb, true, 2.8f, 10, T.b, 0);
        vec(pn, pn->xs, false, 0, 7.5f, T.opt, 0);
        if (show->rk) vec(pn, pr, false, 0, 9, T.rk, 1);
        if (show->tark && st->has_xt) vec(pn, pt, false, 0, 11, T.tark, 2);
        if (ov && ov->on && (ov->halo > 0 || ov->ring > 0)) {
            double a0[3], a1[3];
            panel_coords(pn, ov->prev, a0); panel_coords(pn, ov->proj, a1);
            dashed3(pn, a0, a1, 1.8f * PT, fade(T.row, fmaxf(ov->halo, ov->ring)));
        }
        vec(pn, pb, true, 3.2f, 11, T.bork, 0);
        if (ov && ov->on && ov->halo > 0 && inside(pn, pb)) dl_ring(proj(pn, pb), 11 * PT, 2.4f * PT, fade(T.row, ov->halo));
    }

    /* text */
    bool lab = show->labels;
    if (pn->dom) {
        label(pn, pn->xs, lab, "$x^*$", T.opt, -7, -7);
        label(pn, pb, lab, "$x_k$", T.bork, 7, 7);
        label(pn, pr, lab && show->rk, "$x_k^{\\mathrm{RK}}$", T.rk, 7, -7);
        label(pn, pt, lab && show->tark && st->has_xt, "$\\bar{x}_k$", T.tark, -7, 7);
    } else {
        double cb[3];
        cb_of(pn, cb);
        label(pn, pn->xs, lab, "$Ax^*$", T.opt, -7, -7);
        label(pn, pb, lab, "$Ax_k$", T.bork, 7, 7);
        label(pn, cb, lab && pn->blk->has_rhat, "$b$", T.b, -7, 7);
        label(pn, pr, lab && show->rk, "$Ax_k^{\\mathrm{RK}}$", T.rk, 7, -7);
        label(pn, pt, lab && show->tark && st->has_xt, "$A\\bar{x}_k$", T.tark, -7, 7);
    }
    char names[128] = "$";
    for (int q = 0; q < pn->dim; q++) {
        strcat(names, pn->blk->names[q]);
        strcat(names, q + 1 < pn->dim ? "\\ \\ " : "$");
    }
    text_draw_fit(names, R.x + 0.04f * R.width, R.y + 0.04f * R.height, R.width * 0.62f, 14 * PT, T.muted, FACE_MATH,
                  AL_LEFT, VA_TOP);
    /* grid spacing, subtly, in the lower right corner */
    {
        float t = (float)ease(pn->grid_t);
        int e = t >= 0.5f ? pn->grid_e : pn->grid_from;
        char buf[48];
        snprintf(buf, sizeof buf, "grid $10^{%d}$", e);
        text_draw(buf, R.x + R.width - 8, R.y + R.height - 6, 11 * PT, T.scale_txt, FACE_SANS, AL_RIGHT, VA_BOTTOM);
    }
    if (panel_user_moved(pn)) reset_icon(pn);
    else pn->reset_r = (Rectangle){ 0, 0, 0, 0 };
    scissor_end();
}
