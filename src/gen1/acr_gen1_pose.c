#include "acr_gen1_pose.h"
#include <math.h>

/* Poses by direction, in the order forward, back, left, right, forward-left,
 * forward-right, back-left, back-right. */
static const uint8_t k_air[8] = { 26, 27, 28, 29, 32, 33, 34, 35 };
static const uint8_t k_boost[8] = { 48, 49, 50, 51, 52, 53, 54, 55 };

enum { D_FWD, D_BACK, D_LEFT, D_RIGHT, D_FL, D_FR, D_BL, D_BR, D_NONE };

/* The stick's direction, diagonals first, as the game's input decoder
 * checks them (0x800853E0). */
static int stick(acr_gen1_input in) {
    if (in.move > 0) return in.strafe < 0 ? D_FL : in.strafe > 0 ? D_FR : D_FWD;
    if (in.move < 0) return in.strafe < 0 ? D_BL : in.strafe > 0 ? D_BR : D_BACK;
    if (in.strafe) return in.strafe < 0 ? D_LEFT : D_RIGHT;
    return D_NONE;
}

static int64_t mag(int64_t v) { return v < 0 ? -v : v; }

/* Where the AC is going, relative to its facing, in eight sectors of 45
 * degrees centred on the eight directions (the game: ratan2 of the speed
 * less the facing, + 1/16 turn, / 1/8 turn). */
static int travel(const acr_gen1_ac *ac) {
    const int64_t s = acr_gen1_sin(ac->yaw), c = acr_gen1_cos(ac->yaw);
    const int64_t fwd = ac->vx * s + ac->vz * c;      /* forward = (sin, cos) */
    const int64_t right = ac->vx * c - ac->vz * s;    /* right = (cos, -sin) */
    /* tan(22.5 degrees) = 0.4142 */
    if (mag(right) * 10000 <= mag(fwd) * 4142) return fwd >= 0 ? D_FWD : D_BACK;
    if (mag(fwd) * 10000 <= mag(right) * 4142) return right >= 0 ? D_RIGHT : D_LEFT;
    if (fwd >= 0) return right >= 0 ? D_FR : D_FL;
    return right >= 0 ? D_BR : D_BL;
}

static int opposite(int d) {
    static const uint8_t k[8] = { D_BACK, D_FWD, D_RIGHT, D_LEFT, D_BR, D_BL, D_FR, D_FL };
    return k[d];
}

int acr_gen1_pose_walk_loop(int a) {
    return a == 2 || a == 4 || a == 6 || a == 9 || a == 12 || a == 15 || a == 17 || a == 19;
}

int acr_gen1_pose_shown(const acr_gen1_ac *ac, acr_gen1_input in, int swinging, unsigned jump_ticks) {
    return acr_gen1_pose_shown_legs(ac, in, swinging, jump_ticks, 0);
}

int acr_gen1_pose_shown_legs(const acr_gen1_ac *ac, acr_gen1_input in, int swinging, unsigned jump_ticks,
                             int drive_walk) {
    if (ac->state == ACR_GEN1_CROUCH) return ACR_GEN1_ANIM_JUMP;
    if (ac->state == ACR_GEN1_AIR) {
        if (ac->anim == ACR_GEN1_ANIM_JUMP && ac->anim_frame <= jump_ticks) return ACR_GEN1_ANIM_JUMP;
        const int d = stick(in);
        if (d != D_NONE) return k_air[d];
        if (in.turn) return in.turn < 0 ? ACR_GEN1_SHOW_AIR_TURN_L : ACR_GEN1_SHOW_AIR_TURN_R;
        return in.boost ? ACR_GEN1_SHOW_RISE : ACR_GEN1_SHOW_AIR;
    }
    if (swinging) return ACR_GEN1_SHOW_BLADE;
    if (ac->state == ACR_GEN1_LANDING) return ac->landing_soft ? ACR_GEN1_ANIM_LAND_SOFT : ACR_GEN1_ANIM_LAND;
    if (in.crouch) return ac->anim;
    if (drive_walk && acr_gen1_pose_walk_loop(ac->anim) && !in.boost && !in.cruise) return ac->anim;
    /* Two legs boosting (the game's states 0x30-0x37): the pose of the way
     * the boost is going, also while it carries on after the booster is let
     * go; the slide (0x38) and other legs fall through to the brake pose. */
    if (ac->gb >= ACR_GEN1_GB_FWD && ac->gb <= ACR_GEN1_GB_BACK_R) {
        static const uint8_t k_gb_pose[8] = { 48, 52, 53, 50, 51, 49, 54, 55 };
        return k_gb_pose[ac->gb - ACR_GEN1_GB_FWD];
    }
    if (ac->gb == ACR_GEN1_GB_SLIDE) {
        if (ac->vx || ac->vz) return k_boost[opposite(travel(ac))];
        return ac->anim;
    }
    if (ac->vx || ac->vz) {
        const int d = stick(in);
        /* Boosting (or the modern boost toggle) with a direction: that way's pose. */
        if ((in.boost || in.cruise) && d != D_NONE && !ac->drained) return k_boost[d];
        return k_boost[opposite(travel(ac))];
    }
    if (ac->anim == ACR_GEN1_ANIM_IDLE && ac->turn_rate) return ACR_GEN1_SHOW_TURN;
    return ac->anim;
}

uint16_t acr_gen1_pose_fade_step(int from, int to) {
    if (from == to || to == ACR_GEN1_ANIM_LAND || to == ACR_GEN1_ANIM_LAND_SOFT) return ACR_GEN1_FADE_CUT;
    /* The landing ends in a cut to standing (0x80084C58); moving on from
     * there fades as from standing, and the landing's last pose is close
     * to it. */
    if ((from == ACR_GEN1_ANIM_LAND || from == ACR_GEN1_ANIM_LAND_SOFT) && to == ACR_GEN1_ANIM_IDLE) return ACR_GEN1_FADE_CUT;
    /* A walk's start animation runs into its loop without a fade. */
    if (to == from + 1 && (from == ACR_GEN1_ANIM_WALK_START || from == ACR_GEN1_ANIM_STRAFE_L_START ||
                           from == ACR_GEN1_ANIM_STRAFE_R_START || from == ACR_GEN1_ANIM_BACK_START))
        return ACR_GEN1_FADE_CUT;
    /* The take-off (0x80084648) and the blade swing (0x80084F98) set 0x400. */
    if (to == ACR_GEN1_ANIM_JUMP || to == ACR_GEN1_SHOW_BLADE) return ACR_GEN1_FADE_QUICK;
    /* The air slash too: at the normal fade half of its 16 ticks went on
     * blending in and the arm barely moved (assumed to share the swing's
     * flag; user report 2026-11-27). */
    if (to == ACR_GEN1_SHOW_AIR_SLASH) return ACR_GEN1_FADE_QUICK;
    return ACR_GEN1_FADE_NORMAL;
}

float acr_gen1_pose_fade_amount(uint16_t step, float ticks) {
    if (!step) return 1.0f;
    const float t = ticks * (float)step / 4096.0f;
    return t <= 0.0f ? 0.0f : t >= 1.0f ? 1.0f : t;
}

uint16_t acr_gen1_pose_fade_step_legs(int from, int to, int drive_walk) {
    if (from != to && to >= ACR_GEN1_SHOW_HIT_FRONT && to <= ACR_GEN1_SHOW_AIR_HIT_FRONT + 3) return ACR_GEN1_FADE_QUICK;
    if (drive_walk && from != to && (to == ACR_GEN1_ANIM_IDLE || acr_gen1_pose_walk_loop(to))) return ACR_GEN1_FADE_SLOW;
    return acr_gen1_pose_fade_step(from, to);
}

int acr_gen1_hit_side(uint16_t yaw, int64_t dx, int64_t dz) {
    /* The hit comes from -(dx, dz); seen from the AC: ahead and to the right. */
    const int64_t s = acr_gen1_sin(yaw), c = acr_gen1_cos(yaw);
    const int64_t ahead = -(dx * s + dz * c), right = -(dx * c - dz * s);
    if (mag(ahead) >= mag(right)) return ahead >= 0 ? 0 : 1;
    return right >= 0 ? 3 : 2;
}

int acr_gen1_hit_anim(int side, int air) {
    if (side < 0 || side > 3) side = 0;
    return (air ? ACR_GEN1_SHOW_AIR_HIT_FRONT : ACR_GEN1_SHOW_HIT_FRONT) + side;
}

float acr_gen1_kneel_tick(int32_t kneel_ms, int32_t stand_ms, int32_t need_ms, unsigned length) {
    if (need_ms <= 0 || !length) return 0.0f;
    const int32_t at = stand_ms > 0 ? stand_ms : kneel_ms;
    const float t = (float)at / (float)need_ms;
    return (t >= 1.0f ? 1.0f : t <= 0.0f ? 0.0f : t) * (float)length;
}

int acr_gen1_pose_direction_blend(int anim, uint16_t relative_yaw,
                                  int *a, int *b, float *weight) {
    static const uint8_t clockwise[8] = { D_FWD, D_FR, D_RIGHT, D_BR,
                                          D_BACK, D_BL, D_LEFT, D_FL };
    const uint8_t *family = 0;
    for (int i = 0; i < 8; ++i) {
        if (anim == k_air[i]) family = k_air;
        if (anim == k_boost[i]) family = k_boost;
    }
    if (!family) return 0;
    const unsigned yaw = relative_yaw & 4095u;
    const unsigned sector = yaw / 512u;
    *a = family[clockwise[sector]];
    *b = family[clockwise[(sector + 1u) & 7u]];
    *weight = (float)(yaw & 511u) / 512.0f;
    return 1;
}

int acr_gen1_pose_walk_blend(int anim, uint16_t relative_yaw,
                            int *a, int *b, float *weight) {
    static const int walk[8] = {2, 6, 12, 19, 15, 17, 9, 4};
    if (!acr_gen1_pose_walk_loop(anim)) return 0;
    const unsigned yaw = relative_yaw & 4095u, sector = yaw / 512u;
    *a = walk[sector]; *b = walk[(sector + 1u) & 7u];
    *weight = (float)(yaw & 511u) / 512.0f;
    return 1;
}

int acr_gen1_pose_quick_blend(const acr_gen1_ac *ac, int *a, int *b, float *weight) {
    if (!ac->quick_ticks || (!ac->vx && !ac->vz) ||
        (ac->state != ACR_GEN1_GROUND && ac->state != ACR_GEN1_AIR)) return 0;
    const int heading = (int)lround(atan2((double)ac->vx, (double)ac->vz) * 4096.0 / 6.283185307179586);
    return acr_gen1_pose_direction_blend(ac->state == ACR_GEN1_AIR ? ACR_GEN1_SHOW_AIR_FWD : ACR_GEN1_SHOW_BOOST_FWD,
                                        (uint16_t)(heading - ac->yaw), a, b, weight);
}

float acr_gen1_pose_gait_phase(float phase, float old_length, float new_length) {
    if (!(old_length > 0) || !(new_length > 0) || !(phase >= 0) || !isfinite(phase)) return 0;
    return fmodf(phase, old_length) / old_length * new_length;
}

uint16_t acr_gen1_pose_modern_fade_step(int from, int to, int drive_walk) {
    if ((from == ACR_GEN1_ANIM_LAND || from == ACR_GEN1_ANIM_LAND_SOFT) && acr_gen1_pose_walk_loop(to)) return ACR_GEN1_FADE_QUICK;
    if (from != to && acr_gen1_pose_walk_loop(from) && acr_gen1_pose_walk_loop(to)) return ACR_GEN1_FADE_QUICK;
    return acr_gen1_pose_fade_step_legs(from, to, drive_walk);
}

float acr_gen1_pose_modern_fade_amount(uint16_t step, float ticks) {
    const float t = acr_gen1_pose_fade_amount(step, ticks);
    return t * t * (3.0f - 2.0f * t);
}

/* Move a rigid presentation root a small amount toward the lower foot's
 * world anchor. No individual joint lengths, rotation or simulation state
 * change. Switch feet with hysteresis; rebase unreachable anchors instead of
 * accumulating a correction that would snap on release. */
void acr_gen1_pose_contact(acr_gen1_foot_contact *s, const float feet[2][3],
                           float x, float y, float z, float yaw, float dt,
                           int mode, float local[2]) {
    local[0] = local[1] = 0.0f;
    if (!mode || !isfinite(dt) || dt < 0 || dt > 0.15f ||
        !isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(yaw)) {
        *s = (acr_gen1_foot_contact){0}; return;
    }
    if ((s->active || s->offset[0] || s->offset[1]) &&
        (hypotf(x-s->origin[0], z-s->origin[2]) > 100.0f ||
         fabsf(y-s->origin[1]) > 16.0f)) *s = (acr_gen1_foot_contact){0};
    s->origin[0]=x; s->origin[1]=y; s->origin[2]=z;
    const float c=cosf(yaw), sn=sinf(yaw), step=160.0f*dt;
    if (mode == 2) {
        /* Release the small root offset smoothly into idle, without keeping
         * a stale contact anchor during a stop or the next walk. */
        const float n=hypotf(s->offset[0],s->offset[1]);
        const float w=n>step ? (n-step)/n : 0.0f;
        s->offset[0]*=w; s->offset[1]*=w; s->active=0;
    } else {
        if (!feet) { *s=(acr_gen1_foot_contact){0}; return; }
        for (int i=0;i<2;++i) for (int j=0;j<3;++j) if (!isfinite(feet[i][j])) {
            *s=(acr_gen1_foot_contact){0}; return;
        }
        int foot=s->active ? s->foot : feet[1][1]<feet[0][1];
        if (feet[foot][1]>feet[1-foot][1]+8.0f) foot=1-foot;
        const float wx=x+c*feet[foot][0]+sn*feet[foot][2];
        const float wz=z-sn*feet[foot][0]+c*feet[foot][2];
        const int same=s->active && foot==s->foot;
        if (!same) {
            s->anchor[0]=wx+s->offset[0]; s->anchor[1]=wz+s->offset[1];
            s->foot=foot; s->active=1;
        }
        float dx=s->anchor[0]-wx, dz=s->anchor[1]-wz;
        float len=hypotf(dx,dz);
        if (len>ACR_GEN1_CONTACT_LIMIT) {
            dx*=ACR_GEN1_CONTACT_LIMIT/len; dz*=ACR_GEN1_CONTACT_LIMIT/len;
            s->anchor[0]=wx+dx; s->anchor[1]=wz+dz;
        }
        float ax=dx-s->offset[0], az=dz-s->offset[1];
        len=hypotf(ax,az);
        if (len>step && len>0) { ax*=step/len; az*=step/len; }
        if (same) {
            /* Do not chase the old anchor in a direction that increases the
             * current foot's travel, e.g. on a reversal. For raw motion r
             * and offset change a, |r+a|^2 <= |r|^2 iff 2 r.a + a.a <= 0.
             * This bound precedes model-space integer pose quantization. */
            const float aa=ax*ax+az*az;
            const float toward=-2.0f*((wx-s->raw[0])*ax+(wz-s->raw[1])*az);
            const float w=aa>0 ? fmaxf(0.0f,fminf(1.0f,toward/aa)) : 0.0f;
            ax*=w; az*=w;
        }
        s->offset[0]+=ax; s->offset[1]+=az;
        s->raw[0]=wx; s->raw[1]=wz;
    }
    local[0]=c*s->offset[0]-sn*s->offset[1];
    local[1]=sn*s->offset[0]+c*s->offset[1];
}
