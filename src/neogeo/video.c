/* LSPC: VRAM, registers, palette and per-line drawing of sprites and the fix layer.
 *
 * VRAM (words):
 *   0000-6FFF  SCB1: 64 words per sprite (32 tiles: low code, attributes)
 *   7000-74FF  fix layer: 40 columns x 32 rows, column-major; palette in bits 15-12
 *   8000-81FF  SCB2: shrink (bits 11-8 horizontal, 7-0 vertical)
 *   8200-83FF  SCB3: Y (bits 15-7), chained (bit 6), height in tiles (bits 5-0)
 *   8400-85FF  SCB4: X (bits 15-7)
 *   8600-86FF  per-line sprite lists (written by the LSPC itself, even/odd)
 *
 * Timing: at the start of each line the previous one is drawn (with the VRAM and palette of
 * that moment) and the sprite list of the current one is built: up to 96 of the 381 sprites.
 *
 * The graphics are read directly in DotEmu's unpacked format (4 bpp in rows,
 * low nibble = left pixel), bit-for-bit equivalent to the C ROMs (docs/ROM_MAP.md).
 */
#include <time.h>
#include <stdlib.h>
#include "neogeo.h"

#include <string.h>

#define MAX_SPRITES 381
#define MAX_PER_LINE 96

/* Horizontal shrink: which tile columns are drawn for each value (hardware). */
static const uint16_t ZOOM_X[16] = {
    0x0080, 0x0880, 0x0888, 0x2888, 0x288a, 0x2a8a, 0x2aaa, 0xaaaa,
    0xaaea, 0xbaea, 0xbaeb, 0xbbeb, 0xbbef, 0xfbef, 0xfbff, 0xffff,
};

/* ------------------------------------------------------------------ palette */
/* DAC of each component: 5 resistors (3900, 2200, 1000, 470 and 220 ohm, from the least to the
 * most significant bit) in parallel to the output; the "dark" bit adds 8200 ohm to ground and the
 * shadow 150 ohm. Each bit contributes the voltage of the divider formed by its resistor (to Vcc)
 * against the rest (to ground); the scale is set so that normal white is 255. */
static uint8_t level[32][4];                 /* [5-bit value][normal, dark, shadow, both] */

static void compute_weights(double load, double scale, double weights[5])
{
    static const double R[5] = {3900, 2200, 1000, 470, 220};
    for (int n = 0; n < 5; n++) {
        double g_gnd = load > 0 ? 1.0 / load : 1e-12, g_vcc = 1e-12;
        for (int j = 0; j < 5; j++) {
            if (j == n) g_vcc += 1.0 / R[j];
            else g_gnd += 1.0 / R[j];
        }
        double r_gnd = 1.0 / g_gnd, r_vcc = 1.0 / g_vcc;
        double v = 255.0 * r_gnd / (r_vcc + r_gnd);
        weights[n] = (v < 0 ? 0 : v > 255 ? 255 : v) * scale;
    }
}

static void build_levels(void)
{
    double p[4][5];
    compute_weights(0, 1.0, p[0]);
    double sum = 0;
    for (int n = 0; n < 5; n++) sum += p[0][n];
    double scale = 255.0 / sum;
    const double loads[4] = {0, 8200, 150, 1.0 / (1.0 / 8200 + 1.0 / 150)};
    for (int k = 0; k < 4; k++) compute_weights(loads[k], scale, p[k]);
    for (int i = 0; i < 32; i++)
        for (int k = 0; k < 4; k++) {
            double s = 0;
            for (int n = 0; n < 5; n++) if (i >> n & 1) s += p[k][n];
            level[i][k] = (uint8_t)(int)(s + 0.5);
        }
}

/* TEMP grade cycling: PD_CYCLE=<seconds between grades>  PD_FADE=<seconds of crossfade> */
static int ng_grade_cur = -1;                 /* 0 normal, 1 summer, 2 night, 3 winter */
static int grade_pos;
static long grade_period_ms, grade_fade_ms;
static const int GRADE_CYCLE[12] = {7, 0, 1, 0, 6, 5, 7, 4, 3, 6, 9, 2};   /* morning, normal, summer, normal, dusk, glow, morning, frost, winter, dusk, matrix, night */
static const int DREAM_CYCLE[12] = {1, 2, 7, 5, 4, 6, 8, 3, 1, 5, 7, 6};   /* dream: summer, night, morning, glow, frost, dusk, noir, winter, summer, glow, morning, dusk */
static const int *grade_list = GRADE_CYCLE;
static int grade_n = (int)(sizeof GRADE_CYCLE / sizeof GRADE_CYCLE[0]);

static void grade_init(void)
{
    if (ng_grade_cur >= 0) return;
    const char *c = getenv("PD_CYCLE");
    const char *fd = getenv("PD_FADE");
    int any = getenv("PD_NIGHT") || getenv("PD_SUMMER") || getenv("PD_WINTER") || getenv("PD_FROST") || getenv("PD_GLOW") || getenv("PD_DUSK") || getenv("PD_MORNING") || getenv("PD_NOIR") || getenv("PD_MATRIX") || getenv("PD_INDIGO");
    long sec = c ? strtol(c, NULL, 10) : (any ? 0 : 45);   /* default: Cycle at 45 s per grade; PD_CYCLE=0 forces Normal */
    grade_period_ms = sec > 0 ? sec * 1000 : 0;
    grade_fade_ms = fd ? (long)(strtod(fd, NULL) * 1000.0) : 39000;
    if (grade_fade_ms > grade_period_ms - 2000) grade_fade_ms = grade_period_ms - 2000;
    if (grade_fade_ms < 0) grade_fade_ms = 0;
    if (getenv("PD_DREAM")) { grade_list = DREAM_CYCLE; grade_n = (int)(sizeof DREAM_CYCLE / sizeof DREAM_CYCLE[0]); }
    if (grade_period_ms) ng_grade_cur = grade_list[0];
    else ng_grade_cur = getenv("PD_NIGHT") ? 2 : getenv("PD_SUMMER") ? 1 : getenv("PD_WINTER") ? 3 : getenv("PD_FROST") ? 4 : getenv("PD_GLOW") ? 5 : getenv("PD_DUSK") ? 6 : getenv("PD_MORNING") ? 7 : getenv("PD_NOIR") ? 8 : getenv("PD_MATRIX") ? 9 : getenv("PD_INDIGO") ? 10 : 0;
}

static clock_t grade_clocks(long ms) { return (clock_t)(ms * CLOCKS_PER_SEC / 1000); }

static uint32_t grade_mix(uint32_t a, uint32_t b, int t)   /* t: 0..256 */
{
    uint32_t r = (((a >> 16) & 255) * (uint32_t)(256 - t) + ((b >> 16) & 255) * (uint32_t)t) >> 8;
    uint32_t g = (((a >> 8) & 255) * (uint32_t)(256 - t) + ((b >> 8) & 255) * (uint32_t)t) >> 8;
    uint32_t bl = ((a & 255) * (uint32_t)(256 - t) + (b & 255) * (uint32_t)t) >> 8;
    return 0xFF000000u | r << 16 | g << 8 | bl;
}

/* called once at the start of every frame (machine.c) */
void ng_grade_frame(void)
{
    static clock_t next, fade_start;
    static int from = -1;
    grade_init();
    if (!grade_period_ms) return;
    clock_t now = clock();
    if (!next) next = now + grade_clocks(grade_period_ms);
    if (now >= next) {
        next = now + grade_clocks(grade_period_ms);
        from = ng_grade_cur;
        grade_pos = (grade_pos + 1) % grade_n;
        ng_grade_cur = grade_list[grade_pos];
        fade_start = now;
    }
    clock_t fade = grade_clocks(grade_fade_ms);
    if (from >= 0 && (fade <= 0 || now - fade_start >= fade)) from = -1;
    if (from < 0) {
        for (uint32_t k = 0; k < 0x2000; k++) ng_palette_write(k, ng.palette[k]);
        return;
    }
    int t = (int)((now - fade_start) * 256 / fade);
    t = (grade_list == DREAM_CYCLE) ? ((t * t * (768 - 2 * t)) >> 16) : ((t + ((t * t * (768 - 2 * t)) >> 16)) >> 1);          /* ease in and out */
    int to = ng_grade_cur;
    for (uint32_t k = 0; k < 0x2000; k++) {
        ng_grade_cur = from; ng_palette_write(k, ng.palette[k]);
        uint32_t a0 = ng.pen[0][k], a1 = ng.pen[1][k];
        ng_grade_cur = to;   ng_palette_write(k, ng.palette[k]);
        ng.pen[0][k] = grade_mix(a0, ng.pen[0][k], t);
        ng.pen[1][k] = grade_mix(a1, ng.pen[1][k], t);
    }
}
/* Parco: does colour word w display as (R,G,B) in either level column? returns the column or -1 */
static int parco_k(uint16_t w, int R, int G, int B)
{
    int dk = w >> 15;
    int r = ((w >> 14) & 1) | ((w >> 7) & 0x1E);
    int g = ((w >> 13) & 1) | ((w >> 3) & 0x1E);
    int b = ((w >> 12) & 1) | ((w << 1) & 0x1E);
    for (int c = 0; c < 2; c++) {
        int k = dk + 2 * c;
        if (level[r][k] == R && level[g][k] == G && level[b][k] == B) return k;
    }
    return -1;
}
void ng_palette_write(uint32_t i, uint16_t v)
{
    ng.palette[i] = v;
    int dark = v >> 15;
    int r = ((v >> 14) & 1) | ((v >> 7) & 0x1E);
    int g = ((v >> 13) & 1) | ((v >> 3) & 0x1E);
    int b = ((v >> 12) & 1) | ((v << 1) & 0x1E);
    /* TEMP palette-swap demo: PD_SWAP="120,127" swaps red and blue in those palettes */
    static uint8_t swap_pal[256]; static int swap_init;
    if (!swap_init) {
        swap_init = 1;
        const char *s = getenv("PD_SWAP");
        while (s && *s) {
            char *end; long n = strtol(s, &end, 10);
            if (end == s) break;
            if (n >= 0 && n < 256) swap_pal[n] = 1;
            s = *end ? end + 1 : end;
        }
    }
    if (swap_pal[(i & 0xFFF) >> 4]) { int t = r; r = b; b = t; }
    /* Parco: Marco's vest turns blue and his hair honey brown. He is found by his palette's exact colours
       (skin + vest), so no other character or object changes. PD_PARCO=0 turns it off. */
    int pk = -1, prr = 0, prg = 0, prb = 0;
    static int parco_en = -1;
    if (parco_en < 0) { const char *pe_env = getenv("PD_PARCO"); parco_en = !(pe_env && pe_env[0] == '0'); }
    {
        int pe = (int)(i & 15);
        uint32_t pb = i - (uint32_t)pe;
        if (parco_en && pe >= 12 && pe <= 15 && parco_k(ng.palette[pb + 9], 217, 169, 86) >= 0 &&
            (pe == 12 || parco_k(ng.palette[pb + 12], 182, 65, 0) >= 0)) {
            if (pe == 12)      { pk = parco_k(v, 182, 65, 0);   prr = 0x24; prg = 0x9c; prb = 0xc4; }
            else if (pe == 13) { pk = parco_k(v, 117, 0, 0);    prr = 0x14; prg = 0x4c; prb = 0x7a; }
            else if (pe == 14) { pk = parco_k(v, 255, 233, 73); prr = 0xd4; prg = 0x9a; prb = 0x48; }
            else               { pk = parco_k(v, 233, 160, 38); prr = 0xa3; prg = 0x65; prb = 0x1f; }
        }
    }
    for (int s = 0; s < 2; s++) {
        int k = dark + 2 * s;
        int cr = level[r][k], cg = level[g][k], cb = level[b][k];
        if (pk >= 0) {   /* Parco colour, scaled like the original so shading stays right */
            int num = level[r][k] * 77 + level[g][k] * 151 + level[b][k] * 28;
            int den = level[r][pk] * 77 + level[g][pk] * 151 + level[b][pk] * 28;
            if (den < 1) den = 1;
            cr = prr * num / den; cg = prg * num / den; cb = prb * num / den;
            if (cr > 255) cr = 255;
            if (cg > 255) cg = 255;
            if (cb > 255) cb = 255;
        }
        grade_init();
        int glow = (ng_grade_cur == 5);
        int night = (ng_grade_cur == 2 || glow);
        if (night) {   /* TEMP night-time grade; fire colours become vivid magenta/purple so explosions pop */
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int neon = 0;
            if (glow) {   /* TEMP glow: vivid red and green accents shine through like neon */
                int k = 110 + y * 145 / 255;
                if (k > 255) k = 255;
                if (cr > 140 && cg * 10 < cr * 4 && cb * 10 < cr * 4) { cr = k; cg = k * 12 / 100; cb = k * 22 / 100; neon = 1; }
                else if (cg > 140 && cg > cr + 70 && cg > cb + 70) { int g2 = 105 + y * 125 / 255; cr = g2 * 78 / 100; cg = g2; cb = g2 * 62 / 100; neon = 1; }
            }
            if (neon) { }
            else if (cr > 110 && cb * 5 < cr) {   /* saturated red / orange / yellow */
                int r0 = cr, g0 = cg;
                cr = r0 * 80 / 100 + g0 / 5;
                cg = g0 * 55 / 100;
                cb = r0 * 75 / 100 + g0 / 6;
            } else {
                int bluish = cb > cr + 25;
                cr = ((cr + y) >> 1) * 45 / 100;
                cg = ((cg + y) >> 1) * 42 / 100;
                cb = ((cb + y) >> 1) * 112 / 100;
                if (bluish) { cg = cg * 75 / 100; cr += (cb - cr) / 5; }
                cr = 50 + (cr - 50) * 14 / 10;
                cg = 50 + (cg - 50) * 14 / 10;
                cb = 50 + (cb - 50) * 13 / 10;
                if (y > 150) { int h = y - 150; cr += h * 35 / 100; cg += h * 20 / 100; cb += h * 60 / 100; }
            }
            cr = cr < 0 ? 0 : cr > 255 ? 255 : cr;
            cg = cg < 0 ? 0 : cg > 255 ? 255 : cg;
            cb = cb < 0 ? 0 : cb > 255 ? 255 : cb;
        }
        int summer = (ng_grade_cur == 1);
        if (summer && !night) {   /* TEMP 90s summer grade */
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            cr = y + (cr - y) * 16 / 10;
            cg = y + (cg - y) * 16 / 10;
            cb = y + (cb - y) * 16 / 10;
            cr = 128 + (cr - 128) * 13 / 10;
            cg = 128 + (cg - 128) * 13 / 10;
            cb = 128 + (cb - 128) * 13 / 10;
            cr = cr < 0 ? 0 : cr > 255 ? 255 : cr;
            cg = cg < 0 ? 0 : cg > 255 ? 255 : cg;
            cb = cb < 0 ? 0 : cb > 255 ? 255 : cb;
            if (y > 170) { int h = y - 170; cr += h * 30 / 100; cg += h * 25 / 100; }
            if (cb > cr + 20) { cr = cr * 70 / 100; cb += (255 - cb) / 3; }
            else if (cr > 150 && cg > 130 && cb < 110) { cb = cb / 2; cg += (255 - cg) / 4; }
            else if (cr > 150 && cg < 100 && cb < 100) { cr = cr * 115 / 100; cg = cg * 80 / 100; }
            cr = cr < 0 ? 0 : cr > 255 ? 255 : cr;
            cg = cg < 0 ? 0 : cg > 255 ? 255 : cg;
            cb = cb < 0 ? 0 : cb > 255 ? 255 : cb;
        }
        int winter = (ng_grade_cur == 3);
        if (winter && !night && !summer) {   /* TEMP winter grade: gradient map into turquoise / lavender / silver / cream ramps */
            static const int RAMP[4][3][3] = {
                {{4, 8, 26}, {128, 152, 204}, {244, 250, 255}},   /* silver: neutrals */
                {{0, 10, 36}, {24, 150, 226}, {206, 234, 255}},   /* turquoise: blue sky and water */
                {{10, 8, 42}, {112, 126, 232}, {228, 236, 255}},   /* lavender: warm colours incl. reds */
                {{10, 10, 32}, {204, 208, 222}, {250, 250, 242}}    /* pale cream: yellows */
            };
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int o_r = cr, o_g = cg, o_b = cb;
            int cls = (cb > cr + 20) ? 1 : (cr > cb + 30) ? ((cg > 150) ? 3 : 2) : 0;
            int ty = 128 + (y - 112) * 18 / 10;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            const int *lo = ty < 128 ? RAMP[cls][0] : RAMP[cls][1];
            const int *hi = ty < 128 ? RAMP[cls][1] : RAMP[cls][2];
            int u = ty < 128 ? ty * 2 : (ty - 128) * 2;
            cr = lo[0] + (hi[0] - lo[0]) * u / 255;
            cg = lo[1] + (hi[1] - lo[1]) * u / 255;
            cb = lo[2] + (hi[2] - lo[2]) * u / 255;
            {   /* winter red accent: true reds keep a vivid crimson so important objects still stand out */
                int mx = o_g > o_b ? o_g : o_b;
                int ar = o_r > 0 ? ((o_r - mx) * 100 / o_r - 50) * 256 / 18 : 0;
                int wr = (o_r - 50) * 256 / 50;
                ar = ar < 0 ? 0 : ar > 256 ? 256 : ar;
                wr = wr < 0 ? 0 : wr > 256 ? 256 : wr;
                ar = ar * wr >> 8;
                int k = 100 + y * 155 / 255;
                cr = (cr * (256 - ar) + k * ar) >> 8;
                cg = (cg * (256 - ar) + (k * 12 / 100) * ar) >> 8;
                cb = (cb * (256 - ar) + (k * 22 / 100) * ar) >> 8;
            }
        }
        int frost = (ng_grade_cur == 4);
        if (frost) {   /* TEMP frost grade v2: 5 colour families, 4-stop ramps, earthy tones blended back into highlights */
            int f_r = cr, f_g = cg, f_b = cb;
            static const int FR[5][4][3] = {
                {{0, 0, 0}, {58, 68, 86},  {150, 164, 184}, {238, 244, 252}},   /* steel gray: neutrals */
                {{0, 0, 4}, {44, 58, 92}, {110, 152, 208}, {228, 240, 255}},   /* navy to ice blue: sky */
                {{0, 6, 10}, {8, 110, 128}, {40, 205, 212}, {214, 250, 252}},   /* turquoise: water, greens */
                {{6, 0, 12}, {70, 52, 138}, {160, 140, 230}, {238, 232, 255}},  /* lavender: reds, browns */
                {{0, 0, 0}, {66, 62, 60},  {226, 214, 150}, {255, 250, 222}}    /* pale yellow: sand, skin */
            };
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int cls;
            if (cb > cr + 40) cls = (cg > cb - 25) ? 2 : 1;
            else if (cg > cr + 20 && cg > cb + 10) cls = 2;
            else if (cr > cb + 30) cls = (cg > 150) ? 4 : 3;
            else cls = 0;
            int ty = 128 + (y - 122) * 155 / 100;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            int t3 = ty * 3, seg = t3 >> 8;
            if (seg > 2) seg = 2;
            int u = t3 - (seg << 8);
            int mr = FR[cls][seg][0] + (FR[cls][seg + 1][0] - FR[cls][seg][0]) * u / 256;
            int mg = FR[cls][seg][1] + (FR[cls][seg + 1][1] - FR[cls][seg][1]) * u / 256;
            int mb = FR[cls][seg][2] + (FR[cls][seg + 1][2] - FR[cls][seg][2]) * u / 256;
            int w = (ty - 110) * 64 / 90;
            w = w < 0 ? 0 : w > 64 ? 64 : w;
            int yy = y > 0 ? y : 1;
            int er = cr * ty / yy, eg = cg * ty / yy, eb = cb * ty / yy;
            er = er > 255 ? 255 : er; eg = eg > 255 ? 255 : eg; eb = eb > 255 ? 255 : eb;
            cr = (mr * (256 - w) + er * w) >> 8;
            cg = (mg * (256 - w) + eg * w) >> 8;
            cb = (mb * (256 - w) + eb * w) >> 8;
            {   /* frost gray: mid-tones are pulled about 23% toward a cool frosty gray of the same brightness; blacks and whites are left alone */
                int fy = (cr * 77 + cg * 151 + cb * 28) >> 8;
                int fd = fy > 120 ? fy - 120 : 120 - fy;
                int fg = (100 - fd) * 60 / 100;
                fg = fg < 0 ? 0 : fg > 60 ? 60 : fg;
                int gr = fy * 94 / 100, gg = fy * 99 / 100, gb = fy * 112 / 100;
                gb = gb > 255 ? 255 : gb;
                cr = (cr * (256 - fg) + gr * fg) >> 8;
                cg = (cg * (256 - fg) + gg * fg) >> 8;
                cb = (cb * (256 - fg) + gb * fg) >> 8;
            }
            {   /* frost red accent: true reds become a warm taupe gray, so important objects stand apart from the cool palette */
                int fmx = f_g > f_b ? f_g : f_b;
                int far_ = f_r > 0 ? ((f_r - fmx) * 100 / f_r - 50) * 256 / 18 : 0;
                int fwr = (f_r - 50) * 256 / 50;
                far_ = far_ < 0 ? 0 : far_ > 256 ? 256 : far_;
                fwr = fwr < 0 ? 0 : fwr > 256 ? 256 : fwr;
                far_ = far_ * fwr >> 8;
                int fyy = (f_r * 77 + f_g * 151 + f_b * 28) >> 8;
                int fk = 96 + fyy * 118 / 255;
                int tr = fk, tg = fk * 90 / 100, tb = fk * 84 / 100;
                cr = (cr * (256 - far_) + tr * far_) >> 8;
                cg = (cg * (256 - far_) + tg * far_) >> 8;
                cb = (cb * (256 - far_) + tb * far_) >> 8;
            }
        }        int dusk = (ng_grade_cur == 6);
        if (dusk) {   /* TEMP dusk grade: warm autumn-sunset gradient map blended with a warm-tinted original */
            static const int DK[3][4][3] = {
                {{8, 3, 4},  {128, 58, 26},  {226, 138, 62}, {255, 224, 160}},   /* warm: neutrals, earth, reds */
                {{14, 6, 26}, {104, 54, 88}, {226, 130, 98}, {255, 214, 168}},   /* dusky sky: blues to plum, mauve, salmon */
                {{8, 6, 2},  {92, 80, 26},   {200, 150, 52}, {248, 206, 120}}    /* autumn: greens to olive, gold */
            };
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int cls = (cb > cr + 20) ? 1 : (cg > cr + 25 && cg > cb + 25) ? 2 : 0;
            int ty = (128 + (y - 118) * 12 / 10) * 92 / 100;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            int t3 = ty * 3, seg = t3 >> 8;
            if (seg > 2) seg = 2;
            int u = t3 - (seg << 8);
            int mr = DK[cls][seg][0] + (DK[cls][seg + 1][0] - DK[cls][seg][0]) * u / 256;
            int mg = DK[cls][seg][1] + (DK[cls][seg + 1][1] - DK[cls][seg][1]) * u / 256;
            int mb = DK[cls][seg][2] + (DK[cls][seg + 1][2] - DK[cls][seg][2]) * u / 256;
            int er = cr * 105 / 100, eg = cg * 80 / 100, eb = cb * 55 / 100;
            er = er > 255 ? 255 : er;
            int wo = (cls == 1) ? 25 : 40;
            cr = (mr * (100 - wo) + er * wo) / 100;
            cg = (mg * (100 - wo) + eg * wo) / 100;
            cb = (mb * (100 - wo) + eb * wo) / 100;
        }        int morning = (ng_grade_cur == 7);
        if (morning) {   /* TEMP morning grade: hazy cotton-candy pink and blue, pale and peachy */
            int o_r = cr, o_g = cg, o_b = cb;
            static const int MN[3][4][3] = {
                {{58, 48, 92}, {226, 140, 176}, {255, 204, 196}, {252, 240, 238}},   /* pink and peach: warm colours */
                {{36, 52, 128}, {104, 156, 246}, {166, 206, 252}, {232, 244, 255}},   /* cotton-candy blue: sky, water */
                {{44, 66, 96}, {124, 192, 206}, {196, 230, 234}, {238, 250, 250}}    /* soft mint: greens */
            };
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int cls = (cb > cr + 20) ? 1 : (cg > cr + 25 && cg > cb + 25) ? 2 : 0;
            int ty = 140 + (y - 120) * 85 / 100;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            int t3 = ty * 3, seg = t3 >> 8;
            if (seg > 2) seg = 2;
            int u = t3 - (seg << 8);
            int mr = MN[cls][seg][0] + (MN[cls][seg + 1][0] - MN[cls][seg][0]) * u / 256;
            int mg = MN[cls][seg][1] + (MN[cls][seg + 1][1] - MN[cls][seg][1]) * u / 256;
            int mb = MN[cls][seg][2] + (MN[cls][seg + 1][2] - MN[cls][seg][2]) * u / 256;
            int er = (cr + y) / 2 + 18, eg = (cg + y) / 2 + 24, eb = (cb + y) / 2 + 34;
            er = er > 255 ? 255 : er; eg = eg > 255 ? 255 : eg; eb = eb > 255 ? 255 : eb;
            cr = (mr * 78 + er * 22) / 100;
            cg = (mg * 78 + eg * 22) / 100;
            cb = (mb * 78 + eb * 22) / 100;
            cr = (cr * 88 + 244 * 12) / 100;   /* peach haze veil */
            cg = (cg * 88 + 238 * 12) / 100;
            cb = (cb * 88 + 250 * 12) / 100;
            {   /* keep true black: near-black originals stay black and fade into the morning look */
                int oy = (o_r * 77 + o_g * 151 + o_b * 28) >> 8;
                int kb = oy <= 10 ? 256 : oy >= 50 ? 0 : (50 - oy) * 256 / 40;
                cr = (cr * (256 - kb) + o_r * kb) >> 8;
                cg = (cg * (256 - kb) + o_g * kb) >> 8;
                cb = (cb * (256 - kb) + o_b * kb) >> 8;
            }
        }        int noir = (ng_grade_cur == 8);
        if (noir) {   /* TEMP noir grade: black and white, only true reds and true greens keep their colour */
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int ty = 124 + (y - 124) * 16 / 10;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            int r0 = cr, g0 = cg, b0 = cb;
            int mr = g0 > b0 ? g0 : b0;                 /* strongest non-red channel */
            int mg = r0 > b0 ? r0 : b0;                 /* strongest non-green channel */
            int ar = r0 > 0 ? ((r0 - mr) * 100 / r0 - 50) * 256 / 18 : 0;
            int ag = g0 > 0 ? ((g0 - mg) * 100 / g0 - 50) * 256 / 18 : 0;
            int wr = (r0 - 50) * 256 / 50, wg = (g0 - 50) * 256 / 50;
            ar = ar < 0 ? 0 : ar > 256 ? 256 : ar;
            ag = ag < 0 ? 0 : ag > 256 ? 256 : ag;
            wr = wr < 0 ? 0 : wr > 256 ? 256 : wr;
            wg = wg < 0 ? 0 : wg > 256 ? 256 : wg;
            ar = ar * wr >> 8;
            ag = ag * wg >> 8;
            int rr = r0 * 112 / 100, gg = g0 * 112 / 100;
            rr = rr > 255 ? 255 : rr;
            gg = gg > 255 ? 255 : gg;
            cr = (ty * (256 - ar) + rr * ar) >> 8;
            cg = (ty * (256 - ar) + (g0 * 55 / 100) * ar) >> 8;
            cb = (ty * (256 - ar) + (b0 * 55 / 100) * ar) >> 8;
            cr = (cr * (256 - ag) + (r0 * 55 / 100) * ag) >> 8;
            cg = (cg * (256 - ag) + gg * ag) >> 8;
            cb = (cb * (256 - ag) + (b0 * 55 / 100) * ag) >> 8;
        }        int matrix = (ng_grade_cur == 9);
        if (matrix) {   /* TEMP matrix grade: high-contrast emerald gradient map, pale yellow and pale blue highlights */
            int o_r = cr, o_g = cg, o_b = cb;
            static const int MX[3][4][3] = {
                {{0, 0, 0}, {0, 86, 34},  {60, 214, 104}, {214, 255, 218}},   /* green: neutrals and greens */
                {{0, 0, 0}, {0, 78, 64},  {50, 204, 176}, {196, 242, 255}},   /* aqua to pale blue: sky and water */
                {{0, 0, 0}, {24, 92, 24}, {150, 224, 70}, {248, 255, 186}}    /* lime to pale yellow: sand, skin, fire */
            };
            int y = (cr * 77 + cg * 151 + cb * 28) >> 8;
            int cls = (cb > cr + 25) ? 1 : (cr > cb + 30) ? 2 : 0;
            int ty = 128 + (y - 116) * 17 / 10;
            ty = ty < 0 ? 0 : ty > 255 ? 255 : ty;
            int t3 = ty * 3, seg = t3 >> 8;
            if (seg > 2) seg = 2;
            int u = t3 - (seg << 8);
            cr = MX[cls][seg][0] + (MX[cls][seg + 1][0] - MX[cls][seg][0]) * u / 256;
            cg = MX[cls][seg][1] + (MX[cls][seg + 1][1] - MX[cls][seg][1]) * u / 256;
            cb = MX[cls][seg][2] + (MX[cls][seg + 1][2] - MX[cls][seg][2]) * u / 256;
            {   /* matrix red accent: true reds become a bright red-orange so important objects still stand out */
                int mx = o_g > o_b ? o_g : o_b;
                int ar = o_r > 0 ? ((o_r - mx) * 100 / o_r - 50) * 256 / 18 : 0;
                int wr = (o_r - 50) * 256 / 50;
                ar = ar < 0 ? 0 : ar > 256 ? 256 : ar;
                wr = wr < 0 ? 0 : wr > 256 ? 256 : wr;
                ar = ar * wr >> 8;
                int k = 110 + y * 145 / 255;
                cr = (cr * (256 - ar) + k * ar) >> 8;
                cg = (cg * (256 - ar) + (k * 38 / 100) * ar) >> 8;
                cb = (cb * (256 - ar) + (k * 6 / 100) * ar) >> 8;
            }
        }        int indigo = (ng_grade_cur == 10);
        if (indigo) {   /* TEMP indigo grade: true reds become blue-indigo, saturated yellows become honey gold, the rest is untouched */
            int r0 = cr, g0 = cg, b0 = cb;
            int mx = g0 > b0 ? g0 : b0;
            int ar = r0 > 0 ? ((r0 - mx) * 100 / r0 - 50) * 256 / 18 : 0;
            int wr = (r0 - 40) * 256 / 40;
            ar = ar < 0 ? 0 : ar > 256 ? 256 : ar;
            wr = wr < 0 ? 0 : wr > 256 ? 256 : wr;
            ar = ar * wr >> 8;
            int m = r0 < g0 ? r0 : g0;
            int gr = r0 > 0 ? g0 * 100 / r0 : 0;
            int sat = m > 0 ? ((m - b0) * 100 / m - 60) * 256 / 18 : 0;
            int hue = (gr - 62) * 256 / 16;
            int hue2 = (125 - gr) * 256 / 15;
            if (hue2 < hue) hue = hue2;
            int wy = (m - 60) * 256 / 40;
            sat = sat < 0 ? 0 : sat > 256 ? 256 : sat;
            hue = hue < 0 ? 0 : hue > 256 ? 256 : hue;
            wy = wy < 0 ? 0 : wy > 256 ? 256 : wy;
            int ay = (sat * hue >> 8) * wy >> 8;
            int ir = r0 * 30 / 100, ig = r0 * 18 / 100, ib = r0 + 20;
            if (ib > 255) ib = 255;
            int hr = m * 88 / 100, hg = m * 60 / 100, hb = m * 10 / 100;
            cr = (cr * (256 - ar) + ir * ar) >> 8;
            cg = (cg * (256 - ar) + ig * ar) >> 8;
            cb = (cb * (256 - ar) + ib * ar) >> 8;
            cr = (cr * (256 - ay) + hr * ay) >> 8;
            cg = (cg * (256 - ay) + hg * ay) >> 8;
            cb = (cb * (256 - ay) + hb * ay) >> 8;
        }        ng.pen[s][i] = 0xFF000000u | (uint32_t)cr << 16 | (uint32_t)cg << 8 | (uint32_t)cb;
    }
}

/* ------------------------------------------------------------------ VRAM and registers */
static void set_addr(uint16_t v)
{
    ng.vram_addr = (v & 0x8000) ? (v & 0x87FF) : v;
    ng.vram_buffer = ng.vram[ng.vram_addr];           /* the read happens when the address is set */
}

static void irq2_schedule(void)
{
    ng.irq2_when = ng_cpu.cycles + ((int64_t)ng.irq2_counter + 1) * 2;   /* pixel clock = 6 MHz */
}

/* The line counter is sampled during the operand read, not at the end of the instruction (when
 * ng_cpu.cycles already includes the final prefetch): every reader in the game is a word read of
 * an absolute address followed by a 4-cycle prefetch. 6 cycles before the end matches MAME in all
 * the Phase 8 runs (4 and 8 do not: missions where a read falls right on a line boundary). */
#define LINE_READ_OFFSET 6
uint16_t ng_video_read(uint32_t reg)
{
    switch (reg) {
    case 0: case 1: return ng.vram_buffer;
    case 2: return ng.vram_mod;
    default: {
        /* Vertical counter: 0x100 + vpos, from 0xF8 to 0x1FF. */
        int64_t t = ng_cpu.cycles - LINE_READ_OFFSET - ng.frame_start;
        int vpos = (int)(t / NG_CYCLES_PER_LINE);
        if (vpos >= NG_LINES) vpos = NG_LINES - 1;
        int v = vpos + 0x100;
        if (v >= 0x200) v -= NG_LINES;
        return (uint16_t)(v << 7 | (ng.anim_counter & 7));
    }
    }
}

void ng_video_write(uint32_t reg, uint16_t v)
{
    switch (reg) {
    case 0: set_addr(v); break;
    case 1:
        ng.vram[ng.vram_addr] = v;
        set_addr((uint16_t)((ng.vram_addr & 0x8000) | ((ng.vram_addr + ng.vram_mod) & 0x7FFF)));
        break;
    case 2: ng.vram_mod = v; break;
    case 3:
        ng.anim_speed = (uint8_t)(v >> 8);
        ng.anim_disabled = (v >> 3) & 1;
        ng.irq2_control = v & 0xF0;
        break;
    case 4: ng.irq2_counter = (ng.irq2_counter & 0xFFFF) | (uint32_t)v << 16; break;
    case 5:
        ng.irq2_counter = (ng.irq2_counter & 0xFFFF0000u) | v;
        if (ng.irq2_control & 0x20) irq2_schedule();           /* relative load */
        break;
    case 6:
        if (v & 1) ng.irq3 = 0;
        if (v & 2) ng.irq_raster = 0;
        if (v & 4) {
            ng.irq_vblank = 0;
            if (ng_on_vblank_ack) ng_on_vblank_ack();
        }
        ng_irq_update();
        break;
    default: break;                                            /* 7: PAL only */
    }
}

void ng_video_anim_tick(void)
{
    if (ng.anim_frames == 0) {
        ng.anim_frames = ng.anim_speed;
        ng.anim_counter++;
    } else {
        ng.anim_frames--;
    }
}

/* ------------------------------------------------------------------ sprites */
static int on_line(int line, int y, int rows)
{
    return rows == 0 || rows >= 0x20 || ((line - y) & 0x1FF) < rows * 0x10;
}

static void build_list(int line)
{
    uint16_t *list = &ng.vram[(line & 1) ? 0x8680 : 0x8600];
    int y = 0, rows = 0, n = 0;
    for (int s = 0; s < MAX_SPRITES && n < MAX_PER_LINE; s++) {
        uint16_t ctl = ng.vram[0x8200 | s];
        if (!(ctl & 0x40)) {
            y = 0x200 - (ctl >> 7);
            rows = ctl & 0x3F;
        }
        if (rows == 0 || !on_line(line, y, rows)) continue;
        list[n++] = (uint16_t)s;
    }
    /* the rest set to 0, with one extra entry */
    for (int i = n; i <= MAX_PER_LINE && (list + i) < ng.vram + 0x8800; i++) list[i] = 0;
}

/* Pixel `col` (0-15, left to right on screen) of a tile row. In the DotEmu file each 8-pixel
 * half is stored in reverse order relative to the screen (bit 7 - x of the C ROM planes is
 * pixel x of the half, see docs/ROM_MAP.md), hence col ^ 7. */
static inline uint8_t sprite_pixel(uint32_t code, int row, int col)
{
    col ^= 7;
    const uint8_t *t = ng_roms.tiles + (size_t)code * 128 + row * 8 + (col >> 1);
    return (col & 1) ? (*t >> 4) : (*t & 0x0F);
}

static void draw_list(uint32_t *buf, const uint32_t *pens, int line, const uint16_t *list, int last);

static void draw_sprites(uint32_t *buf, const uint32_t *pens, int line)
{
    const uint16_t *list = &ng.vram[(line & 1) ? 0x8680 : 0x8600];
    int last;
    for (last = MAX_PER_LINE - 1; last >= 0; last--)
        if (list[last] != 0) break;
    /* The list ends in zeros, but a 0 may be sprite 0: one more is drawn. */
    if (last != MAX_PER_LINE - 1) last++;
    draw_list(buf, pens, line, list, last);
}

/* Draws sprites list[0..last] on the line (chained sprites follow the previous one in the list). */
static void draw_list(uint32_t *buf, const uint32_t *pens, int line, const uint16_t *list, int last)
{

    int x = 0, y = 0, rows = 0, zoom_x = 0, zoom_y = 0;
    for (int i = 0; i <= last; i++) {
        int s = list[i] & 0x1FF;
        uint16_t ctl_y = ng.vram[0x8200 | s];
        uint16_t ctl_zoom = ng.vram[0x8000 | s];
        if (ctl_y & 0x40) {                           /* chained: continues to the right */
            x = (x + zoom_x + 1) & 0x1FF;
            zoom_x = (ctl_zoom >> 8) & 0x0F;
        } else {
            y = 0x200 - (ctl_y >> 7);
            x = ng.vram[0x8400 | s] >> 7;
            zoom_y = ctl_zoom & 0xFF;
            zoom_x = (ctl_zoom >> 8) & 0x0F;
            rows = ctl_y & 0x3F;
        }
        if (x >= 0x140 && x <= 0x1F0) continue;       /* off screen */
        if (!on_line(line, y, rows)) continue;

        int spr_line = (line - y) & 0x1FF;
        int zoom_line = spr_line & 0xFF;
        int invert = (spr_line >> 8) & 1;
        if (invert) zoom_line ^= 0xFF;
        if (rows > 0x20) {                            /* sprites taller than 32 tiles: repetition */
            zoom_line %= (zoom_y + 1) << 1;
            if (zoom_line > zoom_y) {
                zoom_line = ((zoom_y + 1) << 1) - 1 - zoom_line;
                invert = !invert;
            }
        }
        uint8_t yt = ng_roms.zoom[zoom_y << 8 | zoom_line];
        int tile_row = yt & 0x0F, tile = yt >> 4;
        if (invert) { tile_row ^= 0x0F; tile ^= 0x1F; }

        uint32_t addr = (uint32_t)s << 6 | (uint32_t)tile << 1;
        uint16_t attr = ng.vram[addr + 1];
        uint32_t code = ((uint32_t)(attr << 12) & 0xF0000) | ng.vram[addr];
        if (!ng.anim_disabled) {
            if (attr & 0x08) code = (code & ~7u) | (ng.anim_counter & 7);
            else if (attr & 0x04) code = (code & ~3u) | (ng.anim_counter & 3);
        }
        if (attr & 0x02) tile_row ^= 0x0F;            /* vertical flip */
        code &= 0x7FFFF;                              /* 64 MB addressable */
        if (code >= ng_roms.n_tiles) continue;        /* outside the ROM: transparent */

        if (ng_dbg.active) {                          /* sprite box (debug mode) */
            NgBox *k = &ng_dbg.box_current[s];
            int x0 = x > 0x1F0 ? x - 0x200 : x, x1 = x0 + zoom_x;
            int yv = line - NG_FIRST_VISIBLE_LINE;
            if (k->x1 < k->x0) *k = (NgBox){(int16_t)x0, (int16_t)x1, (int16_t)yv, (int16_t)yv};
            else {
                if (x0 < k->x0) k->x0 = (int16_t)x0;
                if (x1 > k->x1) k->x1 = (int16_t)x1;
                if (yv < k->y0) k->y0 = (int16_t)yv;
                if (yv > k->y1) k->y1 = (int16_t)yv;
            }
        }
        const uint32_t *p = pens + ((attr >> 8) << 4);
        uint16_t map = ZOOM_X[zoom_x];
        int hflip = attr & 0x01;
        int wrapped = x > 0x1F0;                      /* starts left of the screen */
        int px = x;
        for (int col = 0; col < 16 && map; col++, map = (uint16_t)(map << 1)) {
            if (!(map & 0x8000)) continue;
            int pos = px++;
            if (wrapped && pos < 0x200) continue;
            int dest = pos & 0x1FF;
            uint8_t c = sprite_pixel(code, tile_row, hflip ? 15 - col : col);
            if (c && dest < NG_WIDTH) buf[dest] = p[c];
        }
    }
}

/* ------------------------------------------------------------------ fix layer */
/* NG_FIX_BANK_ROWS: bank of the tile row `row`. The game keeps a list of (0x0200, 0xFFnn) word
 * pairs at VRAM 0x7500/0x7580 + 2k; walking the rows from the top, each marker found sets the
 * bank (nn & 3, inverted) of its row and the following ones. Rows are counted from the first
 * visible one (row 2). */
static uint32_t fix_row_bank(int row)
{
    int bank = 0, y = 0, target = (row - 2) & 31;
    for (int k = 0; y <= target; k += 2) {
        if (ng.vram[0x7500 + k] == 0x0200 && (ng.vram[0x7580 + k] & 0xFF00) == 0xFF00) {
            bank = ng.vram[0x7580 + k] & 3;
            if (y++ == target) break;
        }
        y++;
    }
    return (uint32_t)(bank ^ 3) << 12;
}

static void draw_fix(uint32_t *buf, const uint32_t *pens, int line)
{
    const uint8_t *gfx = ng.cart_fix ? ng_roms.fix_game : ng_roms.fix_bios;
    uint32_t tiles = ng.cart_fix ? ng_roms.fix_game_size / 32 : 0x1000;
    int row = line >> 3, sub = line & 7;
    uint32_t bank = ng.cart_fix && tiles > 0x1000 && ng_game->fix_bank == NG_FIX_BANK_ROWS ? fix_row_bank(row) : 0;
    for (int col = 0; col < 40; col++) {
        uint16_t v = ng.vram[0x7000 | (col << 5) | (row & 0x1F)];
        uint32_t code = ((v & 0x0FFF) + bank) & (tiles - 1);
        const uint32_t *p = pens + ((v >> 12) << 4);
        const uint8_t *t = gfx + code * 32 + sub * 4;
        for (int k = 0; k < 4; k++) {
            uint8_t b = t[k];
            if (b & 0x0F) buf[col * 8 + 2 * k] = p[b & 0x0F];
            if (b & 0xF0) buf[col * 8 + 2 * k + 1] = p[b >> 4];
        }
    }
}

/* ------------------------------------------------------------------ lines */
static void draw_line(int line)
{
    if (line < NG_FIRST_VISIBLE_LINE || line >= NG_VBLANK_LINE) return;
    uint32_t *buf = ng.screen[line - NG_FIRST_VISIBLE_LINE];
    const uint32_t *pens = ng.pen[ng.shadow] + ((uint32_t)ng.palette_bank << 12);
    uint32_t background = pens[0xFFF];
    for (int i = 0; i < NG_WIDTH; i++) buf[i] = background;
    if (!(ng_dbg.hide & NG_HIDE_SPRITES)) draw_sprites(buf, pens, line);
    if (!(ng_dbg.hide & NG_HIDE_FIX)) draw_fix(buf, pens, line);
}

/* Phase 6C: redraws only sprites [first, last] with the current VRAM and palette, over a
   transparent background (0), without touching the machine state. Used to show game graphics
   in the menus (the title screen logo). */
void ng_video_capture_sprites(uint32_t *dest, int first, int last)
{
    const uint32_t *pens = ng.pen[ng.shadow] + ((uint32_t)ng.palette_bank << 12);
    uint16_t list[MAX_SPRITES];
    for (int y = 0; y < NG_HEIGHT; y++) {
        int line = y + NG_FIRST_VISIBLE_LINE, n = 0, yc = 0, rows = 0;
        for (int s = 0; s < MAX_SPRITES; s++) {
            uint16_t ctl = ng.vram[0x8200 | s];
            if (!(ctl & 0x40)) { yc = 0x200 - (ctl >> 7); rows = ctl & 0x3F; }
            if (s < first || s > last || rows == 0 || !on_line(line, yc, rows)) continue;
            list[n++] = (uint16_t)s;
        }
        uint32_t *buf = dest + (size_t)y * NG_WIDTH;
        memset(buf, 0, NG_WIDTH * sizeof *buf);
        if (n) draw_list(buf, pens, line, list, n - 1);
    }
}

void ng_video_line_start(int line)
{
    if (line != 0) draw_line(line - 1);
    build_list(line);
}

void ng_video_init(void)
{
    static int levels_ready;
    if (!levels_ready) { build_levels(); levels_ready = 1; }
    memset(ng.vram, 0, sizeof ng.vram);
    for (uint32_t i = 0; i < 0x2000; i++) ng_palette_write(i, 0);
    ng.vram_addr = ng.vram_buffer = ng.vram_mod = 0;
    ng.anim_speed = ng.anim_disabled = ng.anim_counter = ng.anim_frames = 0;
    ng.irq2_control = 0;
    ng.irq2_counter = 0;
    ng.irq2_when = -1;
}
