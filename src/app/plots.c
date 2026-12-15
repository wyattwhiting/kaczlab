/* Plots in the paper's style: error with the bound, step size alpha_k, and the residual. */
#include "app/app.h"

/* ------------------------------------------------------------------ drawing: plots (paper style) */
typedef struct { Rectangle b; double x0, x1, y0, y1; bool ylog; } Ax;

static float AX_X(const Ax *a, double lk) { return a->b.x + (float)((lk - a->x0) / (a->x1 - a->x0)) * a->b.width; }
static float AX_Y(const Ax *a, double v)
{
    double t = a->ylog ? log10(fmax(v, 1e-300)) : v;
    t = clampd(t, a->y0 - 0.5 * (a->y1 - a->y0), a->y1 + 0.5 * (a->y1 - a->y0));
    return a->b.y + a->b.height * (float)(1 - (t - a->y0) / (a->y1 - a->y0));
}

static void dotted(Vector2 p, Vector2 q, float w, Color c) { dl_dashed(p, q, w, 1.4f * w + 0.6f, 2.2f * w + 1.2f, c); }

static void log_label(char *buf, size_t cap, double v)
{
    int e = (int)floor(log10(v) + 1e-9);
    double m = v / pow(10.0, e);
    if (fabs(m - 1) < 1e-6) snprintf(buf, cap, "$10^{%d}$", e);
    else if (v >= 1e-2 && v < 1e4) snprintf(buf, cap, "$%g$", v);
    else snprintf(buf, cap, "$%g{\\cdot}10^{%d}$", round(m), e);
}

static void plot_frame(Ax *a, const char *ylabel)
{
    Rectangle b = a->b;
    float fs = 16 * PT * 0.66f;                                /* tick labels */
    dl_rect(b, T.panel);
    /* x: log, decades from 10^x0 to 10^x1 */
    float dec_px = b.width / (float)(a->x1 - a->x0);
    for (int d = (int)floor(a->x0); d <= (int)ceil(a->x1); d++)
        for (int mm = 1; mm <= 9; mm++) {
            double lx = d + log10((double)mm);
            if (lx < a->x0 - 1e-9 || lx > a->x1 + 1e-9) continue;
            float X = AX_X(a, lx);
            if (mm == 1) dotted((Vector2){ X, b.y }, (Vector2){ X, b.y + b.height }, 1.0f, T.gmajor);
            else if (dec_px > 36) dotted((Vector2){ X, b.y }, (Vector2){ X, b.y + b.height }, 0.9f, T.gminor);
            dl_line((Vector2){ X, b.y + b.height }, (Vector2){ X, b.y + b.height + (mm == 1 ? 6 : 3.5f) }, 1.1f, T.frame);
        }
    int stride = (int)ceilf(48.0f / fmaxf(dec_px, 1));
    for (int d = (int)ceil(a->x0 - 1e-9); d <= (int)floor(a->x1 + 1e-9); d++) {
        if (d % stride) continue;
        char buf[32];
        snprintf(buf, sizeof buf, "$10^{%d}$", d);
        text_draw(buf, AX_X(a, d), b.y + b.height + 8, fs, T.muted, FACE_MATH, AL_CENTER, VA_TOP);
    }
    text_draw("$\\mathrm{iteration}$", b.x + b.width / 2, b.y + b.height + 32, 15 * PT * 0.72f, T.muted, FACE_MATH,
              AL_CENTER, VA_TOP);
    /* y */
    float maxw = 0;
    if (a->ylog) {
        float dpx = b.height / (float)(a->y1 - a->y0);
        int ndec = (int)floor(a->y1) - (int)ceil(a->y0) + 1;
        int ystride = ndec > 6 ? 2 : 1;
        for (int d = (int)floor(a->y0); d <= (int)ceil(a->y1); d++)
            for (int mm = 1; mm <= 9; mm++) {
                double ly = d + log10((double)mm);
                if (ly < a->y0 - 1e-9 || ly > a->y1 + 1e-9) continue;
                float Y = AX_Y(a, pow(10.0, ly));
                bool major = mm == 1;
                if (major) dotted((Vector2){ b.x, Y }, (Vector2){ b.x + b.width, Y }, 1.0f, T.gmajor);
                else if (dpx > 30) dotted((Vector2){ b.x, Y }, (Vector2){ b.x + b.width, Y }, 0.9f, T.gminor);
                dl_line((Vector2){ b.x - (major ? 6 : 3.5f), Y }, (Vector2){ b.x, Y }, 1.1f, T.frame);
                bool lab = (major && ndec >= 2 && (((d % ystride) + ystride) % ystride) == 0) ||
                           (ndec < 2 && (mm == 1 || mm == 2 || mm == 5));
                if (lab) {
                    char buf[48];
                    log_label(buf, sizeof buf, pow(10.0, ly));
                    float w = text_draw(buf, b.x - 9, Y, fs, T.muted, FACE_MATH, AL_RIGHT, VA_CENTER);
                    maxw = fmaxf(maxw, w);
                }
            }
    } else {
        for (int t = 0; t <= 5; t++) {
            double v = t * 0.2;
            float Y = AX_Y(a, v);
            dotted((Vector2){ b.x, Y }, (Vector2){ b.x + b.width, Y }, 1.0f, T.gmajor);
            dl_line((Vector2){ b.x - 6, Y }, (Vector2){ b.x, Y }, 1.1f, T.frame);
            char buf[16];
            snprintf(buf, sizeof buf, "$%.1f$", v);
            maxw = fmaxf(maxw, text_draw(buf, b.x - 9, Y, fs, T.muted, FACE_MATH, AL_RIGHT, VA_CENTER));
        }
    }
    text_draw_rot(ylabel, b.x - maxw - 20, b.y + b.height / 2, 15 * PT * 0.78f, T.text, FACE_MATH, AL_CENTER,
                  VA_BOTTOM, -90);
}

static void plot_series(const Ax *a, int key, long kd, Color c, float lw)
{
    int j = hist_upto(kd);
    static Vector2 *pts;
    static int cap;
    if (cap < j + 1) { cap = j + 64; pts = realloc(pts, sizeof(Vector2) * cap); }
    int np = 0;
    for (int i = 0; i < j; i++) {
        double v = S.hv[key][i];
        if (!isfinite(v) || (a->ylog && v <= 0)) {
            if (np > 1) dl_polyline(pts, np, lw, c);
            np = 0;
            continue;
        }
        pts[np++] = (Vector2){ AX_X(a, log10((double)S.hk[i] + 1.0)), AX_Y(a, v) };
    }
    if (np > 1) dl_polyline(pts, np, lw, c);
}

static void cur_dot(const Ax *a, int key, long kd, Color c)
{
    int j = hist_upto(kd);
    double v = S.hv[key][j - 1];
    if (!isfinite(v)) return;
    dl_dot((Vector2){ AX_X(a, log10((double)S.hk[j - 1] + 1.0)), AX_Y(a, v) }, 4.2f * PT * 0.9f, c, T.panel, 1.4f);
}

typedef struct { const char *t; Color c; int style; float lw; } LegItem;   /* style 0 solid, 1 dotted */

static void legend(const Ax *a, LegItem *it, int ni)
{
    float fs = 15 * PT * 0.66f, rowh = fs * 1.35f, hl = 2.0f * fs, pad = 6, maxw = 0;
    for (int i = 0; i < ni; i++) maxw = fmaxf(maxw, text_width(it[i].t, fs, FACE_MATH));
    float w = pad * 2 + hl + 8 + maxw, h = pad * 2 + rowh * ni;
    Rectangle r = { a->b.x + a->b.width - w - 6, a->b.y + 6, w, h };
    dl_rrect(r, 4, (Color){ 30, 30, 30, 225 });
    dl_rrect_lines(r, 4, 1.0f, (Color){ 96, 96, 96, 255 });
    for (int i = 0; i < ni; i++) {
        float y = r.y + pad + rowh * (i + 0.5f);
        Vector2 p = { r.x + pad, y }, q = { r.x + pad + hl, y };
        if (it[i].style == 1) dotted(p, q, it[i].lw, it[i].c);
        else dl_line(p, q, it[i].lw, it[i].c);
        text_draw(it[i].t, q.x + 8, y, fs, T.text, FACE_MATH, AL_LEFT, VA_CENTER);
    }
}

static void vline_keps(const Ax *a, bool label)
{
    if (!(P.K_eps >= 1) || log10(P.K_eps) > a->x1) return;
    float X = AX_X(a, log10(P.K_eps));
    dotted((Vector2){ X, a->b.y }, (Vector2){ X, a->b.y + a->b.height }, 2.0f, (Color){ 225, 225, 225, 230 });
    if (label) text_draw("$K_\\epsilon$", X + 5, a->b.y + a->b.height - 6, 15 * PT * 0.7f, T.muted, FACE_MATH, AL_LEFT, VA_BOTTOM);
}

void draw_graphs(void)
{
    long kd = S.k;
    double xe = fmax(glim[0], 1.0);
    float lw = 2.5f * PT * 0.85f, lw2 = 1.6f * PT * 0.85f;
    /* error */
    Ax e = { L.gbox[0], 0, xe, glim[1], glim[2], true };
    plot_frame(&e, "$\\|x_k - x^*\\|_2^2$");
    scissor_begin(e.b);
    if (P.horizon >= pow(10, e.y0) && P.horizon <= pow(10, e.y1)) {
        float Y = AX_Y(&e, P.horizon);
        dotted((Vector2){ e.b.x, Y }, (Vector2){ e.b.x + e.b.width, Y }, 1.6f, T.muted);
        text_draw("RK horizon", e.b.x + 6, Y - 3, 13 * PT * 0.72f, T.muted, FACE_SANS, AL_LEFT, VA_BOTTOM);
    }
    vline_keps(&e, true);
    if (show.rk) plot_series(&e, H_RK, kd, T.rk, lw2);
    if (show.tark) plot_series(&e, H_TARK, kd, T.tark, lw2);
    scissor_end();
    scissor_begin(e.b);
    {
        int j = hist_upto(kd);
        Vector2 prev = { 0 };
        bool have = false;
        for (int i = 0; i < j; i++) {
            double v = S.hv[H_BOUND][i];
            if (!(v > 0)) { have = false; continue; }
            Vector2 p = { AX_X(&e, log10((double)S.hk[i] + 1.0)), AX_Y(&e, v) };
            if (have && (fabsf(p.x - prev.x) + fabsf(p.y - prev.y) > 5 || i == j - 1)) {
                dotted(prev, p, 1.8f, (Color){ 235, 235, 235, 255 });
                prev = p;
            } else if (!have) { prev = p; have = true; }
        }
    }
    plot_series(&e, H_BORK, kd, T.bork, lw);
    cur_dot(&e, H_BORK, kd, T.bork);
    scissor_end();
    LegItem le[5];
    int nl = 0;
    le[nl++] = (LegItem){ "$\\mathrm{BORK}$", T.bork, 0, lw };
    if (show.rk) le[nl++] = (LegItem){ "$\\mathrm{RK}$", T.rk, 0, lw2 };
    if (show.tark) le[nl++] = (LegItem){ "$\\mathrm{TARK}$", T.tark, 0, lw2 };
    le[nl++] = (LegItem){ P.bound_valid ? "$\\mathrm{bound}\\ \\gamma_k\\lambda^2$" : "$\\gamma_k\\lambda^2$",
                          (Color){ 235, 235, 235, 255 }, 1, 1.8f };
    legend(&e, le, nl);
    dl_rect_lines(e.b, 1.3f, T.frame);

    /* step size */
    Ax s = { L.gbox[1], 0, xe, -0.05, 1.1, false };
    plot_frame(&s, "$\\alpha_k$");
    scissor_begin(s.b);
    vline_keps(&s, true);
    if (show.rk || show.tark) {
        float Y = AX_Y(&s, 1.0);
        dl_line((Vector2){ s.b.x, Y }, (Vector2){ s.b.x + s.b.width, Y }, lw2, T.rk);
    }
    plot_series(&s, H_ALPHA, kd, T.bork, lw);
    cur_dot(&s, H_ALPHA, kd, T.bork);
    scissor_end();
    LegItem la[2];
    nl = 0;
    la[nl++] = (LegItem){ "$\\mathrm{BORK}\\ \\alpha_k$", T.bork, 0, lw };
    if (show.rk || show.tark) la[nl++] = (LegItem){ "$\\mathrm{RK}\\ \\alpha \\equiv 1$", T.rk, 0, lw2 };
    legend(&s, la, nl);
    dl_rect_lines(s.b, 1.3f, T.frame);

    /* residual */
    Ax r = { L.gbox[2], 0, xe, glim[3], glim[4], true };
    plot_frame(&r, "$\\|b - Ax_k\\|_2^2$");
    scissor_begin(r.b);
    {
        float Y = AX_Y(&r, P.r2);
        dotted((Vector2){ r.b.x, Y }, (Vector2){ r.b.x + r.b.width, Y }, 1.8f, (Color){ 235, 235, 235, 255 });
    }
    if (show.rk) plot_series(&r, H_RES_RK, kd, T.rk, lw2);
    if (show.tark) plot_series(&r, H_RES_TARK, kd, T.tark, lw2);
    plot_series(&r, H_RES, kd, T.res, lw);
    cur_dot(&r, H_RES, kd, T.res);
    scissor_end();
    LegItem lr[4];
    nl = 0;
    lr[nl++] = (LegItem){ "$\\mathrm{BORK}$", T.res, 0, lw };
    if (show.rk) lr[nl++] = (LegItem){ "$\\mathrm{RK}$", T.rk, 0, lw2 };
    if (show.tark) lr[nl++] = (LegItem){ "$\\mathrm{TARK}$", T.tark, 0, lw2 };
    lr[nl++] = (LegItem){ "$\\|r^*\\|_2^2$", (Color){ 235, 235, 235, 255 }, 1, 1.8f };
    legend(&r, lr, nl);
    dl_rect_lines(r.b, 1.3f, T.frame);
}
