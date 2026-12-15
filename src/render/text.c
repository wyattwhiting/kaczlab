/* Text: embedded Latin Modern Math (TeX look) and DejaVu Sans, rasterised with stb_truetype into
   per-size glyph atlases, plus a small TeX subset for math ($...$): italic letters and Greek,
   sub- and superscripts, \|, \hat, \bar, \mathrm, \mathbb, operators with TeX spacing. */
#include "render/text.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "external/stb_truetype.h"

#define INCBIN(name, file)                                                                    \
    __asm__(".section .rodata\n.global " #name "\n.balign 16\n" #name ":\n.incbin \"" file   \
            "\"\n.global " #name "_end\n" #name "_end:\n.byte 0\n.previous\n");             \
    extern const unsigned char name[], name##_end[];
INCBIN(font_math, FONT_DIR "/lmmath.otf")
INCBIN(font_sans, FONT_DIR "/sans.ttf")
INCBIN(font_bold, FONT_DIR "/bold.ttf")

float g_scale = 1.0f;
Vector2 g_off = { 0, 0 };

typedef struct { int cp, gi; float adv, bx0, by0, bx1, by1; } GMet;   /* em units, y up */
typedef struct { stbtt_fontinfo fi; float em; GMet *m; int nm; } Face;
static Face faces[NFACES];

typedef struct { int cp; float x0, y0, w, h; Rectangle src; } AGl;   /* px, y down from baseline */
typedef struct { int face, px; Texture2D tex; AGl *g; int ng; unsigned used; } Atlas;
#define MAXATLAS 48
static Atlas atlases[MAXATLAS];
static int natl;
static unsigned tick_no;

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static void face_init(int f, const unsigned char *data, const int *ranges)
{
    Face *F = &faces[f];
    stbtt_InitFont(&F->fi, data, stbtt_GetFontOffsetForIndex(data, 0));
    F->em = stbtt_ScaleForMappingEmToPixels(&F->fi, 1.0f);
    int cap = 0;
    for (int r = 0; ranges[r]; r += 2) cap += ranges[r + 1] - ranges[r] + 1;
    F->m = calloc(cap, sizeof(GMet));
    F->nm = 0;
    for (int r = 0; ranges[r]; r += 2)
        for (int cp = ranges[r]; cp <= ranges[r + 1]; cp++) {
            int gi = stbtt_FindGlyphIndex(&F->fi, cp);
            if (!gi && cp != 32) continue;
            GMet *g = &F->m[F->nm++];
            int adv, lsb, x0, y0, x1, y1;
            stbtt_GetGlyphHMetrics(&F->fi, gi, &adv, &lsb);
            if (!stbtt_GetGlyphBox(&F->fi, gi, &x0, &y0, &x1, &y1)) x0 = y0 = x1 = y1 = 0;
            g->cp = cp; g->gi = gi; g->adv = adv * F->em;
            g->bx0 = x0 * F->em; g->by0 = y0 * F->em; g->bx1 = x1 * F->em; g->by1 = y1 * F->em;
        }
    qsort(F->m, F->nm, sizeof(GMet), cmp_int);
}

static const GMet *met(int f, int cp)
{
    Face *F = &faces[f];
    int lo = 0, hi = F->nm - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (F->m[mid].cp == cp) return &F->m[mid];
        if (F->m[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

void text_init(void)
{
    static const int MATH[] = { 0x20, 0x7e, 0xa0, 0xa0, 0xaf, 0xaf, 0xb1, 0xb1, 0xb7, 0xb7, 0xd7, 0xd7,
        0x2c6, 0x2c6, 0x391, 0x3a9, 0x3b1, 0x3c9, 0x2016, 0x2016, 0x2020, 0x2020, 0x2026, 0x2026,
        0x2032, 0x2032, 0x210e, 0x210e, 0x2113, 0x2113, 0x211d, 0x211d, 0x2190, 0x2193, 0x2208, 0x2208,
        0x2212, 0x2212, 0x2217, 0x2217, 0x221d, 0x221e, 0x2223, 0x2223, 0x2225, 0x2225, 0x223c, 0x223c,
        0x2248, 0x2248, 0x2261, 0x2261, 0x2264, 0x2265, 0x22a4, 0x22a4, 0x22c5, 0x22c5,
        0x1d434, 0x1d467, 0x1d53c, 0x1d53c, 0x1d6e2, 0x1d71b, 0 };
    static const int SANS[] = { 0x20, 0x7e, 0xb7, 0xb7, 0xd7, 0xd7, 0x2013, 0x2014, 0x2022, 0x2022,
        0x2026, 0x2026, 0x2190, 0x2193, 0x2212, 0x2212, 0x2264, 0x2264, 0x25b2, 0x25b2, 0x25b4, 0x25b4,
        0x25bc, 0x25bc, 0x25be, 0x25be, 0x2713, 0x2713, 0 };
    face_init(FACE_MATH, font_math, MATH);
    face_init(FACE_SANS, font_sans, SANS);
    face_init(FACE_BOLD, font_bold, SANS);
}

void text_set_scale(float s, Vector2 off) { g_scale = s; g_off = off; }

static Atlas *atlas_get(int f, int px)
{
    tick_no++;
    for (int i = 0; i < natl; i++)
        if (atlases[i].face == f && atlases[i].px == px) { atlases[i].used = tick_no; return &atlases[i]; }
    Atlas *A;
    if (natl < MAXATLAS) A = &atlases[natl++];
    else {                                           /* evict the least recently used */
        A = &atlases[0];
        for (int i = 1; i < natl; i++) if (atlases[i].used < A->used) A = &atlases[i];
        UnloadTexture(A->tex);
        free(A->g);
    }
    Face *F = &faces[f];
    float scale = stbtt_ScaleForMappingEmToPixels(&F->fi, (float)px);
    A->face = f; A->px = px; A->used = tick_no;
    A->g = calloc(F->nm, sizeof(AGl));
    A->ng = F->nm;
    int W = px <= 24 ? 512 : (px <= 56 ? 1024 : 2048);
    int pad = 2, x = pad, y = pad, rowh = 0;
    int (*box)[4] = malloc(sizeof(int[4]) * F->nm);
    for (int i = 0; i < F->nm; i++) {
        stbtt_GetGlyphBitmapBox(&F->fi, F->m[i].gi, scale, scale, &box[i][0], &box[i][1], &box[i][2], &box[i][3]);
        int w = box[i][2] - box[i][0], h = box[i][3] - box[i][1];
        if (x + w + pad > W) { x = pad; y += rowh + pad; rowh = 0; }
        A->g[i].cp = F->m[i].cp;
        A->g[i].x0 = (float)box[i][0]; A->g[i].y0 = (float)box[i][1];
        A->g[i].w = (float)w; A->g[i].h = (float)h;
        A->g[i].src = (Rectangle){ (float)x, (float)y, (float)w, (float)h };
        x += w + pad;
        if (h > rowh) rowh = h;
    }
    int H = 16;
    while (H < y + rowh + pad) H *= 2;
    unsigned char *gray = calloc((size_t)W * H, 1);
    for (int i = 0; i < F->nm; i++) {
        AGl *g = &A->g[i];
        if (g->w <= 0 || g->h <= 0) continue;
        stbtt_MakeGlyphBitmap(&F->fi, gray + (size_t)g->src.y * W + (size_t)g->src.x, (int)g->w, (int)g->h, W,
                              scale, scale, F->m[i].gi);
    }
    unsigned char *ga = malloc((size_t)W * H * 2);
    unsigned char lut[256];
    for (int v = 0; v < 256; v++) lut[v] = (unsigned char)(255.0 * pow(v / 255.0, 0.80) + 0.5);  /* a touch bolder */
    for (size_t i = 0; i < (size_t)W * H; i++) { ga[2 * i] = 255; ga[2 * i + 1] = lut[gray[i]]; }
    Image img = { ga, W, H, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA };
    A->tex = LoadTextureFromImage(img);
    SetTextureFilter(A->tex, TEXTURE_FILTER_BILINEAR);
    free(ga); free(gray); free(box);
    return A;
}

static const AGl *agl(const Atlas *A, int cp)
{
    int lo = 0, hi = A->ng - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (A->g[mid].cp == cp) return &A->g[mid];
        if (A->g[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* ------------------------------------------------------------------ layout */
typedef struct { short face; int cp; float x, y, sz; } LG;     /* em; y down = baseline offset */
typedef struct { float x0, y0, x1, y1; } LR;
typedef struct { LG g[320]; int ng; LR r[16]; int nr; float w, asc, desc; } Lay;

enum { C_ORD, C_BIN, C_REL, C_PUN, C_OPEN, C_CLOSE, C_NONE };

typedef struct { const char *s; int pos; Lay *L; } Ps;

static int utf8(const char *s, int *pos)
{
    const unsigned char *u = (const unsigned char *)s + *pos;
    int c = u[0], n = 1;
    if (c >= 0xf0) { c = ((u[0] & 7) << 18) | ((u[1] & 63) << 12) | ((u[2] & 63) << 6) | (u[3] & 63); n = 4; }
    else if (c >= 0xe0) { c = ((u[0] & 15) << 12) | ((u[1] & 63) << 6) | (u[2] & 63); n = 3; }
    else if (c >= 0xc0) { c = ((u[0] & 31) << 6) | (u[1] & 63); n = 2; }
    *pos += n;
    return c;
}

static float put(Lay *L, int f, int cp, float x, float y, float sz)
{
    const GMet *m = met(f, cp);
    if (!m && f != FACE_MATH) { f = FACE_MATH; m = met(f, cp); }
    if (!m) return 0.5f * sz;
    if (L->ng < (int)(sizeof L->g / sizeof L->g[0]) && cp != 32) {
        LG *g = &L->g[L->ng++];
        g->face = (short)f; g->cp = cp; g->x = x; g->y = y; g->sz = sz;
    }
    return m->adv * sz;
}

static const struct { const char *name; int cp, cls; } CMDS[] = {
    { "alpha", 0x1d6fc, C_ORD }, { "beta", 0x1d6fd, C_ORD }, { "gamma", 0x1d6fe, C_ORD },
    { "delta", 0x1d6ff, C_ORD }, { "epsilon", 0x1d716, C_ORD }, { "varepsilon", 0x1d700, C_ORD },
    { "zeta", 0x1d701, C_ORD }, { "eta", 0x1d702, C_ORD }, { "theta", 0x1d703, C_ORD },
    { "kappa", 0x1d705, C_ORD }, { "lambda", 0x1d706, C_ORD }, { "mu", 0x1d707, C_ORD },
    { "nu", 0x1d708, C_ORD }, { "xi", 0x1d709, C_ORD }, { "pi", 0x1d70b, C_ORD }, { "rho", 0x1d70c, C_ORD },
    { "sigma", 0x1d70e, C_ORD }, { "tau", 0x1d70f, C_ORD }, { "phi", 0x1d719, C_ORD },
    { "varphi", 0x1d711, C_ORD }, { "chi", 0x1d712, C_ORD }, { "psi", 0x1d713, C_ORD },
    { "omega", 0x1d714, C_ORD }, { "Gamma", 0x393, C_ORD }, { "Delta", 0x394, C_ORD },
    { "Lambda", 0x39b, C_ORD }, { "Sigma", 0x3a3, C_ORD }, { "Phi", 0x3a6, C_ORD }, { "Omega", 0x3a9, C_ORD },
    { "|", 0x2016, C_ORD }, { "top", 0x22a4, C_ORD }, { "dagger", 0x2020, C_ORD }, { "ell", 0x2113, C_ORD },
    { "infty", 0x221e, C_ORD }, { "ldots", 0x2026, C_ORD }, { "prime", 0x2032, C_ORD },
    { "times", 0xd7, C_BIN }, { "cdot", 0x22c5, C_BIN }, { "pm", 0xb1, C_BIN },
    { "leq", 0x2264, C_REL }, { "le", 0x2264, C_REL }, { "geq", 0x2265, C_REL }, { "ge", 0x2265, C_REL },
    { "in", 0x2208, C_REL }, { "approx", 0x2248, C_REL }, { "sim", 0x223c, C_REL },
    { "propto", 0x221d, C_REL }, { "equiv", 0x2261, C_REL }, { "leftarrow", 0x2190, C_REL },
    { "rightarrow", 0x2192, C_REL }, { "to", 0x2192, C_REL }, { "uparrow", 0x2191, C_REL },
};

static int read_cmd(Ps *p, char *name, int cap)
{
    /* at '\\': read a command name (letters) or a single symbol */
    p->pos++;
    int n = 0;
    char c = p->s[p->pos];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        while (((c = p->s[p->pos]) >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            if (n < cap - 1) name[n++] = c;
            p->pos++;
        }
    } else if (c) { name[n++] = c; p->pos++; }
    name[n] = 0;
    return n;
}

static int classify(const Ps *p)
{
    char c = p->s[p->pos];
    switch (c) {
    case '+': case '-': return C_BIN;
    case '=': case '<': case '>': return C_REL;
    case ',': case ';': return C_PUN;
    case '(': case '[': return C_OPEN;
    case ')': case ']': return C_CLOSE;
    case '\\': {
        Ps q = *p;
        char name[24];
        read_cmd(&q, name, sizeof name);
        for (size_t i = 0; i < sizeof CMDS / sizeof CMDS[0]; i++)
            if (!strcmp(name, CMDS[i].name)) return CMDS[i].cls;
        return C_ORD;
    }
    default: return C_ORD;
    }
}

static float m_list(Ps *p, float x, float y, float sz, int upright, float *top);

static int math_letter(int c, int upright)
{
    if (upright) return c;
    if (c >= 'A' && c <= 'Z') return 0x1d434 + (c - 'A');
    if (c >= 'a' && c <= 'z') return c == 'h' ? 0x210e : 0x1d44e + (c - 'a');
    return c;
}

static void bump_top(Lay *L, int from, float *top, float y)
{
    for (int i = from; i < L->ng; i++) {
        const GMet *m = met(L->g[i].face, L->g[i].cp);
        if (m) { float t = m->by1 * L->g[i].sz - (L->g[i].y - y); if (t > *top) *top = t; }
    }
}

/* One atom: a character, a command (with its argument) or a {group}. Returns the advance. */
static float m_atom(Ps *p, float x, float y, float sz, int upright, int *italic, float *top)
{
    Lay *L = p->L;
    int g0 = L->ng;
    float adv = 0;
    *italic = 0;
    char c = p->s[p->pos];
    if (c == '{') {
        p->pos++;
        adv = m_list(p, x, y, sz, upright, top);
        if (p->s[p->pos] == '}') p->pos++;
        return adv;
    }
    if (c == '\\') {
        char name[24];
        read_cmd(p, name, sizeof name);
        if (!strcmp(name, ",")) return 3.0f / 18 * sz;
        if (!strcmp(name, ";")) return 5.0f / 18 * sz;
        if (!strcmp(name, ":")) return 4.0f / 18 * sz;
        if (!strcmp(name, "!")) return -3.0f / 18 * sz;
        if (!strcmp(name, " ")) return 0.333f * sz;
        if (!strcmp(name, "quad")) return 1.0f * sz;
        if (!strcmp(name, "qquad")) return 2.0f * sz;
        if (!strcmp(name, "$")) return put(L, FACE_MATH, '$', x, y, sz);
        if (!strcmp(name, "{")) return put(L, FACE_MATH, '{', x, y, sz);
        if (!strcmp(name, "}")) return put(L, FACE_MATH, '}', x, y, sz);
        if (!strcmp(name, "mathrm") || !strcmp(name, "text") || !strcmp(name, "operatorname")) {
            while (p->s[p->pos] == ' ') p->pos++;
            int it;
            return m_atom(p, x, y, sz, 1, &it, top);
        }
        if (!strcmp(name, "mathbb")) {
            while (p->s[p->pos] == ' ') p->pos++;
            int br = p->s[p->pos] == '{';
            if (br) p->pos++;
            char ch = p->s[p->pos++];
            if (br && p->s[p->pos] == '}') p->pos++;
            int cp = ch == 'R' ? 0x211d : (ch == 'E' ? 0x1d53c : ch);
            adv = put(L, FACE_MATH, cp, x, y, sz);
            bump_top(L, g0, top, y);
            return adv;
        }
        if (!strcmp(name, "hat") || !strcmp(name, "bar")) {
            int it;
            float t2 = -1e9f;
            while (p->s[p->pos] == ' ') p->pos++;
            adv = m_atom(p, x, y, sz, upright, &it, &t2);
            if (t2 < -1e8f) t2 = 0.43f * sz;
            float skew = it ? 0.06f * sz : 0;
            if (name[0] == 'h') {
                const GMet *hm = met(FACE_MATH, 0x2c6);
                float hw = hm ? (hm->bx0 + hm->bx1) * 0.5f * sz : 0.25f * sz;
                float lift = fmaxf(0.0f, t2 - 0.45f * sz);       /* the accent sits on x-height */
                put(L, FACE_MATH, 0x2c6, x + adv * 0.5f + skew - hw, y - lift, sz);
                if (0.69f * sz + lift > *top) *top = 0.69f * sz + lift;
            } else if (L->nr < 16) {
                L->r[L->nr++] = (LR){ x + 0.06f * sz + skew, y - t2 - 0.12f * sz, x + adv + skew, y - t2 - 0.08f * sz };
                if (t2 + 0.12f * sz > *top) *top = t2 + 0.12f * sz;
            }
            if (t2 > *top) *top = t2;
            *italic = it;
            return adv;
        }
        static const char *FN[] = { "max", "min", "log", "ln", "exp", "sin", "cos", "arg", "deg" };
        for (size_t i = 0; i < sizeof FN / sizeof FN[0]; i++)
            if (!strcmp(name, FN[i])) {
                for (const char *q = FN[i]; *q; q++) adv += put(L, FACE_MATH, *q, x + adv, y, sz);
                bump_top(L, g0, top, y);
                return adv;
            }
        for (size_t i = 0; i < sizeof CMDS / sizeof CMDS[0]; i++)
            if (!strcmp(name, CMDS[i].name)) {
                adv = put(L, FACE_MATH, CMDS[i].cp, x, y, sz);
                *italic = CMDS[i].cp >= 0x1d6e2;
                bump_top(L, g0, top, y);
                return adv;
            }
        return 0;   /* unknown command: ignore */
    }
    int cp = utf8(p->s, &p->pos);
    if (cp == ' ') return upright ? 0.333f * sz : 0;
    if (cp == '-') cp = 0x2212;
    else if (cp == '*') cp = 0x2217;
    else if (cp == '\'') cp = 0x2032;
    int mc = math_letter(cp, upright);
    *italic = mc != cp;
    adv = put(L, FACE_MATH, mc, x, y, sz);
    bump_top(L, g0, top, y);
    return adv;
}

static float m_list(Ps *p, float x0, float y, float sz, int upright, float *top)
{
    float x = x0;
    int prev = C_NONE;
    for (;;) {
        char c = p->s[p->pos];
        if (!c || c == '}' || c == '$') break;
        if (c == ' ' && !upright) { p->pos++; continue; }
        int cls = classify(p);
        if (cls == C_BIN && (prev == C_NONE || prev == C_BIN || prev == C_REL || prev == C_PUN || prev == C_OPEN))
            cls = C_ORD;
        if (sz > 0.9f && prev != C_NONE) {
            if (cls == C_REL || (prev == C_REL && cls != C_PUN && cls != C_CLOSE)) x += 5.0f / 18 * sz;
            else if (cls == C_BIN || prev == C_BIN) x += 4.0f / 18 * sz;
            else if (prev == C_PUN) x += 3.0f / 18 * sz;
        }
        int italic = 0, tall = 0;
        float atop = -1e9f;
        int g0 = p->L->ng;
        float adv = m_atom(p, x, y, sz, upright, &italic, &atop);
        for (int i = g0; i < p->L->ng; i++) if (p->L->g[i].cp == 0x2016 || p->L->g[i].cp == ')') tall = 1;
        if (atop > *top) *top = atop;
        x += adv;
        /* scripts */
        float sub_w = 0, sup_w = 0;
        int has_sub = 0, has_sup = 0, sub0 = 0, sub1 = 0;
        for (int pass = 0; pass < 2; pass++) {
            char s = p->s[p->pos];
            if (s != '_' && s != '^') break;
            p->pos++;
            float ssz = sz > 0.8f ? sz * 0.7f : sz * 0.72f;
            int it2;
            float t2 = -1e9f;
            if (s == '_') {
                has_sub = 1;
                float dy = (tall ? 0.30f : 0.18f) * sz;
                sub0 = p->L->ng;
                sub_w = m_atom(p, x, y + dy, ssz, upright, &it2, &t2);
                sub1 = p->L->ng;
            } else {
                has_sup = 1;
                float dy = (tall ? 0.50f : 0.40f) * sz;
                float ic = italic ? 0.05f * sz : 0;
                sup_w = m_atom(p, x + ic, y - dy, ssz, upright, &it2, &t2) + ic;
                if (t2 > -1e8f && t2 + dy > *top) *top = t2 + dy;
            }
        }
        if (has_sub && has_sup)            /* subscript a little lower under a superscript */
            for (int i = sub0; i < sub1; i++) p->L->g[i].y += 0.06f * sz;
        x += fmaxf(sub_w, sup_w);
        if (has_sub || has_sup) cls = C_ORD;
        prev = cls == C_OPEN ? C_OPEN : cls;
    }
    return x - x0;
}

static void layout(Lay *L, const char *s, int face)
{
    L->ng = L->nr = 0;
    Ps p = { s, 0, L };
    float x = 0, top = -1e9f;
    while (s[p.pos]) {
        if (s[p.pos] == '$') {
            p.pos++;
            x += m_list(&p, x, 0, 1.0f, 0, &top);
            if (s[p.pos] == '$') p.pos++;
            else if (s[p.pos] == '}') p.pos++;   /* stray brace */
            continue;
        }
        int cp = utf8(s, &p.pos);
        x += put(L, face, cp, x, 0, 1.0f);
    }
    L->w = x;
    L->asc = 0; L->desc = 0;
    for (int i = 0; i < L->ng; i++) {
        const GMet *m = met(L->g[i].face, L->g[i].cp);
        if (!m) continue;
        float t = m->by1 * L->g[i].sz - L->g[i].y, d = L->g[i].y - m->by0 * L->g[i].sz;
        if (t > L->asc) L->asc = t;
        if (d > L->desc) L->desc = d;
    }
    for (int i = 0; i < L->nr; i++) if (-L->r[i].y0 > L->asc) L->asc = -L->r[i].y0;
    if (L->ng == 0) { L->asc = 0.7f; L->desc = 0.2f; }
}

static Lay g_lay;

void text_extent(const char *s, float size, int face, float *w, float *asc, float *desc)
{
    layout(&g_lay, s, face);
    if (w) *w = g_lay.w * size;
    if (asc) *asc = g_lay.asc * size;
    if (desc) *desc = g_lay.desc * size;
}

float text_width(const char *s, float size, int face)
{
    layout(&g_lay, s, face);
    return g_lay.w * size;
}

static float draw_lay(const Lay *L, float x, float y, float size, Color c, int ha, int va, float deg)
{
    float w = L->w * size;
    float ox = ha == AL_CENTER ? -w * 0.5f : (ha == AL_RIGHT ? -w : 0);
    float oy = 0;
    if (va == VA_CENTER) oy = (L->asc - L->desc) * 0.5f * size;
    else if (va == VA_TOP) oy = L->asc * size;
    else if (va == VA_BOTTOM) oy = -L->desc * size;
    bool rot = deg != 0.0f;
    float s = g_scale;
    if (rot) {
        rlPushMatrix();
        rlTranslatef(x, y, 0);
        rlRotatef(deg, 0, 0, 1);
        x = 0; y = 0;
    }
    float bx = x + ox, by = y + oy;
    if (!rot) {               /* snap the baseline and start to whole screen pixels */
        bx = (roundf(g_off.x + bx * s) - g_off.x) / s;
        by = (roundf(g_off.y + by * s) - g_off.y) / s;
    }
    for (int i = 0; i < L->ng; i++) {
        const LG *g = &L->g[i];
        int px = (int)lroundf(size * g->sz * s);
        if (px < 3) continue;
        Atlas *A = atlas_get(g->face, px);
        const AGl *a = agl(A, g->cp);
        if (!a || a->w <= 0) continue;
        float gx = bx + g->x * size, gy = by + g->y * size;
        if (!rot) {
            gx = (roundf(g_off.x + gx * s) - g_off.x) / s;
            gy = (roundf(g_off.y + gy * s) - g_off.y) / s;
        }
        Rectangle dst = { gx + a->x0 / s, gy + a->y0 / s, a->w / s, a->h / s };
        DrawTexturePro(A->tex, a->src, dst, (Vector2){ 0, 0 }, 0, c);
    }
    for (int i = 0; i < L->nr; i++) {
        const LR *r = &L->r[i];
        DrawRectangleRec((Rectangle){ bx + r->x0 * size, by + r->y0 * size, (r->x1 - r->x0) * size,
                                      fmaxf((r->y1 - r->y0) * size, 1.0f / s) }, c);
    }
    if (rot) rlPopMatrix();
    return w;
}

float text_draw(const char *s, float x, float y, float size, Color c, int face, int ha, int va)
{
    layout(&g_lay, s, face);
    return draw_lay(&g_lay, x, y, size, c, ha, va, 0.0f);
}

float text_draw_rot(const char *s, float x, float y, float size, Color c, int face, int ha, int va, float deg)
{
    layout(&g_lay, s, face);
    return draw_lay(&g_lay, x, y, size, c, ha, va, deg);
}

float text_draw_fit(const char *s, float x, float y, float maxw, float size, Color c, int face, int ha, int va)
{
    float w = text_width(s, size, face);
    if (w > maxw) {
        float f = fmaxf(maxw / w, strchr(s, '$') ? 0.55f : 0.74f);
        size *= f;
        w *= f;
    }
    if (w <= maxw + 0.5f || strchr(s, '$')) return text_draw(s, x, y, size, c, face, ha, va);
    char buf[256];
    size_t n = strlen(s);
    if (n > 200) n = 200;
    memcpy(buf, s, n);
    while (n > 0) {
        do { n--; } while (n > 0 && ((unsigned char)buf[n] & 0xc0) == 0x80);   /* drop one UTF-8 char */
        while (n > 0 && buf[n - 1] == ' ') n--;
        memcpy(buf + n, "\xe2\x80\xa6", 4);                                    /* ellipsis */
        if (text_width(buf, size, face) <= maxw) break;
    }
    return text_draw(buf, x, y, size, c, face, ha, va);
}

void tex_num(char *out, size_t cap, double v, int sig)
{
    if (v == 0 || !isfinite(v)) { snprintf(out, cap, "0"); return; }
    if (fabs(v) >= 1e-2 && fabs(v) < 1e4) { snprintf(out, cap, "%.*g", sig, v); return; }
    int e = (int)floor(log10(fabs(v)));
    double mnt = v / pow(10.0, e);
    if (fabs(mnt) >= 9.995 && sig <= 3) { mnt /= 10; e += 1; }
    snprintf(out, cap, "%.*f\\times10^{%d}", sig - 1, mnt, e);
}
