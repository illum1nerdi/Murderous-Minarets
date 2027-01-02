#include "treasures.h"

#include "bells.h"
#include "finds.h"
#include "game.h"
#include "world.h"

enum {
    BANK = 1, ROOM_PLACES = 0xD15F, SLOTS_BEFORE = 20, PLACE_SIZE = 5,
    TOWER_ITEMS = 0xD12D, FIRST_TOWER_ROOM = 0x17, LAST_TOWER_ROOM = 0x1B, /* in the heart's place */
    LEDGE_ITEMS = 0xD132, FIRST_LEDGE_ROOM = 0x1C, LAST_LEDGE_ROOM = 0x24, /* x, y and the item */
    SPLENDOR_ROOM = 0x39, /* in the heart's place too, with its item beside it */
    PEDESTAL_RIGHT = 40, PEDESTAL_UP = 6, /* from where the original's Splendor lies */
    FROM_CHEST = 1 /* in Enemy.stage */
};

/* A dungeon has its cells for rooms, and may hold one treasure in all. (None does so far;
 * treasure_here is the place to add them.) */
static bool taken(const Game *g) {
    return g->room.id == ROOM_MAZE ? g->maze_treasures_taken >> g->map.dungeon & 1 : g->hearts_taken >> g->room.id & 1;
}

static void mark_taken(Game *g) {
    if (g->room.id == ROOM_MAZE) g->maze_treasures_taken |= (uint16_t)(1u << g->map.dungeon);
    else g->hearts_taken |= (uint64_t)1 << g->room.id;
}

bool pedestal_here(const Game *g) { return g->room.id == SPLENDOR_ROOM && change_on(g, CHANGE_PEDESTAL); }

Enemy pedestal_spot(const Game *g, const Rom *rom) {
    const Treasure t = treasure_here(g, rom);
    Enemy e = { .screen = t.screen, .x = t.x, .above = t.above, .y = t.y };
    enemies_place(g, &e);
    return e;
}

Treasure treasure_in(const Rom *rom, int id) {
    const unsigned room = (unsigned)id;
    if (room >= FIRST_LEDGE_ROOM && room <= LAST_LEDGE_ROOM) {
        const unsigned at = rom_word(rom, BANK, LEDGE_ITEMS + (room - FIRST_LEDGE_ROOM) * 2);
        return (Treasure){ .item = rom_byte(rom, BANK, at + 2), .x = rom_byte(rom, BANK, at), .y = rom_byte(rom, BANK, at + 1) };
    }
    if ((room < FIRST_TOWER_ROOM || room > LAST_TOWER_ROOM) && room != SPLENDOR_ROOM) return (Treasure){ 0 };
    const unsigned at = rom_word(rom, BANK, ROOM_PLACES + room * 2) + SLOTS_BEFORE * PLACE_SIZE;
    return (Treasure){ .item = rom_byte(rom, BANK, room == SPLENDOR_ROOM ? at + 4 : TOWER_ITEMS + room - FIRST_TOWER_ROOM),
                       .screen = rom_byte(rom, BANK, at), .x = rom_byte(rom, BANK, at + 1),
                       .above = rom_byte(rom, BANK, at + 2), .y = rom_byte(rom, BANK, at + 3) };
}

Treasure treasure_here(const Game *g, const Rom *rom) {
    Treasure t = treasure_in(rom, g->room.id);
    if (pedestal_here(g)) {
        t.x += PEDESTAL_RIGHT;
        t.y -= PEDESTAL_UP;
    }
    return t;
}

int treasures_missed(const Game *g, const Rom *rom, uint8_t out[MISSED_MOST]) {
    int count = 0;
    if (!change_on(g, CHANGE_MISSED)) return 0;
    for (int tower = 0; tower < BELL_COUNT; tower++) {
        if (!tower_shut(g, tower)) continue;
        for (int room = FIRST_TOWER_ROOM; room <= LAST_LEDGE_ROOM && count < MISSED_MOST; room++) {
            const int item = (int)world_area(room) == AREA_TOWER_1 + tower ? treasure_in(rom, room).item : ITEM_NONE;
            if (item == ITEM_NONE || shop_ever_sells(rom, item)) continue;
            /* One he has just bought stays on the counter until he leaves. */
            if (g->inv.bought_room == room || (!(g->hearts_taken >> room & 1) && item_wanted(g, item))) out[count++] = (uint8_t)room;
        }
    }
    return count;
}

void treasure_sold(Game *g, int room) { g->hearts_taken |= (uint64_t)1 << room; }

static void put(Game *g, const Rom *rom, Treasure t) {
    room_load_item(&g->room, rom, t.item);
    g->enemy[HEART_SLOT] = (Enemy){ .type = KIND_TREASURE, .built = true, .screen = t.screen, .x = t.x, .above = t.above, .y = t.y,
                                    .twin = -1, .body = -1, .view_y = 0xF0, .hidden = true, .frame = TREASURE_FRAME, .timer = t.item };
}

void treasure_place(Game *g, const Rom *rom, Treasure t) {
    if (t.item != ITEM_NONE && !taken(g)) put(g, rom, t);
}

void treasure_drop(Game *g, const Rom *rom, int item, int x, int y) {
    put(g, rom, (Treasure){ .item = (uint8_t)item, .x = (uint8_t)x, .y = (uint8_t)y });
    g->enemy[HEART_SLOT].stage = FROM_CHEST;
}

void treasure_take(Game *g, Enemy *e) {
    if (!item_take(g, e->timer)) {
        g->hands_full = change_on(g, CHANGE_HOLD_UP);
        return;
    }
    const bool from_chest = e->stage == FROM_CHEST; /* these are many, so no tune */
    if (!from_chest) mark_taken(g);
    if (!from_chest && change_on(g, CHANGE_HOLD_UP) && change_on(g, CHANGE_FANFARE)) {
        finds_show_treasure(g, e->timer);
    } else {
        g->effect = SOUND_FOUND;
        if (change_on(g, CHANGE_HOLD_UP)) finds_show_item(g, e->timer);
    }
    e->built = false;
}
