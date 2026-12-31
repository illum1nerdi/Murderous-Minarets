#include "links.h"

#include "shopdoors.h"

#include "bells.h"
#include "world.h"

enum { BANK = 1, LINKS = 0xEE81, LINK_SCREENS = 0xF13E, ARRIVALS = 0xD25B, LINK_COUNT = 0x55 };

Warp link_record(const Rom *rom, int link) {
    const unsigned at = LINKS + (unsigned)link * 8;
    return (Warp){
        .mode = rom_byte(rom, BANK, at), .room = rom_byte(rom, BANK, at + 1), .spawn = rom_byte(rom, BANK, at + 2),
        .screen = rom_byte(rom, BANK, at + 3), .fixed_screen = rom_byte(rom, BANK, LINK_SCREENS + (unsigned)link * 2),
    };
}

void link_arrival(const Rom *rom, int spawn, uint8_t *x, uint8_t *y) {
    *y = rom_byte(rom, BANK, ARRIVALS + (unsigned)spawn * 2);
    *x = rom_byte(rom, BANK, ARRIVALS + (unsigned)spawn * 2 + 1);
}

/* The original asks which screen the camera is on. The one that looks ahead may be on
 * another, so there it is the prince's own, which gives the same answers. */
static int camera_screen(const Game *g) {
    return change_on(g, CHANGE_LOOK_AHEAD) ? game_screen_under(g) : g->screen;
}

/* The original decides with a small routine per room; -1 means not built yet. */
static int exit_number(const Game *g, int kind) {
    /* Rooms with a single way out, by room number. */
    static const int8_t only[ROOM_COUNT] = {
        [0x01] = 0x0C, [0x02] = 0x02, [0x03] = 0x12, [0x04] = 0x04, [0x05] = 0x0E, [0x06] = 0x14, [0x07] = 0x10,
        [0x08] = 0x06, [0x09] = 0x18, [0x0A] = 0x1A, [0x0B] = 0x1C, [0x0C] = 0x08, [0x0D] = 0x0A, [0x0E] = 0x1E,
        [0x16] = 0x01, [0x17] = 0x03, [0x18] = 0x05, [0x19] = 0x07, [0x1A] = 0x09, [0x1B] = 0x0B, [0x1D] = 0x11,
        [0x1E] = 0x13, [0x20] = 0x17, [0x21] = 0x19, [0x22] = 0x1B, [0x23] = 0x1D, [0x24] = 0x1F, [0x25] = 0x21,
        [0x27] = 0x25, [0x30] = 0x49, [0x31] = 0x4A, [0x32] = 0x4B, [0x33] = 0x4C, [0x34] = 0x4D, [0x35] = 0x4E,
        [0x36] = 0x4F, [0x37] = 0x50, [0x39] = 0x52, [0x3A] = 0x53, [0x3B] = 0x54,
    };
    const int screen = camera_screen(g);
    const bool side = kind == 5, marked = kind == 6, upper = g->y < 0x80, high = g->y < 0x90;
    if (g->room.id >= 0x28 && g->room.id <= 0x2F && kind == 7) {
        /* In the original two of these lead to a shop until the seven bells are burned. */
        if (change_on(g, CHANGE_ALL_DUNGEONS) || bells_burned(g) == BELL_COUNT) return -1;
        return g->room.id == 0x29 ? 0x42 : g->room.id == 0x2E ? 0x47 : -1;
    }
    switch (g->room.id) {
    case 0x00: return upper ? 0x00 : -1;
    /* The original's right-hand door here leads back into the same room: its
     * routine calls the exit it wants and then runs on into the next one. */
    case 0x1C: return g->x < 0x80 ? 0x0D : change_on(g, CHANGE_DOOR) ? 0x0F : 0x0E;
    case 0x1F: return g->x < 0x80 ? 0x16 : 0x15;
    case 0x26: return g->y >= 0x60 ? -1 : screen < 2 ? 0x22 : 0x51;
    case 0x28: return !upper ? 0x23 : screen == 0 ? 0x28 : marked ? 0x27 : 0x26;
    case 0x29:
        if (upper) return marked ? 0x2A : 0x29;
        return side ? 0x2C : screen == 0 ? 0x2B : 0x2D;
    case 0x2A: return high ? 0x2E : side ? 0x30 : 0x2F;
    case 0x2B: return high ? 0x31 : 0x32;
    case 0x2C: return !upper ? 0x35 : screen == 0 ? 0x33 : 0x34;
    case 0x2D:
        if (!high) return side ? 0x3A : 0x39;
        return marked ? 0x37 : screen < 2 ? 0x36 : 0x38;
    case 0x2E: return high ? 0x3B : side ? 0x3D : screen < 2 ? 0x3C : 0x3E;
    case 0x2F: return high ? 0x3F : 0x40;
    default: return only[g->room.id] ? only[g->room.id] : -1;
    }
}

bool link_exit(const Game *g, const Rom *rom, int kind, Warp *warp) {
    if (g->room.id == 0 && g->y >= 0xB0) {
        *warp = (Warp){ .mode = MODE_WIDE, .room = 0x2F, .spawn = 0x6A };
        return true;
    }
    if (shop_door_exit(g, rom, warp)) return true;
    const int link = exit_number(g, kind);
    if (link < 0 || link >= LINK_COUNT) return false;
    *warp = link_record(rom, link);
    return true;
}

/* Outside the castle, falling drops to the ledge below or back to the ground. */
bool link_fall(const Game *g, Warp *warp) {
    const int room = g->room.id, screen = camera_screen(g);
    if (room == 0) {
        static const struct { uint8_t line, above, below; } drop[8] = {
            { 0, 1, 1 }, { 0, 2, 2 }, { 0x80, 2, 3 }, { 0x80, 4, 3 }, { 0x80, 4, 5 }, { 0x90, 6, 5 }, { 0x60, 7, 6 }, { 0, 1, 1 },
        };
        int to = g->y < drop[screen].line ? drop[screen].above : drop[screen].below;
        if (screen == 7) {
            for (int corner = 0; corner < 4; corner++) {
                const int tile = game_tile_under(g, corner);
                if (tile == 0x3F || tile == 0x41) to = 7;
            }
        }
        *warp = (Warp){ .mode = MODE_TALL, .room = (uint8_t)to, .spawn = (uint8_t)to };
    } else if (room <= 0x07) {
        static const uint8_t ground[8] = { 0, 0, 2, 3, 4, 5, 6, 7 };
        if (screen < 2)
            *warp = (Warp){ .mode = MODE_WIDE, .room = 0, .screen = ground[room], .spawn = (uint8_t)(0x11 + room) };
        else
            *warp = (Warp){ .mode = MODE_TALL, .room = (uint8_t)(room + 7), .spawn = (uint8_t)(room + 7) };
    } else if (room <= 0x0E) {
        if (screen < 2) *warp = (Warp){ .mode = MODE_TALL, .room = (uint8_t)(room - 7), .screen = 3, .spawn = 0x11 };
        else *warp = (Warp){ .mode = MODE_SINGLE, .room = (uint8_t)(room + 7), .spawn = 0x0F, .fixed_screen = (uint8_t)(room + 0x30) };
    } else if (room <= 0x15) {
        *warp = (Warp){ .mode = MODE_TALL, .room = (uint8_t)(room - 7), .screen = 3, .spawn = 0x10 };
    } else {
        return false;
    }
    return true;
}
