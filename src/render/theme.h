/* KaczLab render: theme colours and colour scales. */
#ifndef KACZLAB_RENDER_THEME_H
#define KACZLAB_RENDER_THEME_H

#include "render/canvas.h"

/* ------------------------------------------------------------------ theme */
#define RGB(h) ((Color){ (unsigned char)(((h) >> 16) & 255), (unsigned char)(((h) >> 8) & 255), (unsigned char)((h) & 255), 255 })
typedef struct {
    Color bg, panel, grid, grid3, axis, text, muted, bork, rk, tark, opt, b, res, row, scale, scale_txt;
    Color frame, gmajor, gminor, button, button_hi, button_on, button_off, play_on;
} Theme;
extern Theme T;
Color fade(Color c, float a);                  /* multiply alpha */
Color mix(Color a, Color b, float t);
Color heat_color(float u);                     /* 0..1: green (accurate) .. magenta (far off) */
Color value_color(float v);                    /* -1..1: blue .. dark .. orange */
Color row_color(int i);                        /* distinct hue per row (hyperplane colour coding) */

#endif
