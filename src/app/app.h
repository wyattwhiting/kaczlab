/* KaczLab app: state shared by the application files (animation clock, layout, drawing, input,
   movie export, main). Everything here was file-scope state of the original single app.c. */
#ifndef KACZLAB_APP_H
#define KACZLAB_APP_H

#include "view/panel.h"

/* ------------------------------------------------------------------ constants */
static const double SPEEDS[] = { 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192,
                                 16384, 65536 };
#define NSPEEDS ((int)(sizeof SPEEDS / sizeof SPEEDS[0]))
#define SPEED_ONE 2
#define PULSE_1X 1.5       /* s per pulse (one row) at 1x */
#define STAGED_MAX 2       /* up to 2x every pulse is staged: hyperplane, camera turn, projection, move */
#define SPRING_FROM 64     /* from 64x the display follows the iterate with momentum */
#define MIN_PULSE 0.25
#define SPRING_PULSE 0.10
#define SPRING_W (2 * M_PI * 1.1)
#define SPRING_Z 0.7
#define PHASED_T 3.4       /* s for one staged step from the "next" button */
static const double ST_PLANE[2] = { 0.04, 0.16 }, ST_TURN[2] = { 0.12, 0.40 }, ST_SPAN[2] = { 0.20, 0.32 },
                    ST_MOVE[2] = { 0.40, 0.78 }, ST_OUT[2] = { 0.84, 1.0 };
#define TRAIL_N 600

/* ------------------------------------------------------------------ state (defined in state.c) */
typedef struct {
    ProblemOpts po;
    int cs, start_far, fps, W, H;
    double speed, duration;
    bool rk, tark, no_graphs, no_labels, fullscreen, show_controls, demo, duration_set;
    long max_steps;
    const char *save;
} Args;

typedef struct { Snap a, b; double t, T; bool phased; } Tween;   /* display tween between two snapshots */

extern Args A;
extern Problem P;
extern Sim S;
extern Panel dom[MAXPANELS], cod[MAXPANELS];
extern int ndom, ncod;
extern Show show;
extern int cs, start_far;
extern int speed_idx;
extern bool playing, interactive, quit_req;
extern Tween tw;
extern bool spring_on;
extern double trail[TRAIL_N][MAXN];
extern int ntrail;
extern double glim[5];
extern char cap_d[200], cap_c[200];
extern bool menu_open;
extern int menu_hover;
extern int drag_panel;
extern bool slider_drag;
extern Vector2 mouse, mouse_prev;
extern long ff_target, ff_k0;          /* big jumps are computed over several frames */
extern int hover_row;                  /* row of A under the cursor */
extern char jbuf[24];                  /* the "jump n steps" field */
extern bool jfocus, jfresh;
extern double jerr, frame_dt;

/* layout (reference canvas) */
typedef struct {
    float top, bottom, sx0, sx1;
    Rectangle gbox[3];
    float ax0, ay0, cw, rh, xx, xy, bx, dmax, cphi, sphi, eqx, lbl_y;
} Layout;
extern Layout L;

enum { B_BACK100, B_BACK10, B_BACK1, B_PLAY, B_PAUSE, B_FWD1, B_FWD10, B_FWD100, B_FIELD, B_GO, B_RESET,
       B_START, B_PROBLEM, B_NEW, B_RK, B_TARK, B_PLANES, B_GRAPHS, B_LABELS, B_ROTATE, NB };
extern Rectangle brect[NB];
extern Rectangle slider_r;
#define CTRL_Y 1013.0f
#define CTRL_H 50.0f

/* ------------------------------------------------------------------ functions */
/* state.c: simulation clock, display tween, trail, plot limits, step overlay */
double mult(void);
void current(Snap *st);
void replay(void);
void new_problem(bool keep_seed);
void play(void);
void pause_(void);
void jump(long j, bool phased);
void toggle_start(void);
void set_case(int c);
void tick(double dt);
int hist_upto(long kd);
void compute_overlay(Overlay *ov);

/* layout.c */
void layout(void);

/* system_view.c: header, the A x = b graphic, row tooltip */
void fmt_k(char *out, size_t cap, long k);
void draw_header(const Snap *st);
void draw_system(const Snap *st);
void draw_tooltip(void);

/* plots.c */
void draw_graphs(void);

/* controls.c: control bar and problem menu */
bool hover(Rectangle r);
void draw_controls(void);
Rectangle menu_item_rect(int i);
void draw_menu(void);

/* input.c */
typedef struct {                       /* one frame of scripted input (reference-canvas coordinates) */
    Vector2 mouse;
    bool click, down;                  /* left button: pressed this frame / held */
    float wheel;
    int keys[8], nkeys;
    int chars[16], nchars;
} VirtualInput;
void input_hook_mouse(void);
void input_virtual(const VirtualInput *v);   /* NULL: back to the real devices */
void handle_input(void);

/* frame.c */
void begin_canvas(void);
void end_canvas(void);
void frame(void);

/* export.c */
int save_movie(void);

/* demo.c: the scripted tour rendered by --demo */
double demo_length(void);
void demo_frame(double t);             /* feeds this frame's scripted input to handle_input */
void demo_draw_cursor(void);

#endif
