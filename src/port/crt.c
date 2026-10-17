/* CRT effect (crt.h). */
#include "crt.h"

#include <math.h>
#include <stdint.h>

#include "neogeo.h"

typedef struct {
    float line_depth;            /* how dark the gap between two lines gets (0-1) */
    float beam;                  /* the beam's width (gaussian sigma, in line heights) */
    float mask;                  /* how much the mask takes from the other two colours (0-1) */
    int dots;                    /* 0 aperture grille, 1 dot mask */
    float give_back;             /* the image added again (0-1) */
    float vignette;              /* darkening at the corners (0-1) */
} Style;

static const Style STYLES[CRT_COUNT] = {
    [CRT_ARCADE] = {0.62f, 0.30f, 0.38f, 0, 0.34f, 0.18f},
    [CRT_TV] = {0.45f, 0.36f, 0.30f, 1, 0.28f, 0.32f},
    [CRT_SOFT] = {0.30f, 0.40f, 0.00f, 0, 0.14f, 0.12f},
};

static SDL_Texture *lines, *grille, *dots, *vignette;
static int lines_h, lines_style = -1;
static float lines_pitch;

void crt_destroy(void)
{
    SDL_Texture **t[4] = {&lines, &grille, &dots, &vignette};
    for (int i = 0; i < 4; i++)
        if (*t[i]) { SDL_DestroyTexture(*t[i]); *t[i] = NULL; }
    lines_style = -1;
}

static SDL_Texture *texture(SDL_Renderer *r, int w, int h, const uint32_t *px, SDL_BlendMode blend, SDL_ScaleMode scale)
{
    SDL_Texture *t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return NULL;
    SDL_UpdateTexture(t, NULL, px, w * 4);
    SDL_SetTextureBlendMode(t, blend);
    SDL_SetTextureScaleMode(t, scale);
    return t;
}

static uint32_t grey(float v)
{
    int g = (int)(v * 255 + 0.5f);
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    return 0xFF000000u | (uint32_t)g << 16 | (uint32_t)g << 8 | (uint32_t)g;
}

/* One column, a row per output pixel: the beam's profile across the game's 224 lines. */
static void make_lines(SDL_Renderer *r, int h, float pitch, const Style *s)
{
    if (lines) SDL_DestroyTexture(lines);
    uint32_t *px = SDL_malloc((size_t)h * 4);
    if (!px) { lines = NULL; return; }
    /* thin lines (small windows) would beat against the pixels: lighter there */
    float depth = s->line_depth * SDL_clamp((pitch - 1.5f) / 2.0f, 0.0f, 1.0f);
    for (int y = 0; y < h; y++) {
        float v = (y + 0.5f) / pitch, f = v - SDL_floorf(v) - 0.5f;      /* -0.5..0.5 from the centre */
        float beam = SDL_expf(-(f * f) / (2 * s->beam * s->beam));
        px[y] = grey(1 - depth * (1 - beam));
    }
    lines = texture(r, 1, h, px, SDL_BLENDMODE_MOD, SDL_SCALEMODE_NEAREST);
    SDL_free(px);
}

static SDL_Texture *make_mask(SDL_Renderer *r, int with_dots, float strength)
{
    uint8_t k = (uint8_t)((1 - strength) * 255);
    uint32_t R = 0xFF000000u | 0xFFu << 16 | (uint32_t)k << 8 | k;
    uint32_t G = 0xFF000000u | (uint32_t)k << 16 | 0xFFu << 8 | k;
    uint32_t B = 0xFF000000u | (uint32_t)k << 16 | (uint32_t)k << 8 | 0xFF;
    if (!with_dots) {
        const uint32_t px[3] = {R, G, B};
        return texture(r, 3, 1, px, SDL_BLENDMODE_MOD, SDL_SCALEMODE_NEAREST);
    }
    /* a TV's slot mask: RGB triads cut by dark gaps, staggered between neighbouring triads */
    uint32_t K = 0xFF000000u | (uint32_t)k << 16 | (uint32_t)k << 8 | k;
    const uint32_t px[24] = {
        K, K, K, R, G, B,
        R, G, B, R, G, B,
        R, G, B, K, K, K,
        R, G, B, R, G, B,
    };
    return texture(r, 6, 4, px, SDL_BLENDMODE_MOD, SDL_SCALEMODE_NEAREST);
}

static void make_vignette(SDL_Renderer *r)
{
    enum { N = 64 };
    static uint32_t px[N * N];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float u = (x + 0.5f) / N * 2 - 1, v = (y + 0.5f) / N * 2 - 1;
            float d = SDL_sqrtf(u * u * 0.8f + v * v);                 /* a bit wider than tall */
            float a = SDL_clamp((d - 0.55f) / 0.85f, 0.0f, 1.0f);
            px[y * N + x] = (uint32_t)(a * a * 255) << 24;            /* black, alpha */
        }
    vignette = texture(r, N, N, px, SDL_BLENDMODE_BLEND, SDL_SCALEMODE_LINEAR);
}

void crt_draw(SDL_Renderer *r, SDL_Texture *base, SDL_FRect d, int style)
{
    if (style <= CRT_OFF || style >= CRT_COUNT) return;
    const Style *s = &STYLES[style];
    int h = (int)SDL_ceilf(d.h);
    float pitch = d.h / NG_HEIGHT;
    if (!lines || h != lines_h || style != lines_style || pitch != lines_pitch) {
        make_lines(r, h, pitch, s);
        lines_h = h;
        lines_style = style;
        lines_pitch = pitch;
    }
    if (!grille) grille = make_mask(r, 0, STYLES[CRT_ARCADE].mask);
    if (!dots) dots = make_mask(r, 1, STYLES[CRT_TV].mask);
    if (!vignette) make_vignette(r);
    /* the lines and the mask, multiplied over the image (whole output pixels) */
    SDL_FRect px = {SDL_floorf(d.x), SDL_floorf(d.y), SDL_ceilf(d.w), (float)h};
    if (lines) SDL_RenderTexture(r, lines, NULL, &px);
    SDL_Texture *mask = s->mask <= 0 ? NULL : s->dots ? dots : grille;
    if (mask && pitch >= 2) SDL_RenderTextureTiled(r, mask, NULL, 1, &px);
    /* part of the brightness back: the image added again (bright areas bloom) */
    if (base && s->give_back > 0) {
        SDL_BlendMode old;
        Uint8 cr, cg, cb;
        SDL_GetTextureBlendMode(base, &old);
        SDL_GetTextureColorMod(base, &cr, &cg, &cb);
        Uint8 k = (Uint8)(s->give_back * 255);
        SDL_SetTextureBlendMode(base, SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(base, k, k, k);
        SDL_RenderTexture(r, base, NULL, &d);
        SDL_SetTextureBlendMode(base, old);
        SDL_SetTextureColorMod(base, cr, cg, cb);
    }
    if (vignette && s->vignette > 0) {
        SDL_SetTextureAlphaMod(vignette, (Uint8)(s->vignette * 255));
        SDL_RenderTexture(r, vignette, NULL, &d);
    }
}
