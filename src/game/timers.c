#include "timers.h"

#include "item_art.h"
#include "worldmap.h"

/* Framed as the minimap across from it, and as high up. */
enum { LEFT = 8, TOP = 16, EDGE = 3, GAP = 2, DIGIT = 8, WIDTH = EDGE * 2 + ITEM_ART + GAP + DIGIT * 2 };
enum { BLACK = 0x0F, BLUE = 0x1C, WHITE = 0x30 };

static void draw_frame(int height, uint8_t out[VIEW_H][VIEW_W]) {
    const int right = WIDTH - 1, bottom = height - 1;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < WIDTH; x++) {
            if ((x == 0 || x == right) && (y == 0 || y == bottom)) continue; /* round corners */
            const bool rim = x < 2 || y < 2 || x > right - 2 || y > bottom - 2;
            const bool shadow = x == right - 2 || y == bottom - 2;
            out[TOP + y][LEFT + x] = rim ? WHITE : shadow ? BLUE : BLACK;
        }
}

void render_timers(const Game *g, const Rom *rom, uint8_t out[VIEW_H][VIEW_W]) {
    int count = 0;
    for (int i = 0; i < SPELL_COUNT; i++) count += spell_seconds(g, (Spell)i) > 0;
    if (!count) return;
    const int height = count * ITEM_ART + EDGE * 2;
    draw_frame(height, out);
    int y = TOP + EDGE;
    for (int i = 0; i < SPELL_COUNT; i++) {
        const int seconds = spell_seconds(g, (Spell)i);
        if (!seconds) continue;
        const ItemPicture *picture = item_picture(rom, spell_item(g, (Spell)i));
        for (int row = 0; row < ITEM_ART; row++)
            for (int col = 0; col < ITEM_ART; col++)
                if ((*picture)[row][col] != ART_CLEAR) out[y + row][LEFT + EDGE + col] = (*picture)[row][col];
        const char text[3] = { seconds < 10 ? ' ' : (char)('0' + seconds / 10), (char)('0' + seconds % 10), 0 };
        worldmap_text(text, LEFT + EDGE + ITEM_ART + GAP, y + 4, out);
        y += ITEM_ART;
    }
    if (g->fade) /* as the room does */
        for (int row = TOP; row < TOP + height; row++)
            for (int col = LEFT; col < LEFT + WIDTH; col++) out[row][col] = out[row][col] >= g->fade * 16 ? (uint8_t)(out[row][col] - g->fade * 16) : BLACK;
}
