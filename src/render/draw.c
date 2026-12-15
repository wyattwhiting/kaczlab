/* Drawing helpers on the reference canvas (everything is drawn under one scale matrix and
   antialiased by 4x MSAA). */
#include "render/draw.h"

static inline void vtx(Vector2 p) { rlVertex2f(p.x, p.y); }
static inline void col(Color c) { rlColor4ub(c.r, c.g, c.b, c.a); }

void dl_line(Vector2 a, Vector2 b, float w, Color c) { DrawLineEx(a, b, w, c); }

void dl_disc(Vector2 c, float r, Color fill) { DrawCircleV(c, r, fill); }

void dl_line_round(Vector2 a, Vector2 b, float w, Color c)
{
    DrawLineEx(a, b, w, c);
    if (w > 2.5f) { DrawCircleV(a, w * 0.5f, c); DrawCircleV(b, w * 0.5f, c); }
}

void dl_dashed(Vector2 a, Vector2 b, float w, float on, float off, Color c)
{
    float dx = b.x - a.x, dy = b.y - a.y, L = sqrtf(dx * dx + dy * dy);
    if (L < 1e-6f) return;
    dx /= L; dy /= L;
    for (float t = 0; t < L; t += on + off) {
        float t1 = fminf(t + on, L);
        DrawLineEx((Vector2){ a.x + dx * t, a.y + dy * t }, (Vector2){ a.x + dx * t1, a.y + dy * t1 }, w, c);
    }
}

/* Thick polyline with mitred joins (clamped), one triangle strip. */
void dl_polyline(const Vector2 *p, int n, float w, Color c)
{
    if (n < 2) return;
    float h = w * 0.5f;
    Vector2 L0 = { 0 }, R0 = { 0 };
    int have = 0;
    int last = 0;                                       /* index of the previous kept point */
    rlBegin(RL_TRIANGLES);
    col(c);
    for (int i = 1; i < n; i++) {
        Vector2 a = p[last], b = p[i];
        float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
        if (len < 0.05f && i < n - 1) continue;
        if (len < 1e-6f) break;
        float nx = -dy / len, ny = dx / len;
        /* join at b with the next segment */
        float mx = nx, my = ny, ml = h;
        int j = i + 1;
        while (j < n) {
            float ex = p[j].x - b.x, ey = p[j].y - b.y, el = sqrtf(ex * ex + ey * ey);
            if (el >= 0.05f) {
                float n2x = -ey / el, n2y = ex / el;
                mx = nx + n2x; my = ny + n2y;
                float mm = sqrtf(mx * mx + my * my);
                if (mm < 1e-3f) { mx = nx; my = ny; ml = h; }
                else { mx /= mm; my /= mm; float d = mx * nx + my * ny; ml = h / fmaxf(d, 0.5f); }
                break;
            }
            j++;
        }
        if (!have) { L0 = (Vector2){ a.x + nx * h, a.y + ny * h }; R0 = (Vector2){ a.x - nx * h, a.y - ny * h }; have = 1; }
        Vector2 L1 = { b.x + mx * ml, b.y + my * ml }, R1 = { b.x - mx * ml, b.y - my * ml };
        vtx(L0); vtx(R0); vtx(R1);
        vtx(L0); vtx(R1); vtx(L1);
        L0 = L1; R0 = R1;
        last = i;
    }
    rlEnd();
}

void dl_poly(const Vector2 *p, int n, Color c)
{
    if (n < 3) return;
    rlBegin(RL_TRIANGLES);
    col(c);
    for (int i = 1; i < n - 1; i++) { vtx(p[0]); vtx(p[i]); vtx(p[i + 1]); }
    rlEnd();
}

void dl_poly_outline(const Vector2 *p, int n, float w, Color c)
{
    for (int i = 0; i < n; i++) dl_line_round(p[i], p[(i + 1) % n], w, c);
}

void dl_dot(Vector2 c, float r, Color fill, Color edge, float ew)
{
    if (ew > 0) DrawCircleV(c, r + ew, edge);
    DrawCircleV(c, r, fill);
}

void dl_ring(Vector2 c, float r, float w, Color col_)
{
    DrawRing(c, r - w * 0.5f, r + w * 0.5f, 0, 360, 48, col_);
}

void dl_diamond(Vector2 c, float r, Color fill, Color edge, float ew)
{
    Vector2 o[4] = { { c.x, c.y - r - ew }, { c.x + r + ew, c.y }, { c.x, c.y + r + ew }, { c.x - r - ew, c.y } };
    Vector2 q[4] = { { c.x, c.y - r }, { c.x + r, c.y }, { c.x, c.y + r }, { c.x - r, c.y } };
    if (ew > 0) dl_poly(o, 4, edge);
    dl_poly(q, 4, fill);
}

void dl_triangle_up(Vector2 c, float r, Color fill, Color edge, float ew)
{
    float R = r + ew * 1.8f;
    Vector2 o[3] = { { c.x, c.y - R }, { c.x + 0.866f * R, c.y + 0.5f * R }, { c.x - 0.866f * R, c.y + 0.5f * R } };
    Vector2 q[3] = { { c.x, c.y - r }, { c.x + 0.866f * r, c.y + 0.5f * r }, { c.x - 0.866f * r, c.y + 0.5f * r } };
    if (ew > 0) dl_poly(o, 3, edge);
    dl_poly(q, 3, fill);
}

void dl_rect(Rectangle r, Color c) { DrawRectangleRec(r, c); }
void dl_rect_lines(Rectangle r, float w, Color c) { DrawRectangleLinesEx(r, w, c); }

void dl_rrect(Rectangle r, float rad, Color c)
{
    float m = fminf(r.width, r.height);
    DrawRectangleRounded(r, m > 0 ? clampf(2 * rad / m, 0, 1) : 0, 8, c);
}

void dl_rrect_lines(Rectangle r, float rad, float w, Color c)
{
    float m = fminf(r.width, r.height);
    DrawRectangleRoundedLinesEx(r, m > 0 ? clampf(2 * rad / m, 0, 1) : 0, 8, w, c);
}

void scissor_begin(Rectangle r)
{
    float s = g_scale;
    int x0 = (int)floorf(g_off.x + r.x * s), y0 = (int)floorf(g_off.y + r.y * s);
    int x1 = (int)ceilf(g_off.x + (r.x + r.width) * s), y1 = (int)ceilf(g_off.y + (r.y + r.height) * s);
    BeginScissorMode(x0, y0, x1 - x0, y1 - y0);
}

void scissor_end(void) { EndScissorMode(); }
