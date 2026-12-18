#ifndef DEMO_COMBAT_GEOMETRY_H
#define DEMO_COMBAT_GEOMETRY_H
#include "demo_model.h"
/* Shared deterministic standing-pose combat geometry, independent of rendering. */
unsigned demo_weapon_barrels(const demo_model *m, const acr_pose *pose, int mount, int back_side, float out[4][3]);
void demo_fighter_tubes(const demo_model *m, acr_gen1_fighter *f);
void demo_fighter_intercept(const demo_model *m, acr_gen1_fighter *f);
void demo_fighter_blade(const demo_model *m, acr_gen1_fighter *f);
void demo_weapon_muzzles(const demo_model *m, demo_ac *d);
#endif
