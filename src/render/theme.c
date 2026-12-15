/* Theme colours: the dark palette, colour scales and per-row hues. */
#include "render/theme.h"

Theme T;

static void __attribute__((constructor)) theme_init(void)
{
    T.bg = RGB(0x1e1e1e);  T.panel = RGB(0x272727);  T.grid = RGB(0x3b3b3b);  T.grid3 = RGB(0x343434);
    T.axis = RGB(0x6e6e6e); T.text = RGB(0xf0f0f0);  T.muted = RGB(0xb0b0b0);  T.bork = RGB(0x4fa3ff);
    T.rk = RGB(0xff9f43);   T.tark = RGB(0xb48cff);  T.opt = RGB(0x3fd68b);    T.b = RGB(0xf2f2f2);
    T.res = RGB(0xff5b5b);  T.row = RGB(0xffd43b);   T.scale = RGB(0x4a4a4a);  T.scale_txt = RGB(0x8a8a8a);
    T.frame = RGB(0x8c8c8c); T.gmajor = RGB(0x4e4e4e); T.gminor = RGB(0x393939);
    T.button = RGB(0x2e2e2e); T.button_hi = RGB(0x3a3a3a); T.button_on = RGB(0x3a3a3a);
    T.button_off = RGB(0x262626); T.play_on = RGB(0x33475e);
}

Color fade(Color c, float a)
{
    c.a = (unsigned char)clampf(c.a * a, 0.0f, 255.0f);
    return c;
}

Color mix(Color a, Color b, float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                    (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}

static Color ramp(const unsigned *hex, int n, float u)
{
    u = clampf(u, 0.0f, 1.0f) * (n - 1);
    int i = (int)u;
    if (i >= n - 1) return RGB(hex[n - 1]);
    return mix(RGB(hex[i]), RGB(hex[i + 1]), u - i);
}

Color heat_color(float u)
{
    static const unsigned H[] = { 0x3fd68b, 0xb9e34f, 0xffd43b, 0xff9f43, 0xff5b5b, 0xff4fb0 };
    return ramp(H, 6, u);
}

Color value_color(float v)
{
    static const unsigned H[] = { 0x4fa3ff, 0x2a2a2a, 0xff9f43 };
    return ramp(H, 3, 0.5f + 0.5f * v);
}

Color row_color(int i)
{
    /* golden-angle hues, soft but distinct on the dark background */
    double h = fmod(0.13 + i * 0.6180339887, 1.0) * 6.0, s = 0.55, v = 0.98;
    int k = (int)h;
    double f = h - k, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f)), r, g, b;
    switch (k % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return (Color){ (unsigned char)(r * 255), (unsigned char)(g * 255), (unsigned char)(b * 255), 255 };
}
