/* Domain and codomain sub-plots. */
#ifndef KACZLAB_VIEW_PANEL_H
#define KACZLAB_VIEW_PANEL_H
#include "core/sim.h"
#include "render/theme.h"
#include "render/text.h"
#include "render/draw.h"

typedef struct { bool rk, tark, graphs, labels, rotate, planes; } Show;

typedef struct {
    bool on;
    double prev[MAXN], proj[MAXN], a[MAXN];
    long nsteps;
    float plane, span, ring, halo, seg, mini;
} Overlay;

typedef struct {
    bool dom;
    int dim;
    const Block *blk;
    const Problem *P;
    double xs[3];                     /* x* (domain) or A x* (codomain) in panel coordinates */
    double ctr[3], full_r, r, r0, c[3], vc[3], vr, lo[3], hi[3];
    bool has_focus; double fc[3], fr;
    double env, env0, A0;
    bool has_wprev; double w_prev[3];
    double line_alpha;
    bool has_turn; double t_az0, t_el0, t_az1, t_el1;
    double az, el;                    /* camera, degrees; the eye moves on a cylinder */
    double uz, upan[3];               /* user zoom and pan, relative to the automatic view */
    int grid_e, grid_from;            /* decade of the gridlines, and the one fading out */
    double grid_t;
    bool grid_init;
    Rectangle rect, reset_r;
    bool reset_hover;
    /* projection of the current frame */
    double right[3], up[3], eye[3], D;
    float cx, cy, S;
} Panel;

typedef struct {
    int hover;                        /* row hovered in A (-1: none): its hyperplane as a ghost */
    bool all_planes;                  /* every row's hyperplane, around x* */
    double dt;
} PanelExtra;

void panel_init(Panel *pn, const Block *b, const Problem *P, bool dom);
double panel_measure(Panel *pn, const Snap *st);
void panel_reset_view(Panel *pn, const Snap *st);
void panel_follow(Panel *pn, const Snap *st, double dt);
void panel_step_dir(const Panel *pn, const double *a, double *w);
void panel_coords(const Panel *pn, const double *x, double *out);   /* B^T x or MA x */
void panel_plan_turn(Panel *pn, const double *w);
void panel_apply_turn(Panel *pn, double u, double w0, double w1);
void panel_draw(Panel *pn, const Snap *st, const Show *show, double (*trail)[MAXN], int ntrail,
                const Overlay *ov, double focus_w, const PanelExtra *ex);
void panel_drag(Panel *pn, float dx, float dy);
void panel_user_zoom(Panel *pn, Vector2 m, float wheel);
void panel_user_pan(Panel *pn, float dx, float dy);
void panel_user_reset(Panel *pn);
bool panel_user_moved(const Panel *pn);
double ease(double u);
double nice_val(double v, int *mnt, int *e);

#endif
