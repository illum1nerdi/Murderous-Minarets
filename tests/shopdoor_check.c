/* Walks the prince in and out of the two shops with doors in the castle, and checks the maps.
 *
 * usage: shopdoor_check ROM [FILE]   FILE gets the pictures of both doorways, new graphics and old */
#include "game/minimap.h"
#include "game/save.h"
#include "game/shopdoors.h"
#include "game/world.h"
#include "game/worldmap.h"
#include "view.h"

#include <stdio.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Color view[VIEW_H][VIEW_W];
static Rom rom;
static Game g;
static int problems;

static void check(bool good, const char *what, int door, int variant) {
    if (!good) problems++, printf("FAIL door %d, variant %d: %s\n", door + 1, variant, what);
}

static void step(uint8_t buttons) {
    for (int i = 0; i < ENEMY_MAX; i++) g.enemy[i] = (Enemy){ 0 };
    game_step(&g, &rom, buttons);
}

static void wait(void) {
    for (int i = 0; i < 600 && (g.leaving != LEAVE_NO || g.arriving); i++) step(0);
}

/* In front of the doorway, a few pixels below it. */
static void stand(const ShopDoor *door) {
    game_enter(&g, &rom, (Warp){ .mode = MODE_WIDE, .room = door->room, .screen = door->screen,
                                 .x = (uint8_t)(door->col * 8 + 8), .y = (uint8_t)(door->row * 8 + 52) });
    wait();
}

static int count(int color) {
    int n = 0;
    for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < VIEW_W; x++) n += view[y][x] == color;
    return n;
}

int main(int argc, char **argv) {
    enum { CAMERA = 1, OLD = 2, WIDE = 4, VARIANTS = 8 };
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL, *out = argc > 2 ? fopen(argv[2], "wb") : NULL;
    const char *error;
    if (!f) return fprintf(stderr, "usage: shopdoor_check ROM [FILE]\n"), 1;
    const size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;

    for (int i = 0; i < SHOP_DOORS; i++) {
        const ShopDoor *door = &shop_doors[i];
        const MapSquare square = { door->room, door->screen };
        for (int variant = 0; variant < VARIANTS; variant++) {
            memset(&g, 0, sizeof g);
            change_defaults(&g);
            change_set(&g, CHANGE_LOOK_AHEAD, !(variant & CAMERA));
            change_set(&g, CHANGE_GRAPHICS, !(variant & OLD));
            g.extra = variant & WIDE ? 128 : 0;
            game_start(&g, &rom);
            stand(door);
            check(g.room.id == door->room && game_screen_under(&g) == door->screen, "he is not in front of it", i, variant);
            check(!map_shop_door(&g.map, square), "on the map before he has been there", i, variant);
            const uint16_t entrances = g.map.entrances;
            if (variant < 4) {
                render_game(&g, &rom, view);
                if (out) write_view(view[0], VIEW_H * VIEW_W, out);
                check(count(0x37) > 40, "no board", i, variant);
            }
            for (int k = 0; k < 120 && g.leaving == LEAVE_NO; k++) step(BTN_UP);
            check(g.leaving != LEAVE_NO, "he can't walk in", i, variant);
            wait();
            check(g.room.id == door->shop && game_in_shop(&g), "it leads elsewhere", i, variant);
            check(g.map.entrances == entrances, "it counts as a dungeon's entrance", i, variant);
            const MapPlace at = map_place(&g.map, door->shop, 0), want = map_place(&g.map, door->room, door->screen);
            check(at.sheet == want.sheet && at.col == want.col && at.row == want.row, "the shop is elsewhere on the map", i, variant);
            check(map_shop_door(&g.map, square), "not on the map", i, variant);

            for (int k = 0; k < 400 && g.leaving == LEAVE_NO; k++) step(g.x > 0x70 ? BTN_LEFT : BTN_UP); /* by the ladder */
            check(g.leaving != LEAVE_NO, "he can't walk out", i, variant);
            wait();
            check(g.room.id == door->room && game_screen_under(&g) == door->screen, "he comes out elsewhere", i, variant);
            for (int k = 0; k < 30; k++) step(0);
            check(g.room.id == door->room && g.leaving == LEAVE_NO, "he does not stay out", i, variant);

            uint8_t data[SAVE_SIZE];
            save_store(&g, 1, data);
            const uint8_t x = g.entered.x, y = g.entered.y;
            check(save_load(&g, &rom, data, sizeof data) && g.room.id == door->room && g.x == x && g.y == y, "a saved game starts elsewhere", i, variant);
            check(map_shop_door(&g.map, square), "a saved game forgets it", i, variant);

            const uint8_t from = g.y;
            for (int k = 0; k < 20; k++) step(BTN_DOWN);
            check(g.y > from, "he can't walk away", i, variant);
        }
        /* the house on the maps, and only with the switch on */
        for (int on = 0; on < 2; on++) {
            change_set(&g, CHANGE_SHOP_ICONS, on);
            map_visit(&g.map, door->room, door->screen - 1);
            color_fill(view[0], COLOR_BLACK, VIEW_H * VIEW_W);
            render_minimap(&g, view);
            check((count(0x16) > 0) == on, "its house on the minimap", i, on);
            WorldmapView map;
            worldmap_open(&map, &g);
            map.clock = 24; /* the helmet is off */
            render_worldmap(&g, &map, view);
            check((count(0x16) > 0) == on, "its house on the world map", i, on);
        }
        /* with either switch off, the original's wall */
        for (int k = 0; k < 2; k++) {
            change_defaults(&g);
            change_set(&g, k ? CHANGE_ALL_DUNGEONS : CHANGE_SHOP_DOORS, false);
            stand(door);
            check(!g.room.shop_row && g.room.tile[door->row + 2][door->screen * SCREEN_COLS + door->col + 1] != 0x24, "a doorway with the switch off", i, k);
        }
    }
    if (out) fclose(out);
    printf("%d problems\n", problems);
    return problems != 0;
}
