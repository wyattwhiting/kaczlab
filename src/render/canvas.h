/* KaczLab render: the 1920 x 1080 reference canvas and its screen transform. */
#ifndef KACZLAB_RENDER_CANVAS_H
#define KACZLAB_RENDER_CANVAS_H

#include "raylib.h"
#include "rlgl.h"
#include "core/util.h"

#define REF_W 1920.0f     /* layout is designed on a 1920 x 1080 canvas and scaled */
#define REF_H 1080.0f
#define PT 1.6667f        /* one typographic point on the reference canvas (120 dpi) */

extern float g_scale;
extern Vector2 g_off;

#endif
