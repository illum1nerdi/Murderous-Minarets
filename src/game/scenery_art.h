/* Made by tools/art/scenery.py, which says what the letters mean. */
#pragma once

#include <stdint.h>

typedef struct { uint8_t w, h; const char *dots; } Picture;

extern const Picture courses_art;
extern const Picture side_wall_art;
extern const Picture big_side_wall_art;
extern const Picture foundation_art;
extern const Picture tower_wall_art;
extern const Picture tower_side_art;
extern const Picture yard_wall_art;
extern const Picture cliff_art;
extern const Picture small_rubble_art;
extern const Picture slabs_art;
extern const Picture flagstones_art;
extern const Picture grass_art;
extern const Picture water_art;
extern const Picture panel_art;
extern const Picture door_art;
extern const Picture low_door_art;
extern const Picture torch_art[4];
extern const Picture window_art;
extern const Picture low_window_art;
extern const Picture slit_art;
extern const Picture low_slit_art;
extern const Picture left_window_art;
extern const Picture right_window_art;
extern const Picture demon_art;
extern const Picture framed_face_art;
extern const Picture gateway_art;
extern const Picture barred_gateway_art;
extern const Picture hall_column_art;
extern const Picture foot_art;
extern const Picture armor_art;
extern const Picture pillar_art;
extern const Picture pillar_foot_art;
extern const Picture frieze_art;
extern const Picture boulder_art;
extern const Picture stump_art;
extern const Picture well_art;
extern const Picture bars_art;
extern const Picture wooden_door_art;
extern const Picture bush_art;
extern const Picture statue_art;
extern const Picture idol_art;
extern const Picture skull_art;
extern const Picture chain_art;
extern const Picture iron_ring_art;
extern const Picture wall_fire_art[4];
extern const Picture loophole_art;
extern const Picture left_arch_art;
extern const Picture right_arch_art;
extern const Picture cross_art;
extern const Picture hole_art;
extern const Picture grate_art;
extern const Picture roots_art;
extern const Picture ladder_art;
extern const Picture parapet_art;
extern const Picture parapet_post_art;
extern const Picture angel_art;
extern const Picture holy_fire_art[4];
extern const Picture lion_art;
extern const Picture curtain_art;
extern const Picture curtain_rod_art;
extern const Picture throne_art;
extern const Picture cushion_art;
extern const Picture table_art;
extern const Picture bottle_art;
extern const Picture orb_art;

/* The statue again for the 16-bit graphics, as Colors; 0 is clear. */
enum { RICH_ANGEL_W = 160, RICH_ANGEL_H = 72 };
extern const uint16_t rich_angel_art[RICH_ANGEL_H * RICH_ANGEL_W];
