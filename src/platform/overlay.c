#include "overlay.h"

enum { LETTER = 8, LINE = 10, EDGE = 6, HELP_LINES = 5, WIDTH = CONSOLE_WIDTH * LETTER + EDGE * 2, LEAST_HEIGHT = 480, LEAST_ON_GLASS = 300, LEAST_FOOT = 180 };

typedef struct { Uint8 r, g, b; } Color;
static const Color WHITE = { 235, 235, 235 }, GREY = { 150, 150, 160 }, GOLD = { 250, 190, 60 }, GREEN = { 110, 230, 120 }, ORANGE = { 255, 130, 70 };

static void put(SDL_Renderer *r, int column, float y, Color color, const char *text) {
    SDL_SetRenderDrawColor(r, color.r, color.g, color.b, 255);
    SDL_RenderDebugText(r, (float)(EDGE + column * LETTER), y, text);
}

static void put_wrapped(SDL_Renderer *r, float y, const char *text) {
    while (*text) {
        size_t count = SDL_strlen(text);
        if (count > CONSOLE_WIDTH)
            for (count = CONSOLE_WIDTH; count > 1 && text[count] != ' '; count--) {}
        char line[CONSOLE_WIDTH + 1];
        SDL_strlcpy(line, text, count + 1);
        put(r, 0, y, WHITE, line);
        text += count;
        if (*text == ' ') text++;
        y += LINE;
    }
}

/* The list with its headings, one text line each. Returns the line row is on, and draws if asked to. */
static int walk_list(SDL_Renderer *r, const Console *c, const Game *g, int first, int shown) {
    int line = 0, chosen = 0;
    for (int row = 0; row < CONSOLE_ROWS; row++) {
        const int change = row - ROW_FIRST_CHANGE;
        if (change >= 0 && (change == 0 || change_info[change].group != change_info[change - 1].group)) {
            if (r && line >= first && line < first + shown) put(r, 0, (float)(EDGE + (line - first) * LINE), GREY, change_group_name[change_info[change].group]);
            line++;
        }
        if (row == c->row) chosen = line;
        if (r && line >= first && line < first + shown) {
            const float y = (float)(EDGE + (line - first) * LINE);
            if (row == c->row) {
                SDL_SetRenderDrawColor(r, 60, 60, 110, 255);
                SDL_RenderFillRect(r, &(SDL_FRect){ 0, y - 1, WIDTH, LINE });
                put(r, 0, y, GOLD, ">");
            }
            if (row == ROW_MUTE) {
                put(r, 2, y, row == c->row ? GOLD : WHITE, "mute");
                put(r, CONSOLE_WIDTH - 9, y, c->mute ? ORANGE : GREEN, c->mute ? "on" : "off");
            } else if (change < 0) {
                put(r, 2, y, row == c->row ? GOLD : WHITE, row == ROW_ALL_NEW ? "Everything new" : "Everything original");
            } else {
                const bool on = change_on(g, (Change)change);
                put(r, 2, y, row == c->row ? GOLD : WHITE, change_info[change].name);
                put(r, CONSOLE_WIDTH - 9, y, on ? GREEN : ORANGE, on ? "new" : "original");
            }
        }
        line++;
    }
    return r ? line : chosen;
}

void overlay_draw(SDL_Renderer *r, const Console *c, const Game *g, const SDL_Rect *within) {
    int w = 0, h = 0;
    SDL_SetRenderLogicalPresentation(r, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    int scale = SDL_max(1, SDL_min(h / LEAST_HEIGHT, w / (WIDTH * 2)));
    if (within) {
        h = within->h;
        /* Larger, for a phone; above its keyboard only the foot has to fit. */
        scale = SDL_max(1, SDL_min(h / (within->w > h * 2 ? LEAST_FOOT : LEAST_ON_GLASS), within->w / WIDTH));
    }
    SDL_SetRenderScale(r, (float)scale, (float)scale);
    if (within) {
        const int left = within->x + SDL_max(0, within->w - WIDTH * scale) / 2;
        SDL_SetRenderViewport(r, &(SDL_Rect){ left / scale, within->y / scale, WIDTH, h / scale });
    }
    h /= scale;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 8, 8, 24, 225);
    SDL_RenderFillRect(r, &(SDL_FRect){ 0, 0, WIDTH, (float)h });

    /* From the foot up: the line being typed, what the console said, the help, and the list. */
    int y = h - EDGE - LETTER;
    char typed[CONSOLE_INPUT + 4];
    const size_t length = SDL_strlen(c->input), fits = CONSOLE_WIDTH - 3;
    SDL_snprintf(typed, sizeof typed, "> %s_", c->input + (length > fits ? length - fits : 0));
    put(r, 0, (float)y, GOLD, typed);
    y -= CONSOLE_LINES * LINE + LETTER / 2;
    for (int i = 0; i < CONSOLE_LINES; i++) put(r, 0, (float)(y + i * LINE), GREY, c->line[i]);
    y -= HELP_LINES * LINE + LETTER / 2;
    put_wrapped(r, (float)y, console_help(c));

    const int shown = SDL_max(1, (y - EDGE - LETTER / 2) / LINE), all = CONSOLE_ROWS + GROUP_COUNT, chosen = walk_list(NULL, c, g, 0, 0);
    const int first = SDL_clamp(chosen - shown / 2, 0, SDL_max(0, all - shown));
    walk_list(r, c, g, first, shown);
    const bool more = first + shown < all;
    SDL_SetRenderDrawColor(r, 90, 90, 130, 255);
    SDL_RenderFillRect(r, &(SDL_FRect){ EDGE, (float)(y - LETTER / 2), (float)(WIDTH - EDGE * 2 - (more ? 7 * LETTER : 0)), 1 });
    if (first) put(r, CONSOLE_WIDTH - 6, EDGE, GOLD, "more ^");
    if (more) put(r, CONSOLE_WIDTH - 6, (float)(y - LETTER / 2 - LETTER / 2), GOLD, "more v");
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    if (within) SDL_SetRenderViewport(r, NULL);
    SDL_SetRenderScale(r, 1, 1);
}
