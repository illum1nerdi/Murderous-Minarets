/* Steps the game rules without a window, for comparison with the original.
 *
 * usage: sim ROM < steps
 * Each input line is a button byte in hex, optionally followed by "shot FILE"
 * to write the picture after that step as raw NES color numbers. The first
 * line may be "clock HH" to set the step counter. "where ROOM SCREEN X Y KIND"
 * takes the exit of that kind (or "fall") from that spot, and "carry ..." sets
 * what the original carries over from the room before. "maze DUNGEON CELL X Y" puts
 * the prince in a dungeon, and "arrive" steps until he is in the next room.
 * "found HHHH" sets the dungeon entrances he knows. One state line per step. */
#include "game/links.h"
#include "game/render.h"
#include "game/world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t image[16 + ROM_PRG_SIZE + 1];
static Rom rom;
static Game game;
static uint8_t view[VIEW_H][VIEW_W];

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return fprintf(stderr, "usage: sim ROM < steps\n"), 2;
    size_t size = fread(image, 1, sizeof image, f);
    fclose(f);
    const char *error;
    if (!rom_load(&rom, image, size, &error)) return fprintf(stderr, "%s\n", error), 1;
    game.original = true;
    game_start(&game, &rom);

    char line[1024], path[1000];
    unsigned value;
    while (fgets(line, sizeof line, stdin)) {
        if (sscanf(line, "clock %x", &value) == 1) {
            game.clock = (uint8_t)value;
            continue;
        }
        unsigned v[12];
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
        if (sscanf(line, "%x", &value) != 1) continue;
        game_step(&game, &rom, (uint8_t)value);
        printf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", game.screen * 256 + game.scroll, game.x, game.y, game.dir, game.frame_bottom,
               game.frame_top, game.sword.active, game.sword.active ? game.sword.x : 0,
               game.sword.active ? game.sword.y : 0, game.leaving, game.warp.mode, game.warp.room,
               game.warp.spawn, game.warp.screen, game.warp.fixed_screen, game.map.cell);
        if (sscanf(line, "%*x shot %999[^\r\n]", path) == 1) {
            render_game(&game, &rom, view);
            FILE *out = fopen(path, "wb");
            if (!out) return 1;
            fwrite(view, 1, sizeof view, out);
            fclose(out);
        }
    }
    return 0;
}
