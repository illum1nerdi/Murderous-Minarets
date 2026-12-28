#include "save.h"

#include "bells.h"
#include "buttons.h"
#include "maze.h"
#include "world.h"
#include "worldmap.h"

#include <string.h>

enum { SUM_AT = 3 }; /* after "MM" and the version: a checksum of all from SAVE_HEAD on */

/* Goes over the saved fields in order, reading or writing them, so that the two can't differ. */
typedef struct {
    uint8_t *at;
    bool loading;
} Tape;

static void byte(Tape *t, uint8_t *value) {
    if (t->loading) *value = *t->at;
    else *t->at = *value;
    t->at++;
}

static void bytes(Tape *t, uint8_t *values, int count) {
    for (int i = 0; i < count; i++) byte(t, &values[i]);
}

/* The low byte comes first. */
static void word(Tape *t, uint16_t *value) {
    uint8_t low = (uint8_t)*value, high = (uint8_t)(*value >> 8);
    byte(t, &low);
    byte(t, &high);
    *value = (uint16_t)(low | high << 8);
}

/* Up to eight yeses and noes in a byte. */
static void flags(Tape *t, bool *const flag[], int count) {
    uint8_t bits = 0;
    for (int i = 0; i < count; i++) bits |= (uint8_t)(*flag[i] << i);
    byte(t, &bits);
    for (int i = 0; i < count; i++) *flag[i] = bits >> i & 1;
}

/* Adding, removing or moving anything here takes a new SAVE_VERSION. */
static void fields(Tape *t, Game *g, int version, uint16_t *order) {
    Warp *in = &g->entered;
    byte(t, &in->mode);
    byte(t, &in->room);
    byte(t, &in->spawn);
    byte(t, &in->screen);
    byte(t, &in->fixed_screen);
    byte(t, &in->x);
    byte(t, &in->y);
    byte(t, &g->map.dungeon);
    byte(t, &g->map.cell);
    byte(t, &g->map.sheet);

    word(t, &g->hp);
    word(t, &g->hp_max);
    word(t, &g->coins);
    byte(t, &g->bells_taken);
    byte(t, &g->bells_burned);
    for (int i = 0; i < 4; i++) {
        uint16_t part = (uint16_t)(g->hearts_taken >> i * 16);
        word(t, &part);
        g->hearts_taken = (g->hearts_taken & ~((uint64_t)0xFFFF << i * 16)) | (uint64_t)part << i * 16;
    }
    word(t, &g->maze_treasures_taken);

    Inventory *inv = &g->inv;
    bytes(t, inv->carried, CARRY_MAX);
    bytes(t, inv->worn, WORN_COUNT);
    bytes(t, inv->spell, SPELL_COUNT);
    flags(t, (bool *const[]){ &inv->agate, &inv->boots, &inv->magic_key, &inv->necklace_broke, &inv->fire_magic, &inv->orange_crystal }, 6);

    Map *map = &g->map;
    word(t, &map->entrances);
    word(t, &map->dungeon_maps);
    word(t, &map->compasses);
    word(t, &map->exits_shown);
    bytes(t, map->maze_kills, ENTRANCE_COUNT);
    bytes(t, map->visited, ROOM_COUNT);
    for (int i = 0; i < ENTRANCE_COUNT; i++) {
        bytes(t, map->maze_visited[i], MAZE_CELLS / 8);
        bytes(t, map->chests_broken[i], MAZE_CELLS / 8);
        for (int find = 0; find < FIND_KINDS; find++) {
            Dropped *drop = &map->dropped[i][find];
            flags(t, (bool *const[]){ &drop->lies }, 1);
            byte(t, &drop->cell);
            byte(t, &drop->x);
            byte(t, &drop->y);
        }
    }
    if (version < 2) return;
    uint16_t low = (uint16_t)g->played, high = (uint16_t)(g->played >> 16);
    word(t, &low);
    word(t, &high);
    g->played = low | (uint32_t)high << 16;
    byte(t, &g->own_slot);
    word(t, order);
}

/* CRC-16 (CCITT). */
static uint16_t checksum(const uint8_t *data, int size) {
    uint16_t sum = 0xFFFF;
    for (int i = 0; i < size; i++) {
        sum ^= (uint16_t)(data[i] << 8);
        for (int bit = 0; bit < 8; bit++) sum = (uint16_t)(sum & 0x8000 ? sum << 1 ^ 0x1021 : sum << 1);
    }
    return sum;
}

SaveAnswer save_check(const Game *g) {
    if (g->hp == 0 || g->ending || g->leaving != LEAVE_NO) return SAVE_NOT_NOW;
    if (g->bell_scene == BELL_HANGS) return SAVE_TAKE_BELL;
    if (g->bell_scene != BELL_NONE) return SAVE_NOT_NOW;
    /* A boss of the Final Tower is gone, and its way on opens in a moment. */
    if (g->room.id >= ROOM_LAST_BOSSES && g->room.id <= ROOM_LAST && g->enemy[0].gone) return SAVE_NOT_NOW;
    return SAVE_READY;
}

void save_store(const Game *g, uint16_t order, uint8_t out[SAVE_SIZE]) {
    static Game copy; /* writing changes nothing, but the fields are gone over the same way as for reading */
    copy = *g;
    memset(out, 0, SAVE_SIZE);
    out[0] = out[1] = 'M';
    out[2] = SAVE_VERSION;
    Tape tape = { .at = out + SAVE_HEAD };
    fields(&tape, &copy, SAVE_VERSION, &order);
    const uint16_t sum = checksum(out + SAVE_HEAD, SAVE_SIZE - SAVE_HEAD);
    out[SUM_AT] = (uint8_t)sum;
    out[SUM_AT + 1] = (uint8_t)(sum >> 8);
}

bool save_good(const uint8_t *data, size_t size) {
    if (size < SAVE_HEAD || data[0] != 'M' || data[1] != 'M') return false;
    if (!(data[2] == 1 && size == SAVE_SIZE_1) && !(data[2] == SAVE_VERSION && size == SAVE_SIZE)) return false;
    return checksum(data + SAVE_HEAD, (int)size - SAVE_HEAD) == (data[SUM_AT] | data[SUM_AT + 1] << 8);
}

/* Good bytes into a game, which keeps what they don't say. */
static void read_fields(Game *g, const uint8_t *data, size_t size, uint16_t *order) {
    uint8_t copy[SAVE_SIZE];
    memcpy(copy, data, size);
    Tape tape = { .at = copy + SAVE_HEAD, .loading = true };
    fields(&tape, g, data[2], order);
}

/* As the world map names it; a dungeon's shops count as the dungeon. */
static uint8_t area_of(const Game *g) {
    const int room = g->entered.room, area = world_area(room);
    if (room == ROOM_MAZE || room == ROOM_MAZE_SHOP) return (uint8_t)(AREA_DUNGEON_1 + g->map.dungeon);
    if (area >= AREA_TOWER_1 && area <= AREA_TOWER_7 && g->map.sheet >= 1 && g->map.sheet <= 7) return (uint8_t)(AREA_TOWER_1 + g->map.sheet - 1);
    return (uint8_t)area;
}

SaveSlot save_describe(const uint8_t *data, size_t size) {
    enum { STEPS_A_SECOND = 60 };
    if (!data) return (SaveSlot){ .state = SLOT_EMPTY };
    if (!save_good(data, size)) return (SaveSlot){ .state = SLOT_BAD };
    static Game g;
    SaveSlot slot = { .state = SLOT_GOOD };
    memset(&g, 0, sizeof g);
    read_fields(&g, data, size, &slot.order);
    slot.area = area_of(&g);
    slot.hp = g.hp;
    slot.hp_max = g.hp_max;
    slot.coins = g.coins;
    slot.bells_taken = g.bells_taken;
    slot.bells_burned = g.bells_burned;
    memcpy(slot.worn, g.inv.worn, sizeof slot.worn);
    slot.seconds = g.played / STEPS_A_SECOND;
    return slot;
}

int save_latest(const SaveSlot slot[SAVE_SLOTS]) {
    int latest = -1;
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (slot[i].state == SLOT_GOOD && (latest < 0 || slot[i].order > slot[latest].order)) latest = i;
    return latest;
}

uint16_t save_next_order(const SaveSlot slot[SAVE_SLOTS]) {
    const int latest = save_latest(slot);
    return latest < 0 ? 1 : (uint16_t)(slot[latest].order + 1);
}

int save_pick(const Game *g, const SaveSlot slot[SAVE_SLOTS], bool *asks) {
    *asks = false;
    if (g->own_slot) return g->own_slot - 1;
    int oldest = 0;
    for (int i = 0; i < SAVE_SLOTS; i++) {
        if (slot[i].state == SLOT_EMPTY) return i;
        if (slot[i].order < slot[oldest].order) oldest = i;
    }
    *asks = true;
    return oldest;
}

bool save_load(Game *g, const Rom *rom, const uint8_t *data, size_t size) {
    if (!save_good(data, size)) return false;
    uint16_t order;
    game_start(g, rom);
    read_fields(g, data, size, &order);

    const uint8_t *worn = g->inv.worn;
    g->inv.defense = (uint8_t)(item_defense(rom, worn[WORN_HELMET], worn[WORN_SHIELD], worn[WORN_ARMOR]) + g->inv.agate);
    if (g->coins > coins_most(g)) g->coins = coins_most(g);
    g->map.gate_open = bells_burned(g) == BELL_COUNT;

    Warp in = g->entered;
    in.dungeon = g->map.dungeon;
    in.cell = g->map.cell;
    if (in.room == ROOM_MAZE_SHOP) maze_enter(g, rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = in.dungeon, .cell = in.cell });
    game_enter(g, rom, in);
    return true;
}

static int length_of(const char *text) {
    int length = 0;
    while (text[length]) length++;
    return length;
}

/* Both maps leave these places free; tests/save_check.c looks. */
void render_save_note(SaveNote note, int slot, bool dungeon_map, uint8_t out[VIEW_H][VIEW_W]) {
    static const char *const text[] = {
        [SAVE_NOTE_DONE] = "SAVED IN SLOT ", [SAVE_NOTE_FAILED] = "SAVING FAILED", [SAVE_NOTE_NOT_NOW] = "NOT NOW",
        [SAVE_NOTE_TAKE_BELL] = "TAKE THE BELL", [SAVE_NOTE_REPLACE] = "REPLACE SLOT ",
    };
    enum { LETTER = 8, LONGEST = 18, BLANK = 0x0F };
    const bool asks = note == SAVE_NOTE_REPLACE;
    if (dungeon_map) {
        worldmap_text(asks ? SIGN_BACK " FOR" : SIGN_BACK " TO", 208, 156, out);
        worldmap_text(asks ? "YES" : "SAVE", 208, 168, out);
    } else {
        worldmap_text(SIGN_BACK, 8, TABS_H + 11, out);
        worldmap_text(asks ? "YES" : "SAVE", 8, TABS_H + 20, out);
    }
    if (note == SAVE_NOTE_NONE) return;
    /* In place of the name: in the middle of the dungeon's map, or in the world map's frame. */
    const int middle = dungeon_map ? 104 : 128, top = TABS_H + (dungeon_map ? 0 : 16);
    for (int y = top; y < top + LETTER; y++) memset(&out[y][middle - LONGEST * LETTER / 2], BLANK, LONGEST * LETTER);
    const bool numbered = asks || note == SAVE_NOTE_DONE;
    const int length = length_of(text[note]), left = middle - (length + numbered) / 2 * LETTER;
    worldmap_text(text[note], left, top, out);
    if (numbered) worldmap_text((const char[]){ (char)('1' + slot), 0 }, left + length * LETTER, top, out);
}
