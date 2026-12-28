#include "touch.h"

#include "game/game.h"

enum { NOTHING, PAD, SWORD, SHIELD, ITEMS, MAP, DEBUG, PICTURE, CONTROLS };

/* Drawn here, a letter for each dot: # light, + half light. */
enum { ICON = 11 };
static const char *const ICONS[CONTROLS] = {
    [SWORD] = ".........##"
              "........###"
              ".......###."
              "......###.."
              ".....###..."
              ".#..###...."
              ".#####....."
              "..###......"
              ".#####....."
              "##..##....."
              "#..........",
    [SHIELD] = "###########"
               "#++++#++++#"
               "#++++#++++#"
               "#++++#++++#"
               "###########"
               "#++++#++++#"
               "#++++#++++#"
               ".#+++#+++#."
               "..#++#++#.."
               "...#+#+#..."
               "....###....",
    [ITEMS] = "....###...."
              "....#.#...."
              "...#####..."
              "....###...."
              "..#+++++#.."
              ".#+++++++#."
              "#+++++++++#"
              "#+++++++++#"
              "#+++++++++#"
              ".#+++++++#."
              "..#######..",
    [MAP] = "..#.....#.."
            ".#+##.##+#."
            "#+++###+++#"
            "#+++#+#+++#"
            "#+++#+#+++#"
            "#+++#+#+++#"
            "#+++#+#+++#"
            "#+++#+#+++#"
            "#++##+##++#"
            "#+#..#..#+#"
            "##.......##",
};
static const char *const LABEL[CONTROLS] = { [SWORD] = "A", [SHIELD] = "B", [ITEMS] = "ITEMS", [MAP] = "MAP", [DEBUG] = "DEBUG" };
static const uint8_t BUTTON[CONTROLS] = { [SWORD] = BTN_A, [SHIELD] = BTN_B, [ITEMS] = BTN_START, [MAP] = BTN_SELECT };

/* NES pixels are 8/7 as wide as they are tall on a television, as in screen.c. */
static const float SHAPE = 256 * 8.0f / 7.0f / 240;

typedef struct { float x, y, r; } Spot;

static bool upright(const Touch *t) { return t->h > t->w; }

/* A hundredth of the window's short side; on a phone about two thirds of a millimeter. */
static float unit(const Touch *t) { return SDL_min(t->w, t->h) / 100; }

static float picture_foot(const Touch *t) { return t->safe.y + SDL_min(t->safe.h * 0.55f, t->safe.w / SHAPE); }

static Spot spot(const Touch *t, int control) {
    const float u = unit(t), left = t->safe.x, right = t->safe.x + t->safe.w;
    if (upright(t)) {
        const float top = picture_foot(t), y = top + (t->safe.y + t->safe.h - top) * 0.58f;
        switch (control) {
        case PAD: return (Spot){ left + 27 * u, y, 21 * u };
        case SWORD: return (Spot){ right - 35 * u, y + 9 * u, 12 * u };
        case SHIELD: return (Spot){ right - 14 * u, y - 7 * u, 12 * u };
        case MAP: return (Spot){ left + 38 * u, top + 10 * u, 6.5f * u };
        case ITEMS: return (Spot){ left + 62 * u, top + 10 * u, 6.5f * u };
        case DEBUG: return (Spot){ left + 9 * u, top + 8 * u, 5 * u };
        }
    } else {
        const float y = t->safe.y + t->safe.h * 0.62f, top = t->safe.y;
        switch (control) {
        case PAD: return (Spot){ left * 0.3f + 24 * u, y, 19 * u }; /* beside the picture, a camera or not */
        case SWORD: return (Spot){ right - 35 * u, y + 9 * u, 12 * u };
        case SHIELD: return (Spot){ right - 14 * u, y - 7 * u, 12 * u };
        case MAP: return (Spot){ right - 34 * u, top + 13 * u, 7 * u };
        case ITEMS: return (Spot){ right - 13 * u, top + 13 * u, 7 * u };
        case DEBUG: return (Spot){ left + 9 * u, top + 9 * u, 5 * u };
        }
    }
    return (Spot){ 0, 0, 0 };
}

static float distance(float x, float y, Spot s) { return SDL_sqrtf((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y)); }

static int control_at(const Touch *t, float x, float y) {
    if (!t->shown) return PICTURE;
    /* The nearest button, with some room around it for a thumb that is not looking. */
    int best = NOTHING;
    float nearest = 1.4f;
    for (int c = SWORD; c <= DEBUG; c++) {
        const Spot s = spot(t, c);
        const float d = distance(x, y, s) / s.r;
        if (d < nearest) { nearest = d; best = c; }
    }
    if (best) return best;
    const Spot pad = spot(t, PAD);
    if (distance(x, y, pad) < pad.r * 1.5f) return PAD;
    if (t->pad == TOUCH_PAD_STICK && x < t->w * (upright(t) ? 0.5f : 0.35f) && y > pad.y - pad.r * 2) return PAD;
    const SDL_Rect p = touch_picture(t);
    return x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h ? PICTURE : NOTHING;
}

/* Which way the thumb pushes. Straight ways are a little wider than slanted ones. */
static uint8_t pad_buttons(const Touch *t, float x, float y) {
    const Spot pad = spot(t, PAD);
    const float dx = x - t->middle.x, dy = y - t->middle.y, d = SDL_sqrtf(dx * dx + dy * dy), limit = 0.45f * d;
    if (d < pad.r * 0.2f) return 0;
    return (uint8_t)((dx > limit ? BTN_RIGHT : dx < -limit ? BTN_LEFT : 0) | (dy > limit ? BTN_DOWN : dy < -limit ? BTN_UP : 0));
}

static uint8_t finger_buttons(const Touch *t, int i) {
    return t->finger[i].control == PAD ? pad_buttons(t, t->finger[i].x, t->finger[i].y) : BUTTON[t->finger[i].control];
}

void touch_open(Touch *t, TouchPad pad) { *t = (Touch){ .on = true, .shown = true, .pad = pad }; }

void touch_resize(Touch *t, SDL_Window *window) {
    int w = 0, h = 0, points = 0;
    SDL_Rect safe;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    if (!SDL_GetWindowSafeArea(window, &safe) || safe.w <= 0) safe = (SDL_Rect){ 0, 0, w, h };
    SDL_GetWindowSize(window, &points, NULL);
    const float density = points ? (float)w / (float)points : 1;
    if (t->w != (float)w || t->h != (float)h) touch_release(t); /* the phone was turned */
    t->w = (float)w;
    t->h = (float)h;
    t->safe = (SDL_FRect){ (float)safe.x * density, (float)safe.y * density, (float)safe.w * density, (float)safe.h * density };
}

void touch_release(Touch *t) {
    SDL_zeroa(t->finger);
    t->pressed = 0;
}

static void finger_down(Touch *t, const SDL_TouchFingerEvent *e, float x, float y) {
    const int control = control_at(t, x, y);
    t->shown = true;
    if (control == PICTURE) {
        t->tapped = true;
        t->tap = (SDL_FPoint){ x, y };
    }
    if (control == DEBUG) t->wants_console = true;
    if (control == NOTHING || control == PICTURE || control == DEBUG) return;
    int place = -1;
    for (int i = 0; i < MAX_FINGERS; i++) {
        if (control == PAD && t->finger[i].control == PAD) return; /* one thumb steers */
        if (!t->finger[i].control && place < 0) place = i;
    }
    if (place < 0) return;
    if (control == PAD) {
        const Spot pad = spot(t, PAD);
        t->middle = t->pad == TOUCH_PAD_STICK ? (SDL_FPoint){ x, y } : (SDL_FPoint){ pad.x, pad.y };
    }
    t->finger[place].id = e->fingerID;
    t->finger[place].control = control;
    t->finger[place].x = x;
    t->finger[place].y = y;
    t->pressed |= finger_buttons(t, place);
}

static void finger_moved(Touch *t, int i, float x, float y) {
    t->finger[i].x = x;
    t->finger[i].y = y;
    if (t->finger[i].control != PAD) {
        /* A thumb may slide between the sword and the shield. */
        const int now = control_at(t, x, y);
        if ((now == SWORD || now == SHIELD) && (t->finger[i].control == SWORD || t->finger[i].control == SHIELD)) t->finger[i].control = now;
    } else if (t->pad == TOUCH_PAD_STICK) {
        /* The stick comes along when the thumb goes far, so that turning back is always short. */
        const float dx = x - t->middle.x, dy = y - t->middle.y, d = SDL_sqrtf(dx * dx + dy * dy), most = spot(t, PAD).r * 0.7f;
        if (d > most) {
            t->middle.x = x - dx * most / d;
            t->middle.y = y - dy * most / d;
        }
    }
}

void touch_event(Touch *t, const SDL_Event *event) {
    if (!t->on) return;
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && SDL_abs(event->gaxis.value) < 16000) return;
        t->shown = false;
        touch_release(t);
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        t->shown = true;
    } else if (event->type == SDL_EVENT_FINGER_DOWN) {
        finger_down(t, &event->tfinger, event->tfinger.x * t->w, event->tfinger.y * t->h);
    } else if (event->type == SDL_EVENT_FINGER_MOTION || event->type == SDL_EVENT_FINGER_UP || event->type == SDL_EVENT_FINGER_CANCELED) {
        for (int i = 0; i < MAX_FINGERS; i++) {
            if (!t->finger[i].control || t->finger[i].id != event->tfinger.fingerID) continue;
            if (event->type == SDL_EVENT_FINGER_MOTION) finger_moved(t, i, event->tfinger.x * t->w, event->tfinger.y * t->h);
            else t->finger[i].control = NOTHING;
        }
    }
}

uint8_t touch_take(Touch *t) {
    uint8_t held = t->pressed;
    t->pressed = 0;
    for (int i = 0; i < MAX_FINGERS; i++)
        if (t->finger[i].control) held |= finger_buttons(t, i);
    return held;
}

SDL_Rect touch_picture(const Touch *t) {
    const int x = (int)t->safe.x, y = (int)t->safe.y, w = (int)t->safe.w, h = (int)t->safe.h;
    if (upright(t) && t->shown) return (SDL_Rect){ x, y, w, (int)(picture_foot(t) - t->safe.y) };
    if (upright(t)) return (SDL_Rect){ x, y, w, h };
    return (SDL_Rect){ 0, y, (int)t->w, h }; /* in the middle, whatever a camera takes on one side */
}

/* ---- drawing ---- */

/* A disc or, with a hole, a ring, with soft edges. */
static void draw_ring(SDL_Renderer *r, float x, float y, float inner, float outer, SDL_FColor color) {
    enum { STEPS = 96, BANDS = 4 };
    SDL_Vertex v[(STEPS + 1) * BANDS];
    int index[STEPS * (BANDS - 1) * 6], n = 0;
    const float radius[BANDS] = { SDL_max(inner - 1, 0), inner, outer - 1, outer };
    for (int i = 0; i <= STEPS; i++) {
        const float a = (float)i * 2 * SDL_PI_F / STEPS, c = SDL_cosf(a), s = SDL_sinf(a);
        for (int b = 0; b < BANDS; b++) {
            SDL_FColor k = color;
            if (b == BANDS - 1 || (b == 0 && inner > 0)) k.a = 0;
            v[i * BANDS + b] = (SDL_Vertex){ .position = { x + c * radius[b], y + s * radius[b] }, .color = k };
            if (i == STEPS || b == BANDS - 1) continue;
            const int at = i * BANDS + b, quad[6] = { at, at + 1, at + BANDS, at + 1, at + BANDS + 1, at + BANDS };
            for (int q = 0; q < 6; q++) index[n++] = quad[q];
        }
    }
    SDL_RenderGeometry(r, NULL, v, SDL_arraysize(v), index, n);
}

static void draw_text(SDL_Renderer *r, float x, float y, float scale, float light, const char *text) {
    const float width = (float)SDL_strlen(text) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawColorFloat(r, 1, 0.95f, 0.82f, light);
    SDL_RenderDebugText(r, x / scale - width / 2, y / scale - SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE / 2.0f, text);
    SDL_SetRenderScale(r, 1, 1);
}

static void draw_icon(SDL_Renderer *r, const char *icon, float x, float y, float dot, float light) {
    for (int i = 0; i < ICON * ICON; i++) {
        if (icon[i] == '.') continue;
        SDL_SetRenderDrawColorFloat(r, 1, 0.95f, 0.82f, icon[i] == '#' ? light : light * 0.35f);
        SDL_RenderFillRect(r, &(SDL_FRect){ x + ((float)(i % ICON) - ICON / 2.0f) * dot, y + ((float)(i / ICON) - ICON / 2.0f) * dot, dot, dot });
    }
}

static void draw_arrow(SDL_Renderer *r, float x, float y, float dx, float dy, float size, float light) {
    const SDL_FColor c = { 1, 0.95f, 0.82f, light };
    const SDL_Vertex v[3] = {
        { { x + dx * size, y + dy * size }, c, { 0, 0 } },
        { { x - dx * size * 0.4f + dy * size, y - dy * size * 0.4f + dx * size }, c, { 0, 0 } },
        { { x - dx * size * 0.4f - dy * size, y - dy * size * 0.4f - dx * size }, c, { 0, 0 } },
    };
    SDL_RenderGeometry(r, NULL, v, 3, NULL, 0);
}

static const SDL_FColor FACE = { 0.16f, 0.14f, 0.24f, 0.62f }, HELD = { 0.62f, 0.36f, 0.12f, 0.80f }, RIM = { 0.86f, 0.68f, 0.36f, 0.75f };

static void draw_pad(const Touch *t, SDL_Renderer *r, uint8_t held, const float *thumb) {
    const Spot s = spot(t, PAD);
    const float u = unit(t);
    if (t->pad == TOUCH_PAD_STICK) {
        const float x = thumb ? t->middle.x : s.x, y = thumb ? t->middle.y : s.y;
        draw_ring(r, x, y, 0, s.r * 0.95f, FACE);
        draw_ring(r, x, y, s.r * 0.95f - 0.6f * u, s.r * 0.95f, RIM);
        draw_ring(r, thumb ? thumb[0] : x, thumb ? thumb[1] : y, 0, s.r * 0.42f, thumb ? HELD : RIM);
        return;
    }
    static const struct { uint8_t button; float dx, dy; } WAY[] = { { BTN_UP, 0, -1 }, { BTN_DOWN, 0, 1 }, { BTN_LEFT, -1, 0 }, { BTN_RIGHT, 1, 0 } };
    const float arm = s.r * 0.36f;
    draw_ring(r, s.x, s.y, 0, s.r * 1.12f, (SDL_FColor){ FACE.r, FACE.g, FACE.b, 0.30f });
    draw_ring(r, s.x, s.y, s.r * 1.12f - 0.6f * u, s.r * 1.12f, RIM);
    SDL_SetRenderDrawColorFloat(r, FACE.r * 1.6f, FACE.g * 1.6f, FACE.b * 1.6f, 0.85f);
    SDL_RenderFillRect(r, &(SDL_FRect){ s.x - arm, s.y - arm, arm * 2, arm * 2 });
    for (size_t i = 0; i < SDL_arraysize(WAY); i++) {
        const bool on = held & WAY[i].button;
        const float x = s.x + WAY[i].dx * (s.r + arm) / 2, y = s.y + WAY[i].dy * (s.r + arm) / 2, along = (s.r - arm) / 2;
        const float half_w = WAY[i].dx != 0 ? along : arm, half_h = WAY[i].dx != 0 ? arm : along;
        if (on) SDL_SetRenderDrawColorFloat(r, HELD.r, HELD.g, HELD.b, HELD.a);
        else SDL_SetRenderDrawColorFloat(r, FACE.r * 1.6f, FACE.g * 1.6f, FACE.b * 1.6f, 0.85f);
        SDL_RenderFillRect(r, &(SDL_FRect){ x - half_w, y - half_h, half_w * 2, half_h * 2 });
        draw_arrow(r, x, y, WAY[i].dx, WAY[i].dy, arm * 0.5f, on ? 1.0f : 0.75f);
    }
}

void touch_draw(const Touch *t, SDL_Renderer *r, const char *note) {
    if (!t->on) return;
    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    const float u = unit(t), small = SDL_max(1.0f, SDL_floorf(u * 0.36f));
    if (note) {
        const SDL_Rect p = touch_picture(t);
        draw_text(r, (float)p.x + (float)p.w / 2, (float)p.y + (float)p.h / 2, small * 1.5f, 1, note);
    }
    if (t->shown) {
        uint8_t held = 0;
        const float *thumb = NULL;
        float at[2];
        for (int i = 0; i < MAX_FINGERS; i++) {
            if (!t->finger[i].control) continue;
            held |= finger_buttons(t, i);
            if (t->finger[i].control != PAD) continue;
            at[0] = t->finger[i].x;
            at[1] = t->finger[i].y;
            thumb = at;
        }
        draw_pad(t, r, held, thumb);
        for (int c = SWORD; c <= DEBUG; c++) {
            const Spot s = spot(t, c);
            const bool on = held & BUTTON[c];
            if (c == DEBUG) {
                draw_text(r, s.x, s.y, SDL_max(1.0f, small - 1), 0.45f, LABEL[c]);
                continue;
            }
            draw_ring(r, s.x, s.y, 0, s.r, on ? HELD : FACE);
            draw_ring(r, s.x, s.y, s.r - 0.6f * u, s.r, RIM);
            const bool large = c == SWORD || c == SHIELD;
            const float dot = SDL_max(1.0f, SDL_floorf(s.r * (large ? 0.95f : 1.15f) / ICON));
            draw_icon(r, ICONS[c], s.x, s.y - (large ? s.r * 0.16f : 0), dot, 0.95f);
            draw_text(r, s.x, s.y + s.r * (large ? 0.66f : 1.45f), small, 0.9f, LABEL[c]);
        }
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}
