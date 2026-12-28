#include "screen.h"

#include "game/colors.h"
#include "signal.h"

/* The tube: how far the glass bulges, how dark the gaps between scanlines are,
 * how strong the color stripes are, how much bright areas glow, and the gain that
 * makes up for the light the gaps and stripes take away. */
static const float BULGE_X = 0.022f, BULGE_Y = 0.032f, SCANLINE = 0.50f, STRIPE = 0.14f, GLOW = 0.12f, GAIN = 1.22f;

enum { GLOW_DOTS = 2 /* of the picture across one of its own */, GLOW_H = 60, MESH_W = 24, MESH_H = 18 };

/* NES pixels are 8/7 as wide as they are tall on a television. */
static const float DOT = 8.0f / 7.0f;

static float shape(const Screen *s) { return (float)s->w * DOT / VIEW_H; }

/* Everything but the glass, for pictures of one width. */
static bool make_textures(Screen *s, int w) {
    SDL_DestroyTexture(s->plain);
    SDL_DestroyTexture(s->signal);
    SDL_DestroyTexture(s->glow);
    s->w = w;
    s->plain = SDL_CreateTexture(s->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, VIEW_H);
    s->signal = SDL_CreateTexture(s->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w * SIGNAL_DOTS, VIEW_H);
    s->glow = SDL_CreateTexture(s->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w / GLOW_DOTS, GLOW_H);
    if (!s->plain || !s->signal || !s->glow) return false;
    SDL_SetTextureScaleMode(s->plain, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureScaleMode(s->signal, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureScaleMode(s->glow, SDL_SCALEMODE_LINEAR);
    return true;
}

bool screen_open(Screen *s, SDL_Renderer *renderer) {
    *s = (Screen){ .settings = SCREEN_DEFAULTS, .renderer = renderer };
    return make_textures(s, VIEW_W);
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
            const float ex = SDL_min(p.x, 1 - p.x) * shape(s), ey = SDL_min(p.y, 1 - p.y);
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

/* Where the picture may go. */
static SDL_Rect room_for(const Screen *s) {
    SDL_Rect all = { 0, 0, 0, 0 };
    if (s->within.w > 0) return s->within;
    SDL_GetRenderOutputSize(s->renderer, &all.w, &all.h); /* the window's, also while plain dots are scaled to it */
    return all;
}

int screen_wide(const Screen *s) {
    const SDL_Rect room = room_for(s);
    if (room.w <= 0 || room.h <= 0) return VIEW_W;
    /* Plain dots are square, and whole numbers of the window's. */
    const int scale = SDL_max(1, SDL_min(room.w / VIEW_W, room.h / VIEW_H));
    const int w = s->settings.crt ? (int)((float)room.w * VIEW_H / DOT / (float)room.h) : room.w / scale;
    return SDL_clamp(w, VIEW_W, WIDE_MOST) & ~1;
}

static void draw_crt(Screen *s, const WidePicture *picture, unsigned tick, float brightness) {
    SDL_Renderer *r = s->renderer;
    void *data;
    int pitch;
    if (SDL_LockTexture(s->signal, NULL, &data, &pitch)) {
        signal_decode(picture->dot[0], WIDE_MOST, picture->w, s->settings.signal, tick, data, pitch);
        SDL_UnlockTexture(s->signal);
    }
    SDL_SetRenderTarget(r, s->glow);
    SDL_SetTextureBlendMode(s->signal, SDL_BLENDMODE_NONE);
    SDL_RenderTexture(r, s->signal, NULL, NULL);
    SDL_SetRenderTarget(r, NULL);

    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderTextureAddressMode(r, SDL_TEXTURE_ADDRESS_CLAMP, SDL_TEXTURE_ADDRESS_CLAMP);
    const SDL_Rect room = room_for(s);
    const int h = SDL_max(1, SDL_min(room.h, (int)((float)room.w / shape(s) + 0.5f)));
    const int w = SDL_max(1, SDL_min(room.w, (int)((float)h * shape(s) + 0.5f)));
    const SDL_FRect area = { (float)(room.x + (room.w - w) / 2), (float)(room.y + (room.h - h) / 2), (float)w, (float)h };
    s->area = area;
    draw_bent(s, s->signal, area, SDL_BLENDMODE_NONE, brightness * (1 - GLOW));
    draw_bent(s, s->glow, area, SDL_BLENDMODE_ADD, brightness * GLOW);
    if (make_glass(s, w, h)) SDL_RenderTexture(r, s->glass, NULL, &area);
}

static void draw_plain(Screen *s, const WidePicture *picture, float brightness) {
    void *data;
    int pitch;
    if (SDL_LockTexture(s->plain, NULL, &data, &pitch)) {
        for (int y = 0; y < VIEW_H; y++) {
            uint32_t *row = (uint32_t *)((uint8_t *)data + y * pitch);
            for (int x = 0; x < s->w; x++) row[x] = 0xFF000000u | nes_color[picture->dot[y][x] & 63];
        }
        SDL_UnlockTexture(s->plain);
    }
    SDL_SetTextureColorModFloat(s->plain, brightness, brightness, brightness);
    if (s->within.w > 0) {
        SDL_SetRenderLogicalPresentation(s->renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        const SDL_Rect room = s->within;
        const int scale = SDL_max(1, SDL_min(room.w / s->w, room.h / VIEW_H)), w = s->w * scale, h = VIEW_H * scale;
        s->area = (SDL_FRect){ (float)(room.x + (room.w - w) / 2), (float)(room.y + (room.h - h) / 2), (float)w, (float)h };
        SDL_RenderTexture(s->renderer, s->plain, NULL, &s->area);
        return;
    }
    SDL_SetRenderLogicalPresentation(s->renderer, s->w, VIEW_H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    SDL_RenderTexture(s->renderer, s->plain, NULL, NULL);
}

void screen_draw(Screen *s, const WidePicture *picture, unsigned tick, float brightness) {
    if (s->w != picture->w && !make_textures(s, picture->w)) SDL_Log("Could not create the wider picture: %s", SDL_GetError());
    SDL_SetRenderDrawColor(s->renderer, 0, 0, 0, 255);
    SDL_RenderClear(s->renderer);
    if (s->settings.crt) draw_crt(s, picture, tick, brightness);
    else draw_plain(s, picture, brightness);
}
