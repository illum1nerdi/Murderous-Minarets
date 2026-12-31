/* Steps the game rules without a window, for comparison with the original.
 *
 * usage: sim ROM [--enemies] < steps
 * Each input line is a button byte in hex, optionally followed by the step's random
 * number (needed to match the original's enemies) and by "shot FILE" to write the
 * picture after that step as raw NES color numbers. "clock HH" sets the step
 * counter, "sword N" the kind of sword he has, "bells HH" those he has taken and "burned HH"
 * those he has burned (given before "where"), "shot SPEED STEP" what enemies' shots carry over, and "peace"
 * keeps enemies out from then on. "where ROOM SCREEN X Y KIND"
 * takes the exit of that kind (or "fall") from that spot, and "carry ..." sets
 * what the original carries over from the room before. "maze DUNGEON CELL X Y" puts
 * the prince in a dungeon, and "arrive" steps until he is in the next room.
 * "health HP MOST" sets his health, "defense HH" what he wears against blows,
 * "homes" and 36 numbers where a boss's parts belong, and "enemy SLOT SCREEN X Y TIMER HEADING HP FRAME"
 * moves an enemy. "found HHHH" sets the dungeon entrances he knows. Prints one state
 * line per step, and with --enemies another for them. With --items there is a third
 * for the second sword, the spells and the defense; "item HH" gives him an item and
 * uses it, and "mace X Y" sets where the mace is. "fill HH" fills his hands, and
 * "treasure" brings the room's treasure to him and prints what comes of it.
 * A step may end in "at X Y life HP", which first moves him and sets the first enemy's health. */
#include "game/links.h"
#include "game/render.h"
#include "game/treasures.h"
#include "game/world.h"
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static Color view[VIEW_H][VIEW_W];

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: sim ROM < steps\n"), 2;
    size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    game.original = true;
    game_start(&game, &rom);
    game.jingle = game.music = SOUND_NONE;

    bool peace = false;
    const bool list_enemies = argc > 2 && strcmp(argv[2], "--enemies") == 0, list_items = argc > 2 && strcmp(argv[2], "--items") == 0;
    char line[1024], path[1000];
    unsigned value;
    while (fgets(line, sizeof line, stdin)) {
        if (sscanf(line, "clock %x", &value) == 1) {
            game.clock = (uint8_t)value;
            continue;
        }
        if (sscanf(line, "fill %x", &value) == 1) {
            while (item_take(&game, (int)value)) {}
            continue;
        }
        if (strncmp(line, "treasure", 8) == 0) {
            const Treasure t = treasure_here(&game, &rom);
            Enemy *e = &game.enemy[HEART_SLOT];
            e->view_x = (uint8_t)game.x;
            e->view_y = (uint8_t)game.y;
            e->hidden = false;
            enemies_touch(&game);
            treasure_place(&game, &rom, t); /* it only comes back if it was not taken */
            printf("room %02X lies %d %d %d %d item %02X taken %d hands", game.room.id, t.screen, t.x, t.above, t.y, t.item, !e->built);
            for (int i = 0; i < CARRY_MAX && game.inv.carried[i]; i++) printf(" %02X", game.inv.carried[i]);
            puts("");
            continue;
        }
        unsigned v[12];
        if (strncmp(line, "peace", 5) == 0) peace = true;
        for (int i = 0; peace && i < ENEMY_MAX; i++) game.enemy[i].built = false;
        if (sscanf(line, "shot %x %x", v, v + 1) == 2) {
            game.shot.straight = false;
            game.shot.lobbed = 0;
            if (game.enemy[SHOT_SLOT].type == KIND_SHOT) game.enemy[SHOT_SLOT].screen = 0xF0;
            game.shot.speed = (uint8_t)v[0];
            game.shot.diagonal_step = (uint8_t)v[1];
            continue;
        }
        if (sscanf(line, "bells %x", &value) == 1) {
            game.bells_taken = (uint8_t)value;
            continue;
        }
        if (sscanf(line, "burned %x", &value) == 1) {
            game.bells_burned = (uint8_t)value;
            continue;
        }
        if (strncmp(line, "homes", 5) == 0) {
            char *at = line + 5;
            for (int i = 0; i < BOSS_PARTS * 2; i++) {
                const uint8_t place = (uint8_t)strtol(at, &at, 16);
                *(i < BOSS_PARTS ? &game.boss.home_x[i] : &game.boss.home_y[i - BOSS_PARTS]) = place;
            }
            continue;
        }
        if (sscanf(line, "defense %x", &value) == 1) {
            game.inv.defense = (uint8_t)value;
            continue;
        }
        if (sscanf(line, "sword %x", &value) == 1) {
            game.inv.worn[WORN_SWORD] = (uint8_t)(ITEM_SHORT_SWORD + value);
            continue;
        }
        if (sscanf(line, "item %x", &value) == 1) {
            item_take(&game, (int)value);
            if (!item_use(&game, &rom, 0)) return puts("cannot use it"), 1;
            continue;
        }
        if (sscanf(line, "mace %x %x", v, v + 1) == 2) {
            game.inv.mace_x = (int8_t)v[0];
            game.inv.mace_y = (int8_t)v[1];
            continue;
        }
        char kind[8];
        if (sscanf(line, "where %x %x %x %x %7s", v, v + 1, v + 2, v + 3, kind) == 5) {
            Warp warp;
            game.room.id = (int)v[0];
            game.screen = (uint8_t)v[1];
            game.x = (uint8_t)v[2];
            game.y = (uint8_t)v[3];
            const bool open = strcmp(kind, "fall") == 0 ? link_fall(&game, &warp)
                                                        : link_exit(&game, &rom, (int)strtol(kind, NULL, 16), &warp);
            if (!open) return puts("closed"), 0;
            game_enter(&game, &rom, warp);
            printf("room %02X mode %d screen %d at %d,%d\n", game.room.id, (int)game.room.mode, game.screen, game.x, game.y);
            continue;
        }
        if (sscanf(line, "found %x", &value) == 1) {
            game.map.entrances = (uint16_t)value;
            continue;
        }
        if (sscanf(line, "maze %x %x %x %x", v, v + 1, v + 2, v + 3) == 4)
            game_enter(&game, &rom, (Warp){ .mode = MODE_SINGLE, .room = ROOM_MAZE, .dungeon = (uint8_t)v[0], .cell = (uint8_t)v[1],
                                            .x = (uint8_t)v[2], .y = (uint8_t)v[3], .face_out = true });
        if (strncmp(line, "arrive", 6) == 0)
            for (int i = 0; i < 500 && game.leaving != LEAVE_NO; i++) game_step(&game, &rom, 0);
        if (strncmp(line, "maze", 4) == 0 || strncmp(line, "arrive", 6) == 0) {
            printf("room %02X mode %d screen %d cell %02X at %d,%d leaving %d\n", game.room.id, (int)game.room.mode, game.screen, game.map.cell,
                   game.x, game.y, (int)game.leaving);
            continue;
        }
        if (sscanf(line, "carry %x %x %x %x %x %x %x", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) == 7) {
            game.diagonal_step = (uint8_t)v[0];
            game.sword_diagonal_step = (uint8_t)v[1];
            game.last_v = (uint8_t)v[2];
            game.last_h = (uint8_t)v[3];
            game.slow_step = (uint8_t)v[4];
            game.sword_button = (uint8_t)v[5];
            game.shown_dir = (uint8_t)v[6];
            continue;
        }
        if (sscanf(line, "health %x %x", v, v + 1) == 2) {
            game.hp = (uint16_t)v[0];
            game.hp_max = (uint16_t)v[1];
            continue;
        }
        if (sscanf(line, "enemy %x %x %x %x %x %x %x %x", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) == 8 && v[0] < ENEMY_MAX) {
            Enemy *e = &game.enemy[v[0]];
            e->screen = (uint8_t)v[1];
            e->x = e->view_x = (uint8_t)v[2];
            e->y = e->view_y = (uint8_t)v[3];
            e->timer = (uint8_t)v[4];
            e->heading = (uint8_t)v[5];
            e->hp = (uint8_t)v[6];
            e->frame = (uint8_t)v[7];
            continue;
        }
        unsigned roll;
        const int given = sscanf(line, "%x %x", &value, &roll);
        if (given < 1) continue;
        const char *more = strstr(line, "at ");
        if (more && sscanf(more, "at %x %x life %x", v, v + 1, v + 2) == 3) {
            game.x = (uint8_t)v[0];
            game.y = (uint8_t)v[1];
            game.enemy[0].hp = (uint8_t)v[2];
        }
        if (given == 2) game_step_with(&game, &rom, (uint8_t)value, (uint8_t)roll);
        else game_step(&game, &rom, (uint8_t)value);
        printf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", game.screen * 256 + game.scroll, game.x, game.y, game.dir, game.frame_bottom,
               game.frame_top, game.sword.active, game.sword.active ? game.sword.x : 0,
               game.sword.active ? game.sword.y : 0, game.leaving, game.warp.mode, game.warp.room,
               game.warp.spawn, game.warp.screen, game.warp.fixed_screen, game.map.cell);
        if (list_enemies || list_items) {
            printf("%d %d %d %d", game.hp, game.hp_max, game.coins, game.hurt);
            if (list_enemies) printf(" %d %d", game.effect == SOUND_STOP ? 0 : game.effect, game.jingle ? game.jingle : game.music);
            game.effect = game.jingle = game.music = SOUND_NONE;
            for (int i = 0; i < ENEMY_MAX; i++) {
                const Enemy *e = &game.enemy[i];
                if (e->built)
                    printf(" | %d %02X %d %d %d %d %d %d %d %d %d %d %d %d %d", i, e->type, e->hidden, e->hidden ? 0 : e->view_x,
                           e->hidden ? 0 : e->view_y, e->frame, e->stun, e->hp, e->drop, e->screen, e->x, e->above, e->y, e->timer, e->heading);
            }
            puts("");
        }
        if (list_items) {
            printf("%d %d %d %d", game.second.active, game.second.active ? game.second.x : 0, game.second.active ? game.second.y : 0, game.inv.defense);
            for (int i = 0; i < SPELL_COUNT; i++) printf(" %d", game.inv.spell[i]);
            puts("");
        }
        if (sscanf(line, "%*[0-9A-Fa-f ]shot %999[^\r\n]", path) == 1) {
            render_game(&game, &rom, view);
            render_health(&game, &rom, view);
            FILE *out = fopen(path, "wb");
            if (!out) return 1;
            write_view(view[0], VIEW_H * VIEW_W, out);
            fclose(out);
        }
    }
    return 0;
}
