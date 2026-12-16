/* KaczLab: command line, window, and the main loop. */
#include "app/app.h"

/* ------------------------------------------------------------------ main */
static void usage(void)
{
    printf("KaczLab: Bound-Optimized Randomized Kaczmarz, animated in the domain and codomain of A.\n\n"
           "usage: kaczlab [options]\n\n"
           "problem\n"
           "  --case NAME          starting problem (see --list-cases; default standard)\n"
           "  -n N, -m M           unknowns and equations (override the case)\n"
           "  --noise X            noise level   --spread X   sigma_max/sigma_min of A\n"
           "  --kappa-scale X      use kappa = X kappa(A)   --gamma-log10 X   use gamma0 = 10^X gamma*\n"
           "  --start zero|far     initial guess x0 = 0, or far away   --far X   distance factor (1000)\n"
           "  --tol X              x column turns green within X ||x*|| / sqrt(n) (3e-3)\n"
           "  --max-dims N         most dimensions drawn per side (18)   --max-steps N (200000000)\n"
           "display\n"
           "  --speed X            starting speed (1 = one row every 1.5 s; up to 65536)\n"
           "  --rk, --tark         also show plain RK / tail-averaged RK\n"
           "  --no-graphs, --no-labels, --fullscreen, --size WxH\n"
           "movie\n"
           "  --save FILE.mp4      render a movie instead of interacting (needs ffmpeg)\n"
           "  --duration S (30)    --fps N (30)    --size WxH (1920x1080)\n"
           "  --show-controls      draw the control bar in the movie too\n"
           "  --demo               render a ~40 s scripted tour instead (with --save; a cursor drives the\n"
           "                       controls on two problems)\n\n"
           "keys: space play/pause, right/left step +-1, shift+right/left +-10, pgup/pgdn +-100,\n"
           "      j jump n steps (type 4.2e4, Enter), up/down speed, r reset, n new problem, p problem menu,\n"
           "      f start 0/far, 1 RK, 2 TARK, h all hyperplanes, g graphs, l labels, a rotate, F11 fullscreen,\n"
           "      q quit.\n"
           "mouse: scroll in a sub-plot to zoom, hold space (or drag a 2-D one) to pan, drag a 3-D one to turn\n"
           "      it; hover a row of A to see its depth and its hyperplane.\n");
}

static int find_case(const char *s)
{
    for (int i = 0; i < NCASES; i++) if (!strcmp(s, CASES[i].key)) return i;
    char *end;
    long v = strtol(s, &end, 10);
    if (!*end && v >= 1 && v <= NCASES) return (int)v - 1;
    return -1;
}

int main(int argc, char **argv)
{
    A.po.max_dims = 18; A.po.tol = 3e-3; A.po.far = 1000;
    A.speed = 1; A.max_steps = 200000000; A.duration = 30; A.fps = 30; A.W = 0; A.H = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : NULL;
#define NEEDV() do { if (!v) { fprintf(stderr, "%s needs a value\n", a); return 2; } i++; } while (0)
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        else if (!strcmp(a, "--list-cases")) {
            for (int c = 0; c < NCASES; c++) printf("%2d  %-13s %s\n", c + 1, CASES[c].key, CASES[c].name);
            return 0;
        }
        else if (!strcmp(a, "--case")) { NEEDV(); A.cs = find_case(v); if (A.cs < 0) { fprintf(stderr, "unknown case '%s' (see --list-cases)\n", v); return 2; } }
        else if (!strcmp(a, "-n")) { NEEDV(); A.po.n = atoi(v); A.po.n_set = true; }
        else if (!strcmp(a, "-m")) { NEEDV(); A.po.m = atoi(v); A.po.m_set = true; }
        else if (!strcmp(a, "--noise")) { NEEDV(); A.po.noise = atof(v); A.po.noise_set = true; }
        else if (!strcmp(a, "--spread")) { NEEDV(); A.po.spread = atof(v); A.po.spread_set = true; }
        else if (!strcmp(a, "--kappa-scale")) { NEEDV(); A.po.kappa_scale = atof(v); A.po.ks_set = true; }
        else if (!strcmp(a, "--gamma-log10")) { NEEDV(); A.po.gamma_log10 = atof(v); A.po.gl_set = true; }
        else if (!strcmp(a, "--start")) { NEEDV(); A.start_far = !strcmp(v, "far"); }
        else if (!strcmp(a, "--far")) { NEEDV(); A.po.far = atof(v); }
        else if (!strcmp(a, "--tol")) { NEEDV(); A.po.tol = atof(v); }
        else if (!strcmp(a, "--max-dims")) { NEEDV(); A.po.max_dims = atoi(v); }
        else if (!strcmp(a, "--max-steps")) { NEEDV(); A.max_steps = atol(v); }
        else if (!strcmp(a, "--speed")) { NEEDV(); A.speed = atof(v); }
        else if (!strcmp(a, "--rk")) A.rk = true;
        else if (!strcmp(a, "--tark")) A.tark = true;
        else if (!strcmp(a, "--no-graphs")) A.no_graphs = true;
        else if (!strcmp(a, "--no-labels")) A.no_labels = true;
        else if (!strcmp(a, "--fullscreen")) A.fullscreen = true;
        else if (!strcmp(a, "--save")) { NEEDV(); A.save = v; }
        else if (!strcmp(a, "--duration")) { NEEDV(); A.duration = atof(v); A.duration_set = true; }
        else if (!strcmp(a, "--show-controls")) A.show_controls = true;
        else if (!strcmp(a, "--demo")) A.demo = true;
        else if (!strcmp(a, "--fps")) { NEEDV(); A.fps = atoi(v); }
        else if (!strcmp(a, "--size")) { NEEDV(); if (sscanf(v, "%dx%d", &A.W, &A.H) != 2) { fprintf(stderr, "--size WxH\n"); return 2; } }
        else { fprintf(stderr, "unknown option '%s' (try --help)\n", a); return 2; }
#undef NEEDV
    }
    if (A.demo && !A.save) { fprintf(stderr, "--demo needs --save FILE.mp4\n"); return 2; }
    if (A.demo) { A.cs = find_case("two"); A.rk = A.tark = false; A.speed = 1; }   /* the tour's starting point */
    if (A.po.n_set && A.po.n < 2) { fprintf(stderr, "need n >= 2\n"); return 2; }
    if (A.po.n_set && A.po.n > MAXN) { fprintf(stderr, "at most %d unknowns\n", MAXN); return 2; }
    show.rk = A.rk; show.tark = A.tark; show.graphs = !A.no_graphs; show.labels = !A.no_labels;
    show.rotate = true; show.planes = false;
    cs = A.cs; start_far = A.start_far;
    double best = 1e9;
    for (int i = 0; i < NSPEEDS; i++) {
        double d = fabs(log(SPEEDS[i] / fmax(A.speed, 1e-9)));
        if (d < best) { best = d; speed_idx = i; }
    }

    SetTraceLogLevel(LOG_WARNING);
    interactive = A.save == NULL || A.show_controls || A.demo;
    if (A.save) {
        if (!A.W) { A.W = 1920; A.H = 1080; }
        SetConfigFlags(FLAG_MSAA_4X_HINT);
        InitWindow(A.W, A.H, "KaczLab (rendering)");
    } else {
        SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
        InitWindow(A.W ? A.W : 1600, A.H ? A.H : 900, "KaczLab");
        if (!IsWindowReady()) goto no_window;
        if (!A.W) {
            int mon = GetCurrentMonitor(), mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
            if (mw > 0 && mh > 0) {
                int w = (int)(mw * 0.9), h = (int)(w * 9 / 16);
                if (h > mh * 0.88) { h = (int)(mh * 0.88); w = h * 16 / 9; }
                SetWindowSize(w, h);
                SetWindowPosition((mw - w) / 2, (mh - h) / 2);
            }
        }
        if (A.fullscreen) ToggleBorderlessWindowed();
        SetTargetFPS(60);
    }
    if (!IsWindowReady()) {
    no_window:
        fprintf(stderr, "Could not open a window. This program needs a desktop session (X11, or Wayland with\n"
                        "XWayland) and OpenGL 3.3. To render a movie without a screen:\n"
                        "  xvfb-run kaczlab --save demo.mp4\n");
        return 1;
    }
    SetExitKey(KEY_NULL);
    if (!A.save) input_hook_mouse();
    text_init();
    new_problem(true);
    if (A.save) {
        int rc = save_movie();
        CloseWindow();
        return rc;
    }
    printf("Keys: space play/pause, arrows step/speed, j jump n steps, p problem menu, r reset, n new problem,\n"
           "      f start 0/far, 1 RK, 2 TARK, h hyperplanes, g graphs, l labels, a rotate, F11 fullscreen, q quit.\n"
           "Mouse: scroll to zoom a sub-plot, hold space to pan, drag 3-D sub-plots to turn, hover rows of A.\n");
    while (!WindowShouldClose() && !quit_req) {
        double dt = fmin(GetFrameTime(), 0.1);
        begin_canvas(); end_canvas();          /* sets the mouse transform */
        layout();
        handle_input();
        tick(dt);
        frame();
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
