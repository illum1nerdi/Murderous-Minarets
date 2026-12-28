#include "ending.h"

#include "coins.h"
#include "ending_art.h"

/* Tables in the original's code bank. */
enum { FLASH_COLORS = 0xF76E, FIRE_FRAMES = 0xF817, SPLASH_FRAMES = 0xF81B, FIRE_ENDS = 0xF81F };
enum { FIGURE_Y = 0xF907, FIGURE_X = 0xF911, FIGURE_FRAMES = 0xF91B, WALK_FRAMES = 0xF992, TALK_FRAMES = 0xFA02 };
enum { FIRES = 15, FIGURES = 10, PRINCE_PARTS = 4, THRONE_SCREEN = 0xA8 };

static uint8_t table(const Rom *rom, int at, int i) {
    return rom_byte(rom, 0, (unsigned)(at + i));
}

static void next(Game *g, EndingScene scene) {
    static const uint8_t music[] = {
        [ENDING_FIRE] = SOUND_FIRE, [ENDING_STORY] = SOUND_HOMECOMING, [ENDING_CREDITS] = SOUND_THRONE, [ENDING_DONE] = 0,
    };
    g->ending = (uint8_t)scene;
    g->music = music[scene];
    g->ending_clock = 0;
}

static void clear(Game *g) {
    enemies_clear(g);
    g->sword = g->second = g->mace = (Sword){ 0 };
    g->flash = 0;
}

bool ending_watch(Game *g) {
    if (g->room.id != ROOM_LAST || !g->enemy[0].gone || coins_lie_about(g)) return false;
    clear(g);
    next(g, ENDING_FLASH);
    return true;
}

static void show(Enemy *e, uint8_t x, uint8_t y, uint8_t frame) {
    *e = (Enemy){ .type = KIND_NONE, .built = true, .x = x, .y = y, .view_x = x, .view_y = y, .frame = frame, .twin = -1, .body = -1 };
}

/* Each fire falls in a column of its own, and bursts on the ground. */
static void rain(Game *g, const Rom *rom, bool more) {
    enum { SPEED = 2, BURST = 4 };
    for (int i = 0; i < FIRES; i++) {
        Enemy *e = &g->enemy[i];
        if (!e->built) {
            if (more && ((g->roll + i) & 0x3F) == 0) show(e, (uint8_t)(i * 16), 0, table(rom, FIRE_FRAMES, 0));
        } else if (e->view_y < table(rom, FIRE_ENDS, i)) {
            e->view_y += SPEED;
            e->frame = table(rom, FIRE_FRAMES, g->clock >> 4 & 3);
        } else if ((g->clock & 15) == 0) {
            if (e->heading == BURST) e->built = false;
            else e->frame = table(rom, SPLASH_FRAMES, e->heading++);
        }
    }
}

static void enter_throne_room(Game *g, const Rom *rom) {
    room_load(&g->room, rom, ROOM_THRONE, MODE_SINGLE, THRONE_SCREEN);
    room_load_ending(&g->room, rom);
    g->screen = g->scroll = 0;
    g->fade = 0;
    clear(g);
    for (int i = 0; i < FIGURES; i++)
        show(&g->enemy[i], table(rom, FIGURE_X, i), table(rom, FIGURE_Y, i), table(rom, FIGURE_FRAMES, i));
}

bool ending_hold(Game *g, const Rom *rom, uint8_t buttons) {
    enum { FLASH_LENGTH = 0x80 * 2, RAIN_LENGTH = 0x80 * 8, LAST_FIRE = 0x60 * 8, FADE_CLOCK = 8, WAIT = 0x50 * 2, TALK_LENGTH = CAPTION_LENGTH * 3, HURRY = 5, READ = 60, MEET_AT = 0x98 };
    Enemy *e = g->enemy;
    if (g->ending == ENDING_NONE) return false;
    const bool scrolls = g->ending == ENDING_STORY || g->ending == ENDING_CREDITS;
    g->ending_clock += scrolls && buttons & BTN_A && change_on(g, CHANGE_HURRY) ? HURRY : 1;
    switch (g->ending) {
    case ENDING_FLASH:
        if ((g->clock & 1) == 0) {
            g->flash = 1;
            g->flash_color = table(rom, FLASH_COLORS, g->roll & 15) & 0x3F;
        }
        if (g->ending_clock < FLASH_LENGTH) break;
        g->flash = 0;
        room_load_ending(&g->room, rom);
        next(g, ENDING_FIRE);
        break;
    case ENDING_FIRE:
        rain(g, rom, g->ending_clock < LAST_FIRE);
        if (g->ending_clock == RAIN_LENGTH) next(g, ENDING_FADE);
        break;
    case ENDING_FADE:
        if (g->ending_clock % FADE_CLOCK || ++g->fade < FADE_STEPS) break;
        clear(g);
        g->fade = 0;
        next(g, ENDING_STORY);
        break;
    case ENDING_STORY:
        if (g->ending_clock < story_length(rom)) break;
        enter_throne_room(g, rom);
        next(g, ENDING_THRONE);
        break;
    case ENDING_THRONE:
        if (g->ending_clock == WAIT) next(g, ENDING_WALK);
        break;
    case ENDING_WALK:
        for (int i = 0; i < PRINCE_PARTS; i++) {
            if (g->ending_clock % 4 == 0) e[i].view_x--;
            e[i].frame = table(rom, WALK_FRAMES, i * 4 + (g->clock >> 4 & 3));
        }
        if (e[0].view_x < MEET_AT) next(g, ENDING_TALK);
        break;
    default:
        for (int i = 0; i < FIGURES; i++) e[i].frame = table(rom, TALK_FRAMES, i * 2 + (g->clock >> 6 & 1));
        if (g->ending == ENDING_TALK) {
            if (g->ending_clock == TALK_LENGTH) next(g, ENDING_CREDITS);
        } else if (g->ending == ENDING_CREDITS) {
            if (g->ending_clock >= credits_length(rom)) next(g, ENDING_DONE);
        } else if (buttons & BTN_A) {
            if (g->ending_clock > READ) game_start(g, rom);
            else g->ending_clock = 0; /* he may still be hurrying the credits along */
        }
    }
    return true;
}
