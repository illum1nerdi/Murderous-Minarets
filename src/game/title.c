#include "title.h"

#include "art.h"
#include "buttons.h"
#include "ending_art.h"
#include "title_art.h"

#include <string.h>

/* As long as in the original. The picture comes down a line a step, and the story rises 11
 * lines in 32 steps until its last picture is on the screen, which stays a while. */
enum { SLIDE_LENGTH = 222, WAIT_LENGTH = 385, DARK_LENGTH = 5, STORY_RISE = 5590, STORY_LAST = 116 };
enum { CHOICES = 3 };

static void next(Title *t, TitleScene scene) {
    t->scene = scene;
    t->scene_clock = 0;
}

static bool painted(const Game *g) { return g->new_art && change_on(g, CHANGE_TITLE); }

/* The original's title is silent. */
static void play_music(Title *t, Game *g) {
    t->plays = painted(g);
    g->music = t->plays ? SOUND_TITLE : SOUND_STOP;
}

void title_open(Title *t, Game *g, bool has_save) {
    *t = (Title){ .open = true, .has_save = has_save, .choice = has_save ? TITLE_CONTINUE : TITLE_NEW_GAME, .before = 0xFF };
    g->jingle = g->effect = SOUND_NONE;
    play_music(t, g);
}

TitleChoice title_step(Title *t, Game *g, uint8_t buttons) {
    static const uint16_t length[] = {
        [TITLE_SLIDE] = SLIDE_LENGTH, [TITLE_WAIT] = WAIT_LENGTH, [TITLE_DARK] = DARK_LENGTH, [TITLE_STORY] = STORY_RISE + STORY_LAST,
    };
    const uint8_t fresh = buttons & (uint8_t)~t->before;
    t->before = buttons;
    t->clock++;
    if (t->plays != painted(g)) play_music(t, g); /* a switch was flipped */
    if (t->scene != TITLE_WAIT && fresh & (BTN_START | BTN_A | BTN_B | BTN_SELECT)) { /* straight to the choice */
        next(t, TITLE_WAIT);
        return TITLE_STAY;
    }
    if (t->scene == TITLE_WAIT) {
        if (fresh & (BTN_START | BTN_A)) {
            t->open = t->choice == TITLE_LOAD;
            t->scene_clock = 0;
            return t->choice;
        }
        if (t->has_save && fresh & (BTN_UP | BTN_DOWN | BTN_SELECT)) {
            const int step = fresh & BTN_UP ? CHOICES - 1 : 1;
            t->choice = (TitleChoice)((t->choice - TITLE_NEW_GAME + step) % CHOICES + TITLE_NEW_GAME);
            t->scene_clock = 0;
            g->effect = SOUND_MOVE;
        }
    }
    if (++t->scene_clock < length[t->scene]) return TITLE_STAY;
    if (t->scene == TITLE_STORY) next(t, TITLE_SLIDE);
    else next(t, (TitleScene)(t->scene + 1));
    return TITLE_STAY;
}

/* ---- the picture ---- */

enum { BLACK = 0x0F, TILE = 8, BANK_CODE = 0, BANK_TILES = 3, NEW_ROW = 0x2A };
typedef uint8_t Picture[VIEW_H][VIEW_W];

/* The original's logo: rows of tiles, each with its place in the NES's video memory. */
enum {
    STRINGS = 0xA2E1, FIRST_LOGO = 0x09, LAST_LOGO = 0x11, FIRST_LINE = 0x1E, LAST_LINE = 0x24, PUSH_START = 0x20,
    LOGO_TILES = 0xCA23, LOGO_TILES_2 = 0xD304, LETTER_BASE = 0x1000
};
enum { NOTHING, FACE, RIM, RING }; /* the logo's colors */

/* "TM" stands beside the last letters. */
static bool is_tm(int x, int y) { return x >= 170 && y >= 84; }

typedef uint8_t Logo[VIEW_H][VIEW_W];

static void load_logo(const Rom *rom, Logo logo) {
    static uint8_t chr[CHR_SIZE];
    memset(chr, 0, sizeof chr);
    memset(logo, NOTHING, sizeof(Logo));
    rom_unpack_tiles(rom, BANK_TILES, LOGO_TILES, chr);
    rom_unpack_tiles(rom, BANK_TILES, LOGO_TILES_2, chr);
    for (int s = FIRST_LOGO; s <= LAST_LOGO; s++) {
        unsigned at = rom_word(rom, BANK_CODE, STRINGS + (unsigned)s * 2);
        int cell = (rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & 0x3FF;
        for (at += 2; rom_byte(rom, BANK_CODE, at) != NEW_ROW; at++, cell++) {
            const uint8_t *tile = chr + LETTER_BASE + rom_byte(rom, BANK_CODE, at) * 16;
            for (int y = 0; y < TILE; y++)
                for (int x = 0; x < TILE; x++)
                    logo[cell / 32 * TILE + y][cell % 32 * TILE + x] = (uint8_t)((tile[y] >> (7 - x) & 1) | (tile[y + 8] >> (7 - x) & 1) << 1);
        }
    }
}

/* One line of what the original says under it. */
static void draw_line(const Rom *rom, int line, int down, const uint8_t colors[SIGN_LINES], Picture out) {
    unsigned at = rom_word(rom, BANK_CODE, STRINGS + (unsigned)line * 2);
    const int cell = (rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & 0x3FF;
    int left = cell % 32 * TILE;
    for (at += 2; rom_byte(rom, BANK_CODE, at) != NEW_ROW; at++, left += TILE)
        render_sign(rom, rom_byte(rom, BANK_CODE, at), left, cell / 32 * TILE + down, colors, out);
}

static void draw_text(const Rom *rom, const char *text, int left, int top, const uint8_t colors[SIGN_LINES], Picture out) {
    for (; *text; text++, left += TILE) render_sign(rom, *text, left, top, colors, out);
}

static const uint8_t gold[SIGN_LINES] = { 0x37, 0x37, 0x27, 0x27, 0x27, 0x17, 0x17, 0x17 };
static const uint8_t dim[SIGN_LINES] = { 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17 };
static const uint8_t plain[SIGN_LINES] = { 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27 };

/* The choices, with a bell beside the one he is on. */
static void draw_choices(const Title *t, const Rom *rom, int top, bool fancy, Picture out) {
    enum { LEFT = 100, APART = 10, BELL_LEFT = 86, BELL_W = 8, BELL_H = 7 };
    static const char bell[BELL_H][BELL_W + 1] = { "...3....", "..322...", "..322...", "..322...", ".32222..", "3222222.", "...1...." };
    static const char *const name[CHOICES] = { "NEW GAME", "CONTINUE", "LOAD" };
    static const uint8_t shade[] = { BLACK, 0x17, 0x27, 0x37 };
    for (int i = 0; i < CHOICES; i++) {
        const bool here = i == (int)t->choice - TITLE_NEW_GAME;
        draw_text(rom, name[i], LEFT, top + i * APART, fancy ? here ? gold : dim : plain, out);
        for (int y = 0; here && y < BELL_H; y++)
            for (int x = 0; x < BELL_W; x++)
                if (bell[y][x] != '.') out[top + i * APART + y][BELL_LEFT + x] = fancy ? shade[bell[y][x] - '0'] : 0x27;
    }
}

static void paint_original(const Title *t, const Rom *rom, const Logo logo, Picture out) {
    enum { CHOICES_TOP = 137 };
    static const uint8_t colors[] = { BLACK, 0x11, 0x27, 0x04 };
    memset(out, BLACK, sizeof(Picture));
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) out[y][x] = colors[logo[y][x]];
    for (int line = FIRST_LINE; line <= LAST_LINE; line++)
        if (line != PUSH_START || !t->has_save) draw_line(rom, line, 0, plain, out);
    if (t->has_save) draw_choices(t, rom, CHOICES_TOP, false, out);
}

static void paint_scene(int frame, Picture out) {
    static const uint8_t band_end[TITLE_BANDS] = { 12, TITLE_WATER_ROW, TITLE_ROWS };
    memset(out, BLACK, sizeof(Picture));
    for (int row = 0, band = 0; row < TITLE_ROWS; row++) {
        band += row == band_end[band];
        const int more = row >= TITLE_WATER_ROW && frame ? TITLE_ROWS - TITLE_WATER_ROW + (frame - 1) * (TITLE_ROWS - TITLE_WATER_ROW) : 0;
        for (int col = 0; col < TITLE_COLS; col++) {
            const uint16_t cell = title_cell[(row + more) * TITLE_COLS + col];
            const uint8_t *tile = title_tile[cell & 0x3FFF];
            for (int y = 0; y < TILE; y++)
                for (int x = 0; x < TILE; x++) {
                    const int c = (tile[y] >> (7 - x) & 1) | (tile[y + 8] >> (7 - x) & 1) << 1;
                    if (c) out[row * TILE + y][col * TILE + x] = title_palette[band][cell >> 14][c - 1];
                }
        }
    }
}

void render_title_scene(unsigned clock, Picture out) {
    enum { WATER_CLOCK = 11 };
    paint_scene((int)(clock / WATER_CLOCK % TITLE_FRAMES), out);
}

/* The logo's own shapes: the letters blue and lit from the upper left, a dark ring where the
 * original's is purple, and the golden rim. No star shines close to it. */
static void paint_logo(const Logo logo, Picture out) {
    enum { UP = 10, CLEAR = 3 };
    for (int pass = 0; pass < 2; pass++)
        for (int y = CLEAR; y < VIEW_H - CLEAR; y++)
            for (int x = CLEAR; x < VIEW_W - CLEAR; x++) {
                const int c = logo[y][x], top = y - UP;
                if (c == NOTHING || is_tm(x, y) || top < CLEAR) continue;
                if (pass == 0)
                    for (int i = -CLEAR; i <= CLEAR; i++) memset(&out[top + i][x - CLEAR], BLACK, CLEAR * 2 + 1);
                else if (c == RIM) out[top][x] = 0x27;
                else if (c == FACE) out[top][x] = logo[y - 1][x] == FACE && logo[y][x - 1] == FACE ? 0x11 : 0x31;
            }
}

/* He stands on the near shore and looks across. */
static void paint_prince(const Game *g, const Rom *rom, Picture out) {
    enum { LEFT = 36, FEET = 188, HEAD_AWAY = 0x3B, LEGS_AWAY = 0x2B };
    static Game him;
    him = *g;
    him.x = LEFT, him.y = FEET;
    him.frame_top = HEAD_AWAY, him.frame_bottom = LEGS_AWAY;
    him.frame_between = false;
    him.shield = 0;
    art_prince(&him, rom, 0, out);
}

/* What the original says, but with the button he has for it. */
static void push_start(const Rom *rom, int down, Picture out) {
    enum { LEFT = 102, ROW = 0x3E0, COLS = 32 };
    if (!buttons_known()) {
        draw_line(rom, PUSH_START, down, gold, out);
        return;
    }
    const unsigned at = rom_word(rom, BANK_CODE, STRINGS + PUSH_START * 2);
    const int top = ((rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & ROW) / COLS * TILE + down;
    draw_text(rom, "PUSH", LEFT, top, gold, out);
    buttons_draw(SIGN_START, 1, LEFT + 5 * TILE, top, out);
}

static void paint_new(const Title *t, const Game *g, const Rom *rom, const Logo logo, Picture out) {
    enum { BLINK = 30, PUSH_DOWN = 70, CHOICES_TOP = 210 };
    render_title_scene(t->clock, out);
    paint_logo(logo, out);
    paint_prince(g, rom, out);
    if (t->has_save) draw_choices(t, rom, CHOICES_TOP, true, out);
    else if (t->scene != TITLE_WAIT || t->scene_clock / BLINK % 3 != 2) push_start(rom, PUSH_DOWN, out);
}

void render_title(const Title *t, const Game *g, const Rom *rom, Picture out) {
    static Logo logo;
    static Picture whole;
    if (t->scene == TITLE_STORY) {
        const int clock = t->scene_clock < STORY_RISE ? t->scene_clock : STORY_RISE;
        render_prologue(g, rom, painted(g), clock * 11 / 32, out);
        return;
    }
    memset(out, BLACK, sizeof(Picture));
    if (t->scene == TITLE_DARK) return;
    load_logo(rom, logo);
    if (painted(g)) paint_new(t, g, rom, logo, whole);
    else paint_original(t, rom, logo, whole);
    /* It comes down from above the screen. */
    const int up = t->scene == TITLE_SLIDE ? SLIDE_LENGTH - t->scene_clock : 0;
    memcpy(out[0], whole[up], (size_t)(VIEW_H - up) * VIEW_W);
}
