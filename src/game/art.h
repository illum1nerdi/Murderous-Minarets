/* The new graphics, which Game's new_art turns on. They change only the picture: no
 * rule may read new_art, and each new picture fits the place of the one it replaces. */
#pragma once
#include "render.h"

/* Whether they are to have 16-bit colors; the functions below then see to it themselves. */
static inline bool art_rich(const Game *g) { return g->new_art && g->sixteen; }

/* The original's picture of the prince, repainted inside its outline. Between two steps
 * he has one more, made from those two. With his shield up it is part of the picture,
 * also in the original's graphics, for which only that calls this. */
void art_prince(const Game *g, const Rom *rom, int reel, Color out[VIEW_H][VIEW_W]);

void art_sword(const Game *g, const Rom *rom, const Sword *s, int frame, Color out[VIEW_H][VIEW_W]);

/* The Magic Mace as it circles him, and a flame of the Fire Magic: the original's sprite
 * frame in new colors. */
void art_mace(const Game *g, const Rom *rom, const Sword *mace, int frame, Color out[VIEW_H][VIEW_W]);
void art_flame(const Game *g, const Rom *rom, int frame, int x, int y, Color out[VIEW_H][VIEW_W]);

/* An item lying about or held up: its picture from the menus, with a dark edge to stand
 * out from any floor. */
void art_item(const Game *g, const Rom *rom, int item, int x, int y, Color out[VIEW_H][VIEW_W]);

/* A coin of any value, and a chest. The original has no chests and no coins above 5: with
 * its graphics the coins don't turn, and the chest takes its colors. */
/* The heart of a dungeon's last cell, centered on the place of a common one. */
void art_big_heart(const Game *g, int x, int y, Color out[VIEW_H][VIEW_W]);

void art_coin(const Game *g, int value, int x, int y, Color out[VIEW_H][VIEW_W]);
void art_chest(const Game *g, int x, int y, Color out[VIEW_H][VIEW_W]);

/* The pedestal of Splendor, centered on the place of a common sprite and with its foot there. */
void art_pedestal(const Game *g, bool sword, int x, int y, Color out[VIEW_H][VIEW_W]);

/* The original's sprite of smoke, redrawn. False if this is another sprite. */
bool art_smoke(const Game *g, int frame, int x, int y, Color out[VIEW_H][VIEW_W]);

/* Whatever is in an enemy's slot. False if it has no new picture yet: then the
 * original's is drawn. */
bool art_enemy(const Game *g, const Rom *rom, const Enemy *e, Color out[VIEW_H][VIEW_W]);

/* The creatures themselves, repainted from the player's ROM; art_enemy's own part. */
bool art_creature(const Game *g, const Rom *rom, const Enemy *e, Color out[VIEW_H][VIEW_W]);

/* One sprite of the flame that burns the bells, which grows tall then. */
void art_holy_flame(const Game *g, const Rom *rom, int frame, int x, int y, Color out[VIEW_H][VIEW_W]);

/* Where each of one, two or three dropped hearts is drawn, from the drop's own place; the hindmost first. */
extern const struct HeartPlace { int8_t x, y; } heart_places[3][3];
