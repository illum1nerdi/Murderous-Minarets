#include "bells.h"

#include "art.h"
#include "coins.h"
#include "world.h"

enum { BELL_FRAME = 0x8A, BELL_Y = 0x48, FLASH_COLORS = 0xF76E, BELL_X = 0xF4D1, CLOSED_SCREENS = 0x835D, GATE_SCREENS = 0x8372, FLAMES_BELOW = 0xB56C, FLAME_TOPS = 0xB570 };
enum { ALL_BELLS = (1 << BELL_COUNT) - 1 };
enum { FLASH_LENGTH = 0x80, HOLD_LENGTH = 0x30, OFFER_LENGTH = 0x40, BURN_LENGTH = 0xA0, JUST_NOW = 0xFF };
enum { FLAME_BOTTOM = 18, FLAME_TOP = 19 }; /* slots of the Holy Flame */

static int count(uint8_t bits) {
    int n = 0;
    for (; bits; bits &= bits - 1) n++;
    return n;
}

int bells_taken(const Game *g) { return count(g->bells_taken) + g->bells_again; }
int bells_burned(const Game *g) { return count(g->bells_burned) + g->again_burned; }

/* The bits, and as many more from the lowest free ones. */
static uint8_t filled(uint8_t bits, uint8_t free, int more) {
    for (; more > 0 && free; more--, free &= free - 1) bits |= free & (uint8_t)-free;
    return bits;
}

uint8_t bells_shown(const Game *g) { return filled(g->bells_taken, ALL_BELLS & ~g->bells_taken, g->bells_again); }
uint8_t bells_shown_burned(const Game *g) { return filled(g->bells_burned, ALL_BELLS & ~g->bells_taken, g->again_burned); }

/* In the Japanese release a boss that came back has a bell again, and it counts like any
 * other. The USA release counts each tower's once. */
static void take(Game *g, const Rom *rom) {
    const uint8_t bell = (uint8_t)(1 << bell_tower(g->room.id));
    if (!(g->bells_taken & bell)) {
        if (bells_taken(g) < BELL_COUNT) g->bells_taken |= bell;
        else if (g->bells_again > g->again_burned) g->bells_again--, g->bells_taken |= bell; /* its own is better */
    } else if (rom->release == ROM_JAPAN && bells_taken(g) < BELL_COUNT) g->bells_again++;
}

int bell_tower(int room) {
    for (int i = 0; i < BELL_COUNT; i++) if (world_bells[i].room == room) return i;
    return -1;
}

/* The boss of this tower left a heart, or will, and it was not taken. */
static bool heart_waits(const Game *g, int tower) {
    return change_on(g, CHANGE_BOSS_HEARTS) && !(g->hearts_taken >> world_bells[tower].room & 1);
}

bool tower_shut(const Game *g, int tower) { return g->bells_taken >> tower & 1 && !heart_waits(g, tower); }

static uint8_t bell_x(const Game *g, const Rom *rom) { return rom_byte(rom, 0, BELL_X + (unsigned)g->room.id - 0x0F); }

/* On the ground he can walk to, nearest to this place but clear of the bell. No enemy is left
 * to use the shot's slot, where no sword strikes it. */
static void leave_heart(Game *g, const Rom *rom, int x, int y) {
    enum { HIGHEST = BELL_Y + 0x28 };
    if (y < HIGHEST) y = HIGHEST;
    coins_ground(g, &x, &y);
    room_load_heart(&g->room, rom);
    g->shot.straight = false;
    g->shot.lobbed = 0;
    g->enemy[SHOT_SLOT] = (Enemy){ .type = KIND_HEART, .built = true, .x = (uint8_t)x, .y = (uint8_t)y, .view_y = 0xF0, .hidden = true, .twin = -1, .body = -1 };
}

void bells_place_heart(Game *g, const Rom *rom) {
    if (!is_bell_room(g->room.id) || g->enemy[0].built) return;
    const int tower = bell_tower(g->room.id);
    if (g->bells_taken >> tower & 1 && heart_waits(g, tower)) leave_heart(g, rom, bell_x(g, rom), 0);
}

void bells_change_room(Game *g, const Rom *rom) {
    if (g->room.id == ROOM_START && bells_burned(g) == BELL_COUNT) {
        for (int s = 0; s < 4; s++) room_show_screen(&g->room, rom, s, rom_byte(rom, 1, GATE_SCREENS + (unsigned)s));
    } else if (g->room.id == 0) {
        for (int i = 0; i < BELL_COUNT; i++)
            for (int s = 0; s < ROOM_SCREENS; s++)
                if (tower_shut(g, i) && world_bells[i].original >> s & 1)
                    room_show_screen(&g->room, rom, s, rom_byte(rom, 1, CLOSED_SCREENS + (unsigned)s));
    }
}

bool bells_watch(Game *g) {
    if (!is_bell_room(g->room.id)) return false;
    if (g->bell_scene == BELL_NONE && g->enemy[0].slain) g->bell_scene = BELL_FLASHES;
    else if (g->bell_scene == BELL_HANGS && g->enemy[HEART_SLOT].slain) g->bell_scene = BELL_HELD;
    else return false;
    g->bell_clock = 0;
    return true;
}

void bells_offer(Game *g) {
    if (g->room.id != 0 || g->bell_scene != BELL_NONE || bells_taken(g) == bells_burned(g)) return;
    g->bell_scene = BELL_OFFERED;
    g->bell_clock = JUST_NOW;
}

/* The boss is gone, and its bell hangs in the room. */
static void show_bell(Game *g, const Rom *rom) {
    static const uint8_t colors[3] = { 0x10, 0x30, 0x00 };
    int x = g->x, y = g->y;
    coins_boss_place(g, &x, &y);
    enemies_clear(g);
    if (heart_waits(g, bell_tower(g->room.id))) leave_heart(g, rom, x, y);
    if (change_on(g, CHANGE_SHOWER)) coins_shower(g, x, y, &boss_shower);
    g->enemy[HEART_SLOT] = (Enemy){ .type = KIND_BELL, .built = true, .x = bell_x(g, rom),
                                    .y = BELL_Y, .view_y = 0xF0, .hidden = true, .frame = BELL_FRAME, .twin = -1, .body = -1 };
    for (int i = 0; i < 3; i++) g->room.palette[16 + 5 + i] = colors[i];
    g->bell_scene = BELL_HANGS;
    g->music = SOUND_BOSS;
}

static unsigned flicker(const Game *g) { return g->clock >> 1 & 3; }

/* The background flashes in some color or other. */
static void flash(Game *g, const Rom *rom, int which) {
    g->flash = (uint8_t)which;
    g->flash_color = rom_byte(rom, 0, FLASH_COLORS + (g->roll & 15u)) & 0x3F;
}

static void burn(Game *g, const Rom *rom) {
    if (g->bell_clock == BURN_LENGTH) {
        g->flash = 0;
        return;
    }
    g->enemy[FLAME_TOP].frame = rom_byte(rom, 0, FLAME_TOPS + flicker(g));
    flash(g, rom, 2);
}

bool bells_hold(Game *g, const Rom *rom) {
    enum { PRINCE_BOTTOM = 0x2A, PRINCE_TOP = 0x3A };
    const bool even = (g->clock & 1) == 0;
    switch (g->bell_scene) {
    case BELL_FLASHES:
        if (g->bell_clock == FLASH_LENGTH) {
            show_bell(g, rom);
        } else if (even) {
            if (++g->bell_clock == FLASH_LENGTH) g->flash = 0, g->music = SOUND_FIRE; /* for one step only, so what is heard is the boss's music starting over */
            else flash(g, rom, 1);
        }
        return true;
    case BELL_HELD:
        if (g->bell_clock == 0) g->jingle = SOUND_BELL, g->effect = SOUND_STOP;
        if (g->bell_clock == 0 || even) g->bell_clock++;
        g->frame_bottom = PRINCE_BOTTOM;
        g->frame_top = PRINCE_TOP;
        g->frame_between = false;
        if (g->bell_clock < HOLD_LENGTH) return true;
        take(g, rom);
        g->bell_scene = BELL_NONE;
        g->enemy[0].slain = false;
        g->music = SOUND_BOSS;
        return true;
    case BELL_OFFERED:
        g->enemy[FLAME_BOTTOM].hidden = true;
        g->enemy[FLAME_TOP].frame = BELL_FRAME;
        if (g->bell_clock == JUST_NOW) g->bell_clock = 0, g->music = SOUND_BURNING;
        else if (even) g->bell_clock++;
        if (g->bell_clock != OFFER_LENGTH) return true;
        g->bell_scene = BELL_BURNS;
        burn(g, rom);
        return true;
    case BELL_BURNS:
        if (g->bell_clock < BURN_LENGTH) {
            if (even) g->bell_clock++;
            burn(g, rom);
        } else {
            const uint8_t carried = g->bells_taken & (uint8_t)~g->bells_burned;
            if (carried) g->bells_burned |= carried & (uint8_t)-carried;
            else g->again_burned++;
            g->map.gate_open = bells_burned(g) == BELL_COUNT;
            g->hp = g->hp_max;
            if (change_on(g, CHANGE_FLAME_MUSIC)) game_music(g, rom);
            g->bell_scene = BELL_NONE;
        }
        return true;
    default:
        return false;
    }
}

void render_burning(const Game *g, const Rom *rom, Color out[VIEW_H][VIEW_W]) {
    enum { FLAMES = 4, APART = 8 };
    if (g->bell_scene != BELL_BURNS) return;
    const Enemy *top = &g->enemy[FLAME_TOP];
    for (int i = 1; i <= FLAMES; i++) {
        const int frame = rom_byte(rom, 0, FLAMES_BELOW + flicker(g)), y = top->view_y - i * APART;
        if (g->new_art && change_on(g, CHANGE_ENEMIES)) art_holy_flame(g, rom, frame, top->view_x, y, out);
        else render_sprite(g, rom, frame, top->view_x, y, out);
    }
}
