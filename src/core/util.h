/* KaczLab core: limits and small numeric helpers (no raylib). */
#ifndef KACZLAB_CORE_UTIL_H
#define KACZLAB_CORE_UTIL_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 128          /* most unknowns */
#define MAXPANELS 12      /* most panels per side */

static inline double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline double sq(double v) { return v * v; }

#endif
