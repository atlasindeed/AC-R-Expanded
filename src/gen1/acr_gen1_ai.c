/* Gen 1 computer pilot, first version. See acr_gen1_ai.h and docs/AI.md. */
#include "acr_gen1_ai.h"

#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>

/* ---- profiles ---------------------------------------------------------- */

static const struct { const char *name; uint8_t s[ACR_GEN1_AI_SLIDERS]; } k_presets[ACR_GEN1_AI_PRESETS] = {
    /*                shoot blade lock avoid fly range   (AC1Recomp moa_card.c) */
    { "CUSTOM",    {  50,  50,  50,  50,  50,  50 } },
    { "BALANCED",  {  50,  50,  50,  50,  50,  50 } },
    { "AGGRESSOR", {  90,  85,  95,  85,  80,  30 } },
    { "SNIPER",    {  95,  10,  95,  50,  30,  90 } },
    { "DUELIST",   {  40, 100,  70,  60,  70,   0 } },
    { "EVASIVE",   {  60,  30,  60, 100,  90,  70 } },
};

static const char *const k_slider_key[ACR_GEN1_AI_SLIDERS] = {
    "shoot", "blade", "lock", "avoid", "fly", "range"
};

const char *acr_gen1_ai_preset_name(int preset) {
    return preset > 0 && preset < ACR_GEN1_AI_PRESETS ? k_presets[preset].name : "CUSTOM";
}

void acr_gen1_ai_preset(acr_gen1_ai_profile *p, int preset) {
    if (preset <= 0 || preset >= ACR_GEN1_AI_PRESETS) preset = ACR_GEN1_AI_BALANCED;
    memset(p, 0, sizeof *p);
    p->preset = (uint8_t)preset;
    memcpy(p->slider, k_presets[preset].s, sizeof p->slider);
    p->skill = 50;
}

static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int word_is(const char *a, int n, const char *b) {
    for (int i = 0; i < n; ++i)
        if (!b[i] || lower(a[i]) != lower(b[i])) return 0;
    return b[n] == 0;
}

int acr_gen1_ai_parse(acr_gen1_ai_profile *p, const char *text) {
    int got = 0;
    const char *s = text;
    while (s && *s) {
        const char *end = s;
        while (*end && *end != '\n') ++end;
        const char *k = s;
        while (k < end && (*k == ' ' || *k == '\t')) ++k;
        const char *ke = k;
        while (ke < end && ((*ke >= 'a' && *ke <= 'z') || (*ke >= 'A' && *ke <= 'Z') || *ke == '_')) ++ke;
        const char *v = ke;
        while (v < end && (*v == ' ' || *v == '\t')) ++v;
        if (ke > k && v < end && *v == '=') {
            ++v;
            while (v < end && (*v == ' ' || *v == '\t' || *v == '"' || *v == '\'')) ++v;
            const char *ve = v;
            while (ve < end && *ve != '"' && *ve != '\'' && *ve != '#' && *ve != ' ' && *ve != '\t' && *ve != '\r') ++ve;
            const int kn = (int)(ke - k), vn = (int)(ve - v);
            int num = 0, is_num = vn > 0;
            for (const char *c = v; c < ve; ++c) {
                if (*c < '0' || *c > '9') { is_num = 0; break; }
                if (num < 1000) num = num * 10 + (*c - '0');
            }
            if (num > 100) num = 100;
            if (word_is(k, kn, "preset")) {
                for (int i = 1; i < ACR_GEN1_AI_PRESETS; ++i)
                    if (word_is(v, vn, k_presets[i].name)) {
                        const uint8_t rebel = p->rebel, skill = p->skill;
                        acr_gen1_ai_preset(p, i);
                        p->rebel = rebel;
                        if (got) p->skill = skill;
                        got = 1;
                    }
                if (word_is(v, vn, "custom")) { p->preset = ACR_GEN1_AI_CUSTOM; got = 1; }
            } else if (is_num) {
                for (int i = 0; i < ACR_GEN1_AI_SLIDERS; ++i)
                    if (word_is(k, kn, k_slider_key[i])) {
                        if (p->slider[i] != num) p->preset = ACR_GEN1_AI_CUSTOM;
                        p->slider[i] = (uint8_t)num;
                        got = 1;
                    }
                if (word_is(k, kn, "skill")) { p->skill = (uint8_t)num; got = 1; }
                if (word_is(k, kn, "rebel")) { p->rebel = (uint8_t)(num > 9 ? 9 : num); got = 1; }
            }
        }
        s = *end ? end + 1 : NULL;
    }
    return got;
}

static int put(char *out, int size, int at, const char *s) {
    while (*s) {
        if (at + 1 < size) out[at] = *s;
        ++at; ++s;
    }
    if (size > 0) out[at + 1 < size ? at : size - 1] = 0;
    return at;
}

static int put_num(char *out, int size, int at, int n) {
    char b[8];
    int k = 0;
    do { b[k++] = (char)('0' + n % 10); n /= 10; } while (n && k < 7);
    char r[8];
    for (int i = 0; i < k; ++i) r[i] = b[k - 1 - i];
    r[k] = 0;
    return put(out, size, at, r);
}

int acr_gen1_ai_write(const acr_gen1_ai_profile *p, char *out, int size) {
    int at = put(out, size, 0, "# Armored-CoreR AI profile (Gen 1). Sliders 0..100 as in MoA's AI editor.\n");
    at = put(out, size, at, "preset = \"");
    char name[16];
    const char *n = acr_gen1_ai_preset_name(p->preset);
    int i = 0;
    for (; n[i] && i < 15; ++i) name[i] = (char)lower(n[i]);
    name[i] = 0;
    at = put(out, size, at, name);
    at = put(out, size, at, "\"\n");
    for (int k = 0; k < ACR_GEN1_AI_SLIDERS; ++k) {
        at = put(out, size, at, k_slider_key[k]);
        at = put(out, size, at, " = ");
        at = put_num(out, size, at, p->slider[k]);
        at = put(out, size, at, "\n");
    }
    at = put(out, size, at, "rebel = ");
    at = put_num(out, size, at, p->rebel);
    at = put(out, size, at, "\nskill = ");
    at = put_num(out, size, at, p->skill);
    return put(out, size, at, "\n");
}

void acr_gen1_ai_record(const acr_gen1_ai_profile *p, uint8_t a[ACR_GEN1_AI_RECORD_SIZE]) {
    static const uint8_t k_default[ACR_GEN1_AI_RECORD_SIZE] = {
        0, 50, 50, 50, 0, 0, 0, 0, 80, 50, 55, 51, 12, 51, 50, 0,
        0xE8, 0x03, 0x88, 0x13,                          /* 1000, 5000 */
        50, 25, 50, 25, 50, 25, 50, 25, 50, 25,
        50, 50, 50, 50, 50, 50,
    };
    int s[ACR_GEN1_AI_SLIDERS];
    for (int i = 0; i < ACR_GEN1_AI_SLIDERS; ++i) s[i] = p->slider[i] > 100 ? 100 : p->slider[i];
    memcpy(a, k_default, ACR_GEN1_AI_RECORD_SIZE);
    const int shoot = s[ACR_GEN1_AI_SHOOT], blade = s[ACR_GEN1_AI_BLADE], lock = s[ACR_GEN1_AI_LOCK];
    const int avoid = s[ACR_GEN1_AI_AVOID], fly = s[ACR_GEN1_AI_FLY], range = s[ACR_GEN1_AI_RANGE];
    a[13] = (uint8_t)(shoot + 1);
    a[9] = (uint8_t)blade;
    a[10] = (uint8_t)(105 - blade);
    a[11] = (uint8_t)(lock == 100 ? 0 : lock + 1);
    a[12] = (uint8_t)((100 - lock) / 4);
    a[14] = (uint8_t)avoid;
    a[1] = (uint8_t)(100 - fly);
    a[2] = (uint8_t)(100 - fly);
    a[3] = (uint8_t)fly;
    a[20] = (uint8_t)((range + 100 - fly) / 2);
    a[22] = (uint8_t)((fly + 100 - range) / 2);
    a[24] = (uint8_t)range;
    a[28] = (uint8_t)(100 - range);
    a[0] = p->rebel;
}

/* ---- maths (the movement's sine table, so every machine agrees) --------- */

static uint32_t isqrt64(uint64_t v) {
    uint64_t r = 0, bit = (uint64_t)1 << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return (uint32_t)r;
}

static int32_t wrap(int32_t a) {
    a &= 4095;
    return a >= 2048 ? a - 4096 : a;
}

static uint16_t angle_of(int64_t s, int64_t c) {
    if (!s && !c) return 0;
    const int64_t as = s < 0 ? -s : s, ac = c < 0 ? -c : c;
    int lo = 0, hi = 1024;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if ((int64_t)acr_gen1_sin((uint16_t)mid) * ac >= (int64_t)acr_gen1_cos((uint16_t)mid) * as) hi = mid;
        else lo = mid + 1;
    }
    if (c >= 0 && s >= 0) return (uint16_t)lo;
    if (c < 0 && s >= 0) return (uint16_t)(2048 - lo);
    if (c < 0) return (uint16_t)(2048 + lo);
    return (uint16_t)((4096 - lo) & 4095);
}

static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }

/* ---- what the pilot sees ------------------------------------------------ */

/* How far the hard brain fires straight weapons (rockets): no lead, so
 * further out they mostly miss. */
#define STRAIGHT_REACH 5000

void acr_gen1_ai_look(const acr_gen1_battle *b, int me, int32_t arena_half, acr_gen1_ai_view *v) {
    /* The target the battle picked for us (enemies only); with none, our own
     * AC stands in and target_alive stays 0. */
    int ti = acr_gen1_battle_target_any(b, me);
    const acr_gen1_fighter *f = &b->f[me];
    const acr_gen1_ac *a = &f->ac;
    /* The FCS target can be a mission unit. If no target is in the sight,
     * turn toward the nearest living hostile mission unit (radar stand-in).
     * This only supplies a pilot observation, not a battle lock or a hit. */
    if (ti >= ACR_GEN1_MAX_FIGHTERS) {
        const acr_gen1_unit *u = &b->unit[ti - ACR_GEN1_MAX_FIGHTERS];
        if (!u->active || u->wait || u->down || u->ghost || u->ap <= 0) ti = -1;
    }
    if (ti < 0 && b->units) {
        int64_t best = INT64_MAX;
        for (int j = 0; j < b->units; ++j) {
            const acr_gen1_unit *u = &b->unit[j];
            if (!u->active || u->wait || u->down || u->ghost || u->ap <= 0 ||
                (u->team & 1) == acr_gen1_battle_team(b, me)) continue;
            const int64_t dx = ((int64_t)u->x - a->x) / 64, dz = ((int64_t)u->z - a->z) / 64;
            const int64_t d = dx * dx + dz * dz;
            if (d < best) { best = d; ti = ACR_GEN1_UNIT(j); }
        }
    }
    const acr_gen1_unit *u = ti >= ACR_GEN1_MAX_FIGHTERS ? &b->unit[ti - ACR_GEN1_MAX_FIGHTERS] : NULL;
    const acr_gen1_fighter *t = &b->f[ti < 0 || u ? me : ti];
    acr_gen1_ac unit_pose = {0};
    if (u) {
        unit_pose.x = u->x; unit_pose.y = u->y; unit_pose.z = u->z;
        unit_pose.yaw = u->yaw;
    }
    const acr_gen1_ac *o = u ? &unit_pose : &t->ac;
    memset(v, 0, sizeof *v);
    v->x = a->x / 64; v->y = a->y / 64; v->z = a->z / 64;
    v->yaw = a->yaw;
    v->pitch = a->pitch;
    v->turn_rate = a->turn_rate;
    v->turn_accel = f->def ? f->def->motion.turn_accel : 1;
    v->state = a->state;
    v->speed = (int32_t)isqrt64((uint64_t)((int64_t)a->vx * a->vx + (int64_t)a->vz * a->vz));
    v->energy = a->energy;
    v->energy_max = f->def ? f->def->stats.energy_capacity : 0;
    v->drained = a->drained;
    v->ap = f->ap; v->ap_max = f->ap_max;
    v->legs = f->legs; v->human_plus = f->human_plus; v->kneeling = f->kneeling;
    v->modern = f->modern;
    v->weapons = f->weapons; v->current = f->current;
    v->selected = f->switch_pending ? f->switch_to : f->current;
    v->blade = -1;
    for (int k = 0; k < f->weapons && k < ACR_GEN1_MAX_WEAPONS; ++k) {
        const acr_gen1_weapon *w = &f->weapon[k];
        v->kind[k] = w->kind;
        v->reload[k] = k == f->current ? f->cooldown : f->stowed_cooldown[k];
        v->shot_energy[k] = w->energy_per_shot;
        v->energy_weapon[k] = w->energy;
        v->ammo[k] = w->ammo ? f->ammo[k] : 0xFFFF;
        v->range[k] = w->lock_range && w->lock_range < w->range ? w->lock_range : w->range;   /* where it can lock */
        v->stance[k] = w->stance;
        v->max_locks[k] = w->max_locks ? w->max_locks : 1;
        v->straight[k] = (uint8_t)(w->kind == ACR_GEN1_GUN && (w->straight || (!w->box_w && !w->box_h)));
        v->slot[k] = w->slot;
        v->part[k] = w->part;
        if (w->kind == ACR_GEN1_BLADE) { v->blade = (int8_t)k; v->blade_drain = w->charge_drain; }
    }
    if (f->weapons && f->current < f->weapons) {
        const acr_gen1_weapon *w = &f->weapon[f->current];
        v->in_box = (uint8_t)acr_gen1_in_lock_box(b, me, w);
        v->ready = (uint8_t)(!f->cooldown && !f->hold_left && (!w->ammo || f->ammo[f->current]) &&
                             acr_gen1_stance_ok(f));
    }
    v->locked = f->locked; v->locks = f->locks;
    v->volley = (uint8_t)(f->volley_ticks != 0);
    v->swinging = (uint8_t)(f->swing != 0);

    v->target_alive = (uint8_t)(ti >= 0 && (u ? u->ap > 0 : t->ap > 0));
    const int64_t dx = (o->x - a->x) / 64, dy = (o->y - a->y) / 64, dz = (o->z - a->z) / 64;
    v->dist = (int32_t)isqrt64((uint64_t)(dx * dx + dz * dz));
    v->bearing = (int16_t)wrap((int32_t)angle_of(dx, dz) - a->yaw);
    v->elevation = (int16_t)wrap((int32_t)angle_of(-dy, v->dist));
    v->target_height = -o->y / 64;
    /* Line of sight, chest to chest: the hard brain held its trigger on a
     * target in the lock box behind a wall and emptied its guns into the
     * wall (community report, 2026-12-03). */
    if (b->stage && v->target_alive) {
        const int32_t p0[3] = { a->x / 64, a->y / 64 - 120, a->z / 64 }, p1[3] = { o->x / 64, o->y / 64 - 120, o->z / 64 };
        int32_t ht;
        v->blocked = (uint8_t)(acr_gen1_stage_segment(b->stage, p0, p1, &ht) != 0);
        /* The shots themselves (2026-12-04): seeing the target's chest from
         * ours is not a clear shot. The gun sits lower and to one side, a
         * lock aims ahead of a moving target, missiles leave from the
         * shoulders: with the chest line clear the pilots still fired into
         * low cover, pillar edges and the corner a target was running for
         * (Community Arena reports). The fight walks each shot's own way. */
        v->shot_blocked = (uint8_t)(v->blocked || acr_gen1_battle_shot_blocked(b, me));
    }
    /* A straight weapon (rockets): on line when the target's hit cylinder
     * (about 100 wide, 225 tall) is under the facing and the view tilt, and
     * close enough for unled shots to land (STRAIGHT_REACH). */
    if (v->target_alive && f->weapons && f->current < f->weapons && v->straight[f->current]) {
        const int32_t reach = v->range[f->current] && v->range[f->current] < STRAIGHT_REACH ? v->range[f->current] : STRAIGHT_REACH;
        const int32_t d = v->dist > 1 ? v->dist : 1;
        int32_t yaw_tol = 100 * 652 / d, pitch_tol = 112 * 652 / d;   /* 652 facing units a radian */
        if (yaw_tol < 10) yaw_tol = 10;
        if (yaw_tol > 300) yaw_tol = 300;
        if (pitch_tol < 12) pitch_tol = 12;
        if (pitch_tol > 300) pitch_tol = 300;
        v->in_line = (uint8_t)(v->dist <= reach && iabs(v->bearing) <= yaw_tol &&
                               iabs(v->elevation - v->pitch) <= pitch_tol);
    }
    /* Threats: any enemy with a lock on us or swinging at us, and missiles
     * flying at us. */
    const int n = acr_gen1_battle_fighters(b);
    const int my_team = acr_gen1_battle_team(b, me);
    for (int j = 0; j < n; ++j) {
        const acr_gen1_fighter *e = &b->f[j];
        if (j == me || acr_gen1_battle_team(b, j) == my_team || e->ap <= 0 || acr_gen1_battle_target(b, j) != me) continue;
        if (e->locked || e->locks) v->target_locked = 1;
        if (e->swing) v->target_swinging = 1;
    }
    for (int j = 0; j < b->units; ++j) {
        const acr_gen1_unit *e = &b->unit[j];
        if (!e->active || e->wait || e->down || e->ap <= 0 || (e->team & 1) == my_team || e->target != me) continue;
        if (e->eac_locks) v->target_locked = 1;
        if (e->eac_blade_active) v->target_swinging = 1;
    }
    for (int k = 0; k < ACR_GEN1_MAX_SHOTS; ++k) {
        const acr_gen1_shot *s = &b->shot[k];
        if (s->active && s->missile && s->owner != me && acr_gen1_battle_team(b, s->owner) != my_team &&
            (!b->count || s->target == me) && v->missiles_in < 255) ++v->missiles_in;
    }
    /* For the original brain. */
    v->step_rate = b->step_rate; v->gen1_rate = b->gen1_rate;
    v->tx = o->x / 64; v->ty = o->y / 64; v->tz = o->z / 64;
    v->tvx = u ? u->fvx : o->vx; v->tvy = u ? u->fvy : o->vy; v->tvz = u ? u->fvz : o->vz;
    v->tyaw = o->yaw;
    v->target_ap = u ? u->ap : t->ap;
    v->target_ap_max = u ? u->ap_max : t->ap_max;
    v->target_range = 4000;                       /* ai.md 5 +0x236: 4000 with none */
    if (ti >= 0 && !u && t->weapons && t->current < t->weapons) {
        const acr_gen1_weapon *w = &t->weapon[t->current];
        if (w->range > 0) v->target_range = w->range;
    }
    for (int k = 0; k < f->weapons && k < ACR_GEN1_MAX_WEAPONS; ++k)
        v->shot_speed[k] = f->weapon[k].kind == ACR_GEN1_GUN ? f->weapon[k].speed : 0;
    {
        int64_t best = -1;
        for (int k = 0; k < ACR_GEN1_MAX_SHOTS; ++k) {
            const acr_gen1_shot *s = &b->shot[k];
            if (!s->active || s->owner == me) continue;
            if (acr_gen1_battle_team(b, s->owner) == my_team) continue;
            const int64_t sx = s->x / 64 - v->x, sz = s->z / 64 - v->z;
            const int64_t d2 = sx * sx + sz * sz;
            if (s->missile) {
                if (b->count && s->target != me) continue;
                if (best < 0 || d2 < best) {
                    best = d2;
                    v->missile_x = (int32_t)(s->x / 64); v->missile_z = (int32_t)(s->z / 64);
                    v->missile_dist = (int32_t)isqrt64((uint64_t)d2);
                    v->missile_yaw = s->yaw;
                }
            } else if (!s->wave && (s->vx || s->vz)) {
                /* heading at us within about 11 degrees (128 units) */
                const int32_t to_me = (int32_t)angle_of(-sx, -sz);
                const int32_t head = (int32_t)angle_of(s->vx, s->vz);
                if (iabs(wrap(to_me - head)) < 128 && d2 < (int64_t)6000 * 6000 && v->shots_in < 255) {
                    if (!v->shots_in) v->shot_yaw = (uint16_t)head;
                    ++v->shots_in;
                }
            }
        }
    }
    v->arena_half = arena_half;
    /* Where the AC will be in about a second at its speed, plus a body's
     * length more that way (a boost slides on after it is let go). */
    const int64_t spd_ = isqrt64((uint64_t)((int64_t)a->vx * a->vx + (int64_t)a->vz * a->vz));
    int32_t ahx = 0, ahz = 0;
    if (spd_ > 0) {
        ahx = (int32_t)((int64_t)a->vx * 22 / 64 + (int64_t)a->vx * 400 / spd_);
        ahz = (int32_t)((int64_t)a->vz * 22 / 64 + (int64_t)a->vz * 400 / spd_);
    }
    int32_t mx = 0, mz = 0;   /* the middle of the area to head for */
    const acr_gen1_stage *st = b->stage;
    if (st && acr_gen1_stage_has_area_rule(st)) {
        /* The stage's own rule: the warning zone is inside box 0 and
         * outside an inner box. */
        int32_t lo[2] = { INT32_MAX, INT32_MAX }, hi[2] = { INT32_MIN, INT32_MIN };
        for (unsigned i = 0; i < st->bounds && i < ACR_GEN1_STAGE_BOUNDS; ++i) {
            const acr_gen1_stage_bound *bd = &st->bound[i];
            if (bd->bit != 1 && bd->bit != 2) continue;
            if (bd->lo[0] < lo[0]) lo[0] = bd->lo[0];
            if (bd->lo[2] < lo[1]) lo[1] = bd->lo[2];
            if (bd->hi[0] > hi[0]) hi[0] = bd->hi[0];
            if (bd->hi[2] > hi[1]) hi[1] = bd->hi[2];
        }
        if (lo[0] <= hi[0]) { mx = (int32_t)(((int64_t)lo[0] + hi[0]) / 2); mz = (int32_t)(((int64_t)lo[1] + hi[1]) / 2); }
        const uint8_t now_ = acr_gen1_stage_area_bits(st, v->x, v->y, v->z);
        const uint8_t then_ = acr_gen1_stage_area_bits(st, v->x + ahx, v->y, v->z + ahz);
        if ((now_ & 1) && (now_ & ACR_GEN1_AREA_INNER) != ACR_GEN1_AREA_INNER) v->edge = 2;
        else if ((then_ & 1) && (then_ & ACR_GEN1_AREA_INNER) != ACR_GEN1_AREA_INNER) v->edge = 1;
    } else if (arena_half) {
        const int32_t near_ = arena_half - 300;
        if (iabs(v->x) > near_ || iabs(v->z) > near_) v->edge = 2;
        else if (iabs(v->x + ahx) > near_ - 400 || iabs(v->z + ahz) > near_ - 400) v->edge = 1;
    }
    if (arena_half || v->edge) {
        const int32_t fx = acr_gen1_sin(a->yaw), fz = acr_gen1_cos(a->yaw);
        const int64_t cx = (int64_t)mx - v->x, cz = (int64_t)mz - v->z;
        v->centre_ahead = (int32_t)((cx * fx + cz * fz) / 4096);
        v->centre_side = (int32_t)((cx * fz - cz * fx) / 4096);
    }
}

/* ---- the brain ----------------------------------------------------------- */

static int rnd(acr_gen1_ai *ai, int below) {            /* 0 .. below - 1 */
    ai->rng = ai->rng * 1103515245u + 12345u;
    return below > 0 ? (int)(((ai->rng >> 16) & 0x7FFF) % (uint32_t)below) : 0;
}
static int chance(acr_gen1_ai *ai, int percent) { return rnd(ai, 100) < percent; }

/* ---- the AI setting ---------------------------------------------------- */

static int g_brain_option = ACR_GEN1_BRAIN_ORIGINAL, g_style_option = ACR_GEN1_STYLE_NATIVE;

void acr_gen1_ai_set_options(int brain, int style) {
    g_brain_option = brain == ACR_GEN1_BRAIN_UTILITY ? ACR_GEN1_BRAIN_UTILITY : ACR_GEN1_BRAIN_ORIGINAL;
    g_style_option = style > 0 && style < ACR_GEN1_STYLES ? style : ACR_GEN1_STYLE_NATIVE;
}
int acr_gen1_ai_brain_option(void) { return g_brain_option; }
int acr_gen1_ai_style_option(void) { return g_style_option; }

const char *acr_gen1_ai_brain_name(int brain) {
    return brain == ACR_GEN1_BRAIN_UTILITY ? "ACR UTILITY (HARD)" : "ORIGINAL";
}
const char *acr_gen1_ai_style_name(int style) {
    return style == ACR_GEN1_STYLE_PP ? "PHANTASMA" : style == ACR_GEN1_STYLE_MOA ? "MASTER OF ARENA" : "OWN DISC";
}
const char *acr_gen1_ai_style_note(int style) {
    switch (style) {
    case ACR_GEN1_STYLE_PP:  return "FIRES WHENEVER LINED UP, AIMS AT YOU, DODGES MISSILES ONLY.";
    case ACR_GEN1_STYLE_MOA: return "DICE TO FIRE, SLOW START, AIMS AHEAD, DODGES SHOTS, LAST STAND.";
    default:                 return "PHANTASMA FOES FIGHT LIKE PHANTASMA, MoA FOES LIKE MoA.";
    }
}

/* acr_gen1_ai_orig.c */
void acr_gen1_ai_orig_init(acr_gen1_ai *ai);
void acr_gen1_ai_orig_think(acr_gen1_ai *ai, const acr_gen1_ai_view *v, acr_gen1_input *in, acr_gen1_actions *act);

void acr_gen1_ai_init(acr_gen1_ai *ai, const acr_gen1_ai_profile *p, uint32_t seed) {
    memset(ai, 0, sizeof *ai);
    ai->prof = *p;
    ai->acquisition_policy = p->skill == 100 ? ACR_AI_ACQ_STANDOFF : ACR_AI_ACQ_BASELINE;
    ai->energy_policy = p->skill == 100 ? ACR_AI_DEFENSE_AUTO : 0;
    ai->rng = seed ? seed : 0x5EED1234u;
    ai->want_weapon = -1;
    ai->last_ap = -1;
    ai->strafe = (int8_t)(rnd(ai, 2) ? 1 : -1);
    ai->brain = (uint8_t)(p->brain == ACR_GEN1_BRAIN_ORIGINAL || p->brain == ACR_GEN1_BRAIN_UTILITY
                          ? p->brain : g_brain_option);
    /* The numbers the utility brain decides with: a trained pilot's, or the
     * ones its sliders always meant (the same play as before pilots). */
    if (p->pilot.present) { ai->pl = p->pilot; acr_gen1_pilot_clamp(&ai->pl); }
    else acr_gen1_pilot_from_sliders(&ai->pl, p->slider, p->skill);
    if (ai->brain == ACR_GEN1_BRAIN_ORIGINAL) acr_gen1_ai_orig_init(ai);
}

/* A trained pilot's habits with weapon `k` (NULL: none; habits learned on
 * another part don't apply). */
static const acr_gen1_pilot_weapon *habit(const acr_gen1_ai *ai, const acr_gen1_ai_view *v, int k) {
    if (k < 0 || k >= v->weapons) return NULL;
    const int ws = acr_gen1_pilot_weapon_slot(v->slot[k]);
    if (ws < 0) return NULL;
    const acr_gen1_pilot_weapon *h = &ai->pl.weapon[ws];
    return h->on && h->part == v->part[k] ? h : NULL;
}

/* The AP standing: 1 ahead, -1 behind, 0 even (10 % of the whole either way). */
static int standing(const acr_gen1_ai_view *v) {
    if (v->ap_max <= 0 || v->target_ap_max <= 0) return 0;
    const int mine = (int)((int64_t)(v->ap > 0 ? v->ap : 0) * 100 / v->ap_max);
    const int theirs = (int)((int64_t)(v->target_ap > 0 ? v->target_ap : 0) * 100 / v->target_ap_max);
    return mine - theirs > 10 ? 1 : mine - theirs < -10 ? -1 : 0;
}

/* Below the pilot's retreat line (a habit; off for slider pilots). */
static int retreating(const acr_gen1_ai *ai, const acr_gen1_ai_view *v) {
    return ai->pl.retreat_ap && v->ap_max > 0 && (int)((int64_t)(v->ap > 0 ? v->ap : 0) * 100 / v->ap_max) < ai->pl.retreat_ap;
}

/* How far the pilot likes to fight, world units: its distance (the RANGE
 * slider's, from blade reach with a blade to long range), or the one it
 * keeps with this weapon, held inside the weapon's reach. */
static int32_t wanted_distance(const acr_gen1_ai *ai, const acr_gen1_ai_view *v, int wi) {
    const acr_gen1_pilot *pl = &ai->pl;
    int32_t d = v->blade >= 0 ? pl->dist_blade : pl->dist;
    const acr_gen1_pilot_weapon *h = habit(ai, v, wi);
    if (h && h->dist > 0) d = h->dist;
    if (pl->ahead_push || pl->behind_push) {
        const int st = standing(v);
        if (st > 0) d += pl->ahead_push;
        if (st < 0) d += pl->behind_push;
    }
    if (wi >= 0 && v->kind[wi] != ACR_GEN1_BLADE && v->range[wi] > 0) {
        const int32_t reach = v->range[wi] * 4 / 5;
        if (d > reach) d = reach;
    }
    if (retreating(ai, v)) d += pl->retreat_dist;   /* backing off, reach or not */
    return d < 300 ? 300 : d;
}

static int has_ammo(const acr_gen1_ai_view *v, int k) { return v->ammo[k] != 0; }

/* Which gun or missile suits this distance: a score per weapon, the
 * pilot's numbers tilting it. */
static int modern_weapon_affordable(const acr_gen1_ai_view *v, int k) {
    return !(v->energy_weapon[k] && v->drained) &&
           (!v->shot_energy[k] || v->energy > v->shot_energy[k]);
}

static int choose_weapon(acr_gen1_ai *ai, const acr_gen1_ai_view *v) {
    const acr_gen1_pilot *pl = &ai->pl;
    int best = -1, best_score = -1;
    int useful_ready = 0;

    if (v->modern) for (int k = 0; k < v->weapons; ++k) {
        if (v->kind[k] != ACR_GEN1_BLADE && has_ammo(v,k) && !v->reload[k] &&
            modern_weapon_affordable(v,k) && v->dist <= v->range[k] &&
            (!v->stance[k] || v->human_plus || v->state == ACR_GEN1_GROUND)) useful_ready = 1;
    }
    for (int k = 0; k < v->weapons; ++k) {
        if (v->kind[k] == ACR_GEN1_BLADE || !has_ammo(v, k)) continue;
        /* A mobile lock-capable gun already in reach is worth retaining
         * through cooldown rather than repeatedly resetting FCS for missiles.
         * Empty, unaffordable, out-of-range and stance weapons get no bonus. */
        const int gun_first = v->modern && ai->prof.skill == 100 &&
            ai->acquisition_policy >= ACR_AI_ACQ_GUN_FIRST &&
            v->kind[k] == ACR_GEN1_GUN && !v->straight[k] && !v->stance[k] &&
            v->range[k] > 0 && v->dist <= v->range[k];
        int score = 50;
        if (v->modern) {
            if (!modern_weapon_affordable(v,k)) continue;
            if (v->reload[k] && useful_ready && !gun_first) continue;
            if (v->reload[k] && k != v->current) score -= 35;
            if (v->stance[k] && !v->human_plus && v->state != ACR_GEN1_GROUND) score -= 35;
            /* Energy is also a mobility resource. Prefer a shell weapon
             * when the reserve is low, but don't prohibit an energy-only AC. */
            if (v->shot_energy[k] && v->energy < v->energy_max / 3) score -= 20;
        }
        if (v->range[k] && v->dist > v->range[k]) score -= 40;
        if (gun_first) score += 100;
        if (v->kind[k] == ACR_GEN1_MISSILE) {
            score += v->dist > 1500 ? 20 : -20;
            score += pl->missile_bias;
            if (v->target_height > 300) score += 10;      /* missiles chase a flyer */
        } else {
            score += pl->gun_bias;
            /* Rockets: no lock and no lead, so a gun that locks wins when
             * both reach; past rocket reach they're kept for closer in. */
            if (v->straight[k]) score -= v->dist > STRAIGHT_REACH ? 30 : 10;
        }
        if (v->stance[k] && !v->human_plus && v->legs != ACR_GEN1_LEGS_TRACKS) {
            /* A cannon pins the AC down: worth it far away and when not
             * pressed. */
            score += v->dist > 2500 ? 15 : -30;
            score += pl->cannon_bias;
            if (ai->hurt_ms < 1500) score -= 25;
        }
        if (k == v->current) score += pl->stay_bonus;     /* don't flit between weapons */
        const acr_gen1_pilot_weapon *h = habit(ai, v, k);
        if (h) score += h->bias;
        if (score > best_score) { best_score = score; best = k; }
    }
    return best;
}

/* How keen to fire weapon `wi` (%): the weapon's own habit, else the
 * pilot's for its kind. */
static int keenness(const acr_gen1_ai *ai, const acr_gen1_ai_view *v, int wi, int kind_pct) {
    const acr_gen1_pilot_weapon *h = habit(ai, v, wi);
    return h && h->fire > 0 ? h->fire : kind_pct;
}

static void decide(acr_gen1_ai *ai, const acr_gen1_ai_view *v) {
    const acr_gen1_pilot *pl = &ai->pl;
    /* (A pilot made from the sliders gives exactly the old formulas:
     * acr_gen1_pilot_from_sliders. Calls to rnd stay in the same order, so
     * the same seed plays the same fight.) */

    /* Reaction time 350 ms (skill 0) to 90 ms (100), with some spread. */
    ai->think_ms = pl->react_ms + rnd(ai, pl->react_spread);
    /* Aim: off by up to 120 facing units (about 10 degrees) at skill 0. */
    const int err = pl->aim_err;
    ai->aim_error = (int16_t)(err ? rnd(ai, err * 2 + 1) - err : 0);
    if (v->current < v->weapons && v->straight[v->current]) ai->aim_error /= 3;   /* rockets: aiming is all it has */

    /* Weapon */
    ai->want_weapon = (int8_t)choose_weapon(ai, v);
    const int wi = ai->want_weapon >= 0 ? ai->want_weapon : v->current;
    const int planted = v->stance[wi] && !v->human_plus && v->legs == ACR_GEN1_LEGS_TWO;
    const int seen = v->in_box && ai->box_ms >= pl->sight_ms;   /* (sight_ms 0: as soon as it's in the box) */

    /* Distance */
    const int32_t want = wanted_distance(ai, v, wi);
    const int32_t band = pl->band;
    ai->move = (int8_t)(v->dist > want + band ? 1 : v->dist < want - band ? -1 : 0);
    if (!ai->move && chance(ai, pl->lively)) ai->move = (int8_t)(rnd(ai, 2) ? 1 : -1);   /* keep it lively */

    /* Side to side: more often and quicker the more it likes to dodge. */
    ai->strafe_ms -= ai->think_ms;
    if (ai->strafe_ms <= 0) {
        if (chance(ai, pl->strafe_flip)) {
            if (pl->strafe_right != 50) ai->strafe = (int8_t)(chance(ai, pl->strafe_right) ? 1 : -1);   /* a side it favours */
            else ai->strafe = (int8_t)-ai->strafe;
        }
        ai->strafe_ms = pl->strafe_ms + rnd(ai, pl->strafe_spread);
    }
    const int threatened = v->target_locked || (v->missiles_in && ai->missile_ms >= pl->missile_react_ms) ||
                           v->target_swinging || ai->hurt_ms < pl->hurt_ms;

    /* Booster: a dodge burst when threatened, a dash to close a long gap,
     * a jump to get above (FLY), all only with energy to spare. */
    const int32_t reserve = v->energy_max * pl->reserve / 100 +
                            (v->blade >= 0 && pl->reserve_blade ? v->blade_drain : 0);
    if (!ai->boost && !v->drained && v->energy > reserve + v->energy_max / 10) {
        int start = 0, hop = 0, ms = 0;
        if (threatened && chance(ai, pl->dodge)) { start = 1; ms = pl->dodge_ms + rnd(ai, pl->dodge_spread); hop = chance(ai, pl->dodge_hop); }
        else if (v->dist > want + pl->dash_gap && chance(ai, pl->dash)) { start = 1; ms = pl->dash_ms + rnd(ai, pl->dash_spread); }
        else if (chance(ai, pl->hop)) { start = 1; hop = 1; ms = pl->hop_ms + rnd(ai, pl->hop_spread); }
        else if (v->target_height > pl->chase_height && chance(ai, pl->chase_hop)) { start = 1; hop = 1; ms = pl->chase_ms + rnd(ai, pl->chase_spread); }
        if (start && !planted) {
            ai->boost = 1; ai->boost_ms = ms; ai->hop = (uint8_t)hop;
            ai->overdrain = (uint8_t)(pl->overdrain && chance(ai, pl->overdrain));
        }
    }

    /* Trigger: how keen it is, and how long it waits for a lock. */
    ai->fire = 0;
    ai->want_locks = 1;
    if (v->kind[wi] == ACR_GEN1_MISSILE) {
        ai->want_locks = (uint8_t)(1 + (v->max_locks[wi] - 1) * pl->missile_locks / 100);
        if (v->ammo[wi] != 0xFFFF && ai->want_locks > v->ammo[wi]) ai->want_locks = (uint8_t)v->ammo[wi];
        if (v->modern && ai->prof.skill==100 && ai->acquisition_policy==ACR_AI_ACQ_GUN_FIRST_SINGLE_MISSILE && ai->want_locks>1) ai->want_locks=1;
        ai->fire = (uint8_t)((v->modern || v->locks >= ai->want_locks) && chance(ai, keenness(ai, v, wi, pl->fire_missile)));
    } else if (v->straight[wi]) {
        /* Rockets: nothing to lock; keen to fire whenever the line is on. */
        ai->fire = (uint8_t)chance(ai, keenness(ai, v, wi, pl->fire_rocket));
    } else if (v->modern) {
        /* Modern intent is independent of acquisition. The controller below
         * deliberately maintains aim while waiting for the physical FCS. */
        ai->want_locks = (uint8_t)chance(ai, pl->lock_wait);
        ai->fire = (uint8_t)chance(ai, keenness(ai, v, wi, pl->fire_gun));
    } else if (seen) {
        const int waits = chance(ai, pl->lock_wait);
        ai->fire = (uint8_t)((v->locked || !waits) && chance(ai, keenness(ai, v, wi, pl->fire_gun)));
    }
    /* A habit: shots with the target past the weapon's reach. */
    ai->wasting = 0;
    if (pl->waste && v->kind[wi] != ACR_GEN1_BLADE && v->range[wi] > 0 && v->dist > v->range[wi] && iabs(v->bearing) < 300)
        ai->wasting = (uint8_t)chance(ai, pl->waste);
    /* A habit: low on AP and out of sight, it may stay behind cover. */
    ai->holding = 0;
    if (pl->cover && retreating(ai, v) && v->blocked) ai->holding = (uint8_t)chance(ai, pl->cover);
    if (planted) {
        /* Plant for a few seconds, then move again. */
        if (ai->plant_ms <= 0 && seen && v->state == ACR_GEN1_GROUND && !threatened) ai->plant_ms = pl->plant_ms + rnd(ai, pl->plant_spread);
    }
}

static void think_brain(acr_gen1_ai *ai, const acr_gen1_ai_view *v, int step_ms,
                        acr_gen1_input *in, acr_gen1_actions *act);

/* Both brains: stay in the fight's area (the original game's pilots very
 * rarely left it; ours kept dodging and boosting out). Heading for the
 * edge: no stick that way. In the warning zone: straight back toward the
 * middle, without turning, so the guns stay on the target. */
static void keep_in(const acr_gen1_ai_view *v, acr_gen1_input *in) {
    if (!v->edge || v->ap <= 0) return;
    const int8_t to_ahead = (int8_t)(v->centre_ahead > 0 ? 1 : -1), to_side = (int8_t)(v->centre_side > 0 ? 1 : -1);
    if (v->edge == 2) {
        in->move = iabs(v->centre_ahead) > 150 ? to_ahead : 0;
        in->strafe = iabs(v->centre_side) > 150 ? to_side : 0;
        if (!in->move && !in->strafe) in->move = to_ahead;
        return;
    }
    if (in->move && in->move != to_ahead && iabs(v->centre_ahead) > 150) in->move = 0;
    if (in->strafe && in->strafe != to_side && iabs(v->centre_side) > 150) in->strafe = 0;
    /* A boost with its direction taken away: send it toward the middle. */
    if (in->boost && !in->move && !in->strafe && v->state == ACR_GEN1_GROUND) in->move = to_ahead;
}

void acr_gen1_ai_think(acr_gen1_ai *ai, const acr_gen1_ai_view *v, int step_ms,
                       acr_gen1_input *in, acr_gen1_actions *act) {
    if (!v->modern && ai->brain == ACR_GEN1_BRAIN_ORIGINAL) acr_gen1_ai_orig_think(ai, v, in, act);
    else think_brain(ai, v, step_ms, in, act);
    keep_in(v, in);
}

static void think_brain(acr_gen1_ai *ai, const acr_gen1_ai_view *v, int step_ms,
                        acr_gen1_input *in, acr_gen1_actions *act) {
    memset(in, 0, sizeof *in);
    memset(act, 0, sizeof *act);
    if (step_ms <= 0) step_ms = 45;
    if (v->ap <= 0) { ai->prev_boost = 0; return; }

    if (ai->last_ap >= 0 && v->ap < ai->last_ap) ai->hurt_ms = 0;
    else if (ai->hurt_ms < 100000) ai->hurt_ms += step_ms;
    ai->last_ap = v->ap;
    if (ai->switch_ms > 0) ai->switch_ms -= step_ms;
    if (ai->blade_ms > 0) ai->blade_ms -= step_ms;
    if (ai->plant_ms > 0) ai->plant_ms -= step_ms;
    /* how long missiles have been coming, and the target in the box (the
     * pilot's reaction habits; nothing changes at 0) */
    ai->missile_ms = v->missiles_in ? ai->missile_ms + step_ms : 0;
    ai->box_ms = v->in_box ? ai->box_ms + step_ms : 0;

    if (!v->target_alive) {           /* won: stand and wait */
        ai->boost = 0;
        ai->prev_boost = 0;
        return;
    }

    ai->think_ms -= step_ms;
    if (ai->think_ms <= 0) decide(ai, v);

    const acr_gen1_pilot *pl = &ai->pl;
    const int wi = ai->want_weapon >= 0 ? ai->want_weapon : v->current;
    const int planted = ai->plant_ms > 0 && v->stance[wi] && !v->human_plus && v->legs == ACR_GEN1_LEGS_TWO;
    const int seen = v->in_box && ai->box_ms >= pl->sight_ms;
    const int32_t opening = ai->live_ms;   /* the opening routine's clock */
    if (ai->live_ms < 1000000) ai->live_ms += step_ms;

    /* Face the target. Turning stops at once on release, so let go when
     * the next tick would carry past it. */
    const int32_t off = v->bearing + ai->aim_error;
    const int32_t carry = iabs(v->turn_rate) + (v->turn_accel ? v->turn_accel : 1);
    if (iabs(off) > carry / 2 + 6) in->turn = (int8_t)(off > 0 ? 1 : -1);
    /* Tilt the view with the target's height (L2 / R2). */
    const int32_t tilt = v->elevation - v->pitch;
    if (tilt > ACR_GEN1_PITCH_RATE) in->look = 1;
    else if (tilt < -ACR_GEN1_PITCH_RATE) in->look = -1;

    if (!planted && !v->swinging) {
        in->move = ai->move;
        /* Strafe unless it's lining up a turn it can't make yet. */
        if (v->modern || iabs(off) < 900) in->strafe = ai->strafe;
        /* Walls: never back or slide into one. */
        if (v->arena_half) {
            const int32_t margin = 700;
            const int32_t from_centre = iabs(v->x) > iabs(v->z) ? iabs(v->x) : iabs(v->z);
            if (from_centre > v->arena_half - margin) {
                if (v->centre_ahead > 0 && in->move < 0) in->move = 0;
                if (v->centre_ahead < -margin) in->move = -1;
                if ((v->centre_side > 0) != (in->strafe > 0) && iabs(v->centre_side) > margin / 2) {
                    in->strafe = (int8_t)(v->centre_side > 0 ? 1 : -1);
                    ai->strafe = in->strafe;
                }
            }
        }
        /* Booster. A jump from a stand; a ground boost needs the AC moving
         * first, so wait for speed. Let go when the energy runs low. */
        if (ai->boost) {
            ai->boost_ms -= step_ms;
            const int32_t floor = v->energy_max * pl->boost_floor / 100;
            if (ai->boost_ms <= 0 || v->drained || (v->energy < floor && !ai->overdrain)) ai->boost = 0;
            else if (ai->hop || v->speed > 0 || v->state != ACR_GEN1_GROUND) in->boost = 1;
            if (in->boost && !ai->hop && !in->move && !in->strafe) in->strafe = ai->strafe;
            /* A jump: the booster alone rises (two legs don't jump with a
             * direction or a turn held); steer once off the ground. */
            if (in->boost && ai->hop && v->state == ACR_GEN1_GROUND) { in->move = in->strafe = 0; in->turn = 0; }
        }
        /* Habits (off for slider pilots): staying in cover, and the
         * opening routine from GO. */
        if (ai->holding && v->blocked) in->move = in->strafe = 0;
        if (pl->open_ms && opening < pl->open_ms) {
            in->move = (int8_t)pl->open_move;
            in->strafe = (int8_t)pl->open_strafe;
            const int jump = pl->open_hop && opening < 400;
            in->boost = (uint8_t)((pl->open_boost || jump) && !v->drained);
            if (jump && v->state == ACR_GEN1_GROUND) { in->move = in->strafe = 0; in->turn = 0; }
        }
    }

    /* Weapon change: one press at a time, then wait to see it land. */
    if (ai->want_weapon >= 0 && ai->want_weapon != v->selected && !v->volley && ai->switch_ms <= 0) {
        act->next_weapon = 1;
        ai->switch_ms = 150;
    }
    /* Trigger: held while the plan says so and the target stays in sight. */
    if (ai->fire && v->current == wi) {
        if (v->kind[wi] == ACR_GEN1_MISSILE) act->fire = (uint8_t)(v->locks >= ai->want_locks || v->volley);
        else if (v->straight[wi]) act->fire = v->in_line;
        else act->fire = (uint8_t)(seen || (planted && v->kneeling));
    }
    if (ai->wasting && v->current == wi && v->kind[wi] != ACR_GEN1_MISSILE && iabs(v->bearing) < 300) act->fire = 1;   /* a habit */
    if (v->shot_blocked && !v->volley) act->fire = 0;     /* no shooting at a wall */
    /* Cannon stance: a press of the trigger kneels; once down, fire only
     * with the target in the box. */
    if (planted) act->fire = (uint8_t)(v->kneeling ? seen && !v->shot_blocked : v->state == ACR_GEN1_GROUND);

    /* Blade: close, ahead and with the energy for it. */
    if (v->blade >= 0 && !v->swinging && ai->blade_ms <= 0 && !v->drained &&
        v->energy > (int32_t)v->blade_drain + v->energy_max / 20 &&
        v->dist < pl->blade_reach && iabs(v->bearing) < pl->blade_cone) {
        if (chance(ai, keenness(ai, v, v->blade, pl->blade))) act->blade = 1;
        ai->blade_ms = pl->blade_wait;
    }

    in->boost_tapped = (uint8_t)(in->boost && !ai->prev_boost);
    ai->prev_boost = in->boost;
}

/* M87: constant-velocity swept cylinder for ordinary direct-fire shots.
 * Use native tick units consistently; unlike the legacy heuristic, compute
 * entry rather than closest horizontal approach. A small uncertainty margin
 * accounts for acceleration and integer pose rounding. Homing and splash
 * threats deliberately stay on the conservative legacy path. */
static int direct_threat(const acr_gen1_battle *b, const acr_gen1_ac *a,
                         const acr_gen1_shot *s, int radius, int height,
                         int *time, uint16_t *heading, double horizon) {
    const double scale = b->step_rate && b->gen1_rate ? (double)b->step_rate / b->gen1_rate : 1.0;
    const double vx = s->vx * scale / 64.0, vy = s->vy * scale / 64.0, vz = s->vz * scale / 64.0;
    const double x = ((double)s->x-a->x)/64, y = ((double)s->y-a->y)/64, z = ((double)s->z-a->z)/64;
    const double dx = vx-a->vx/64.0, dy = vy-a->vy/64.0, dz = vz-a->vz/64.0;
    const double r = radius+20, low = -height-20, high = 20;
    double lo = 0, hi = horizon;
    const double speed2 = dx*dx+dz*dz, dot = x*dx+z*dz, c = x*x+z*z-r*r;
    if (speed2 > 0) {
        const double disc = dot*dot-speed2*c;
        if (disc < 0) return 0;
        const double root = sqrt(disc), enter = (-dot-root)/speed2, exit = (-dot+root)/speed2;
        if (enter > lo) lo = enter;
        if (exit < hi) hi = exit;
    } else if (c > 0) return 0;
    if (dy != 0) {
        double enter = (low-y)/dy, exit = (high-y)/dy;
        if (enter > exit) { double tmp=enter; enter=exit; exit=tmp; }
        if (enter > lo) lo=enter;
        if (exit < hi) hi=exit;
    } else if (y < low || y > high) return 0;
    if (lo > hi || (!vx && !vz)) return 0;
    if (b->stage && lo > 0) {
        const int32_t start[3]={s->x/64,s->y/64,s->z/64};
        const int32_t end[3]={(int32_t)(s->x/64.0+vx*lo),(int32_t)(s->y/64.0+vy*lo),(int32_t)(s->z/64.0+vz*lo)};
        int32_t hit;
        if (acr_gen1_stage_segment(b->stage,start,end,&hit) && hit < 1024) return 0;
    }
    *time=(int)(lo*256); *heading=angle_of((int64_t)vx,(int64_t)vz);
    return 1;
}

/* Limit missile speculation to ordinary, non-splash AC missiles aimed at
 * this pilot. Other threats retain the previous conservative response. */
static int forecastable_missile(const acr_gen1_battle *b, int me, const acr_gen1_shot *s) {
    if (!s->missile || s->owner >= acr_gen1_battle_fighters(b) || s->target != me ||
        s->split || s->flight.kind != 0 || s->mine || s->wave || s->bomb || s->streak || s->fuse) return 0;
    const acr_gen1_weapon *w=acr_gen1_battle_shot_weapon(b,s);
    return w && !w->blast_on && !w->timed;
}

/* M91O: estimate time to a nearby timed burst in 1/256 native ticks.
 * Match the integer range counter and include the last whole step.
 * Contact or terrain may cause earlier detonation. Record zero expands
 * to (100 + 15*512 - 105*26)/4 world units over its lifetime. */
static int nearby_burst(const acr_gen1_battle *b, const acr_gen1_ac *a,
                        const acr_gen1_shot *s, int64_t dx, int64_t dy, int64_t dz,
                        int step, int rate, int *escape) {
    if (s->missile || s->bomb || s->wave || s->streak ||
        s->owner >= acr_gen1_battle_fighters(b)) return -1;
    const acr_gen1_weapon *w = acr_gen1_battle_shot_weapon(b,s);
    if (!w || !w->timed || !w->blast_on || w->blast || w->straight || s->fuse > w->range) return -1;
    const int64_t advance = (int64_t)w->speed * rate / step;
    if (advance <= 0) return -1;
    const int64_t n = ((int64_t)s->fuse - s->travelled + advance - 1) / advance;
    const int64_t time = n * rate * 256 / step;
    if (time > 8 * 256) return -1;
    const int64_t bx = dx + n * s->vx / 64, bz = dz + n * s->vz / 64;
    const int64_t x = bx - time * a->vx / (256 * 64);
    const int64_t y = dy + n * s->vy / 64 - time * a->vy / (256 * 64);
    const int64_t z = bz - time * a->vz / (256 * 64);
    const int reach = 1262;
    if (x < -reach || x > reach || y < -reach || y > reach || z < -reach || z > reach) return -1;
    if (x*x+y*y+z*z >= reach*reach) return -1;
    /* Quick boost replaces horizontal velocity. Steer from our current
     * position, even when coasting would carry us beyond the burst. */
    *escape = bx || bz ? (int)angle_of(-bx,-bz) : -1;
    return (int)time;
}

/* Predict a short relative-motion encounter with a hostile projectile.
 * Guns travel per simulation step, missiles per native tick. Convert to a
 * common native-tick basis before projecting. This is a short observation,
 * not access to future RNG, homing decisions or damage outcomes. */
static int modern_threat(const acr_gen1_battle *b, int me, uint16_t *heading, int precise, int fuse_response, int *complex, int *escape) {
    const acr_gen1_fighter *f = &b->f[me];
    const acr_gen1_ac *a = &f->ac;
    const int height = f->legs == ACR_GEN1_LEGS_TWO ? 225 : 150;
    const int radius = f->legs == ACR_GEN1_LEGS_TWO ? 100 : 112;
    const int team = acr_gen1_battle_team(b,me);
    const int step = b->step_rate && b->gen1_rate ? b->step_rate : 1;
    const int rate = b->step_rate && b->gen1_rate ? b->gen1_rate : 1;
    int best = 8 * 256 + 1;
    *complex = 0;
    *escape = -1;
    for (int k = 0; k < ACR_GEN1_MAX_SHOTS; ++k) {
        const acr_gen1_shot *s = &b->shot[k];
        if (!s->active || s->owner == me || s->mine ||
            acr_gen1_battle_team(b,s->owner) == team) continue;
        const int64_t dx = ((int64_t)s->x - a->x) / 64;
        const int64_t dy = ((int64_t)s->y - a->y) / 64 + height / 2;
        const int64_t dz = ((int64_t)s->z - a->z) / 64;
        if (dx < -8000 || dx > 8000 || dz < -8000 || dz > 8000) continue;
        if (fuse_response && s->fuse > s->travelled) {
            int away;
            const int burst = nearby_burst(b,a,s,dx,dy,dz,step,rate,&away);
            if (burst >= 0) {
                *complex = 1;
                if (burst < best) {
                    best = burst;
                    *escape = away;
                    *heading = angle_of(s->vx,s->vz);
                }
            }
        }
        if (precise && s->owner < acr_gen1_battle_fighters(b) &&
            !s->missile && !s->wave && !s->bomb && !s->streak && !s->fuse) {
            const acr_gen1_weapon *w = acr_gen1_battle_shot_weapon(b,s);
            if (w && !w->blast_on && !w->timed) {
                int entry; uint16_t dir;
                if (direct_threat(b,a,s,radius,height,&entry,&dir,8) && entry < best) {
                    best=entry; *heading=dir; *escape=-1;
                }
                continue;
            }
        }
        const int64_t vx = (int64_t)s->vx * (s->missile ? 1 : step) / (s->missile ? 1 : rate) / 64;
        const int64_t vy = (int64_t)s->vy * (s->missile ? 1 : step) / (s->missile ? 1 : rate) / 64;
        const int64_t vz = (int64_t)s->vz * (s->missile ? 1 : step) / (s->missile ? 1 : rate) / 64;
        const int64_t rx = vx - a->vx / 64, ry = vy - a->vy / 64, rz = vz - a->vz / 64;
        const int64_t speed2 = rx * rx + rz * rz;
        if (!speed2 || (!vx && !vz)) continue;
        const int64_t dot = dx * rx + dz * rz;
        if (dot >= 0) continue;    /* already receding */
        const int64_t t = -dot * 256 / speed2;
        if (t > 8 * 256 || (precise < 2 && t >= best)) continue;
        const int64_t x = dx + rx * t / 256, y = dy + ry * t / 256, z = dz + rz * t / 256;
        const int margin = radius + 100;
        if (x*x + z*z > (int64_t)margin * margin || y < -height/2-80 || y > height/2+80) continue;
        if (precise < 3 || !forecastable_missile(b,me,s)) *complex = 1;
        if (t < best) { best = (int)t; *heading = angle_of(vx,vz); *escape = -1; }
    }
    return best <= 8 * 256;
}

/* A conservative short-path clearance check for either evasive direction.
 * The real controller and collision solver still determine all movement. */
static int modern_dodge_clear(const acr_gen1_battle *b, int me, const acr_gen1_ai_view *v, uint16_t yaw) {
    const acr_gen1_fighter *f = &b->f[me];
    const int radius = f->legs == ACR_GEN1_LEGS_TWO ? 100 : 112;
    const int height = f->legs == ACR_GEN1_LEGS_TWO ? 225 : 150;
    const int speed = v->state == ACR_GEN1_AIR ? f->def->motion.air_max : f->def->motion.boost_max;
    const int distance = speed * (ACR_GEN1_QUICK_TICKS + 2) / 64 + radius;
    const int32_t dx = acr_gen1_sin(yaw) * distance / 4096, dz = acr_gen1_cos(yaw) * distance / 4096;
    const int32_t x = v->x + dx, z = v->z + dz;
    if (b->stage && acr_gen1_stage_has_area_rule(b->stage)) {
        const uint8_t bits = acr_gen1_stage_area_bits(b->stage,x,v->y,z);
        if ((bits & ACR_GEN1_AREA_INNER) != ACR_GEN1_AREA_INNER) return 0;
    } else if (v->arena_half && (iabs(x) + radius >= v->arena_half || iabs(z) + radius >= v->arena_half)) return 0;
    if (b->stage) for (int side = -1; side <= 1; ++side) {
        const int32_t sx = side * radius * acr_gen1_cos(yaw) / 4096;
        const int32_t sz = -side * radius * acr_gen1_sin(yaw) / 4096;
        const int32_t a[3] = {v->x+sx,v->y-height/2,v->z+sz}, e[3] = {x+sx,v->y-height/2,z+sz};
        int32_t hit;
        if (acr_gen1_stage_segment(b->stage,a,e,&hit)) return 0;
    }
    return speed > 0;
}

/* M91: forecast the same rate-limited aiming direction as the live
 * modern controller, not the old snap/face-movement behavior. Target
 * position is held at its observed location for this short forecast. */
static void forecast_aim(const acr_gen1_ai_view *v, const acr_gen1_ac *copy,
                         const acr_gen1_ac_def *def, acr_gen1_input *pad) {
    const int32_t desired = angle_of((int64_t)v->tx-copy->x/64,
                                     (int64_t)v->tz-copy->z/64);
    const int32_t d = ((desired-copy->yaw+2048)&4095)-2048;
    const int32_t dead = def->motion.turn_max>16?def->motion.turn_max:16;
    pad->turn = (int8_t)(d>dead?1:d<-dead?-1:0);
}

/* M89: run guidance and locomotion at the actual battle scheduler rate.
 * No future opponent actions or random drift are assumed. Nearby unsupported
 * missiles veto ordinary evasion rather than being silently ignored. */
static int missile_paths_clear(const acr_gen1_battle *b, int me, const acr_gen1_ai_view *v,
                              acr_gen1_ac copy, const acr_gen1_ac_def *def,
                              acr_gen1_input pad, uint16_t yaw, int mag) {
    acr_gen1_shot shots[ACR_GEN1_MAX_SHOTS];
    int count=0;
    const int team=acr_gen1_battle_team(b,me);
    for (int k=0;k<ACR_GEN1_MAX_SHOTS;++k) {
        const acr_gen1_shot *s=&b->shot[k];
        if (!s->active || !s->missile || s->owner==me || acr_gen1_battle_team(b,s->owner)==team) continue;
        if (llabs((int64_t)s->x-copy.x)>8000*64 || llabs((int64_t)s->z-copy.z)>8000*64) continue;
        if (!forecastable_missile(b,me,s)) return 0;
        shots[count++]=*s;
    }
    if (!count) return 1;
    const unsigned rn=b->step_rate&&b->gen1_rate?b->gen1_rate:1, rd=b->step_rate&&b->gen1_rate?b->step_rate:1;
    unsigned phase=rn==rd?0:b->tick_phase, elapsed=0;
    const int radius=b->f[me].legs==ACR_GEN1_LEGS_TWO?100:112;
    const int height=b->f[me].legs==ACR_GEN1_LEGS_TWO?225:150;
    static const int8_t moves[8]={1,1,0,-1,-1,-1,0,1}, strafes[8]={0,1,1,1,0,-1,-1,-1};
    while (elapsed<8*rd) {
        phase+=rn;
        const int ticks=phase/rd; phase%=rd; elapsed+=rn;
        if (mag) {
            const int dir=((yaw-copy.yaw+256)&4095)/512;
            pad.move=moves[dir]; pad.strafe=strafes[dir];
        }
        forecast_aim(v,&copy,def,&pad);
        const acr_gen1_ac prev=copy;
        acr_gen1_ac_advance(&copy,def,pad,ticks,phase,rd);
        if (copy.state!=ACR_GEN1_GROUND || (pad.cruise && copy.drained)) return 0;
        if (v->arena_half && (iabs(copy.x/64)+radius>=v->arena_half || iabs(copy.z/64)+radius>=v->arena_half)) return 0;
        if (b->stage && acr_gen1_stage_has_area_rule(b->stage) &&
            (acr_gen1_stage_area_bits(b->stage,copy.x/64,copy.y/64,copy.z/64)&ACR_GEN1_AREA_INNER)!=ACR_GEN1_AREA_INNER) return 0;
        for (int j=0;j<count;++j) {
            acr_gen1_shot *s=&shots[j];
            if (!s->active) continue;
            const acr_gen1_shot old=*s;
            for (int t=0;t<ticks && s->active;++t)
                if (!acr_gen1_missile_forecast_tick(s,&copy)) return 0;
            if (!s->active) continue;
            s->x+=(int32_t)((int64_t)s->vx*rn/rd);
            s->y+=(int32_t)((int64_t)s->vy*rn/rd);
            s->z+=(int32_t)((int64_t)s->vz*rn/rd);
            if (acr_gen1_forecast_body_hit(&old,s,&prev,&copy,radius,height)) return 0;
        }
    }
    return 1;
}

/* M88: evaluate ordinary grounded movement using the real locomotion tick
 * on a private copy. Project straight shots in native-tick units. This is
 * a short local forecast, not a full battle rollout (no future enemy input).
 * Conservative fallback for complex projectiles and vertical maneuvers. */
static int ordinary_clear(const acr_gen1_battle *b, int me,
                          const acr_gen1_ai_view *v, uint16_t yaw, int mag,
                          int cruise, uint16_t camera, int missiles) {
    const acr_gen1_fighter *f=&b->f[me];
    acr_gen1_ac copy=f->ac;
    acr_gen1_ac_def def=*f->def;
    if (b->stage) def.stage=b->stage;
    acr_gen1_input pad={0};
    pad.modern=1; pad.cruise=(uint8_t)cruise;
    const uint16_t rel=(yaw-camera)&4095;
    pad.stick_lx=(int8_t)(acr_gen1_sin(rel)*mag/4096);
    pad.stick_ly=(int8_t)(acr_gen1_cos(rel)*mag/4096);
    if (mag) yaw=(uint16_t)((camera+angle_of(pad.stick_lx,pad.stick_ly))&4095);
    pad.modern_heading=mag?yaw+1:0;
    static const int8_t moves[8]={1,1,0,-1,-1,-1,0,1}, strafes[8]={0,1,1,1,0,-1,-1,-1};
    if (missiles && !missile_paths_clear(b,me,v,copy,&def,pad,yaw,mag)) return 0;
    const int radius=f->legs==ACR_GEN1_LEGS_TWO?100:112;
    const int height=f->legs==ACR_GEN1_LEGS_TWO?225:150;
    const double scale=b->step_rate&&b->gen1_rate?(double)b->step_rate/b->gen1_rate:1;
    const int team=acr_gen1_battle_team(b,me);
    /* Only accept trajectories that remain in bounds and on the ground. */
    for (int tick=0;tick<8;++tick) {
        if (mag) {
            const int dir=((yaw-copy.yaw+256)&4095)/512;
            pad.move=moves[dir]; pad.strafe=strafes[dir];
        }
        forecast_aim(v,&copy,&def,&pad);
        acr_gen1_ac prev=copy;
        acr_gen1_ac_advance(&copy,&def,pad,1,1,1);
        if (copy.state!=ACR_GEN1_GROUND || (cruise && copy.drained)) return 0;
        if (v->arena_half && (iabs(copy.x/64)+radius>=v->arena_half ||
                              iabs(copy.z/64)+radius>=v->arena_half)) return 0;
        if (b->stage && acr_gen1_stage_has_area_rule(b->stage) &&
            (acr_gen1_stage_area_bits(b->stage,copy.x/64,copy.y/64,copy.z/64)&ACR_GEN1_AREA_INNER)!=ACR_GEN1_AREA_INNER) return 0;
        prev.vx=copy.x-prev.x; prev.vy=copy.y-prev.y; prev.vz=copy.z-prev.z;
        for (int k=0;k<ACR_GEN1_MAX_SHOTS;++k) {
            const acr_gen1_shot *s=&b->shot[k];
            if (!s->active || s->owner==me || acr_gen1_battle_team(b,s->owner)==team ||
                s->owner>=acr_gen1_battle_fighters(b) || s->missile || s->wave || s->bomb || s->streak || s->fuse || s->mine) continue;
            const acr_gen1_weapon *w=acr_gen1_battle_shot_weapon(b,s);
            if (!w || w->blast_on || w->timed) continue;
            if (llabs((int64_t)s->x-f->ac.x)>8000*64 || llabs((int64_t)s->z-f->ac.z)>8000*64) continue;
            acr_gen1_shot q=*s;
            q.x+=(int32_t)(s->vx*scale*tick); q.y+=(int32_t)(s->vy*scale*tick); q.z+=(int32_t)(s->vz*scale*tick);
            /* A shot which already struck stage geometry is no longer a threat. */
            if (b->stage && tick) {
                int32_t start[3]={s->x/64,s->y/64,s->z/64}, end[3]={q.x/64,q.y/64,q.z/64}, hit;
                if (acr_gen1_stage_segment(b->stage,start,end,&hit) && hit<1024) continue;
            }
            int entry; uint16_t dir;
            if (direct_threat(b,&prev,&q,radius,height,&entry,&dir,1)) return 0;
        }
    }
    return 1;
}

void acr_gen1_ai_step_timed(acr_gen1_ai *ai, const acr_gen1_battle *b, int me, int32_t arena_half,
                      int32_t remaining_ms, acr_gen1_input *in, acr_gen1_actions *act) {
    acr_gen1_ai_view v;
    acr_gen1_ai_look(b, me, arena_half, &v);
    acr_gen1_ai_think(ai, &v, b->step_ms, in, act);
    const acr_gen1_fighter *f = &b->f[me];
    if (!f->modern || !v.target_alive || v.ap <= 0) return;
    /* Use the existing body-relative plans for boundary recovery and trained
     * opening routines. Otherwise strafe and manage range relative to the
     * opponent, not the arbitrary direction of our moving chassis. */
    const uint16_t target = (uint16_t)((v.yaw + v.bearing) & 4095);
    const uint32_t lock_range = b->modern.hard_lock_start ? b->modern.hard_lock_start : ACR_GEN1_MODERN_HARD_LOCK_START;
    const int live_target = acr_gen1_battle_target_any(b,me) >= 0;
    const int lock = live_target && (f->hard_lock || !lock_range || (uint32_t)v.dist <= lock_range);
    act->hard_lock = (uint8_t)(lock && !f->hard_lock);
    const int near_wall = v.edge || (v.arena_half && (iabs(v.x) > v.arena_half-700 || iabs(v.z) > v.arena_half-700));
    const uint16_t basis = near_wall || (ai->pl.open_ms && ai->live_ms <= ai->pl.open_ms) ? v.yaw : target;
    int32_t reserve = (int32_t)((int64_t)v.energy_max * ai->pl.reserve / 100) +
                            (v.blade >= 0 && ai->pl.reserve_blade ? v.blade_drain : 0);
    /* M86: keep a machine-specific mobility reserve, above the slow-refill
     * red zone. Discretionary actions respect it; emergency dodges may spend it. */
    const int duel = acr_gen1_battle_fighters(b) == 2 &&
        !b->units && !b->mission.map && !b->mission.own;
    const int fuse_response = ai->energy_policy == ACR_AI_DEFENSE_FUSE;
    const int defense = (ai->energy_policy == ACR_AI_DEFENSE_AUTO || fuse_response) ?
        (duel && ai->prof.skill == 100 ? 3 : 0) : ai->energy_policy;
    const int budget = defense == 1 && f->def && v.energy_max > 0;
    const int32_t quick_cost = budget ? acr_gen1_quick_cost(f->def,v.state == ACR_GEN1_AIR) : 0;
    int32_t recovery_goal = 0;
    if (budget) {
        int32_t floor = f->def->stats.red_zone + quick_cost;
        if (floor < 2 * quick_cost) floor = 2 * quick_cost;
        if (floor > v.energy_max * 2 / 3) floor = v.energy_max * 2 / 3;
        if (reserve < floor) reserve = floor;
        if (reserve >= v.energy_max) reserve = v.energy_max - 1;
        recovery_goal = reserve + quick_cost;
        if (recovery_goal > v.energy_max) recovery_goal = v.energy_max;
        if (v.energy <= reserve || v.drained) ai->energy_recharging = 1;
        else if (v.energy >= recovery_goal) ai->energy_recharging = 0;
        if (ai->energy_recharging) ++ai->energy_recharge_steps;
    }
    int moving = in->move || in->strafe;
    int magnitude = 127;
    uint16_t world = (uint16_t)((basis + angle_of(in->strafe,in->move)) & 4095);
    /* Acquire and maintain an actual firing solution. Merely entering the
     * outer FCS box is not enough: a missile needs sustained tracking, and
     * a gun may need its smaller inner box. Track while maneuvering, and
     * change approach if actual acquisition stops progressing. */
    const int wi = v.current;
    if (lock && f->weapons && wi < v.weapons && ai->want_weapon == wi &&
        v.kind[wi] != ACR_GEN1_BLADE && !act->next_weapon &&
        v.dist <= v.range[wi] && modern_weapon_affordable(&v,wi) && has_ammo(&v,wi)) {
        const int missile = v.kind[wi] == ACR_GEN1_MISSILE;
        const int stance = v.stance[wi] && !v.human_plus && v.legs == ACR_GEN1_LEGS_TWO;
        const int acquired = missile ? v.locks >= ai->want_locks && v.locks > 0 :
                            v.straight[wi] ? v.in_line :
                            v.in_box && (v.locked || (!ai->want_locks && !((ai->acquisition_policy==ACR_AI_ACQ_ACTUAL || ai->acquisition_policy==ACR_AI_ACQ_CLOSE) && ai->prof.skill == 100)) || !f->weapon[wi].lock_ms);
        const int safe_hold = !missile && !v.straight[wi] && (f->cooldown > 1 || f->hold_left > 1);
        /* Hold the ordinary trigger through gun recovery to keep the body
         * aimed. Never start a missile volley just to align the body. */
        if (v.volley) act->fire = 1;
        else if (!v.shot_blocked && ai->fire && (acquired || safe_hold ||
                 (stance && !f->kneeling && v.state == ACR_GEN1_GROUND && !missile))) act->fire = 1;
        else act->fire = 0;
        if (ai->track_weapon != wi || ai->track_target != acr_gen1_battle_target_any(b,me)) {
            ai->track_stage = ai->track_progress = 0;
            ai->track_stall_ms = 0;
            ai->track_weapon = (int8_t)wi;
            ai->track_target = (int8_t)acr_gen1_battle_target_any(b,me);
        }
        /* Progress means actual acquisition, not camera alignment. A fresh
         * lock counter or completed lock earns more time on this approach. */
        const unsigned progress = missile ? (unsigned)v.locks * 256u + f->lock_count :
                                  (unsigned)f->lock_wait + f->lock_lead;
        if (acquired || v.volley) {
            ai->track_stall_ms = 0;
            ai->track_stage = 0;
            ai->track_progress = 0;
        } else if (progress > ai->track_progress) {
            ai->track_stall_ms = 0;
            ai->track_progress = (uint16_t)progress;
        }
        else if (!near_wall && !v.blocked && !f->stagger && !f->jam_ticks) {
            ai->track_stall_ms += b->step_ms;
            if (ai->track_stall_ms >= 900 - ai->prof.skill * 4) {
                ai->track_stage = (uint8_t)((ai->track_stage + 1) % 4);
                ai->track_stall_ms = 0;
                ai->track_progress = (uint16_t)progress;
            }
        }
        if (!near_wall && !v.blocked) {
            act->track = 1;
            if (!acquired && !v.volley) {
                if (ai->track_stage == 1) magnitude = 64;
                if (ai->track_stage == 2) { world = (uint16_t)((target - (ai->strafe < 0 ? -1024 : 1024)) & 4095); moving = 1; magnitude = 80; }
                if (ai->track_stage == 3 || stance) {
                    moving = 0;
                    in->move = in->strafe = in->boost = in->boost_tapped = 0;
                }
            }
        }
    } else {
        ai->track_stall_ms = 0;
        ai->track_stage = ai->track_progress = 0;
    }

    /* Competitive VS scores absolute remaining AP, not percentage health.
     * Only explicit timed duels opt in: mission kills and untimed battles
     * retain their previous objectives. Preserve boundary/cover navigation,
     * stance, and emergency dodge priority. No simulation state is changed. */
    const int timed_duel = remaining_ms > 0 && duel;
    if (!timed_duel || ai->trade_disabled) { ai->trade_active = 0; ai->trade_reset_ms = 0; }
    else {
        const int t = acr_gen1_battle_target_any(b,me);
        if (!ai->trade_active || ai->trade_target != t) {
            ai->trade_active = 1; ai->trade_target = (int8_t)t;
            ai->trade_ms = ai->trade_reset_ms = 0;
            ai->trade_own_ap = v.ap; ai->trade_target_ap = v.target_ap;
            ai->trade_side = ai->strafe < 0 ? -1 : 1;
            ai->operation = ACR_AI_OP_ORBIT; ai->operation_applied = 0; ai->operation_windows=0;
            for (int op=0; op<ACR_AI_OP_COUNT; ++op) ai->operation_value[op]=0;
        } else {
            if (ai->trade_reset_ms > 0) ai->trade_reset_ms -= b->step_ms;
            ai->trade_ms += b->step_ms;
            if (ai->trade_ms >= 3000) {
                const int32_t received = ai->trade_own_ap - v.ap;
                const int32_t dealt = ai->trade_target_ap - v.target_ap;
                /* Credit only an operation that actually supplied movement. This is
                 * a window-level heuristic, not causal attribution of damage. */
                if (ai->operation_applied) {
                    const int op = ai->operation;
                    int net = (dealt - received) / 16;
                    if (net > 100) net = 100;
                    if (net < -100) net = -100;
                    ai->operation_value[op] = (int16_t)((ai->operation_value[op] + net) / 2);
                    ++ai->operation_results[op];
                    ai->operation_applied = 0;
                }
                if (received >= 300 && received - dealt >= 250) {
                    ai->trade_reset_ms = 700;
                    ++ai->trade_resets;
                    ai->trade_side = -ai->trade_side;
                    /* Initially prefer the proven M83 lateral reset. Later
                     * trials use range, score pressure and observed outcomes. */
                    ++ai->operation_windows;
                    int best = -10000;
                    for (int op=0; op<ACR_AI_OP_COUNT; ++op) {
                        int score = ai->operation_value[op];
                        if (op == ACR_AI_OP_ORBIT) score += 12;
                        if (op == ACR_AI_OP_PURSUIT) {
                            if (wi >= v.weapons || !has_ammo(&v,wi) || !modern_weapon_affordable(&v,wi)) continue;
                            score += v.dist > v.range[wi]*3/4 ? 24 : -24;
                            if (v.ap < v.target_ap && remaining_ms < 45000) score += 20;
                        }
                        if (op == ACR_AI_OP_RETREAT) {
                            if (v.ap < v.target_ap && remaining_ms < 15000) continue;
                            score += v.dist < v.target_range ? 12 : -24;
                            if (v.ap > v.target_ap) score += 12;
                        }
                        if (ai->operation_windows == 1 && op == ACR_AI_OP_ORBIT) score += 100;
                        if (score > best) { best=score; ai->operation=(uint8_t)op; }
                    }
                    if (ai->operations_disabled) ai->operation = ACR_AI_OP_ORBIT;
                }
                ai->trade_ms = 0; ai->trade_own_ap = v.ap; ai->trade_target_ap = v.target_ap;
            }
        }
    }
    if (timed_duel && f->def && !near_wall &&
        !v.swinging && !f->kneeling && !f->stagger) {
        const int32_t lead = v.ap - v.target_ap;
        const int32_t margin = remaining_ms <= 15000 ? 0 : remaining_ms <= 45000 ? 300 : 1000;
        const int usable = wi < v.weapons && has_ammo(&v,wi) &&
                           modern_weapon_affordable(&v,wi);
        const int32_t reach = usable ? v.range[wi] : 0;
        const int planted = usable && v.stance[wi] && !v.human_plus && v.legs == ACR_GEN1_LEGS_TWO;
        if (lead > margin) {
            /* Protect the lead: give ground inside hostile reach; don't
             * chase a distant opponent or abandon an ongoing volley. */
            if (!v.volley && !planted &&
                (remaining_ms <= 45000 || reach > v.target_range + 700)) {
                if (v.blocked) {
                    /* A protected lead need not expose itself just to get a lock.
                     * Do not camp at melee range or with an incoming threat. */
                    if (v.dist > 1200 && !v.missiles_in && !v.shots_in) {
                        moving = 0; in->move = in->strafe = in->boost = in->boost_tapped = 0;
                    }
                } else if (v.dist < v.target_range + 500) {
                    world = (uint16_t)((target + 2048 + (ai->strafe < 0 ? 384 : -384)) & 4095);
                    if (modern_dodge_clear(b,me,&v,world)) { moving = 1; magnitude = 127; }
                } else { moving = 0; in->move = in->strafe = in->boost = in->boost_tapped = 0; }
                act->blade = 0;
            }
        } else if (lead < -margin && usable && reach > 0 && !planted && !v.volley && !v.blocked) {
            /* Behind on points: close toward a usable weapon's envelope.
             * Inside it, retain the adaptive FCS acquisition sequence. */
            if (v.dist > reach * 3 / 4 && (!act->track || ai->track_stage == 0) &&
                modern_dodge_clear(b,me,&v,target)) {
                world = target; moving = 1; magnitude = 127;
            }
        }
    }

    /* Acquisition trial: test whether closing reduces native FCS
     * acquisition delay. Never replace emergency evasion or edge recovery. */
    if (ai->acquisition_policy == ACR_AI_ACQ_CLOSE && ai->prof.skill == 100 && f->def &&
        act->track && !v.locked && !v.volley && !near_wall && !v.blocked &&
        !v.swinging && !f->stagger && !f->kneeling && !f->jam_ticks &&
        wi < v.weapons && v.kind[wi] == ACR_GEN1_GUN && !v.straight[wi] &&
        !v.stance[wi] && v.dist > v.range[wi]/2 &&
        (!timed_duel || v.ap <= v.target_ap) && modern_dodge_clear(b,me,&v,target)) {
        world = target; moving = 1; magnitude = 127;
        in->boost = in->boost_tapped = 0;
    }

    /* A losing local exchange merits a bounded tactical operation:
     * respect stance, acquisition and imminent time.
     * The normal threat dodge below still takes priority. */
    int operation_requested = 0;
    if (timed_duel && ai->trade_active && ai->trade_reset_ms > 0 && remaining_ms > 5000 &&
        f->def && !near_wall && !v.blocked && !v.swinging && !f->kneeling &&
        !f->stagger && !v.volley && !v.drained && (act->track || ai->operation == ACR_AI_OP_PURSUIT) && ai->track_stage < 3 &&
        !(wi < v.weapons && v.stance[wi] && !v.human_plus && v.legs == ACR_GEN1_LEGS_TWO)) {
        int offset = ai->trade_side * 1024;
        if (ai->operation == ACR_AI_OP_PURSUIT) offset = ai->trade_side * 256;
        if (ai->operation == ACR_AI_OP_RETREAT) offset = 2048 - ai->trade_side * 384;
        const uint16_t change = (uint16_t)((target + offset) & 4095);
        if (modern_dodge_clear(b,me,&v,change)) {
            world = change; moving = 1; magnitude = 80; operation_requested = 1;
        }
    }
    /* M91K: exploit the usable gun envelope in both timed and untimed duels.
     * Lateral/radial variants are benchmark-only. Keep native collision,
     * acquisition, weapon and emergency-evasion priorities. */
    if (ai->prof.skill == 100 && ai->acquisition_policy >= ACR_AI_ACQ_STANDOFF &&
        duel && f->def && !near_wall && !v.blocked && !v.volley &&
        !v.swinging && !f->stagger && !f->kneeling && !v.drained &&
        wi < v.weapons && v.kind[wi] == ACR_GEN1_GUN && !v.straight[wi] &&
        !v.stance[wi] && ai->want_weapon == wi && has_ammo(&v,wi) &&
        modern_weapon_affordable(&v,wi)) {
        const int reach = v.range[wi];
        const int side = ai->strafe < 0 ? -1 : 1;
        const int advantage = reach >= v.target_range + 1200;
        int angle = 0;
        if (advantage && ai->acquisition_policy != ACR_AI_ACQ_LATERAL) {
            const int ideal = (reach + v.target_range) / 2;
            angle = v.dist < ideal-350 ? 1536 : v.dist > ideal+350 ? 512 : 1024;
            if (ai->acquisition_policy == ACR_AI_ACQ_RADIAL)
                angle = v.dist < v.target_range ? 1792 : v.dist > ideal+350 ? 256 : angle;
        } else if ((ai->acquisition_policy == ACR_AI_ACQ_LATERAL || ai->acquisition_policy == ACR_AI_ACQ_ENVELOPE ||
                    (ai->acquisition_policy == ACR_AI_ACQ_ASYMMETRIC && reach*5 <= v.target_range*4)) && act->track && v.locked &&
                   v.dist > 1000 && v.dist < reach*9/10) angle = 1024;
        /* M91L trials: shorter-range guns need to cross the opponent's
         * envelope, then use their refire interval to move laterally. Keep
         * acquisition and the final two native ticks before a fresh shot. */
        if (!advantage && ai->acquisition_policy >= ACR_AI_ACQ_RECOVERY_ORBIT &&
            reach > 0 && reach < v.target_range && !f->burst_left && !f->hold_left &&
            !f->switch_pending && !act->next_weapon &&
            (!timed_duel || v.ap <= v.target_ap || remaining_ms > 45000)) {
            const int recovery = f->cooldown > 2;
            if (ai->acquisition_policy != ACR_AI_ACQ_RECOVERY_ORBIT &&
                v.dist > reach * 9 / 10) angle = 256;
            else if (recovery && v.locked && act->track && v.dist > 1000)
                angle = v.dist > reach * 3 / 4 ? 768 : 1024;
            else if (ai->acquisition_policy == ACR_AI_ACQ_PRESSURE && v.dist > reach * 3 / 4)
                angle = 512;
        }
        if (angle) {
            uint16_t heading = (uint16_t)((target + side*angle) & 4095);
            if (!modern_dodge_clear(b,me,&v,heading)) heading = (uint16_t)((target-side*angle)&4095);
            if (modern_dodge_clear(b,me,&v,heading)) {
                world = heading; moving = 1; magnitude = 127; operation_requested = 0;
                in->boost = in->boost_tapped = 0;
                if (v.energy > reserve + v.energy_max/5 && (angle != 1024 || !advantage)) in->cruise = 1;
            }
        }
    }
    /* Convert the old boost plan into cruise while moving on the ground;
     * a vertical hop still uses the booster button. */
    if (in->boost && v.energy > reserve && !v.drained) {
        in->cruise = 1;
        if (moving && v.state == ACR_GEN1_GROUND && !ai->hop) in->boost = 0;
    } else in->boost = 0;
    /* A threat must cross our predicted body in the next eight native ticks.
     * Try the preferred perpendicular side, then the other if obstructed. */
    uint16_t incoming;
    int complex_threat, escape;
    const int quick_ready=f->def && !f->ac.quick_cool && !v.drained &&
        (budget ? v.energy > quick_cost : v.energy > reserve + acr_gen1_quick_cost(f->def,v.state == ACR_GEN1_AIR));
    const int ordinary_ready=(defense>=3 && defense<=5) && v.state==ACR_GEN1_GROUND && lock && !in->boost && !act->blade;
    if (ai->pl.dodge && f->def && !v.edge && !f->stagger && !f->recover_ms && !f->kneeling && !v.swinging &&
        !f->ac.quick_ticks && !f->ac.quick_pending &&
        (v.state == ACR_GEN1_GROUND || v.state == ACR_GEN1_AIR) &&
        (quick_ready || ordinary_ready) && modern_threat(b,me,&incoming,defense >= 4 ? 3 : defense >= 2 ? defense-1 : 0,fuse_response && duel,&complex_threat,&escape)) {
        uint16_t dodge = (uint16_t)((incoming + (ai->strafe < 0 ? -1024 : 1024)) & 4095);
        if (escape >= 0 && modern_dodge_clear(b,me,&v,(uint16_t)escape)) dodge = (uint16_t)escape;
        int ordinary=0;
        if (ordinary_ready && !complex_threat) {
            /* Preserve a safe planned trajectory first. Then try cheap
             * perpendicular steps, opposite side, and stopping. */
            const uint16_t headings[4]={world,dodge,(uint16_t)((dodge+2048)&4095),world};
            const int mags[4]={moving?magnitude:0,127,127,0};
            for (int j=0;j<4;++j) {
                if (!ordinary_clear(b,me,&v,headings[j],mags[j],j==0?in->cruise:0,target,defense>=4)) continue;
                ordinary=1;
                if (j) {
                    world=headings[j]; magnitude=mags[j]; moving=magnitude!=0;
                    in->move=in->strafe=in->stick_lx=in->stick_ly=0;
                    in->boost=in->cruise=in->boost_tapped=0;
                    operation_requested=0;
                }
                ++ai->ordinary_evasions;
                break;
            }
        }
        if (!ordinary && !modern_dodge_clear(b,me,&v,dodge)) dodge = (uint16_t)((dodge + 2048) & 4095);
        if (!ordinary && quick_ready && modern_dodge_clear(b,me,&v,dodge)) {
            world = dodge; moving = 1; magnitude = 127; act->track = 0;
            operation_requested = 0;
            in->quick = 1;
            in->boost = in->cruise = in->boost_tapped = 0;
        }
    }
    if (operation_requested) {
        ++ai->trade_requests;
        if (!ai->operation_applied) ++ai->operation_attempts[ai->operation];
        ai->operation_applied = 1;
    }
    /* Camera movement is resolved before the stick in modern_input. Mirror
     * that calculation so a world heading survives camera/body rotation. */
    const int ticks = b->step_rate && b->gen1_rate ? (b->tick_phase+b->gen1_rate)/b->step_rate : 1;
    const uint16_t camera = lock ? target : (uint16_t)(((f->look_init ? f->look_yaw : v.yaw) + in->turn * ACR_GEN1_MODERN_CAM_RATE * ticks) & 4095);
    if (moving) {
        const uint16_t rel = (uint16_t)((world - camera) & 4095);
        in->stick_lx = (int8_t)(acr_gen1_sin(rel) * magnitude / 4096);
        in->stick_ly = (int8_t)(acr_gen1_cos(rel) * magnitude / 4096);
        in->strafe = (in->stick_lx > 0) - (in->stick_lx < 0);
        in->move = (in->stick_ly > 0) - (in->stick_ly < 0);
    }
    /* Never issue a trigger during a switch or with insufficient energy.
     * Holding a gun trigger during reload is legitimate human input. */
    if (f->weapons && v.current < v.weapons && !v.volley &&
        (!modern_weapon_affordable(&v,v.current) || act->next_weapon)) act->fire = 0;
    if (budget) {
        const int32_t rise = f->def->stats.rise_drain * ACR_GEN1_MODERN_RISE_EN_PCT / 100;
        if ((in->boost || in->cruise) && (ai->energy_recharging || v.energy <= reserve + rise)) {
            in->boost = in->cruise = in->boost_tapped = 0;
            ++ai->energy_boost_suppressed;
        }
        if (act->fire && v.current < v.weapons) {
            const acr_gen1_weapon *w = &f->weapon[v.current];
            /* Budget a complete trigger, including automatic follow-up shots.
             * Already committed bursts are handled by the real weapon scheduler. */
            const int32_t count = w->shots ? w->shots : 1;
            const int32_t cost = (int32_t)w->energy_per_shot * count * (1 + w->burst) *
                                 (w->pellets == 2 && count == 1 ? 2 : 1);
            const int32_t mobility = in->quick ? quick_cost : (in->boost || in->cruise) ? rise : 0;
            if (cost && (ai->energy_recharging || v.energy <= reserve + cost + mobility)) {
                act->fire = 0;
                ++ai->energy_fire_suppressed;
            }
        }
        if (act->blade && v.blade >= 0 && (ai->energy_recharging ||
            v.energy <= reserve + v.blade_drain + (in->quick ? quick_cost : 0))) act->blade = 0;
    }
    /* M90: arbitrate a simultaneous emergency burst and a new offensive
     * commitment only. Existing bursts remain under the native scheduler. */
    if (defense == 5 && f->def && (in->quick || f->ac.quick_pending)) {
        const int64_t available = (int64_t)v.energy - acr_gen1_quick_cost(f->def,v.state == ACR_GEN1_AIR);
        if (act->fire && v.current < v.weapons && !f->burst_left && !v.volley) {
            const acr_gen1_weapon *w = &f->weapon[v.current];
            const int count = w->shots ? w->shots : 1;
            const int follow = w->alternate ? 2*w->burst+1 : w->burst;
            const int64_t cost = (int64_t)w->energy_per_shot * count * (1+follow) *
                                 (w->pellets == 2 && count == 1 ? 2 : 1);
            if (cost && available <= cost) {
                act->fire = 0;
                ++ai->energy_fire_suppressed;
            }
        }
        if (act->blade && v.blade >= 0 && available <= v.blade_drain) act->blade = 0;
    }
    /* Expert modern pilots should not initiate speculative lock-capable gunfire.
     * The first cannon press may be needed to plant; committed bursts are native. */
    act->require_gun_lock = (uint8_t)(ai->prof.skill == 100);
    if (act->require_gun_lock && act->fire && v.current < v.weapons && !f->burst_left && !v.volley) {
        const acr_gen1_weapon *w = &f->weapon[v.current];
        const int planting = v.stance[v.current] && !v.human_plus && v.legs == ACR_GEN1_LEGS_TWO && !f->kneeling;
        if (w->kind != ACR_GEN1_MISSILE && w->kind != ACR_GEN1_BLADE && !w->straight && w->lock_ms && (!v.locked || f->jam_ticks) && !planting)
            act->fire = 0;
    }
    ai->prev_boost = in->boost;
}

void acr_gen1_ai_step(acr_gen1_ai *ai, const acr_gen1_battle *b, int me, int32_t arena_half,
                      acr_gen1_input *in, acr_gen1_actions *act) {
    acr_gen1_ai_step_timed(ai,b,me,arena_half,-1,in,act);
}
