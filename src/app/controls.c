/* The control bar (transport, speed slider, jump field, toggles) and the problem menu. */
#include "app/app.h"

/* ------------------------------------------------------------------ drawing: controls */
static void icon(int kind, Rectangle r, const char *count)
{
    float q = 0.40f * r.height, cy = r.y + r.height * (count ? 0.40f : 0.5f), cx = r.x + r.width / 2;
#define PP(u, v) ((Vector2){ cx + (u) * q / 2, cy - (v) * q / 2 })
    Color c = T.text;
#define TRI(u0, u1, flip) do { Vector2 t_[3]; \
        if (!(flip)) { t_[0] = PP(u0, -0.85f); t_[1] = PP(u1, 0.0f); t_[2] = PP(u0, 0.85f); } \
        else { t_[0] = PP(u1, -0.85f); t_[1] = PP(u0, 0.0f); t_[2] = PP(u1, 0.85f); } \
        dl_poly(t_, 3, c); } while (0)
#define BAR(u0, u1) do { Vector2 a_ = PP(u0, 0.85f), b_ = PP(u1, -0.85f); \
        dl_rect((Rectangle){ a_.x, a_.y, b_.x - a_.x, b_.y - a_.y }, c); } while (0)
    switch (kind) {
    case B_PLAY: TRI(-0.65f, 0.85f, 0); break;
    case B_PAUSE: BAR(-0.55f, -0.18f); BAR(0.18f, 0.55f); break;
    case B_FWD1: TRI(-0.85f, 0.45f, 0); BAR(0.5f, 0.78f); break;
    case B_BACK1: BAR(-0.78f, -0.5f); TRI(-0.45f, 0.85f, 1); break;
    case B_FWD10: TRI(-1.05f, 0.0f, 0); TRI(0.0f, 1.05f, 0); break;
    case B_BACK10: TRI(-1.05f, 0.0f, 1); TRI(0.0f, 1.05f, 1); break;
    case B_FWD100: TRI(-1.25f, -0.25f, 0); TRI(-0.25f, 0.75f, 0); BAR(0.8f, 1.08f); break;
    case B_BACK100: BAR(-1.08f, -0.8f); TRI(-0.75f, 0.25f, 1); TRI(0.25f, 1.25f, 1); break;
    case B_GO: TRI(-1.0f, 0.1f, 0); TRI(0.1f, 1.2f, 0); BAR(1.25f, 1.5f); break;
    }
#undef TRI
#undef BAR
#undef PP
    if (count) text_draw(count, cx, r.y + r.height * 0.80f, 10 * PT, T.muted, FACE_SANS, AL_CENTER, VA_CENTER);
}

bool hover(Rectangle r) { return CheckCollisionPointRec(mouse, r); }

static void button(int id, const char *label, Color fill, Color txt)
{
    Rectangle r = brect[id];
    if (interactive && hover(r) && !menu_open) fill = mix(fill, WHITE, 0.08f);
    dl_rect(r, fill);
    dl_rect_lines(r, 1.0f, T.grid);
    if (label) text_draw_fit(label, r.x + r.width / 2, r.y + r.height / 2, r.width - 12, 12 * PT, txt, FACE_SANS,
                             AL_CENTER, VA_CENTER);
}

static void speed_text(char *buf, size_t cap)
{
    double m = mult();
    if (m < 1) snprintf(buf, cap, "%g\xc3\x97", m);
    else {
        char kk[32];
        fmt_k(kk, sizeof kk, (long)m);
        char out[48];
        int o = 0;
        for (const char *p = kk; *p; p++) if (*p != '{' && *p != '}') out[o++] = *p;
        out[o] = 0;
        snprintf(buf, cap, "%s\xc3\x97", out);
    }
}

static void draw_field(void)
{
    Rectangle r = brect[B_FIELD];
    Color edge = jerr > 0 ? T.res : (jfocus ? T.bork : (hover(r) ? RGB(0x5a5a5a) : T.grid));
    dl_rect(r, jfocus ? RGB(0x1b1b1b) : T.button);
    dl_rect_lines(r, jfocus || jerr > 0 ? 1.8f : 1.0f, edge);
    float w = text_draw_fit(jbuf, r.x + 9, r.y + r.height * 0.40f, r.width - 18, 13 * PT, jfresh && jfocus ? T.bork : T.text,
                            FACE_SANS, AL_LEFT, VA_CENTER);
    if (jfocus && fmod(GetTime(), 1.0) < 0.6) {
        float cx = r.x + 9 + fminf(w, r.width - 18) + 1.5f;
        dl_line((Vector2){ cx, r.y + 10 }, (Vector2){ cx, r.y + r.height * 0.62f }, 1.6f, T.text);
    }
    text_draw("steps", r.x + r.width / 2, r.y + r.height * 0.80f, 10 * PT, T.muted, FACE_SANS, AL_CENTER, VA_CENTER);
}

void draw_controls(void)
{
    static const char *cnt[NB] = { "100", "10", "1", NULL, NULL, "1", "10", "100" };
    for (int b = B_BACK100; b <= B_FWD100; b++) {
        Color f = T.button;
        if (b == B_PLAY && playing) f = T.play_on;
        if (b == B_PAUSE && !playing) f = T.play_on;
        button(b, NULL, f, T.text);
        icon(b, brect[b], cnt[b]);
    }
    /* speed slider */
    float frac = (float)speed_idx / (NSPEEDS - 1);
    dl_rrect(slider_r, 7, T.button);
    dl_rrect((Rectangle){ slider_r.x, slider_r.y, fmaxf(slider_r.width * frac, 14), slider_r.height }, 7, T.bork);
    dl_dot((Vector2){ slider_r.x + slider_r.width * frac, slider_r.y + slider_r.height / 2 }, 10, T.text, T.bg, 1.5f);
    char sp[40];
    speed_text(sp, sizeof sp);
    text_draw_fit(sp, slider_r.x + slider_r.width + 14, CTRL_Y + CTRL_H / 2, 84, 13 * PT, T.text, FACE_SANS, AL_LEFT, VA_CENTER);
    draw_field();
    button(B_GO, NULL, T.button, T.text);
    icon(B_GO, brect[B_GO], "go");
    if (ff_target >= 0) {
        char buf[64];
        snprintf(buf, sizeof buf, "computing\xe2\x80\xa6 %d%%", (int)(100.0 * (S.k - ff_k0) / fmax(1.0, (double)(ff_target - ff_k0))));
        text_draw(buf, brect[B_FIELD].x, CTRL_Y - 8, 12 * PT, T.bork, FACE_SANS, AL_LEFT, VA_BOTTOM);
    }
    button(B_RESET, "reset", T.button, T.text);
    button(B_START, start_far ? "start: far" : "start $x_0 = 0$", T.button, T.text);
    {
        Rectangle r = brect[B_PROBLEM];
        button(B_PROBLEM, NULL, menu_open ? T.play_on : T.button, T.text);
        text_draw_fit(CASES[cs].shrt, r.x + 12, r.y + r.height / 2, r.width - 40, 12 * PT, T.text, FACE_SANS, AL_LEFT, VA_CENTER);
        text_draw("\xe2\x96\xb4", r.x + r.width - 14, r.y + r.height / 2, 12 * PT, T.muted, FACE_SANS, AL_RIGHT, VA_CENTER);
    }
    button(B_NEW, "new problem", T.button, T.text);
    struct { int id; const char *t; bool on; Color c; } tg[] = {
        { B_RK, "RK", show.rk, T.rk }, { B_TARK, "TARK", show.tark, T.tark }, { B_PLANES, "planes", show.planes, RGB(0x8fd3ff) },
        { B_GRAPHS, "graphs", show.graphs, T.text }, { B_LABELS, "labels", show.labels, T.text },
        { B_ROTATE, "rotate", show.rotate, T.text } };
    for (size_t i = 0; i < sizeof tg / sizeof tg[0]; i++)
        button(tg[i].id, tg[i].t, tg[i].on ? T.button_on : T.button_off, tg[i].on ? tg[i].c : RGB(0x666666));
}

Rectangle menu_item_rect(int i)
{
    float w = 1040, rowh = 40, h = rowh * NCASES + 16;
    float x = brect[B_PROBLEM].x, y0 = CTRL_Y - 10 - h;
    if (x + w > 1900) x = 1900 - w;
    return (Rectangle){ x + 8, y0 + 8 + i * rowh, w - 16, rowh };
}

void draw_menu(void)
{
    if (!menu_open) return;
    Rectangle first = menu_item_rect(0), last = menu_item_rect(NCASES - 1);
    Rectangle box = { first.x - 8, first.y - 8, first.width + 16, last.y + last.height - first.y + 16 };
    dl_rect((Rectangle){ 0, 0, REF_W, REF_H }, (Color){ 0, 0, 0, 90 });
    dl_rrect(box, 8, (Color){ 40, 40, 40, 250 });
    dl_rrect_lines(box, 8, 1.2f, T.grid);
    for (int i = 0; i < NCASES; i++) {
        Rectangle r = menu_item_rect(i);
        if (i == menu_hover) dl_rrect(r, 5, T.button_hi);
        if (i == cs) dl_rect((Rectangle){ r.x + 2, r.y + 8, 4, r.height - 16 }, T.bork);
        text_draw_fit(CASES[i].name, r.x + 18, r.y + r.height / 2, 300, 12 * PT, i == cs ? T.bork : T.text, FACE_SANS,
                      AL_LEFT, VA_CENTER);
        text_draw_fit(CASES[i].desc, r.x + 330, r.y + r.height / 2, r.width - 342, 11 * PT, T.muted, FACE_SANS,
                      AL_LEFT, VA_CENTER);
    }
}
