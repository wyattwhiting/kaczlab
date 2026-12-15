/* KaczLab render: text with embedded fonts and a small TeX subset. */
#ifndef KACZLAB_RENDER_TEXT_H
#define KACZLAB_RENDER_TEXT_H

#include "render/canvas.h"

/* ------------------------------------------------------------------ text */
enum { FACE_MATH, FACE_SANS, FACE_BOLD, NFACES };
enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };
enum { VA_BASE = 0, VA_CENTER = 1, VA_TOP = 2, VA_BOTTOM = 3 };
void text_init(void);
void text_set_scale(float s, Vector2 off);         /* reference canvas -> screen */
/* s may contain $...$ math (TeX subset). face is used outside math. size is the em size in
   reference px. Returns the width in reference px. */
float text_draw(const char *s, float x, float y, float size, Color c, int face, int ha, int va);
float text_draw_rot(const char *s, float x, float y, float size, Color c, int face, int ha, int va, float deg);
float text_width(const char *s, float size, int face);
/* like text_draw, but shrinks (and for plain text, shortens with an ellipsis) to fit maxw */
float text_draw_fit(const char *s, float x, float y, float maxw, float size, Color c, int face, int ha, int va);
void text_extent(const char *s, float size, int face, float *w, float *asc, float *desc);
void tex_num(char *out, size_t cap, double v, int sig);   /* number as TeX */

#endif
