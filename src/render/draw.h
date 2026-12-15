/* KaczLab render: drawing helpers in reference-canvas pixels. */
#ifndef KACZLAB_RENDER_DRAW_H
#define KACZLAB_RENDER_DRAW_H

#include "render/canvas.h"

/* ------------------------------------------------------------------ drawing helpers (reference px) */
void dl_line(Vector2 a, Vector2 b, float w, Color c);
void dl_line_round(Vector2 a, Vector2 b, float w, Color c);
void dl_dashed(Vector2 a, Vector2 b, float w, float on, float off, Color c);
void dl_polyline(const Vector2 *p, int n, float w, Color c);
void dl_poly(const Vector2 *p, int n, Color c);           /* convex fill */
void dl_poly_outline(const Vector2 *p, int n, float w, Color c);
void dl_disc(Vector2 c, float r, Color fill);
void dl_dot(Vector2 c, float r, Color fill, Color edge, float ew);
void dl_ring(Vector2 c, float r, float w, Color col);
void dl_diamond(Vector2 c, float r, Color fill, Color edge, float ew);
void dl_triangle_up(Vector2 c, float r, Color fill, Color edge, float ew);
void dl_rect(Rectangle r, Color c);
void dl_rect_lines(Rectangle r, float w, Color c);
void dl_rrect(Rectangle r, float rad, Color c);
void dl_rrect_lines(Rectangle r, float rad, float w, Color c);
void scissor_begin(Rectangle r);
void scissor_end(void);

#endif
