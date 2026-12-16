/* Keyboard and mouse input. */
#include "app/app.h"
#define GLFW_INCLUDE_NONE
#include "external/glfw/include/GLFW/glfw3.h"

/* Quick taps (touchpads, remote clickers) can press and release within one frame; count presses
   in the GLFW callback so none is lost. Key presses come from raylib's queue for the same reason. */
static GLFWmousebuttonfun prev_mb;
static int clicks;
static void mb_cb(GLFWwindow *w, int button, int action, int mods)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) clicks++;
    if (prev_mb) prev_mb(w, button, action, mods);
}
static int kp[512];

static bool space_down, space_panned;
static int pan_panel = -1;

void input_hook_mouse(void) { prev_mb = glfwSetMouseButtonCallback((GLFWwindow *)GetWindowHandle(), mb_cb); }

/* Scripted input (--demo): while set, handle_input reads this instead of the real devices, so a
   recorded tour drives exactly the same code paths as a person would. */
static bool vin_on;
static VirtualInput vin;
static int vin_key, vin_char;

void input_virtual(const VirtualInput *v)
{
    vin_on = v != NULL;
    if (v) vin = *v;
    vin_key = vin_char = 0;
}

static int in_key_pressed(void) { return vin_on ? (vin_key < vin.nkeys ? vin.keys[vin_key++] : 0) : GetKeyPressed(); }
static int in_char_pressed(void) { return vin_on ? (vin_char < vin.nchars ? vin.chars[vin_char++] : 0) : GetCharPressed(); }
static bool in_key_down(int k) { return vin_on ? false : IsKeyDown(k); }
static int in_key_repeat(int k) { return vin_on ? 0 : IsKeyPressedRepeat(k); }
static bool in_mouse_pressed(void) { return vin_on ? vin.click : IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
static bool in_mouse_down(void) { return vin_on ? vin.down : IsMouseButtonDown(MOUSE_BUTTON_LEFT); }
static float in_wheel(void) { return vin_on ? vin.wheel : GetMouseWheelMove(); }

/* ------------------------------------------------------------------ input */
static void toggle(int id)
{
    switch (id) {
    case B_RK: show.rk = !show.rk; break;
    case B_TARK: show.tark = !show.tark; break;
    case B_PLANES: show.planes = !show.planes; break;
    case B_GRAPHS: show.graphs = !show.graphs; break;
    case B_LABELS: show.labels = !show.labels; break;
    case B_ROTATE: show.rotate = !show.rotate; break;
    }
}

static void field_go(void)
{
    char *end;
    double v = strtod(jbuf, &end);
    while (*end == ' ') end++;
    if (end == jbuf || *end || !isfinite(v) || fabs(v) < 0.5) { jerr = 0.8; return; }
    v = clampd(v, -(double)A.max_steps, (double)A.max_steps);
    jump((long)llround(v), false);
    jfocus = false;
}

static void click_button(int b)
{
    switch (b) {
    case B_BACK100: jump(-100, false); break;
    case B_BACK10: jump(-10, false); break;
    case B_BACK1: jump(-1, false); break;
    case B_PLAY: play(); break;
    case B_PAUSE: pause_(); break;
    case B_FWD1: jump(1, true); break;
    case B_FWD10: jump(10, false); break;
    case B_FWD100: jump(100, false); break;
    case B_FIELD: jfocus = true; jfresh = true; break;
    case B_GO: field_go(); break;
    case B_RESET: replay(); break;
    case B_START: toggle_start(); break;
    case B_PROBLEM: menu_open = !menu_open; menu_hover = cs; break;
    case B_NEW: new_problem(false); break;
    default: toggle(b);
    }
}

static int key(int k) { return k >= 0 && k < 512 && kp[k] ? kp[k] : in_key_repeat(k); }
static bool keyp(int k) { return k >= 0 && k < 512 && kp[k]; }

static Panel *panel_at(Vector2 p, int *idx)
{
    for (int side = 0; side < 2; side++) {
        Panel *ps = side ? cod : dom;
        int np = side ? ncod : ndom;
        for (int i = 0; i < np; i++)
            if (CheckCollisionPointRec(p, ps[i].rect)) { if (idx) *idx = side * 100 + i; return &ps[i]; }
    }
    if (idx) *idx = -1;
    return NULL;
}

static Panel *panel_by(int idx) { return idx < 0 ? NULL : (idx >= 100 ? &cod[idx - 100] : &dom[idx]); }

static void toggle_play(void) { if (playing) pause_(); else play(); }

void handle_input(void)
{
    mouse_prev = mouse;
    memset(kp, 0, sizeof kp);
    for (int c; (c = in_key_pressed()) != 0;) if (c > 0 && c < 512) kp[c]++;
    bool click = clicks > 0 || in_mouse_pressed();
    clicks = 0;
    if (vin_on) mouse = vin.mouse;                  /* already on the reference canvas */
    else {
        Vector2 m = GetMousePosition();
        mouse = (Vector2){ (m.x - g_off.x) / g_scale, (m.y - g_off.y) / g_scale };
    }
    float wheel = in_wheel();
    bool shift = in_key_down(KEY_LEFT_SHIFT) || in_key_down(KEY_RIGHT_SHIFT);
    if (jerr > 0) jerr -= frame_dt;
    if (keyp(KEY_F11) || (keyp(KEY_ENTER) && (in_key_down(KEY_LEFT_ALT) || in_key_down(KEY_RIGHT_ALT)))) {
        ToggleBorderlessWindowed();
        return;
    }
    /* the "jump n steps" field takes the keyboard while it has focus */
    if (jfocus) {
        for (int ch; (ch = in_char_pressed()) > 0;) {
            if (ch < 128 && strchr("0123456789.eE+-", ch)) {
                if (jfresh) { jbuf[0] = 0; jfresh = false; }
                size_t n = strlen(jbuf);
                if (n < 20) { jbuf[n] = (char)ch; jbuf[n + 1] = 0; }
            }
        }
        for (int r = key(KEY_BACKSPACE); r > 0; r--) {
            if (jfresh) { jbuf[0] = 0; jfresh = false; }
            size_t n = strlen(jbuf);
            if (n) jbuf[n - 1] = 0;
        }
        if (keyp(KEY_ENTER) || keyp(KEY_KP_ENTER)) field_go();
        if (keyp(KEY_ESCAPE)) jfocus = false;
        if (click && !hover(brect[B_FIELD]) && !hover(brect[B_GO])) jfocus = false;
        else if (click && hover(brect[B_GO])) { field_go(); return; }
        if (jfocus) return;
    } else while (in_char_pressed() > 0) {}
    if (menu_open) {
        hover_row = -1;
        bool moved = mouse.x != mouse_prev.x || mouse.y != mouse_prev.y;
        if (moved) for (int i = 0; i < NCASES; i++) if (hover(menu_item_rect(i))) menu_hover = i;
        menu_hover = ((menu_hover + key(KEY_DOWN) - key(KEY_UP)) % NCASES + NCASES) % NCASES;
        if (click) {
            int hit = -1;
            for (int i = 0; i < NCASES; i++) if (hover(menu_item_rect(i))) hit = i;
            menu_open = false;
            if (hit >= 0) set_case(hit);
        } else if (keyp(KEY_ENTER) && menu_hover >= 0) { menu_open = false; set_case(menu_hover); }
        else if (keyp(KEY_ESCAPE) || keyp(KEY_P)) menu_open = false;
        return;
    }
    /* rows of A (or b) under the cursor */
    hover_row = -1;
    if (drag_panel < 0 && !slider_drag && mouse.y >= L.ay0 && mouse.y < L.bottom &&
        ((mouse.x >= L.ax0 - L.dmax * L.cphi && mouse.x <= L.ax0 + P.n * L.cw + 8) || (mouse.x >= L.bx && mouse.x <= L.bx + L.cw)))
        hover_row = (int)clampf((mouse.y - L.ay0) / L.rh, 0, P.m - 1);
    /* reset icons */
    for (int side = 0; side < 2; side++) {
        Panel *ps = side ? cod : dom;
        int np = side ? ncod : ndom;
        for (int i = 0; i < np; i++) ps[i].reset_hover = ps[i].reset_r.width > 0 && hover(ps[i].reset_r);
    }
    if (click) {
        for (int side = 0; side < 2; side++) {
            Panel *ps = side ? cod : dom;
            int np = side ? ncod : ndom;
            for (int i = 0; i < np; i++)
                if (ps[i].reset_r.width > 0 && hover(ps[i].reset_r)) { panel_user_reset(&ps[i]); return; }
        }
        Rectangle sr = { slider_r.x - 10, CTRL_Y, slider_r.width + 20, CTRL_H };
        if (hover(sr)) slider_drag = true;
        else {
            for (int b = 0; b < NB; b++) if (hover(brect[b])) { click_button(b); return; }
            panel_at(mouse, &drag_panel);           /* 3-D: turn; 2-D: pan */
        }
    }
    if (!in_mouse_down()) { slider_drag = false; drag_panel = -1; }
    if (slider_drag) {
        float f = clampf((mouse.x - slider_r.x) / slider_r.width, 0, 1);
        speed_idx = (int)lroundf(f * (NSPEEDS - 1));
    }
    if (drag_panel >= 0) {
        Panel *pn = panel_by(drag_panel);
        float dx = mouse.x - mouse_prev.x, dy = mouse.y - mouse_prev.y;
        if (pn->dim == 3) panel_drag(pn, dx, dy); else panel_user_pan(pn, dx, dy);
    }
    /* scroll: zoom the sub-plot under the cursor */
    if (wheel != 0) {
        Panel *pn = panel_at(mouse, NULL);
        if (pn) panel_user_zoom(pn, mouse, wheel);
    }
    /* space: a tap plays or pauses; held with the cursor in a sub-plot, moving the mouse pans it */
    if (keyp(KEY_SPACE)) {
        if (!in_key_down(KEY_SPACE)) toggle_play();
        else { space_down = true; space_panned = false; panel_at(mouse, &pan_panel); }
    }
    if (space_down) {
        if (in_key_down(KEY_SPACE)) {
            float dx = mouse.x - mouse_prev.x, dy = mouse.y - mouse_prev.y;
            if (pan_panel >= 0 && (dx != 0 || dy != 0)) { panel_user_pan(panel_by(pan_panel), dx, dy); space_panned = true; }
        } else {
            space_down = false;
            if (!space_panned) toggle_play();
        }
    }
    for (int r = key(KEY_RIGHT); r > 0; r--) jump(shift ? 10 : 1, !shift);
    for (int r = key(KEY_LEFT); r > 0; r--) jump(shift ? -10 : -1, false);
    for (int r = key(KEY_PAGE_UP); r > 0; r--) jump(100, false);
    for (int r = key(KEY_PAGE_DOWN); r > 0; r--) jump(-100, false);
    speed_idx = (int)clampf(speed_idx + key(KEY_UP) - key(KEY_DOWN), 0, NSPEEDS - 1);
    if (keyp(KEY_R)) replay();
    if (keyp(KEY_N)) new_problem(false);
    if (keyp(KEY_F)) toggle_start();
    if (keyp(KEY_P)) { menu_open = true; menu_hover = cs; }
    if (keyp(KEY_J)) { jfocus = true; jfresh = true; }
    if (keyp(KEY_ONE)) toggle(B_RK);
    if (keyp(KEY_TWO)) toggle(B_TARK);
    if (keyp(KEY_H)) toggle(B_PLANES);
    if (keyp(KEY_G)) toggle(B_GRAPHS);
    if (keyp(KEY_L)) toggle(B_LABELS);
    if (keyp(KEY_A)) toggle(B_ROTATE);
    if (keyp(KEY_Q) || keyp(KEY_ESCAPE)) quit_req = true;
}
