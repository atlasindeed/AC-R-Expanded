#include "demo_combat_geometry.h"
#include "../../model/acr_aim.h"
#include <math.h>
#include <string.h>

/* A weapon's own barrels on the posed model (acr_gen1_weapon.barrel): the
 * first point of pair n in the weapon piece's point list ("#tube" lines of
 * its piece file; the game's 0x8005A8D4), side x 2 + n. Side A: the hand
 * weapon, the left arm or the left of a two-slot back unit, a one-slot
 * unit's own; B: the right. Weapon arms keep theirs in the forearm
 * (pieces 0 / 4) or further down the arm (AW-R/4: 2 / 6). Returns a bit
 * for each one found. */
unsigned demo_weapon_barrels(const demo_model *m, const acr_pose *pose, int mount, int back_side, float out[4][3]) {
    memset(out, 0, 4 * sizeof out[0]); /* unmeasured slots stay deterministic during side swaps */
    if (!m->ok) return 0;
    int kind[2] = { -1, -1 };
    if (mount == ACR_GEN1_MOUNT_HAND) kind[0] = ACR_PART_HAND;
    else if (mount == ACR_GEN1_MOUNT_ARMS) kind[0] = kind[1] = ACR_PART_ARMS;
    else if (mount != ACR_GEN1_MOUNT_BACK) return 0;
    else if (back_side == 2) { kind[0] = ACR_PART_BACK_LEFT; kind[1] = ACR_PART_BACK_RIGHT; }
    else kind[0] = back_side == 1 ? ACR_PART_BACK_RIGHT : ACR_PART_BACK_LEFT;
    unsigned mask = 0;
    for (int sd = 0; sd < 2; ++sd) {
        if (kind[sd] < 0) continue;
        static const int k_arm_piece[4] = { 0, 2, 1, 3 };
        const int tries = mount == ACR_GEN1_MOUNT_ARMS ? 4 : 1;
        for (int q = 0; q < tries && !(mask & (3u << (sd * 2))); ++q) {
            const int piece = mount == ACR_GEN1_MOUNT_ARMS ? sd * 4 + k_arm_piece[q] : 0;
            for (int n = 0; n < 2; ++n) {
                float b[3], t[3];
                if (!demo_model_tube(m, pose, kind[sd], piece, n, ACR_GEN1_MODEL_SCALE, b, t)) break;
                if (!(fabsf(b[0]) < 600 && fabsf(b[2]) < 600 && b[1] > -100 && b[1] < 600)) break;
                memcpy(out[sd * 2 + n], b, sizeof b);
                mask |= 1u << (sd * 2 + n);
            }
        }
    }
    /* Side A is the left one (as fighter_tubes): swap if measured otherwise. */
    if ((mask & 1) && (mask & 4) && kind[0] == kind[1] && out[0][0] > out[2][0]) {
        for (int n = 0; n < 2; ++n)
            for (int c = 0; c < 3; ++c) { const float v = out[n][c]; out[n][c] = out[2 + n][c]; out[2 + n][c] = v; }
        mask = ((mask & 3) << 2) | ((mask >> 2) & 3);
    }
    return mask;
}

/* Missile launch tubes on fighter who's own model (2026-12-02): standing
 * (animation 0, tick 0) with the launcher's aim table settled, as the game
 * reads them off the drawn AC (VS 0x800815A4 -> 0x8005A8D4). Aim tables 1 /
 * 2 tip a selected one-slot launcher's mount 45 degrees forward (fixed), so
 * WM-SMSS24's back-leaning tube stands straight up and the others come
 * down toward level; the mount sits where these legs put it. Replaces the
 * part file's two-legged bind-pose tubes; kept to a grid (8 units, 8 /
 * 4096) so two kinds of machine land on the same numbers online. */
void demo_fighter_tubes(const demo_model *m, acr_gen1_fighter *f) {
    if (!m->ok) return;
    for (int w = 0; w < f->weapons && w < ACR_GEN1_MAX_WEAPONS; ++w) {
        acr_gen1_weapon *wp = &f->weapon[w];
        if (wp->kind != ACR_GEN1_MISSILE || wp->mount == ACR_GEN1_MOUNT_HAND) continue;
        acr_pose rest, pose;
        acr_pose_play(&m->skel, &m->anims, 0, 0, &rest);
        pose = rest;
        if (wp->aim_table != 255) {
            acr_aim_state st;
            const int16_t level[3] = { 0, 0, 0 };
            acr_aim_reset(&st);
            acr_aim_apply(&st, &m->skel, &m->anims, wp->aim_table, level, 0.0f, &pose);
            pose = rest;
            acr_aim_apply(&st, &m->skel, &m->anims, wp->aim_table, level, 1000.0f, &pose);
        }
        /* Side A / B: arms' forearms 0 / 4, back left / right piece 0 (A is
         * the shoulder worn on; a two-slot unit's A the left). Swapped when
         * the measured sides say otherwise (A is left unless back_side 1). */
        int kind[2], piece[2];
        if (wp->mount == ACR_GEN1_MOUNT_ARMS) { kind[0] = kind[1] = ACR_PART_ARMS; piece[0] = 0; piece[1] = 4; }
        else {
            kind[0] = wp->back_side == 1 ? ACR_PART_BACK_RIGHT : ACR_PART_BACK_LEFT;
            kind[1] = wp->back_side == 1 ? ACR_PART_BACK_LEFT : ACR_PART_BACK_RIGHT;
            piece[0] = piece[1] = 0;
        }
        const int want[2] = { wp->volley_a, wp->volley_b };
        int16_t got[2][3][5] = {0};
        int n_got[2] = { 0, 0 };
        float side_x[2] = { 0, 0 };
        for (int sd = 0; sd < 2; ++sd) {
            for (int n = 0; n < want[sd] && n < 3; ++n) {
                float b[3], t[3];
                if (!demo_model_tube(m, &pose, kind[sd], piece[sd], n, ACR_GEN1_MODEL_SCALE, b, t)) break;
                const float dr = t[0] - b[0], du = t[1] - b[1], da = t[2] - b[2];
                int16_t *o = got[sd][n];
                for (int c = 0; c < 3; ++c) o[c] = (int16_t)(lroundf(b[c] / 8.0f) * 8);
                o[3] = (int16_t)(lroundf(atan2f(du, sqrtf(dr * dr + da * da)) * 2048.0f / 3.14159265358979323846f / 8.0f) * 8);
                o[4] = (int16_t)(lroundf(atan2f(dr, da) * 2048.0f / 3.14159265358979323846f / 8.0f) * 8);
                side_x[sd] += b[0];
                n_got[sd] = n + 1;
            }
        }
        const int a_left = wp->mount == ACR_GEN1_MOUNT_ARMS || wp->back_side != 1;
        int swap = 0;
        if (n_got[0] && n_got[1] && n_got[0] >= want[1] && n_got[1] >= want[0])
            swap = a_left ? side_x[0] > side_x[1] : side_x[0] < side_x[1];
        for (int sd = 0; sd < 2; ++sd) {
            const int from = swap ? 1 - sd : sd;
            if (!want[sd]) continue;
            if (n_got[from] < want[sd]) { wp->tubes_posed = 0; goto next; }   /* keep the part file's */
        }
        for (int sd = 0; sd < 2; ++sd) {
            const int from = swap ? 1 - sd : sd;
            if (!want[sd]) continue;
            memcpy(wp->tube[sd], got[from], sizeof got[from]);
            wp->tubes[sd] = (uint8_t)want[sd];
        }
        wp->tubes_posed = 1;
    next:;
    }
}

/* The missile interceptor's muzzle on fighter who's own core (2026-12-02):
 * point 1 of the core's point list (VS 0x800829E4 -> 0x8005A8D4), standing
 * (animation 0, tick 0), to the tubes' 8-unit grid so both machines agree
 * online. XCH-01 and XXL-D0 have no such point (their list holds one): they
 * keep the stand-in. */
void demo_fighter_intercept(const demo_model *m, acr_gen1_fighter *f) {
    f->intercept_at_ok = 0;
    if (!m->ok) return;
    acr_pose pose;
    acr_pose_play(&m->skel, &m->anims, 0, 0, &pose);
    float p[3];
    if (!demo_model_intercept(m, &pose, ACR_GEN1_MODEL_SCALE, p)) return;
    for (int c = 0; c < 3; ++c) f->intercept_at[c] = (int16_t)(lroundf(p[c] / 8.0f) * 8);
    f->intercept_at_ok = 1;
}

/* The blade arm's hand on fighter who's standing model (animation 0, tick
 * 0): where its Human PLUS waves start (the disc starts them at the blade
 * line's base, ACG1PLUS mapping/blade.md 7). The same reach the beam's
 * effect uses (side -1: the left arm), to an 8-unit grid so two kinds of
 * machine land on the same numbers online. */
void demo_fighter_blade(const demo_model *m, acr_gen1_fighter *f) {
    f->blade_at_ok = 0;
    if (!m->ok) return;
    acr_pose pose;
    acr_pose_play(&m->skel, &m->anims, 0, 0, &pose);
    float root[3], tip[3];
    if (!demo_model_part_reach(m, &pose, (1u << ACR_PART_ARMS) | (1u << ACR_PART_HAND), -1, ACR_GEN1_MODEL_SCALE, root, tip))
        return;
    if (fabsf(tip[0]) >= 600 || fabsf(tip[2]) >= 600 || tip[1] <= -100 || tip[1] >= 600) return;
    for (int c = 0; c < 3; ++c) f->blade_at[c] = (int16_t)(lroundf(tip[c] / 8.0f) * 8);
    f->blade_at_ok = 1;
}

/* Online: every weapon's muzzle measured on fighter who's standing model
 * (animation 0, tick 0), into its weapon data, so the shots leave the gun on
 * both PCs alike (the drawn muzzle differs per PC and can't feed the match). */
void demo_weapon_muzzles(const demo_model *m, demo_ac *d) {
    for (int w = 0; w < d->weapons && w < ACR_GEN1_MAX_WEAPONS; ++w) {
        acr_gen1_weapon *wp = &d->weapon[w];
        wp->muzzle_ok = wp->barrel_ok = 0;
        if (!m->ok || wp->kind == ACR_GEN1_BLADE) continue;
        const unsigned kinds = wp->mount == ACR_GEN1_MOUNT_HAND ? 1u << ACR_PART_HAND
                             : wp->mount == ACR_GEN1_MOUNT_ARMS ? 1u << ACR_PART_ARMS
                             : (1u << ACR_PART_BACK_LEFT) | (1u << ACR_PART_BACK_RIGHT);
        acr_pose pose;
        acr_pose_play(&m->skel, &m->anims, 0, 0, &pose);
        float p[3];
        if (demo_model_part_tip(m, &pose, kinds, ACR_GEN1_MODEL_SCALE, p) && fabsf(p[0]) < 600 && fabsf(p[2]) < 600 &&
            p[1] > -100 && p[1] < 600) {
            /* To an 8-unit grid: the model maths is floating point, and two
             * kinds of machine (PC / Android) must land on the same number. */
            for (int c = 0; c < 3; ++c) wp->muzzle[c] = (int16_t)(lroundf(p[c] / 8.0f) * 8);
            wp->muzzle_ok = 1;
        }
        /* The weapon's own barrels (2026-12-03), with the weapon raised as
         * selected (its aim table, level; as fighter_tubes): the first is
         * the muzzle. To a 4-unit grid (WG-XW11's two are 12 apart). */
        if (wp->aim_table != 255) {
            acr_aim_state st;
            const int16_t level[3] = { 0, 0, 0 };
            acr_pose rest = pose;
            acr_aim_reset(&st);
            acr_aim_apply(&st, &m->skel, &m->anims, wp->aim_table, level, 0.0f, &pose);
            pose = rest;
            acr_aim_apply(&st, &m->skel, &m->anims, wp->aim_table, level, 1000.0f, &pose);
        }
        float bp[4][3];
        const unsigned mask = demo_weapon_barrels(m, &pose, wp->mount, wp->back_side, bp);
        for (int q = 0; q < 4; ++q) {
            if (!(mask >> q & 1)) continue;
            for (int c = 0; c < 3; ++c) wp->barrel[q][c] = (int16_t)(lroundf(bp[q][c] / 4.0f) * 4);
            wp->barrel_ok |= (uint8_t)(1u << q);
        }
        if (wp->barrel_ok & 1) { memcpy(wp->muzzle, wp->barrel[0], sizeof wp->muzzle); wp->muzzle_ok = 1; }
    }
}

