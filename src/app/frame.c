/* One frame: the canvas transform and drawing every part of the window. */
#include "app/app.h"

/* ------------------------------------------------------------------ render */
static void render(void)
{
    layout();
    Snap st;
    current(&st);
    Overlay ov;
    compute_overlay(&ov);
    double fw = 0;
    if (tw.phased) {
        double u = tw.t / tw.T;
#define RP(w) clampd((u - (w)[0]) / ((w)[1] - (w)[0]), 0.0, 1.0)
        fw = ease(RP(ST_TURN)) * (1.0 - ease(RP(ST_OUT)));
#undef RP
    }
    /* trail: stored iterates, the last replaced by the displayed one */
    static double tr[TRAIL_N][MAXN];
    int nt = ntrail;
    memcpy(tr, trail, sizeof(tr[0]) * nt);
    memcpy(tr[nt - 1], st.xb, sizeof(double) * P.n);
    PanelExtra ex = { interactive ? hover_row : -1, show.planes, frame_dt };
    for (int i = 0; i < ndom; i++) panel_draw(&dom[i], &st, &show, tr, nt, &ov, fw, &ex);
    for (int i = 0; i < ncod; i++) panel_draw(&cod[i], &st, &show, NULL, 0, &ov, 0, &ex);
    draw_system(&st);
    draw_header(&st);
    if (show.graphs) draw_graphs();
    if (interactive) { draw_controls(); draw_tooltip(); draw_menu(); }
    if (A.demo) demo_draw_cursor();
}

/* ------------------------------------------------------------------ frame */
void begin_canvas(void)
{
    int W = GetRenderWidth(), H = GetRenderHeight();
    float s = fminf(W / REF_W, H / REF_H);
    Vector2 off = { (W - REF_W * s) / 2, (H - REF_H * s) / 2 };
    text_set_scale(s, off);
    rlPushMatrix();
    rlTranslatef(off.x, off.y, 0);
    rlScalef(s, s, 1);
}

void end_canvas(void) { rlPopMatrix(); }

void frame(void)
{
    BeginDrawing();
    ClearBackground(T.bg);
    rlDisableBackfaceCulling();
    begin_canvas();
    render();
    end_canvas();
}
