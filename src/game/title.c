#include "title.h"

#include "art.h"
#include "buttons.h"
#include "ending_art.h"
#include "menu_art.h"
#include "menu_draw.h"
#include "rich_art.h"
#include "rich_page.h"
#include "title_art.h"

#include <string.h>

/* As long as in the original. The picture comes down a line a step, and the story rises until
 * its last picture is on the screen, which stays a while. Our own text is shorter. */
enum { SLIDE_LENGTH = 222, WAIT_LENGTH = 385, DARK_LENGTH = 5 };
static const struct { uint16_t rise, rise_new, rest; } story[] = { [ROM_USA] = { 5590, 5356, 116 }, [ROM_JAPAN] = { 4830, 4667, 208 } };

static int story_rise(const Title *t, const Game *g) { return change_on(g, CHANGE_STORY_TEXT) ? story[t->release].rise_new : story[t->release].rise; }
static bool tells(const Title *t) { return t->scene == TITLE_STORY || t->scene == TITLE_OPENING; }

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

void title_open(Title *t, Game *g, const Rom *rom, bool has_save) {
    *t = (Title){ .open = true, .has_save = has_save, .choice = has_save ? TITLE_CONTINUE : TITLE_NEW_GAME, .before = 0xFF, .version = t->version, .checks = t->checks, .release = rom->release };
    g->jingle = g->effect = SOUND_NONE;
    g->coins_heard = 0;
    play_music(t, g);
}

/* The choices there are now, from top to bottom. Without a save and Quit there is only a new game, and no list. */
enum { CHOICES = 4 };
static int choices(const Title *t, const Game *g, TitleChoice list[CHOICES]) {
    int count = 0;
    list[count++] = TITLE_NEW_GAME;
    if (t->has_save) list[count++] = TITLE_CONTINUE, list[count++] = TITLE_LOAD;
    if (change_on(g, CHANGE_QUIT)) list[count++] = TITLE_QUIT;
    return count;
}

/* Where the highlight is on the list. */
static int chosen(const Title *t, const TitleChoice list[], int count) {
    for (int i = 0; i < count; i++)
        if (list[i] == t->choice) return i;
    return 0;
}

/* Where one of them is written: under each other, or all four in two columns, as there is no
 * room for more lines. */
enum { NAME_W = 64, BELL_APART = 14, LINES_APART = 10 };
typedef struct { int x, y; } NamePlace;
static NamePlace name_place(const Game *g, int count, int i) {
    enum { MIDDLE = 100, LEFT = 64, RIGHT = 144, TOP = 212, TOP_ORIGINAL = 137, ROWS = 2 };
    const int top = painted(g) ? TOP : TOP_ORIGINAL;
    if (count < CHOICES) return (NamePlace){ MIDDLE, (count > ROWS && painted(g) ? top - 2 : top) + i * LINES_APART };
    return (NamePlace){ i < ROWS ? LEFT : RIGHT, top + i % ROWS * LINES_APART };
}

/* In the lower right corner. */
enum { VERSION_RIGHT = 246, VERSION_TOP = 226, LETTER_W = 8, SIGN_APART = 2 * LETTER_W };
static int version_left(const char *version) { return VERSION_RIGHT - (menu_text_length(version) + 1) * LETTER_W; }
static bool shows_version(const Title *t, const Game *g) { return t->version && *t->version && change_on(g, CHANGE_VERSION); }

bool title_checks(const Title *t, const Game *g) { return t->checks && t->scene == TITLE_WAIT && shows_version(t, g); }

bool title_tap_version(const Title *t, const Game *g, int x, int y) {
    enum { FINGER = 6 }; /* that much room around it */
    return title_checks(t, g) && x >= version_left(t->version) - SIGN_APART - FINGER && y >= VERSION_TOP - FINGER;
}

bool title_tap(Title *t, const Game *g, int x, int y) {
    TitleChoice list[CHOICES];
    const int count = choices(t, g, list);
    if (t->scene != TITLE_WAIT || count < 2) return true;
    for (int i = 0; i < count; i++) {
        const NamePlace at = name_place(g, count, i);
        if (x < at.x - BELL_APART || x >= at.x + NAME_W || y < at.y - 1 || y >= at.y + LINES_APART - 1) continue;
        t->choice = list[i];
        return true;
    }
    return t->choice != TITLE_QUIT;
}

TitleChoice title_step(Title *t, Game *g, uint8_t buttons) {
    const int told = story_rise(t, g) + story[t->release].rest;
    const int length[] = {
        [TITLE_SLIDE] = SLIDE_LENGTH, [TITLE_WAIT] = WAIT_LENGTH, [TITLE_DARK] = DARK_LENGTH, [TITLE_STORY] = told, [TITLE_OPENING] = told,
    };
    const uint8_t fresh = buttons & (uint8_t)~t->before;
    t->before = buttons;
    t->clock++;
    if (t->plays != painted(g)) play_music(t, g); /* a switch was flipped */
    if (t->scene == TITLE_OPENING) {
        t->open = !(fresh & (BTN_START | BTN_A)) && ++t->scene_clock < length[TITLE_OPENING];
        return t->open ? TITLE_STAY : TITLE_NEW_GAME;
    }
    if (t->scene != TITLE_WAIT && fresh & (BTN_START | BTN_A | BTN_B | BTN_SELECT)) { /* straight to the choice */
        next(t, TITLE_WAIT);
        return TITLE_STAY;
    }
    if (t->scene == TITLE_WAIT) {
        TitleChoice list[CHOICES];
        const int count = choices(t, g, list), here = chosen(t, list, count);
        t->choice = list[here]; /* Quit can be switched off */
        if (fresh & (BTN_START | BTN_A)) {
            if (t->choice == TITLE_NEW_GAME && change_on(g, CHANGE_OPENING)) {
                next(t, TITLE_OPENING);
                return TITLE_STAY;
            }
            t->open = t->choice == TITLE_LOAD || t->choice == TITLE_QUIT;
            t->scene_clock = 0;
            return t->choice;
        }
        if (count > 1 && fresh & (BTN_UP | BTN_DOWN | BTN_SELECT | (count == CHOICES ? BTN_LEFT | BTN_RIGHT : 0))) {
            t->choice = list[(here + (fresh & BTN_UP ? count - 1 : fresh & (BTN_LEFT | BTN_RIGHT) ? CHOICES / 2 : 1)) % count];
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
typedef Color View[VIEW_H][VIEW_W];

/* The original's logo and the lines under it: rows of tiles, each with its place in the
 * NES's video memory. The Japanese release has a logo and lines of its own. */
enum { TILE_LISTS = 0x811C, LOGO_LISTS = 11, FIRST_LOGO = 0x09, LAST_LOGO = 0x14, LETTER_BASE = 0x1000 };
typedef struct {
    uint16_t strings; /* the table of them all */
    uint8_t first_line, last_line, push_start;
    uint8_t push_down; /* from the original's place to ours */
} Lines;
static const Lines release_lines[] = {
    [ROM_USA] = { .strings = 0xA2E1, .first_line = 0x1E, .last_line = 0x24, .push_start = 0x20, .push_down = 70 },
    [ROM_JAPAN] = { .strings = 0xA2F4, .first_line = 0, .last_line = 2, .push_start = 1, .push_down = 78 },
};

static unsigned line_at(const Rom *rom, int line) {
    return rom_word(rom, BANK_CODE, release_lines[rom->release].strings + (unsigned)line * 2);
}

enum { NOTHING, FACE, RIM, RING }; /* the logo's colors; the Japanese one has blue for the ring and purple for the face */

/* "TM" stands beside the USA logo's last letters. */
static bool is_tm(const Rom *rom, int x, int y) { return rom->release == ROM_USA && x >= 170 && y >= 84; }

typedef uint8_t Logo[VIEW_H][VIEW_W];

static void put_logo_tile(const uint8_t *tile, int cell, Logo logo) {
    for (int y = 0; y < TILE; y++)
        for (int x = 0; x < TILE; x++)
            logo[cell / 32 * TILE + y][cell % 32 * TILE + x] = (uint8_t)((tile[y] >> (7 - x) & 1) | (tile[y + 8] >> (7 - x) & 1) << 1);
}

static void load_logo(const Rom *rom, Logo logo) {
    static uint8_t chr[CHR_SIZE];
    memset(chr, 0, sizeof chr);
    memset(logo, NOTHING, sizeof(Logo));
    for (unsigned i = 0; i < 2; i++) rom_unpack_tiles(rom, BANK_TILES, rom_word(rom, BANK_TILES, TILE_LISTS + (LOGO_LISTS + i) * 2), chr);
    for (int s = FIRST_LOGO; s <= LAST_LOGO; s++) {
        unsigned at = line_at(rom, s);
        int cell = (rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & 0x3FF;
        for (at += 2; rom_byte(rom, BANK_CODE, at) != NEW_ROW; at++, cell++)
            put_logo_tile(chr + LETTER_BASE + rom_byte(rom, BANK_CODE, at) * 16, cell, logo);
    }
    /* This one's tile has the number that ends a row, so the original puts it there by itself. */
    enum { ALONE = 0x165 };
    if (rom->release == ROM_JAPAN) put_logo_tile(chr + LETTER_BASE + NEW_ROW * 16, ALONE, logo);
}

/* One line of what the original says under it. */
static void draw_line(const Rom *rom, int line, int down, const uint8_t colors[SIGN_LINES], View out) {
    unsigned at = line_at(rom, line);
    const int cell = (rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & 0x3FF;
    int left = cell % 32 * TILE;
    for (at += 2; rom_byte(rom, BANK_CODE, at) != NEW_ROW; at++, left += TILE)
        render_sign(rom, rom_byte(rom, BANK_CODE, at), left, cell / 32 * TILE + down, colors, out);
}

static void draw_text(const Rom *rom, const char *text, int left, int top, const uint8_t colors[SIGN_LINES], View out) {
    for (; *text; text++, left += TILE) render_sign(rom, *text, left, top, colors, out);
}

static const uint8_t gold[SIGN_LINES] = { 0x37, 0x37, 0x27, 0x27, 0x27, 0x17, 0x17, 0x17 };
static const uint8_t dim[SIGN_LINES] = { 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17, 0x17 };
static const uint8_t plain[SIGN_LINES] = { 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27, 0x27 };

/* The choices, with a bell beside the one he is on. */
static void draw_choices(const Title *t, const Game *g, const Rom *rom, bool fancy, View out) {
    enum { BELL_W = 8, BELL_H = 7 };
    static const char bell[BELL_H][BELL_W + 1] = { "...3....", "..322...", "..322...", "..322...", ".32222..", "3222222.", "...1...." };
    static const char *const name[] = { [TITLE_NEW_GAME] = "NEW GAME", [TITLE_CONTINUE] = "CONTINUE", [TITLE_LOAD] = "LOAD", [TITLE_QUIT] = "QUIT" };
    static const uint8_t shade[] = { BLACK, 0x17, 0x27, 0x37 };
    TitleChoice list[CHOICES];
    const int count = choices(t, g, list), on = chosen(t, list, count);
    for (int i = 0; i < count; i++) {
        const bool here = i == on;
        const NamePlace at = name_place(g, count, i);
        draw_text(rom, name[list[i]], at.x, at.y, fancy ? here ? gold : dim : plain, out);
        for (int y = 0; here && y < BELL_H; y++)
            for (int x = 0; x < BELL_W; x++)
                if (bell[y][x] != '.') out[at.y + y][at.x - BELL_APART + x] = fancy ? shade[bell[y][x] - '0'] : 0x27;
    }
}

static bool has_list(const Title *t, const Game *g) {
    TitleChoice list[CHOICES];
    return choices(t, g, list) > 1;
}

static void paint_original(const Title *t, const Game *g, const Rom *rom, const Logo logo, View out) {
    static const uint8_t colors[] = { BLACK, 0x11, 0x27, 0x04 };
    color_fill(out[0], BLACK, VIEW_H * VIEW_W);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) out[y][x] = colors[logo[y][x]];
    const Lines *lines = &release_lines[rom->release];
    for (int line = lines->first_line; line <= lines->last_line; line++)
        if (line != lines->push_start || !has_list(t, g)) draw_line(rom, line, 0, plain, out);
    if (has_list(t, g)) draw_choices(t, g, rom, false, out);
}

static void paint_scene(int frame, View out) {
    static const uint8_t band_end[TITLE_BANDS] = { 12, TITLE_WATER_ROW, TITLE_ROWS };
    color_fill(out[0], BLACK, VIEW_H * VIEW_W);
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

void render_title_scene(unsigned clock, View out) {
    enum { WATER_CLOCK = 11 };
    paint_scene((int)(clock / WATER_CLOCK % TITLE_FRAMES), out);
}

/* The logo's own shapes: the letters blue and lit from the upper left, a dark ring where the
 * original's is purple, and the golden rim. No star shines close to it. */
static void paint_logo(const Rom *rom, const Logo logo, View out) {
    enum { CLEAR = 3 };
    const bool japan = rom->release == ROM_JAPAN;
    const int up = japan ? 18 : 10, face = japan ? RING : FACE;
    for (int pass = 0; pass < 2; pass++)
        for (int y = CLEAR; y < VIEW_H - CLEAR; y++)
            for (int x = CLEAR; x < VIEW_W - CLEAR; x++) {
                const int c = logo[y][x], top = y - up;
                if (c == NOTHING || is_tm(rom, x, y) || top < CLEAR) continue;
                if (pass == 0)
                    for (int i = -CLEAR; i <= CLEAR; i++) color_fill(&out[top + i][x - CLEAR], BLACK, CLEAR * 2 + 1);
                else if (c == RIM) out[top][x] = 0x27;
                else if (c == face) out[top][x] = logo[y - 1][x] == face && logo[y][x - 1] == face ? 0x11 : 0x31;
            }
}

static void paint_rich_logo(const Rom *rom, const Logo logo, View out) {
    static Logo part;
    const bool japan = rom->release == ROM_JAPAN;
    const int up = japan ? 18 : 10, face = japan ? RING : FACE;
    memset(part, NOTHING, sizeof part);
    for (int y = up; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (!is_tm(rom, x, y)) part[y - up][x] = logo[y][x] == RIM ? RIM : logo[y][x] == face ? FACE : NOTHING;
    rich_logo(part, out);
}

/* He stands on the near shore and looks across. */
static void paint_prince(const Game *g, const Rom *rom, View out) {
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
static void push_start(const Rom *rom, View out) {
    enum { LEFT = 102, ROW = 0x3E0, COLS = 32 };
    const int line = release_lines[rom->release].push_start, down = release_lines[rom->release].push_down;
    if (!buttons_known()) {
        draw_line(rom, line, down, gold, out);
        return;
    }
    const unsigned at = line_at(rom, line);
    const int top = ((rom_byte(rom, BANK_CODE, at) << 8 | rom_byte(rom, BANK_CODE, at + 1)) & ROW) / COLS * TILE + down;
    draw_text(rom, "PUSH", LEFT, top, gold, out);
    buttons_draw(SIGN_START, 1, LEFT + 5 * TILE, top, out);
}

static void paint_new(const Title *t, const Game *g, const Rom *rom, const Logo logo, View out) {
    enum { BLINK = 30 };
    if (art_rich(g)) {
        rich_title(t->clock, out);
        paint_rich_logo(rom, logo, out);
    } else {
        render_title_scene(t->clock, out);
        paint_logo(rom, logo, out);
    }
    paint_prince(g, rom, out);
    if (has_list(t, g)) draw_choices(t, g, rom, true, out);
    else if (t->scene != TITLE_WAIT || t->scene_clock / BLINK % 3 != 2) push_start(rom, out);
}

/* In our own letters, on whatever is there. */
static void paint_version(const char *version, bool checks, View out) {
    enum { TOP = VERSION_TOP };
    const int font = DIM_TEXT;
    int x = version_left(version);
    if (checks) buttons_draw(SIGN_CHECK, 1, x - SIGN_APART + 2, TOP, out);
    menu_draw_tile(menu_font[font]['v' - ' '], GOLD, x, TOP, true, false, false, out);
    for (; *version; version++) menu_draw_tile(menu_font[font][*version - ' '], GOLD, x += TILE, TOP, true, false, false, out);
}

/* ---- the story over the picture ---- */

/* How much of the picture's light is left, in 16ths. It fades as the story begins. */
static int story_light(const Title *t) {
    enum { FULL = 16, LEAST = 7, FADE_CLOCK = 4 };
    const int light = FULL - (tells(t) ? t->scene_clock / FADE_CLOCK * 2 : 0);
    return light > LEAST ? light : LEAST;
}

static Color dimmed(Color c, int light) {
    enum { FULL = 16, HALFWAY = 12, ROW = 16 };
    if (light >= FULL) return c;
    if (!(c & COLOR_RICH)) { /* an NES color goes to a darker row, and only the darkest to black: else the towers would go as well */
        if (c < ROW || (c & 15) > 12) return BLACK;
        const int rows = light >= HALFWAY ? 1 : 2, row = c / ROW - rows;
        return (Color)((row > 0 ? row : 0) * ROW + c % ROW);
    }
    return (Color)(COLOR_RICH | (c >> 10 & 31) * light / FULL << 10 | (c >> 5 & 31) * light / FULL << 5 | (c & 31) * light / FULL);
}

static void paint_story(const Title *t, const Game *g, const Rom *rom, int clock, View out) {
    enum { CLEAR = 0x7F }; /* no color */
    static View page;
    const bool rich = art_rich(g);
    const int light = story_light(t);
    if (rich) rich_title(t->clock, out);
    else render_title_scene(t->clock, out);
    paint_prince(g, rom, out);
    if (rich) rich_rest(out[0], VIEW_H * VIEW_W);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++) out[y][x] = dimmed(out[y][x], light);
    if (!tells(t)) return;
    if (rich) { /* the letters get their shine and a shadow */
        render_prologue(g, rom, true, clock, out);
        rich_page(out[0], VIEW_W, VIEW_H, VIEW_W, RICH_DARK);
        return;
    }
    color_fill(page[0], CLEAR, VIEW_H * VIEW_W);
    render_prologue(g, rom, true, clock, page);
    for (int y = 0; y < VIEW_H; y++) /* first black around them */
        for (int x = 0; x < VIEW_W; x++)
            if (page[y][x] != CLEAR)
                for (int i = y ? y - 1 : 0; i <= y + 1 && i < VIEW_H; i++)
                    for (int j = x ? x - 1 : 0; j <= x + 1 && j < VIEW_W; j++) out[i][j] = BLACK;
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < VIEW_W; x++)
            if (page[y][x] != CLEAR) out[y][x] = page[y][x];
}

/* It comes down from above the screen. */
static int lines_above(const Title *t) { return t->scene == TITLE_SLIDE ? SLIDE_LENGTH - t->scene_clock : 0; }

void render_title_beside(const Title *t, const Game *g, WidePicture *picture) {
    if (!painted(g) || !art_rich(g)) return;
    rich_title_beside(t->clock, lines_above(t), picture);
    if (!tells(t)) return;
    const int left = (picture->w - VIEW_W) / 2, light = story_light(t);
    for (int y = 0; y < VIEW_H; y++)
        for (int x = 0; x < left; x++) {
            Color *row = picture->dot[y];
            row[x] = dimmed(row[x], light);
            row[left + VIEW_W + x] = dimmed(row[left + VIEW_W + x], light);
        }
}

void render_title(const Title *t, const Game *g, const Rom *rom, View out) {
    static Logo logo;
    static View whole;
    if (tells(t) || t->scene == TITLE_DARK) {
        const int rise = story_rise(t, g), clock = t->scene_clock < rise ? t->scene_clock : rise;
        if (painted(g)) {
            paint_story(t, g, rom, clock, out);
            return;
        }
        color_fill(out[0], BLACK, VIEW_H * VIEW_W);
        if (tells(t)) render_prologue(g, rom, false, clock, out);
        return;
    }
    color_fill(out[0], BLACK, VIEW_H * VIEW_W);
    load_logo(rom, logo);
    if (painted(g)) paint_new(t, g, rom, logo, whole);
    else paint_original(t, g, rom, logo, whole);
    if (shows_version(t, g)) paint_version(t->version, t->checks, whole);
    if (painted(g) && art_rich(g)) rich_page(whole[0], VIEW_W, VIEW_H, VIEW_W, RICH_DARK);
    const int up = lines_above(t);
    memcpy(out[0], whole[up], (size_t)(VIEW_H - up) * sizeof out[0]);
}
