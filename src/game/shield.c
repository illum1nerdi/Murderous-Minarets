#include "shield.h"

#include "game.h"

void shield_step(Game *g) {
    const int worn = g->inv.worn[WORN_SHIELD];
    if (g->shield_rings) g->shield_rings--;
    g->shield = 0;
    if (!change_on(g, CHANGE_RAISED_SHIELD) || !(g->buttons & BTN_B) || game_in_shop(g)) return;
    if (is_cursed(g)) return;
    if (g->inv.spell[SPELL_MACE] || g->shown_dir == FACE_NONE || g->shown_dir >= FACE_DOORWAY) return; /* what the mace costs him */
    if (worn >= ITEM_SHIELD && worn <= ITEM_KINGS_SHIELD) g->shield = (uint8_t)(worn - ITEM_SHIELD + 1);
    else if (worn == ITEM_CURSED_SHIELD) g->shield = SHIELD_CURSED;
}

bool shield_faces(const Game *g, int x, int y) {
    static const int8_t dx[8] = { 1, -1, 0, 0, 1, -1, 1, -1 }, dy[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };
    if (!g->shield || g->shield == SHIELD_CURSED) return false;
    const int way = g->shown_dir - 1, right = x - g->x, down = y - g->y;
    const int ahead = right * dx[way] + down * dy[way], aside = right * dy[way] - down * dx[way];
    return ahead > 0 && (aside < 0 ? -aside : aside) <= ahead * 3; /* some 70 degrees to each side */
}

int shield_softens(const Game *g, int damage) {
    enum { WHOLE = 100, EACH = 20 };
    return (damage * (WHOLE - EACH * g->shield) + WHOLE - 1) / WHOLE;
}

bool shield_slows(Game *g) {
    return g->shield && !g->hurt && (++g->shield_pace & 3) == 0;
}
