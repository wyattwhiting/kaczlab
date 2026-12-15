/* The header line, the A x = b graphic in the middle, and the tooltip for a hovered row. */
#include "app/app.h"

/* ------------------------------------------------------------------ drawing: header */
void fmt_k(char *out, size_t cap, long k)
{
    char raw[32], buf[64];
    snprintf(raw, sizeof raw, "%ld", k);
    int len = (int)strlen(raw), o = 0;
    for (int i = 0; i < len; i++) {
        if (i > 0 && (len - i) % 3 == 0) { memcpy(buf + o, "{,}", 3); o += 3; }
        buf[o++] = raw[i];
    }
    buf[o] = 0;
    snprintf(out, cap, "%s", buf);
}

static void draw_marker(int kind, Vector2 c, float r, Color col)
{
    if (kind == 0) dl_disc(c, r, col);
    else if (kind == 1) dl_diamond(c, r * 0.8f, col, BLANK, 0);
    else if (kind == 2) dl_triangle_up(c, r * 1.05f, col, BLANK, 0);
    else if (kind == 3) dl_rect((Rectangle){ c.x - r * 0.85f, c.y - r * 0.85f, 1.7f * r, 1.7f * r }, fade(col, 0.8f));
    else dl_line((Vector2){ c.x - r * 1.2f, c.y }, (Vector2){ c.x + r * 1.2f, c.y }, 2.5f * PT, col);
}

void draw_header(const Snap *st)
{
    text_draw("BORK", 23, 35, 19 * PT, T.text, FACE_BOLD, AL_LEFT, VA_CENTER);
    long k = (long)llround(st->k);
    double alpha = isfinite(S.last_alpha) ? S.last_alpha : sim_alpha_next(&S);
    double err = problem_err2(&P, st->xb) / P.xs2;
    char kk[64], an[64], en[64], buf[400];
    fmt_k(kk, sizeof kk, k);
    tex_num(an, sizeof an, alpha, 3);
    tex_num(en, sizeof en, err, 2);
    snprintf(buf, sizeof buf, "$k = %s\\qquad \\alpha_k = %s\\qquad \\|x_k - x^*\\|_2^2 \\,/\\, \\|x^*\\|_2^2 = %s$", kk, an, en);
    float status_w = text_draw(buf, 144, 35, 17 * PT, T.text, FACE_MATH, AL_LEFT, VA_CENTER);
    /* legend, right-aligned */
    struct { int kind; Color c; const char *t; } it[8];
    int ni = 0;
    it[ni++] = (typeof(it[0])){ 0, T.bork, "BORK $x_k$" };
    if (show.rk) it[ni++] = (typeof(it[0])){ 1, T.rk, "RK $x_k^{\\mathrm{RK}}$" };
    if (show.tark) it[ni++] = (typeof(it[0])){ 2, T.tark, "TARK $\\bar{x}_k$" };
    it[ni++] = (typeof(it[0])){ 0, T.opt, "$x^*,\\ Ax^*$" };
    it[ni++] = (typeof(it[0])){ 0, T.b, "$b$" };
    it[ni++] = (typeof(it[0])){ 3, T.res, "area $\\|b - Ax_k\\|_2^2$" };
    it[ni++] = (typeof(it[0])){ 4, T.row, "row $i_k$" };
    float em = 14 * PT, total = 0, ws[8];
    for (int i = 0; i < ni; i++) { ws[i] = text_width(it[i].t, em, FACE_SANS); total += 1.45f * em + ws[i] + (i ? 1.0f * em : 0); }
    float room = 1906 - (144 + status_w + 48);
    if (total > room) {                         /* shrink the legend rather than overlap the status */
        float f = fmaxf(0.72f, room / total);
        em *= f; total = 0;
        for (int i = 0; i < ni; i++) { ws[i] *= f; total += 1.45f * em + ws[i] + (i ? 1.0f * em : 0); }
    }
    float x = 1906 - total;
    for (int i = 0; i < ni; i++) {
        draw_marker(it[i].kind, (Vector2){ x + 0.55f * em, 35 }, 0.32f * em, it[i].c);
        text_draw(it[i].t, x + 1.45f * em, 35, em, T.muted, FACE_SANS, AL_LEFT, VA_CENTER);
        x += 1.45f * em + ws[i] + 1.0f * em;
    }
    /* side headings */
    char sub[200];
    text_draw("DOMAIN", 29, 106, 21 * PT, T.text, FACE_BOLD, AL_LEFT, VA_CENTER);
    snprintf(sub, sizeof sub, "$x \\in \\mathbb{R}^{%d}$   basis: right singular vectors $v_i$%s", P.n,
             P.dom_shown == P.n ? "" : "   (slowest shown)");
    text_draw(sub, 29, 140, 13 * PT, T.muted, FACE_SANS, AL_LEFT, VA_CENTER);
    text_draw("CODOMAIN", 1891, 106, 21 * PT, T.text, FACE_BOLD, AL_RIGHT, VA_CENTER);
    snprintf(sub, sizeof sub, "$b,\\ Ax \\in \\mathbb{R}^{%d}$   basis: $\\hat{r}$ and $u_i$%s", P.m,
             P.cod_shown == P.n + 1 ? "" : "   (largest shown)");
    text_draw(sub, 1891, 140, 13 * PT, T.muted, FACE_SANS, AL_RIGHT, VA_CENTER);
    if (cap_d[0]) text_draw(cap_d, 326, 92, 14 * PT, T.row, FACE_SANS, AL_LEFT, VA_CENTER);
    if (cap_c[0]) text_draw(cap_c, 1603, 92, 14 * PT, T.row, FACE_SANS, AL_RIGHT, VA_CENTER);
}

/* ------------------------------------------------------------------ drawing: A x = b */
static void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col)
{
    Vector2 v[4] = { a, b, c, d };
    dl_poly(v, 4, col);
}

static Color shade(Color c, float f) { return (Color){ (unsigned char)(c.r * f), (unsigned char)(c.g * f), (unsigned char)(c.b * f), c.a }; }

/* a column of cells with a uniform depth (x and b) */
static void draw_column(float x, float y, float w, int cnt, float ch, float depth, Color (*colf)(int, void *),
                        void *ud, bool seps, float outline)
{
    float ox = -L.cphi * depth, oy = -L.sphi * depth;
    Color c0 = colf(0, ud);
    /* left face as one strip per cell (bottom to top), then the top face of the first cell */
    for (int i = cnt - 1; i >= 0; i--) {
        float y0 = y + i * ch, y1 = y0 + ch;
        Color c = colf(i, ud);
        quad((Vector2){ x, y0 }, (Vector2){ x, y1 }, (Vector2){ x + ox, y1 + oy }, (Vector2){ x + ox, y0 + oy }, shade(c, 0.55f));
    }
    quad((Vector2){ x, y }, (Vector2){ x + w, y }, (Vector2){ x + w + ox, y + oy }, (Vector2){ x + ox, y + oy }, shade(c0, 0.75f));
    for (int i = 0; i < cnt; i++) dl_rect((Rectangle){ x, y + i * ch, w, ch + 0.5f }, colf(i, ud));
    if (seps) for (int i = 1; i < cnt; i++) dl_line((Vector2){ x, y + i * ch }, (Vector2){ x + w, y + i * ch }, 1.2f * PT, T.bg);
    if (outline > 0) {
        dl_rect_lines((Rectangle){ x, y, w, cnt * ch }, outline, T.text);
        dl_line((Vector2){ x, y }, (Vector2){ x + ox, y + oy }, outline * 0.5f, fade(T.text, 0.6f));
        dl_line((Vector2){ x + w, y }, (Vector2){ x + w + ox, y + oy }, outline * 0.5f, fade(T.text, 0.6f));
        dl_line((Vector2){ x + ox, y + oy }, (Vector2){ x + w + ox, y + oy }, outline * 0.5f, fade(T.text, 0.6f));
    }
}

static Color col_b(int i, void *ud)
{
    (void)ud;
    Color c = value_color((float)(P.b[i] / P.vb));
    return hover_row >= 0 && i != hover_row ? fade(c, 0.13f) : c;
}
static Color col_x(int i, void *ud)
{
    const Snap *st = ud;
    double d = fabs(st->xb[i] - P.x_star[i]);
    return heat_color((float)clampd(log10(fmax(d / P.tau, 1.0)) / 4.0, 0, 1));
}

void draw_system(const Snap *st)
{
    int n = P.n, m = P.m, hv = hover_row;
    float cw = L.cw, rh = L.rh, dx = -L.cphi, dy = -L.sphi;
    /* A: rows from the bottom up, so nearer (upper) rows cover the faces behind them. While a row
       is hovered the others turn nearly transparent, so its whole slab (its depth) shows. */
    for (int i = m - 1; i >= 0; i--) {
        float al = (hv >= 0 && i != hv) ? 0.13f : 1.0f;
        float y0 = L.ay0 + i * rh, y1 = y0 + rh;
        float d = (float)(L.dmax * P.rown[i] / P.rown_max), ox = dx * d, oy = dy * d;
        const double *a = P.A + (size_t)i * n;
        quad((Vector2){ L.ax0, y0 }, (Vector2){ L.ax0, y1 }, (Vector2){ L.ax0 + ox, y1 + oy },
             (Vector2){ L.ax0 + ox, y0 + oy }, fade(RGB(0x4d4d4d), al));
        if (rh >= 2.5f)
            dl_line((Vector2){ L.ax0, y1 }, (Vector2){ L.ax0 + ox, y1 + oy }, 0.9f, fade(RGB(0x333333), al));
        for (int j = 0; j < n; j++) {
            float x = L.ax0 + j * cw;
            Color c = value_color((float)(a[j] / P.vA));
            quad((Vector2){ x, y0 }, (Vector2){ x + cw, y0 }, (Vector2){ x + cw + ox, y0 + oy },
                 (Vector2){ x + ox, y0 + oy }, fade(mix(shade(c, 0.72f), T.grid, 0.25f), al));
        }
        for (int j = 0; j < n; j++)
            dl_rect((Rectangle){ L.ax0 + j * cw, y0, cw + 0.4f, rh + 0.4f }, fade(value_color((float)(a[j] / P.vA)), al));
    }
    if (show.planes)                    /* colour key: each row's hyperplane colour */
        for (int i = 0; i < m; i++)
            dl_rect((Rectangle){ L.ax0 + n * cw + 3, L.ay0 + i * rh, 4, rh + 0.3f },
                    hv >= 0 && i != hv ? fade(row_color(i), 0.25f) : row_color(i));
    /* x and b */
    float dd = 0.3f * cw;
    draw_column(L.xx, L.xy, cw, n, cw, dd, col_x, (void *)st, n <= 60, 2.4f * PT);
    draw_column(L.bx, L.ay0, cw, m, rh, dd, col_b, NULL, false, 0);
    text_draw("$=$", L.eqx, L.xy + n * cw * 0.5f, 26 * PT, T.muted, FACE_MATH, AL_CENTER, VA_CENTER);
    /* labels */
    text_draw("$A$", L.ax0 + n * cw * 0.5f - L.dmax * L.cphi * 0.5f, L.ay0 - L.dmax * L.sphi - 6, 20 * PT, T.text,
              FACE_MATH, AL_CENTER, VA_BOTTOM);
    text_draw("$x_k$", L.xx + cw * 0.5f, L.xy - dd * L.sphi - 6, 24 * PT, T.text, FACE_MATH, AL_CENTER, VA_BOTTOM);
    text_draw("$b$", L.bx + cw * 0.5f, L.ay0 - dd * L.sphi - 6, 20 * PT, T.text, FACE_MATH, AL_CENTER, VA_BOTTOM);
    char buf[200];
    snprintf(buf, sizeof buf, "row depth $\\propto \\|a_i\\|_2$ (hover a row)      $\\kappa(A) = %.3g$", P.kappa_A);
    text_draw_fit(buf, (L.sx0 + L.sx1) / 2, L.bottom + 10, L.sx1 - L.sx0 + 40, 13 * PT, T.muted, FACE_SANS,
                  AL_CENTER, VA_TOP);
    /* the hovered row, outlined in its own colour */
    if (hv >= 0) {
        Color c = row_color(hv);
        float y0 = L.ay0 + hv * rh, y1 = y0 + rh, w = 1.6f * PT;
        float d = (float)(L.dmax * P.rown[hv] / P.rown_max), ox = dx * d, oy = dy * d;
        Vector2 lf[4] = { { L.ax0, y0 }, { L.ax0, y1 }, { L.ax0 + ox, y1 + oy }, { L.ax0 + ox, y0 + oy } };
        Vector2 tp[4] = { { L.ax0, y0 }, { L.ax0 + n * cw, y0 }, { L.ax0 + n * cw + ox, y0 + oy }, { L.ax0 + ox, y0 + oy } };
        dl_poly_outline(lf, 4, w, c);
        dl_poly_outline(tp, 4, w, c);
        dl_rect_lines((Rectangle){ L.ax0 - w * 0.5f, y0 - w * 0.5f, n * cw + w, rh + w }, w, c);
        dl_rect_lines((Rectangle){ L.bx - w * 0.5f, y0 - w * 0.5f, cw + w, rh + w }, w, c);
    }
    /* highlighted row */
    int i = st->i;
    if (i >= 0) {
        float y0 = L.ay0 + i * rh, y1 = y0 + rh;
        float d = (float)(L.dmax * P.rown[i] / P.rown_max), ox = dx * d, oy = dy * d, w = 2.2f * PT;
        float ha = hv >= 0 && hv != i ? 0.5f : 1.0f;
        Vector2 lf[4] = { { L.ax0, y0 }, { L.ax0, y1 }, { L.ax0 + ox, y1 + oy }, { L.ax0 + ox, y0 + oy } };
        dl_poly(lf, 4, fade(T.row, 0.35f * ha));
        dl_poly_outline(lf, 4, w * 0.6f, fade(T.row, ha));
        Vector2 tp[4] = { { L.ax0, y0 }, { L.ax0 + n * cw, y0 }, { L.ax0 + n * cw + ox, y0 + oy }, { L.ax0 + ox, y0 + oy } };
        dl_poly_outline(tp, 4, w * 0.6f, fade(T.row, ha));
        dl_rect_lines((Rectangle){ L.ax0 - w * 0.5f, y0 - w * 0.5f, n * cw + w, rh + w }, w, fade(T.row, ha));
        dl_rect_lines((Rectangle){ L.bx - w * 0.5f, y0 - w * 0.5f, cw + w, rh + w }, w, fade(T.row, ha));
        snprintf(buf, sizeof buf, "$\\leftarrow\\ i_k = %d$", i + 1);
        text_draw(buf, L.bx + cw + 8, y0 + rh * 0.5f, 15 * PT, fade(T.row, ha), FACE_MATH, AL_LEFT, VA_CENTER);
    }
    /* colour bar for the error of each entry of x_k */
    float mc = (L.sx0 + L.sx1) / 2, bw = 192, by = 84, bh = 14;
    for (int s = 0; s < 96; s++)
        dl_rect((Rectangle){ mc - bw / 2 + s * bw / 96, by, bw / 96 + 0.6f, bh }, heat_color(s / 95.0f));
    text_draw("error of each entry of $x_k$", mc, by - 4, 12 * PT, T.muted, FACE_SANS, AL_CENTER, VA_BOTTOM);
    text_draw("$\\leq\\tau$", mc - bw / 2 - 6, by + bh / 2, 13 * PT, T.muted, FACE_MATH, AL_RIGHT, VA_CENTER);
    text_draw("$10^{4}\\tau$", mc + bw / 2 + 6, by + bh / 2, 13 * PT, T.muted, FACE_MATH, AL_LEFT, VA_CENTER);
}

void draw_tooltip(void)
{
    if (hover_row < 0 || menu_open) return;
    int i = hover_row;
    double ax = 0;
    for (int j = 0; j < P.n; j++) ax += P.A[(size_t)i * P.n + j] * P.x_star[j];
    char l[4][128];
    snprintf(l[0], sizeof l[0], "row %d", i + 1);
    snprintf(l[1], sizeof l[1], "$\\|a_{%d}\\|_2 = %.3g$", i + 1, P.rown[i]);
    snprintf(l[2], sizeof l[2], "picked with $p = %.3g\\,$%%", 100.0 * P.n2[i] / P.fro2);
    snprintf(l[3], sizeof l[3], "residual $r^*_{%d} = %.3g$", i + 1, P.b[i] - ax);
    float fs = 12 * PT, lh = fs * 1.45f, w = 0;
    for (int k = 0; k < 4; k++) w = fmaxf(w, text_width(l[k], fs, FACE_SANS));
    Rectangle r = { mouse.x + 20, mouse.y + 16, w + 24, lh * 4 + 14 };
    if (r.x + r.width > REF_W - 6) r.x = mouse.x - 20 - r.width;
    if (r.y + r.height > CTRL_Y - 6) r.y = CTRL_Y - 6 - r.height;
    dl_rrect(r, 6, (Color){ 32, 32, 32, 240 });
    dl_rrect_lines(r, 6, 1.4f, row_color(i));
    for (int k = 0; k < 4; k++)
        text_draw(l[k], r.x + 12, r.y + 7 + lh * (k + 0.5f), fs, k == 0 ? row_color(i) : T.text, FACE_SANS, AL_LEFT, VA_CENTER);
}
