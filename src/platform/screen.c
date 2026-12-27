#include "screen.h"

#include "signal.h"

/* Plain colors for the 64 NES color numbers, used without the CRT. */
static const uint32_t COLORS[64] = {
    0x626262, 0x001FB2, 0x2404C8, 0x5200B2, 0x730076, 0x800024, 0x730B00, 0x522800, 0x244400, 0x005700, 0x005C00,
    0x005324, 0x003C76, 0x000000, 0x000000, 0x000000, 0xABABAB, 0x0D57FF, 0x4B30FF, 0x8A13FF, 0xBC08D6, 0xD21269,
    0xC72E00, 0x9D5400, 0x607B00, 0x209800, 0x00A300, 0x009942, 0x007DB4, 0x000000, 0x000000, 0x000000, 0xFFFFFF,
    0x53AEFF, 0x9085FF, 0xD365FF, 0xFF57FF, 0xFF5DCF, 0xFF7757, 0xFA9E00, 0xBDC700, 0x7AE700, 0x43F611, 0x26EF7E,
    0x2CD5F6, 0x4E4E4E, 0x000000, 0x000000, 0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFBCFF, 0xFFBDF4, 0xFFC6C3,
    0xFFD59A, 0xE9E681, 0xCEF481, 0xB6FB9A, 0xA9FAC3, 0xA9F0F4, 0xB8B8B8, 0x000000, 0x000000,
};

/* The tube: how far the glass bulges, how dark the gaps between scanlines are,
 * how strong the color stripes are, how much bright areas glow, and the gain that
 * makes up for the light the gaps and stripes take away. */
static const float BULGE_X = 0.022f, BULGE_Y = 0.032f, SCANLINE = 0.50f, STRIPE = 0.14f, GLOW = 0.12f, GAIN = 1.22f;

enum { GLOW_W = 128, GLOW_H = 60, MESH_W = 24, MESH_H = 18 };

/* NES pixels are 8/7 as wide as they are tall on a television. */
static const float SHAPE = VIEW_W * 8.0f / 7.0f / VIEW_H;

bool screen_open(Screen *s, SDL_Renderer *renderer) {
    *s = (Screen){ .settings = SCREEN_DEFAULTS, .renderer = renderer };
    s->plain = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, VIEW_W, VIEW_H);
    s->signal = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SIGNAL_W, VIEW_H);
    s->glow = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, GLOW_W, GLOW_H);
    if (!s->plain || !s->signal || !s->glow) return false;
    SDL_SetTextureScaleMode(s->plain, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureScaleMode(s->signal, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureScaleMode(s->glow, SDL_SCALEMODE_LINEAR);
    return true;
}

void screen_close(Screen *s) {
    SDL_DestroyTexture(s->plain);
    SDL_DestroyTexture(s->signal);
    SDL_DestroyTexture(s->glow);
    SDL_DestroyTexture(s->glass);
}

/* From a place on the glass to a place in the picture, both 0 to 1. */
static SDL_FPoint bulge(float u, float v) {
    const float x = u * 2 - 1, y = v * 2 - 1;
    return (SDL_FPoint){ (x * (1 + BULGE_X * y * y) + 1) / 2, (y * (1 + BULGE_Y * x * x) + 1) / 2 };
}

/* The part of the tube that stays put: scanlines, color stripes, edges. It is
 * multiplied over the picture, and made again when the window changes size. */
static bool make_glass(Screen *s, int w, int h) {
    if (s->glass && s->glass_w == w && s->glass_h == h) return true;
    SDL_DestroyTexture(s->glass);
    s->glass = SDL_CreateTexture(s->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    s->glass_w = w;
    s->glass_h = h;
    if (!s->glass) return false;
    /* Source * picture + picture * source: a multiply that can also brighten. */
    const SDL_BlendMode doubled = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_DST_COLOR, SDL_BLENDFACTOR_SRC_COLOR, SDL_BLENDOPERATION_ADD,
        SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    const bool can_double = SDL_SetTextureBlendMode(s->glass, doubled);
    const float full = can_double ? 127.5f * GAIN : 255.0f;
    void *data;
    int pitch;
    if (!SDL_LockTexture(s->glass, NULL, &data, &pitch)) return false;
    /* Scanlines and stripes need a few window pixels each; fade them out below that. */
    const float line_h = (float)h / VIEW_H;
    const float scanline = SCANLINE * SDL_clamp((line_h - 1.5f) / 1.5f, 0.0f, 1.0f);
    const float stripe = STRIPE * SDL_clamp((line_h - 1.5f) / 1.5f, 0.0f, 1.0f);
    const int stripe_w = SDL_max(1, (int)(line_h / 4 + 0.5f));
    for (int y = 0; y < h; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)data + y * pitch);
        for (int x = 0; x < w; x++) {
            const SDL_FPoint p = bulge(((float)x + 0.5f) / (float)w, ((float)y + 0.5f) / (float)h);
            const float ex = SDL_min(p.x, 1 - p.x) * SHAPE, ey = SDL_min(p.y, 1 - p.y);
            /* Rounded corners, then a slight darkening toward the rim. */
            const float r = 0.03f, dx = SDL_max(r - ex, 0), dy = SDL_max(r - ey, 0);
            const float inside = SDL_clamp((r - SDL_sqrtf(dx * dx + dy * dy)) * (float)h / 2, 0.0f, 1.0f);
            const float rim = SDL_min(1.0f, 0.80f + 2.5f * SDL_min(ex, ey));
            const float light = inside * rim * (1 - scanline * (0.5f + 0.5f * SDL_cosf(p.y * VIEW_H * 2 * SDL_PI_F)));
            uint32_t c = 0xFF;
            for (int k = 0; k < 3; k++) c = c << 8 | (uint32_t)(full * light * (x / stripe_w % 3 == k ? 1 : 1 - stripe));
            row[x] = c;
        }
    }
    SDL_UnlockTexture(s->glass);
    if (!can_double) SDL_SetTextureBlendMode(s->glass, SDL_BLENDMODE_MUL);
    return true;
}

/* Draws a texture bent to the glass, scaled by strength. */
static void draw_bent(Screen *s, SDL_Texture *texture, SDL_FRect area, SDL_BlendMode blend, float strength) {
    static SDL_Vertex vertices[(MESH_W + 1) * (MESH_H + 1)];
    static int indices[MESH_W * MESH_H * 6];
    int n = 0;
    for (int y = 0; y <= MESH_H; y++) {
        for (int x = 0; x <= MESH_W; x++) {
            const float u = (float)x / MESH_W, v = (float)y / MESH_H;
            vertices[y * (MESH_W + 1) + x] = (SDL_Vertex){
                .position = { area.x + u * area.w, area.y + v * area.h },
                .color = { strength, strength, strength, 1 },
                .tex_coord = bulge(u, v),
            };
            if (x == MESH_W || y == MESH_H) continue;
            const int a = y * (MESH_W + 1) + x, b = a + MESH_W + 1;
            const int quad[6] = { a, a + 1, b, a + 1, b + 1, b };
            for (int i = 0; i < 6; i++) indices[n++] = quad[i];
        }
    }
    SDL_SetTextureBlendMode(texture, blend);
    SDL_RenderGeometry(s->renderer, texture, vertices, SDL_arraysize(vertices), indices, n);
}

static void draw_crt(Screen *s, uint8_t view[VIEW_H][VIEW_W], unsigned tick, float brightness) {
    SDL_Renderer *r = s->renderer;
    void *data;
    int pitch;
    if (SDL_LockTexture(s->signal, NULL, &data, &pitch)) {
        signal_decode(view, s->settings.signal, tick, data, pitch);
        SDL_UnlockTexture(s->signal);
    }
    SDL_SetRenderTarget(r, s->glow);
    SDL_SetTextureBlendMode(s->signal, SDL_BLENDMODE_NONE);
    SDL_RenderTexture(r, s->signal, NULL, NULL);
    SDL_SetRenderTarget(r, NULL);

    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderTextureAddressMode(r, SDL_TEXTURE_ADDRESS_CLAMP, SDL_TEXTURE_ADDRESS_CLAMP);
    int window_w = 0, window_h = 0;
    SDL_GetCurrentRenderOutputSize(r, &window_w, &window_h);
    const int h = SDL_max(1, SDL_min(window_h, (int)((float)window_w / SHAPE + 0.5f)));
    const int w = SDL_max(1, SDL_min(window_w, (int)((float)h * SHAPE + 0.5f)));
    const SDL_FRect area = { (float)((window_w - w) / 2), (float)((window_h - h) / 2), (float)w, (float)h };
    draw_bent(s, s->signal, area, SDL_BLENDMODE_NONE, brightness * (1 - GLOW));
    draw_bent(s, s->glow, area, SDL_BLENDMODE_ADD, brightness * GLOW);
    if (make_glass(s, w, h)) SDL_RenderTexture(r, s->glass, NULL, &area);
}

static void draw_plain(Screen *s, uint8_t view[VIEW_H][VIEW_W], float brightness) {
    void *data;
    int pitch;
    if (SDL_LockTexture(s->plain, NULL, &data, &pitch)) {
        for (int y = 0; y < VIEW_H; y++) {
            uint32_t *row = (uint32_t *)((uint8_t *)data + y * pitch);
            for (int x = 0; x < VIEW_W; x++) row[x] = 0xFF000000u | COLORS[view[y][x] & 63];
        }
        SDL_UnlockTexture(s->plain);
    }
    SDL_SetRenderLogicalPresentation(s->renderer, VIEW_W, VIEW_H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    SDL_SetTextureColorModFloat(s->plain, brightness, brightness, brightness);
    SDL_RenderTexture(s->renderer, s->plain, NULL, NULL);
}

void screen_draw(Screen *s, uint8_t view[VIEW_H][VIEW_W], unsigned tick, float brightness) {
    SDL_SetRenderDrawColor(s->renderer, 0, 0, 0, 255);
    SDL_RenderClear(s->renderer);
    if (s->settings.crt) draw_crt(s, view, tick, brightness);
    else draw_plain(s, view, brightness);
}
