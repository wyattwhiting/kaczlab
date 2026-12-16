/* --demo: a scripted tour for a movie. A drawn cursor moves, clicks, drags, scrolls and types;
   its input goes through handle_input, so every action is the program's own response. Targets are
   looked up in the live layout each frame (buttons, slider, rows of A, panels, menu items). */
#include "app/app.h"

enum { EV_MOVE, EV_CLICK, EV_DRAG, EV_WHEEL, EV_TYPE };
enum { TG_NONE, TG_BUTTON, TG_SLIDER, TG_ROW, TG_PANEL, TG_RESET, TG_MENU, TG_POINT, TG_REL };

typedef struct {
    double t, dur;
    int kind, tg, a;                  /* a: button id, speed index, row, panel (dom i, cod 100 + i), case, notches */
    float fx, fy;                     /* position within the target, or a point / offset */
    const char *text;
} Ev;

#define MOVE(t, d, tg, a, fx, fy) { t, d, EV_MOVE, tg, a, fx, fy, NULL }
#define CLICK(t) { t, 0, EV_CLICK, TG_NONE, 0, 0, 0, NULL }
#define DRAG(t, d, tg, a, fx, fy) { t, d, EV_DRAG, tg, a, fx, fy, NULL }
#define WHEEL(t, d, n) { t, d, EV_WHEEL, TG_NONE, n, 0, 0, NULL }
#define TYPE(t, s) { t, 0, EV_TYPE, TG_NONE, 0, 0, 0, s }

/* Starts on "Two unknowns", paused at 1x; switches to "Gaussian rows" through the menu at ~24 s. */
static const Ev EVS[] = {
    MOVE(0.3, 1.0, TG_BUTTON, B_FWD1, 0.5f, 0.5f),        /* two staged steps */
    CLICK(1.5),
    CLICK(5.1),
    MOVE(8.7, 0.8, TG_BUTTON, B_RK, 0.5f, 0.5f),          /* plain RK for comparison */
    CLICK(9.6),
    MOVE(10.0, 0.8, TG_BUTTON, B_PLAY, 0.5f, 0.5f),       /* play, then speed up */
    CLICK(10.9),
    MOVE(11.6, 0.6, TG_SLIDER, SPEED_ONE, 0, 0),
    DRAG(12.3, 1.6, TG_SLIDER, 10, 0, 0),                 /* 256x */
    MOVE(14.2, 1.0, TG_ROW, 7, 0.5f, 0),                  /* hover a row: tooltip and its hyperplane */
    MOVE(17.6, 0.8, TG_PANEL, 0, 0.5f, 0.5f),             /* zoom the domain view about x* */
    WHEEL(18.5, 1.2, 4),
    MOVE(20.0, 0.8, TG_RESET, 0, 0, 0),                   /* and reset it */
    CLICK(21.0),
    MOVE(21.6, 0.8, TG_BUTTON, B_PROBLEM, 0.5f, 0.5f),    /* switch problems */
    CLICK(22.5),
    MOVE(23.0, 0.9, TG_MENU, 0, 0, 0),
    CLICK(24.1),
    MOVE(24.6, 0.8, TG_BUTTON, B_TARK, 0.5f, 0.5f),       /* add TARK */
    CLICK(25.5),
    MOVE(26.0, 0.6, TG_SLIDER, 10, 0, 0),
    DRAG(26.7, 1.2, TG_SLIDER, 14, 0, 0),                 /* 4096x */
    MOVE(28.0, 0.9, TG_PANEL, 0, 0.5f, 0.55f),            /* turn a 3-D view */
    DRAG(29.0, 1.6, TG_REL, 0, 170, -45),
    MOVE(30.8, 0.9, TG_BUTTON, B_FIELD, 0.5f, 0.5f),      /* jump 100,000 steps */
    CLICK(31.8),
    TYPE(32.0, "1e5"),
    MOVE(32.6, 0.4, TG_BUTTON, B_GO, 0.5f, 0.5f),
    CLICK(33.1),
    MOVE(33.5, 0.7, TG_BUTTON, B_PLAY, 0.5f, 0.5f),       /* (a jump pauses) play on */
    CLICK(34.3),
    MOVE(34.8, 1.0, TG_ROW, 40, 0.5f, 0),                 /* hover another row */
    MOVE(37.6, 1.2, TG_POINT, 0, 960, 900),               /* rest */
};
#define NEV ((int)(sizeof EVS / sizeof EVS[0]))
#define DEMO_LEN 40.5
#define CHAR_DT 0.15

static Vector2 cur = { 960, 760 };
static Vector2 ev_from[NEV];
static bool ev_started[NEV];
static double click_t = -1e9;
static Vector2 click_p;
static bool down_now;
static double demo_t;

double demo_length(void) { return DEMO_LEN; }

static Panel *panel_of(int a) { return a >= 100 ? &cod[a - 100] : &dom[a]; }

static Vector2 target(const Ev *e, Vector2 from)
{
    switch (e->tg) {
    case TG_BUTTON: {
        Rectangle r = brect[e->a];
        return (Vector2){ r.x + e->fx * r.width, r.y + e->fy * r.height };
    }
    case TG_SLIDER:
        return (Vector2){ slider_r.x + slider_r.width * e->a / (NSPEEDS - 1), slider_r.y + slider_r.height / 2 };
    case TG_ROW:
        return (Vector2){ L.ax0 + P.n * L.cw * e->fx, L.ay0 + (e->a + 0.5f) * L.rh };
    case TG_PANEL: {
        Rectangle r = panel_of(e->a)->rect;
        return (Vector2){ r.x + e->fx * r.width, r.y + e->fy * r.height };
    }
    case TG_RESET: {
        const Panel *pn = panel_of(e->a);
        Rectangle r = pn->reset_r.width > 0 ? pn->reset_r : (Rectangle){ pn->rect.x + pn->rect.width - 30, pn->rect.y + 10, 20, 20 };
        return (Vector2){ r.x + r.width / 2, r.y + r.height / 2 };
    }
    case TG_MENU: {
        Rectangle r = menu_item_rect(e->a);
        return (Vector2){ r.x + 150, r.y + r.height / 2 };
    }
    case TG_POINT: return (Vector2){ e->fx, e->fy };
    case TG_REL: return (Vector2){ from.x + e->fx, from.y + e->fy };
    }
    return from;
}

static Vector2 lerp2(Vector2 a, Vector2 b, double u) { return (Vector2){ a.x + (float)u * (b.x - a.x), a.y + (float)u * (b.y - a.y) }; }

void demo_frame(double t)
{
    double h = 1.0 / A.fps, eps = 1e-9;
    demo_t = t;
    VirtualInput v = { 0 };
    for (int i = 0; i < NEV; i++) {
        const Ev *e = &EVS[i];
        bool now = t >= e->t - eps && t < e->t + h - eps;           /* the event's first frame */
        switch (e->kind) {
        case EV_MOVE:
        case EV_DRAG:
            if (t < e->t - eps || t > e->t + e->dur + eps) break;
            if (!ev_started[i]) { ev_from[i] = cur; ev_started[i] = true; }
            cur = lerp2(ev_from[i], target(e, ev_from[i]), ease(clampd((t - e->t) / e->dur, 0, 1)));
            if (e->kind == EV_DRAG) { v.down = true; if (now) { v.click = true; click_t = t; click_p = ev_from[i]; } }
            break;
        case EV_CLICK:
            if (now) { v.click = v.down = true; click_t = t; click_p = cur; }
            break;
        case EV_WHEEL:
            if (t >= e->t - eps && t < e->t + e->dur - eps) v.wheel += (float)(e->a * h / e->dur);
            break;
        case EV_TYPE:
            for (int k = 0; e->text[k] && v.nchars < 16; k++) {
                double tk = e->t + k * CHAR_DT;
                if (t >= tk - eps && t < tk + h - eps) v.chars[v.nchars++] = (unsigned char)e->text[k];
            }
            break;
        }
    }
    v.mouse = cur;
    down_now = v.down;
    input_virtual(&v);
}

/* the pointer, with a ripple where it last clicked */
void demo_draw_cursor(void)
{
    double age = demo_t - click_t;
    if (age >= 0 && age < 0.45) {
        float u = (float)(age / 0.45);
        dl_ring(click_p, 8 + 26 * u, 2.6f * (1 - u) + 0.6f, fade(T.bork, 0.9f * (1 - u)));
    }
    static const Vector2 shape[7] = { { 0, 0 }, { 0, 25 }, { 5.5f, 19.5f }, { 10, 30 }, { 14.5f, 28 }, { 9.5f, 17.5f }, { 17.5f, 17.5f } };
    float s = down_now ? 1.05f : 1.15f;
    Vector2 p[7];
    for (int i = 0; i < 7; i++) p[i] = (Vector2){ cur.x + s * shape[i].x, cur.y + s * shape[i].y };
    Vector2 head[3] = { p[0], p[1], p[6] }, tail[4] = { p[2], p[3], p[4], p[5] };
    dl_poly(head, 3, WHITE);
    dl_poly(tail, 4, WHITE);
    dl_poly_outline(p, 7, 1.6f, (Color){ 20, 20, 20, 255 });
}
