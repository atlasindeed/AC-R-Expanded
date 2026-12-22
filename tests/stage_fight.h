#pragma once
#include "acr_gen1_ai.h"
#include "acr_gen1_battle.h"
#include <string.h>
static const acr_gen1_root_key k_walk[] = { { 2, 0, 0, -248 }, { 4, 0, 0, -548 } };
static const acr_gen1_root_key k_jump[] = { { 7, 0, 0, 0 }, { 9, 0, -400, 0 } };

static acr_gen1_ac_def make_def(const acr_gen1_stage *stage) {
    acr_gen1_ac_def d;
    memset(&d, 0, sizeof d);
    d.stats.energy_capacity = 28000;
    d.stats.rise_drain = 400;
    d.stats.refill_standing = 200;
    d.stats.refill_moving = 100;
    d.stats.red_zone = 8000;
    d.stats.thrust = 32; d.stats.thrust_80 = 25; d.stats.thrust_120 = 38;
    d.stats.turn_accel = 22; d.stats.turn_speed = 41; d.stats.friction = 43;
    acr_gen1_motion_from_stats(&d.stats, &d.motion);
    static acr_gen1_root_track walk = { 4, 2, k_walk, 0, 0 }, jump = { 9, 2, k_jump, 0, 0 };
    d.anim[ACR_GEN1_ANIM_WALK] = &walk;
    d.anim[ACR_GEN1_ANIM_JUMP] = &jump;
    d.landing_steps = 20;
    d.stage = stage;
    return d;
}

static int64_t sqrt_i(int64_t v) {
    int64_t r = 0;
    while ((r + 1) * (r + 1) <= v) ++r;
    return r;
}

/* Two computer pilots (balanced and aggressor) fight two minutes on a
 * stage from their starts: the farthest either gets from the middle, the
 * lowest feet, the AP left. */
static uint64_t ai_fight(const acr_gen1_stage *st, const acr_gen1_ac_def *def, const int32_t start[2][4], int32_t *far,
                     int32_t *low, int32_t ap[2]) {
    static acr_gen1_battle b;
    memset(&b, 0, sizeof b);
    b.stage = st;
    b.step_ms = 45;
    acr_gen1_ai ai[2];
    for (int i = 0; i < 2; ++i) {
        acr_gen1_fighter *f = &b.f[i];
        f->def = def;
        f->intercept_shot = -1; f->swing_target = -1; f->last_missile = -1;
        f->ap = f->ap_max = 8000;
        f->shell_factor = 27; f->energy_factor = 32;
        acr_gen1_weapon *w = &f->weapon[0];
        memset(w, 0, sizeof *w);
        w->kind = ACR_GEN1_GUN; w->attack = 218; w->ammo = 2000; w->range = 6100;
        w->lock_ms = 1; w->box_w = 240; w->box_h = 240; w->inner_w = 200; w->inner_h = 200;
        w->lock_value = 60; w->interval = 5; w->speed = 700; w->shots = 1;
        f->weapons = 1; f->ammo[0] = 2000;
        acr_gen1_ac_spawn(&f->ac, def, start[i][0] * 64, start[i][2] * 64, (uint16_t)start[i][3]);
        f->ac.y = f->ac.py = f->ac.sy = start[i][1] * 64;
        acr_gen1_ai_profile prof;
        acr_gen1_ai_preset(&prof, i ? ACR_GEN1_AI_AGGRESSOR : ACR_GEN1_AI_BALANCED);
        acr_gen1_ai_init(&ai[i], &prof, 77u + (uint32_t)i);
    }
    uint64_t trace=14695981039346656037ULL;
    *far = 0;
    *low = -100000;
    for (int t = 0; t < 120 * 22 && b.f[0].ap > 0 && b.f[1].ap > 0; ++t) {
        acr_gen1_input in[2];
        acr_gen1_actions act[2];
        for (int i = 0; i < 2; ++i) acr_gen1_ai_step(&ai[i], &b, i, 4700, &in[i], &act[i]);
        acr_gen1_battle_step(&b, in, act);
        for (int i = 0; i < 2; ++i) {
            const int32_t sample[] = {b.f[i].ac.x,b.f[i].ac.y,b.f[i].ac.z,b.f[i].ap,b.f[i].ammo[0]};
            for (unsigned k=0;k<5;++k)
                trace=(trace^(uint32_t)sample[k])*1099511628211ULL;
            const int64_t x = b.f[i].ac.x / 64, z = b.f[i].ac.z / 64;
            const int32_t r = (int32_t)sqrt_i(x * x + z * z);
            if (r > *far) *far = r;
            if (b.f[i].ac.y / 64 > *low) *low = b.f[i].ac.y / 64;
        }
    }
    ap[0] = b.f[0].ap;
    ap[1] = b.f[1].ap;
    return trace;
}
