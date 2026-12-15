/* Layout of panels, the A x = b column, graph boxes and the control bar on the reference canvas. */
#include "app/app.h"

/* ------------------------------------------------------------------ layout */
static void grid_panels(Panel *ps, int np, float x0, float x1, float y0, float y1)
{
    int cols = np == 1 ? 1 : (np <= 4 ? 2 : 3);
    int rows = (np + cols - 1) / cols;
    float W = (x1 - x0) / cols, H = (y1 - y0) / rows, side = fminf(W, H) * 0.92f;
    for (int j = 0; j < np; j++) {
        int r = j / cols, c = j % cols;
        float cx = x0 + (c + 0.5f) * W, cy = y0 + (r + 0.5f) * H;
        ps[j].rect = (Rectangle){ cx - side / 2, cy - side / 2, side, side };
    }
}

void layout(void)
{
    L.top = 162;
    L.bottom = show.graphs ? 738 : 972;
    L.sx0 = 700; L.sx1 = 1220;
    grid_panels(dom, ndom, 29, L.sx0 - 12, L.top, L.bottom);
    grid_panels(cod, ncod, L.sx1 + 12, 1891, L.top, L.bottom);
    float dc = (29 + L.sx0 - 12) / 2, cc = (L.sx1 + 12 + 1891) / 2, mc = (L.sx0 + L.sx1) / 2;
    float gy0 = 790, gy1 = 948;
    L.gbox[0] = (Rectangle){ dc - 190 + 40, gy0, 390, gy1 - gy0 };
    L.gbox[1] = (Rectangle){ mc - 170 + 40, gy0, 330, gy1 - gy0 };
    L.gbox[2] = (Rectangle){ cc - 190 + 40, gy0, 390, gy1 - gy0 };
    /* A x = b: A has flat cells and depth (its rows recede up-left by their norms); x has
       square cells, A's width equals x's height so the shapes match up */
    int n = P.n;
    float phi = 38 * (float)M_PI / 180;
    L.cphi = cosf(phi); L.sphi = sinf(phi);
    float H = L.bottom - L.top, lbl_w = 150, eq_w = 52, gap = 16, label_h = 46;
    float avail = (L.sx1 - L.sx0) - lbl_w - eq_w - gap;
    float cw = fminf(fminf(avail / (n + 2 + 0.5f * n * L.cphi), 0.80f * H / n), 66);
    L.cw = cw;
    L.dmax = clampf(0.5f * n * cw, 26, 140);
    float total = L.dmax * L.cphi + n * cw + gap + cw + eq_w + cw + lbl_w;
    float x = mc - total / 2;
    L.ax0 = x + L.dmax * L.cphi;
    L.ay0 = L.top + label_h + L.dmax * L.sphi;
    L.rh = (L.bottom - L.ay0) / P.m;
    L.xx = L.ax0 + n * cw + gap;
    float hx = n * cw;
    L.xy = L.ay0 + ((L.bottom - L.ay0) - hx) / 2;
    if (L.xy < L.ay0) L.xy = L.ay0;
    L.eqx = L.xx + cw + eq_w / 2;
    L.bx = L.xx + cw + eq_w;
    /* controls */
    float bx = 29, w = 54, g = 5, y = CTRL_Y, h = CTRL_H;
    for (int b = B_BACK100; b <= B_PAUSE; b++) { brect[b] = (Rectangle){ bx, y, w, h }; bx += w + g; }
    slider_r = (Rectangle){ bx + 10, y + h * 0.5f - 7, 110, 14 };
    bx += 10 + 110 + 100;
    for (int b = B_FWD1; b <= B_FWD100; b++) { brect[b] = (Rectangle){ bx, y, w, h }; bx += w + g; }
    brect[B_FIELD] = (Rectangle){ bx + 1, y, 92, h };
    bx += 1 + 92 + g;
    brect[B_GO] = (Rectangle){ bx, y, 50, h };
    bx += 50 + 12;
    const float ws[] = { 70, 120, 230, 122, 48, 62, 74, 74, 68, 68 };
    for (int b = B_RESET; b < NB; b++) { brect[b] = (Rectangle){ bx, y, ws[b - B_RESET], h }; bx += ws[b - B_RESET] + g; }
}
