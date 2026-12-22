/* Gen 1 computer pilot: the editor's record, profiles, and whole matches
 * flown by the AI through the real battle rules. */
#include <stdio.h>
#include <string.h>

#include "acr_gen1_ai.h"

static int failures;
#define EXPECT(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static acr_gen1_ac_def def;

static acr_gen1_weapon rifle(void) {
    acr_gen1_weapon w;
    memset(&w, 0, sizeof w);
    w.kind = ACR_GEN1_GUN;
    strcpy(w.name, "RIFLE");
    w.attack = 218; w.ammo = 200; w.range = 6100;
    w.lock_ms = 1; w.box_w = 240; w.box_h = 240; w.inner_w = 200; w.inner_h = 200; w.lock_value = 60;
    w.interval = 5; w.hold = 13; w.speed = 700; w.shots = 1;
    return w;
}

static acr_gen1_weapon small_missile(void) {
    acr_gen1_weapon w;
    memset(&w, 0, sizeof w);
    w.kind = ACR_GEN1_MISSILE;
    strcpy(w.name, "MISSILE");
    w.attack = 830; w.ammo = 40; w.range = 8000;
    w.box_w = 200; w.box_h = 200; w.inner_w = 160; w.inner_h = 160;
    w.interval = 10; w.lock_value = 128; w.lock_ticks = (256 - 128) / 8; w.max_locks = 4;
    w.volley_a = 1; w.ignition = 1;
    w.flight = (acr_gen1_flight){ 50, 60, 80, 350, 110, 1024, 0, 0 };
    return w;
}

static acr_gen1_weapon blade(void) {
    acr_gen1_weapon w;
    memset(&w, 0, sizeof w);
    w.kind = ACR_GEN1_BLADE;
    strcpy(w.name, "LS-2001");
    w.attack = 738; w.energy = 1; w.range = ACR_GEN1_BLADE_REACH; w.charge_drain = 2050;
    return w;
}

#define ARENA 6000

static void setup(acr_gen1_battle *b, int armed1) {
    memset(b, 0, sizeof *b);
    b->step_ms = 1000 / 60;
    b->step_rate = 60;
    b->gen1_rate = 22;
    for (int i = 0; i < 2; ++i) {
        acr_gen1_fighter *f = &b->f[i];
        f->def = &def;
        f->intercept_shot = -1;
        f->swing_target = -1;
        acr_gen1_ac_spawn(&f->ac, &def, 0, i ? 2500 * 64 : -2500 * 64, i ? 2048 : 0);
        f->ap = f->ap_max = 8384;
        f->shell_factor = 27;
        f->energy_factor = 32;
        if (i == 0 || armed1) {
            f->weapon[0] = rifle();
            f->weapon[1] = small_missile();
            f->weapon[2] = blade();
            f->weapons = 3;
            for (int k = 0; k < 3; ++k) f->ammo[k] = f->weapon[k].ammo;
        }
    }
}

static void walls(acr_gen1_battle *b) {
    const int32_t lim = ARENA * 64;
    for (int k = 0; k < 2; ++k) {
        acr_gen1_ac *q = &b->f[k].ac;
        int32_t *const xs[3] = { &q->x, &q->px, &q->sx }, *const zs[3] = { &q->z, &q->pz, &q->sz };
        for (int c = 0; c < 3; ++c) {
            if (*xs[c] > lim) { *xs[c] = lim; q->vx = 0; }
            if (*xs[c] < -lim) { *xs[c] = -lim; q->vx = 0; }
            if (*zs[c] > lim) { *zs[c] = lim; q->vz = 0; }
            if (*zs[c] < -lim) { *zs[c] = -lim; q->vz = 0; }
        }
    }
}

typedef struct stats { int steps, result; int64_t dist_sum; int air, drained, at_wall, shots; int quick[2], switches[2], fire[2]; } stats;

/* A match: AI on side 0 (and on side 1 if p1 is given), up to `seconds`. */
static int competitive_side = -1;
static int operations_side = -1;
static int trades_side = -1; /* -1: both enabled; 0/1: chosen side only */
static stats match(acr_gen1_battle *b, const acr_gen1_ai_profile *p0, const acr_gen1_ai_profile *p1,
                   uint32_t seed, int seconds) {
    static acr_gen1_ai ai[2];
    stats s;
    memset(&s, 0, sizeof s);
    acr_gen1_ai_init(&ai[0], p0, seed);
    if (p1) acr_gen1_ai_init(&ai[1], p1, seed * 7 + 1);
    if (operations_side >= 0) ai[1-operations_side].operations_disabled = 1;
    if (trades_side >= 0) ai[1-trades_side].trade_disabled = 1;
    const int total = seconds * 60;
    for (s.steps = 0; s.steps < total; ++s.steps) {
        acr_gen1_input in[2];
        acr_gen1_actions act[2];
        memset(in, 0, sizeof in);
        memset(act, 0, sizeof act);
        acr_gen1_ai_step_timed(&ai[0], b, 0, ARENA, (competitive_side==0 || competitive_side==2) ? (total-s.steps)*1000/60 : -1, &in[0], &act[0]);
        if (p1) acr_gen1_ai_step_timed(&ai[1], b, 1, ARENA, (competitive_side==1 || competitive_side==2) ? (total-s.steps)*1000/60 : -1, &in[1], &act[1]);
        const int current[2] = {b->f[0].current,b->f[1].current};
        for (int k = 0; k < 2; ++k) { s.quick[k] += in[k].quick; s.fire[k] += act[k].fire; }
        acr_gen1_battle_step(b, in, act);
        for (int k = 0; k < 2; ++k) s.switches[k] += current[k] != b->f[k].current;
        walls(b);
        const acr_gen1_ac *a = &b->f[0].ac, *o = &b->f[1].ac;
        const int64_t dx = (o->x - a->x) / 64, dz = (o->z - a->z) / 64;
        int64_t d2 = dx * dx + dz * dz, r = 0;
        while ((r + 1) * (r + 1) <= d2) r += (r + 1) * (r + 1) * 4 <= d2 ? r + 1 : 1;
        s.dist_sum += r;
        s.air += a->state == ACR_GEN1_AIR;
        s.drained += a->drained;
        s.at_wall += a->x == ARENA * 64 || a->x == -ARENA * 64 || a->z == ARENA * 64 || a->z == -ARENA * 64;
        for (int k = 0; k < ACR_GEN1_MAX_SHOTS; ++k) s.shots += b->shot[k].active && b->shot[k].owner == 0 && b->shot[k].age == 0 && !b->shot[k].travelled;
        s.result = acr_gen1_battle_result(b, 0);
        if (s.result) break;
    }
    if (!s.result) s.result = 4 + acr_gen1_battle_result(b, 1);   /* time up: 5, 6, 7 */
    return s;
}

int main(void) {
    def.stats.energy_capacity = 28000;
    def.stats.rise_drain = 400;
    def.stats.refill_standing = 200;
    def.stats.refill_moving = 100;
    def.stats.red_zone = 8000;
    def.stats.thrust = 32; def.stats.thrust_80 = 25; def.stats.thrust_120 = 38;
    def.stats.turn_accel = 22; def.stats.turn_speed = 41; def.stats.friction = 43;
    acr_gen1_motion_from_stats(&def.stats, &def.motion);
    def.step_rate = 60; def.gen1_rate = 22;
    /* Walking tracks (1/4 world units; -z ahead, +x to the left), as an
     * import gives them, so the AI can walk as well as boost. */
    static const acr_gen1_root_key k_fwd[] = { { 2, 0, 0, -248 }, { 4, 0, 0, -548 } };
    static const acr_gen1_root_key k_back[] = { { 4, 0, 0, 400 } };
    static const acr_gen1_root_key k_left[] = { { 4, 400, 0, 0 } };
    static const acr_gen1_root_key k_right[] = { { 4, -400, 0, 0 } };
    static const acr_gen1_root_key k_jump[] = { { 7, 0, 0, 0 }, { 9, 0, -400, 0 } };
    static const acr_gen1_root_track t_fwd = { 4, 2, k_fwd, 0, 0 }, t_back = { 4, 1, k_back, 0, 0 },
        t_left = { 4, 1, k_left, 0, 0 }, t_right = { 4, 1, k_right, 0, 0 }, t_jump = { 9, 2, k_jump, 0, 0 };
    def.anim[ACR_GEN1_ANIM_WALK] = &t_fwd;
    def.anim[ACR_GEN1_ANIM_BACK] = &t_back;
    def.anim[ACR_GEN1_ANIM_STRAFE_L] = &t_left;
    def.anim[ACR_GEN1_ANIM_STRAFE_R] = &t_right;
    def.anim[ACR_GEN1_ANIM_JUMP] = &t_jump;
    def.landing_steps = 20;

    /* The record, as the game's editor writes it (AC1Recomp moa_card.c). */
    {
        acr_gen1_ai_profile p;
        uint8_t r[ACR_GEN1_AI_RECORD_SIZE];
        acr_gen1_ai_preset(&p, ACR_GEN1_AI_BALANCED);
        acr_gen1_ai_record(&p, r);
        EXPECT(r[0] == 0 && r[13] == 51 && r[9] == 50 && r[10] == 55 && r[11] == 51 && r[12] == 12);
        EXPECT(r[16] == 0xE8 && r[17] == 0x03 && r[18] == 0x88 && r[19] == 0x13);
        acr_gen1_ai_preset(&p, ACR_GEN1_AI_SNIPER);
        p.rebel = 5;
        acr_gen1_ai_record(&p, r);
        EXPECT(r[0] == 5 && r[13] == 96 && r[9] == 10 && r[10] == 95 && r[11] == 96 && r[12] == 1);
        EXPECT(r[14] == 50 && r[1] == 70 && r[2] == 70 && r[3] == 30);
        EXPECT(r[20] == 80 && r[22] == 20 && r[24] == 90 && r[28] == 10);
        acr_gen1_ai_preset(&p, ACR_GEN1_AI_AGGRESSOR);
        acr_gen1_ai_record(&p, r);
        EXPECT(r[11] == 96 && r[12] == 1);
        p.slider[ACR_GEN1_AI_LOCK] = 100;
        acr_gen1_ai_record(&p, r);
        EXPECT(r[11] == 0 && r[12] == 0);
    }

    /* Profiles read and written as text. */
    {
        acr_gen1_ai_profile p, q;
        acr_gen1_ai_preset(&p, ACR_GEN1_AI_BALANCED);
        EXPECT(acr_gen1_ai_parse(&p, "# a test\npreset = \"duelist\"\nrange = 20  # a bit further\nskill=80\nrebel = 3\nnonsense = 4\n"));
        EXPECT(p.preset == ACR_GEN1_AI_CUSTOM && p.slider[ACR_GEN1_AI_BLADE] == 100 &&
               p.slider[ACR_GEN1_AI_RANGE] == 20 && p.skill == 80 && p.rebel == 3);
        char text[512];
        EXPECT(acr_gen1_ai_write(&p, text, sizeof text) < (int)sizeof text);
        acr_gen1_ai_preset(&q, ACR_GEN1_AI_SNIPER);
        EXPECT(acr_gen1_ai_parse(&q, text));
        EXPECT(!memcmp(&p, &q, sizeof p));
        acr_gen1_ai_preset(&q, ACR_GEN1_AI_BALANCED);
        EXPECT(acr_gen1_ai_parse(&q, "preset = 'Evasive'"));
        EXPECT(q.preset == ACR_GEN1_AI_EVASIVE && q.slider[ACR_GEN1_AI_AVOID] == 100);
        EXPECT(!strcmp(acr_gen1_ai_preset_name(ACR_GEN1_AI_SNIPER), "SNIPER"));
        EXPECT(!strcmp(acr_gen1_ai_preset_name(99), "CUSTOM"));
    }

    static acr_gen1_battle b, b2;
    /* Campaign actors are not fighter slots. A pilot can observe and turn
     * toward living hostiles even before the FCS selects them. */
    {
        setup(&b, 0);
        b.count = 1; b.f[0].target = -1;
        b.units = 5;
        for (int j = 0; j < b.units; ++j) {
            b.unit[j].active = 1; b.unit[j].team = 1;
            b.unit[j].ap = b.unit[j].ap_max = 4000;
            b.unit[j].x = b.f[0].ac.x + (j + 1) * 100 * 64;
            b.unit[j].z = b.f[0].ac.z;
        }
        b.unit[0].team = 0; b.unit[1].wait = 1;
        b.unit[2].ghost = 1; b.unit[3].down = 1;
        b.unit[4].ap = 2500; b.unit[4].fvx = 123;
        b.unit[4].target = 0; b.unit[4].eac_locks = 1;
        acr_gen1_ai_view v;
        acr_gen1_ai_look(&b, 0, ARENA, &v);
        EXPECT(v.target_alive && v.target_ap == 2500 && v.target_ap_max == 4000);
        EXPECT(v.dist == 500 && v.tvx == 123 && v.target_locked);
        EXPECT(b.f[0].target == -1 && !v.in_box);
        b.f[0].target = ACR_GEN1_UNIT(4);
        acr_gen1_ai_look(&b, 0, ARENA, &v);
        EXPECT(v.target_alive && v.target_ap == 2500);
        b.unit[4].active = 0;
        acr_gen1_ai_look(&b, 0, ARENA, &v);
        EXPECT(!v.target_alive);
    }
    acr_gen1_ai_profile prof[ACR_GEN1_AI_PRESETS];
    /* These matches test the utility brain ("ACR UTILITY (HARD)"), which
     * the presets flew before the original brain came in; the original
     * brain has its own tests (test_gen1_ai_orig.c). */
    for (int k = 1; k < ACR_GEN1_AI_PRESETS; ++k) {
        acr_gen1_ai_preset(&prof[k], k);
        prof[k].brain = ACR_GEN1_BRAIN_UTILITY;
    }

    /* Every preset finds and beats an AC that just stands there. */
    for (int k = 1; k < ACR_GEN1_AI_PRESETS; ++k) {
        setup(&b, 0);
        const stats s = match(&b, &prof[k], NULL, 11u + (uint32_t)k, 120);
        printf("%-9s vs still target: %s after %.1f s, AP left %d, mean distance %d, air %d%%, drained %d%%\n",
               acr_gen1_ai_preset_name(k), s.result == 1 ? "won" : "no result", s.steps / 60.0,
               (int)b.f[0].ap, (int)(s.dist_sum / (s.steps + 1)), s.air * 100 / (s.steps + 1),
               s.drained * 100 / (s.steps + 1));
        EXPECT(s.result == 1);   /* a knock-out inside two minutes */
        EXPECT(s.at_wall * 10 < s.steps + 1);      /* not stuck on a wall */
    }

    /* Ranges: the sniper fights further away than the duelist. */
    {
        setup(&b, 0);
        const stats sn = match(&b, &prof[ACR_GEN1_AI_SNIPER], NULL, 5, 30);
        setup(&b, 0);
        const stats du = match(&b, &prof[ACR_GEN1_AI_DUELIST], NULL, 5, 30);
        EXPECT(sn.dist_sum / (sn.steps + 1) > du.dist_sum / (du.steps + 1) + 1000);
    }

    /* AI against AI, every preset against Balanced: a fight that ends, and
     * the same seed replays the same match. */
    for (int k = 1; k < ACR_GEN1_AI_PRESETS; ++k) {
        int wins = 0, losses = 0, kos = 0;
        int64_t dealt = 0, taken = 0;
        for (uint32_t seed = 1; seed <= 6; ++seed) {
            setup(&b, 1);
            const stats s = match(&b, &prof[k], &prof[ACR_GEN1_AI_BALANCED], seed, 120);
            const int r = s.result > 4 ? s.result - 4 : s.result;
            wins += r == 1;
            losses += r == 2;
            kos += s.result <= 3;
            dealt += b.f[1].ap_max - (b.f[1].ap > 0 ? b.f[1].ap : 0);
            taken += b.f[0].ap_max - (b.f[0].ap > 0 ? b.f[0].ap : 0);
            /* Both sides fight: each loses at least a tenth of its AP. */
            EXPECT(b.f[0].ap < b.f[0].ap_max * 9 / 10 && b.f[1].ap < b.f[1].ap_max * 9 / 10);
            if (seed == 1) {
                setup(&b2, 1);
                const stats s2 = match(&b2, &prof[k], &prof[ACR_GEN1_AI_BALANCED], seed, 120);
                EXPECT(s2.steps == s.steps && s2.result == s.result && b2.f[0].ap == b.f[0].ap &&
                       b2.f[1].ap == b.f[1].ap && b2.f[0].ac.x == b.f[0].ac.x && b2.f[1].ac.z == b.f[1].ac.z);
            }
        }
        printf("%-9s vs BALANCED, 6 two-minute rounds: %d won, %d lost (%d knock-outs), AP dealt %d, taken %d\n",
               acr_gen1_ai_preset_name(k), wins, losses, kos, (int)(dealt / 6), (int)(taken / 6));
    }

    /* A downed AI does nothing. */
    {
        setup(&b, 1);
        b.f[0].ap = 0;
        acr_gen1_ai ai;
        acr_gen1_ai_init(&ai, &prof[ACR_GEN1_AI_AGGRESSOR], 3);
        acr_gen1_input in;
        acr_gen1_actions act;
        acr_gen1_ai_step(&ai, &b, 0, ARENA, &in, &act);
        EXPECT(!in.move && !in.turn && !in.boost && !act.fire && !act.blade);
    }

    /* Rockets (straight, no lock box): the hard brain fires them with the
     * target on line, and holds them off line (2026-12-03: PILLBOX never
     * fired, waiting for a lock box rockets don't have). */
    for (int on = 0; on < 2; ++on) {
        acr_gen1_ai_profile p = prof[ACR_GEN1_AI_BALANCED];
        p.brain = ACR_GEN1_BRAIN_UTILITY;
        acr_gen1_ai ai;
        acr_gen1_ai_init(&ai, &p, 5);
        acr_gen1_ai_view v;
        memset(&v, 0, sizeof v);
        v.ap = v.ap_max = 8000; v.energy = v.energy_max = 20000;
        v.weapons = 1; v.current = v.selected = 0; v.blade = -1;
        v.kind[0] = ACR_GEN1_GUN; v.ammo[0] = 100; v.range[0] = 12500; v.straight[0] = 1;
        v.max_locks[0] = 1; v.ready = 1;
        v.target_alive = 1; v.dist = 2000; v.in_line = (uint8_t)on;
        int fired = 0;
        for (int k = 0; k < 200; ++k) {
            acr_gen1_input in;
            acr_gen1_actions act;
            acr_gen1_ai_think(&ai, &v, 45, &in, &act);
            fired += act.fire;
        }
        EXPECT(on ? fired > 50 : fired == 0);
    }

    /* M91J: expert modern pilots retain their primary mobile gun through
     * recovery, but fall back to missiles if it is unusable. No change to
     * lower-skilled or legacy selection. */
    for (int mode=0; mode<8; ++mode) {
        setup(&b,1); b.f[0].modern=(uint8_t)(mode!=7); b.f[0].hard_lock=1;
        acr_gen1_fighter *f=&b.f[0];
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=mode==6?80:100;
        p.brain=ACR_GEN1_BRAIN_UTILITY;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&p,19);
        acr_gen1_ai baseline; acr_gen1_ai_init(&baseline,&p,19);
        baseline.acquisition_policy=ACR_AI_ACQ_BASELINE;
        EXPECT(ai.acquisition_policy==(mode==6?ACR_AI_ACQ_BASELINE:ACR_AI_ACQ_STANDOFF));
        if(mode==1) f->cooldown=10;
        if(mode==2) f->ammo[0]=0;
        if(mode==3) f->weapon[0].range=4000;
        if(mode==4) f->weapon[0].energy_per_shot=(uint16_t)(f->ac.energy+1);
        if(mode==5) { f->weapon[0].stance=1; f->weapon[0].range=4000; }
        acr_gen1_input in={0}, oldin={0}; acr_gen1_actions act={0}, oldact={0};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        acr_gen1_ai_step(&baseline,&b,0,ARENA,&oldin,&oldact);
        if(mode<=1) EXPECT(ai.want_weapon==0 && !act.next_weapon);
        else if(mode<=5) EXPECT(ai.want_weapon==1);
        else EXPECT(ai.want_weapon==baseline.want_weapon && !memcmp(&in,&oldin,sizeof in) && !memcmp(&act,&oldact,sizeof act));
    }
    /* M91K: normal Arena and timed duels exploit a real range advantage.
     * No advantage, lower skill, and legacy control retain M91J movement. */
    for (int mode=0; mode<8; ++mode) {
        setup(&b,1); b.f[0].modern=(uint8_t)(mode!=5); b.f[0].hard_lock=1;
        b.f[0].weapon[0].range=10000;
        b.f[0].weapons=1;
        int dist=mode==1?11000:mode==2?8050:5000;
        b.f[1].ac.z=b.f[0].ac.z+dist*64;
        if(mode==3) b.f[0].weapon[0].range=6100;
        if(mode==7) b.f[0].ammo[0]=0;
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=mode==4?80:100;
        p.brain=ACR_GEN1_BRAIN_UTILITY;
        acr_gen1_ai ai, old; acr_gen1_ai_init(&ai,&p,19);
        ai.think_ms=100000; ai.want_weapon=0; ai.fire=1; ai.want_locks=0;
        ai.move=0; ai.strafe=1; old=ai; old.acquisition_policy=ACR_AI_ACQ_GUN_FIRST;
        acr_gen1_input in={0}, oi={0}; acr_gen1_actions act={0}, oa={0};
        int ms=mode==6?60000:-1;
        acr_gen1_ai_step_timed(&ai,&b,0,20000,ms,&in,&act);
        acr_gen1_ai_step_timed(&old,&b,0,20000,ms,&oi,&oa);
        if(mode==0||mode==6) EXPECT(in.stick_ly<0 && in.stick_lx!=0);
        else if(mode==1) EXPECT(in.stick_ly>0 && in.stick_lx!=0);
        else if(mode==2) EXPECT(in.stick_ly==0 && in.stick_lx!=0);
        else EXPECT(!memcmp(&in,&oi,sizeof in) && !memcmp(&act,&oa,sizeof act));
    }
    /* M91B: expert modern pilots wait for actual gun acquisition. */
    {
        setup(&b,0); b.f[0].modern=1; b.f[0].hard_lock=1;
        b.f[0].weapons=1;
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=100;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&p,19);
        ai.think_ms=100000; ai.want_weapon=0; ai.fire=1; ai.want_locks=0;
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        b.f[0].locked=0;
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
        EXPECT(!act[0].fire && act[0].track && act[0].require_gun_lock);
        for (int t=0;t<120;++t) {
            acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
            acr_gen1_battle_step(&b,in,act);
        }
        printf("M91B expert stationary acquired=%u hits=%u barrel=%u\n",b.gun_launch[0][2],b.gun_direct_hit[0][2],b.gun_launch[0][1]);
        EXPECT(b.gun_launch[0][2]>0 && b.gun_direct_hit[0][2]>0 && b.gun_launch[0][1]==0);
    }
    /* M91F integration: a real expert trigger is chosen from a valid lock,
     * then the world changes before that exact command is executed. */
    {
        setup(&b,0); b.f[0].modern=1; b.f[0].hard_lock=1; b.f[0].weapons=1;
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=100;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&p,19);
        ai.think_ms=100000; ai.want_weapon=0; ai.fire=1; ai.want_locks=0;
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        int executed=0;
        for(int t=0;t<180;++t) {
            acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
            if(act[0].fire && b.f[0].locked && !b.f[0].cooldown && !b.f[0].hold_left) {
                EXPECT(act[0].require_gun_lock);
                const unsigned ammo=b.f[0].ammo[0], serial=b.shot_serial;
                b.f[0].jam_ticks=20;
                acr_gen1_battle_step(&b,in,act);
                EXPECT(b.f[0].ammo[0]==ammo && b.shot_serial==serial);
                executed=1; break;
            }
            acr_gen1_battle_step(&b,in,act);
        }
        EXPECT(executed);
        printf("M91F expert decision-to-execution interruption tested=%d\n",executed);
    }
    /* M91C autonomous marksmanship: no preloaded decision or forced lock.
     * Target uses normal battle inputs, not position teleportation. */
    for (int scenario=0; scenario<4; ++scenario) {
        for (unsigned seed=1; seed<=3; ++seed) {
            setup(&b,0);
            b.f[0].modern=1; b.f[1].modern=1;
            b.f[0].weapons=1;
            if(scenario==3) acr_gen1_ac_set_yaw(&b.f[0].ac,2048);
            acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=100;
            acr_gen1_ai ai; acr_gen1_ai_init(&ai,&p,seed);
            unsigned locked=0, tracked=0, steps=0;
            int32_t start_x=b.f[1].ac.x, min_x=start_x, max_x=start_x;
            for (;steps<1800 && b.f[1].ap>0 && b.f[0].ap>0;++steps) {
                acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
                if (scenario==1 || scenario==2) {
                    int direction=scenario==1 ? 1 : ((steps/120)%2 ? -1 : 1);
                    in[1].strafe=(int8_t)direction; in[1].stick_lx=(int8_t)(direction*80);
                }
                acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
                acr_gen1_battle_step(&b,in,act); walls(&b);
                locked+=!!b.f[0].locked; tracked+=!!b.f[0].hard_lock;
                if(b.f[1].ac.x<min_x) min_x=b.f[1].ac.x;
                if(b.f[1].ac.x>max_x) max_x=b.f[1].ac.x;
            }
            printf("M91C scenario=%d seed=%u steps=%u tracked=%u locked=%u acquired=%u hits=%u barrel=%u barrel_hits=%u target_dx=%d damage=%d\n",
                scenario,seed,steps,tracked,locked,b.gun_launch[0][2],b.gun_direct_hit[0][2],b.gun_launch[0][1],b.gun_direct_hit[0][1],(max_x-min_x)/64,8384-b.f[1].ap);
            EXPECT(b.gun_launch[0][2]>0 && b.gun_direct_hit[0][2]>0);
            EXPECT(b.gun_launch[0][1]==0);
            if(scenario==1 || scenario==2) EXPECT(max_x-min_x>100*64);
            if(scenario==3) EXPECT(locked<steps-2);
            EXPECT(b.gun_direct_hit[0][2]*2>=b.gun_launch[0][2]);
        }
    }
    /* M91D: autonomous marksmanship under rapid target movement and return fire.
     * Each scenario uses native inputs and the same expert utility profile. */
    for (int scenario=0; scenario<3; ++scenario) {
        for (unsigned seed=1; seed<=3; ++seed) {
            setup(&b,scenario==2);
            b.f[0].modern=1; b.f[1].modern=1;
            b.f[0].weapons=1;
            if(scenario==2) b.f[1].weapons=1;
            acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=100;
            acr_gen1_ai ai, opponent; acr_gen1_ai_init(&ai,&p,seed);
            acr_gen1_ai_init(&opponent,&p,seed+100);
            unsigned steps=0, locked=0, bursts=0, reacquired=0, lost=0;
            int previous=0, ever=0;
            for(;steps<1800 && b.f[0].ap>0 && b.f[1].ap>0;++steps) {
                acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
                acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
                if(scenario==2) acr_gen1_ai_step(&opponent,&b,1,ARENA,&in[1],&act[1]);
                else {
                    int direction=(steps/90)%2 ? -1 : 1;
                    in[1].strafe=(int8_t)direction; in[1].stick_lx=(int8_t)(direction*127);
                    in[1].quick=(steps%90==0);
                    if(scenario==1) in[1].turn=(steps/180)%2 ? -1 : 1;
                }
                int before=b.f[1].ac.quick_ticks;
                acr_gen1_battle_step(&b,in,act); walls(&b);
                bursts+=!before && b.f[1].ac.quick_ticks>0;
                int now=!!b.f[0].locked; locked+=now;
                if(now && !previous && ever) ++reacquired;
                if(!now && previous) ++lost;
                ever|=now; previous=now;
            }
            printf("M91D scenario=%d seed=%u steps=%u locked=%u lost=%u reacquired=%u target_bursts=%u acquired=%u hits=%u barrel=%u enemy_acquired=%u enemy_hits=%u player_ap=%d target_ap=%d\n",
                scenario,seed,steps,locked,lost,reacquired,bursts,b.gun_launch[0][2],b.gun_direct_hit[0][2],b.gun_launch[0][1],b.gun_launch[1][2],b.gun_direct_hit[1][2],b.f[0].ap,b.f[1].ap);
            EXPECT(b.gun_launch[0][2]>0 && b.gun_direct_hit[0][2]>0);
            EXPECT(b.gun_launch[0][1]==0);
            if(scenario<2) EXPECT(bursts>0);
            if(scenario==2) EXPECT(b.gun_launch[1][2]>0 && b.gun_direct_hit[1][2]>0);
        }
    }
    /* M91E: actual stage obstruction and native lock interruption. The
     * wall insertion/removal and jammer timer are explicit test stimuli,
     * not pilot decisions. Persistent cover is a diagnostic, not a win gate. */
    for (int scenario=0;scenario<3;++scenario) for (unsigned seed=1;seed<=3;++seed) {
        setup(&b,0); b.f[0].modern=b.f[1].modern=1; b.f[0].weapons=1;
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_BALANCED]; p.skill=100;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&p,seed);
        acr_gen1_stage stage={0};
        const int32_t half=scenario==2?500:60000;
        const int32_t wall[4][3]={{-half,-20000,0},{half,-20000,0},{half,1000,0},{-half,1000,0}};
        EXPECT(acr_gen1_stage_add(&stage,wall,4));
        unsigned blocked=0, blocked_fire=0, lost=0, recovered=0, after_hits=0, before_hits=0;
        int previous=0, ever=0, stimulus=0, cleared=0, recovery_step=-1;
        for(int t=0;t<1800 && b.f[1].ap>0;++t) {
            acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
            if(!stimulus && t>=120 && b.f[0].locked) {
                stimulus=t; before_hits=b.gun_direct_hit[0][2];
                if(scenario==1) b.f[0].jam_ticks=44;
                else b.stage=&stage;
            }
            if(stimulus && !cleared && scenario==0 && t==stimulus+180) {b.stage=NULL; cleared=t;}
            if(stimulus && !cleared && scenario==1 && !b.f[0].jam_ticks) cleared=t;
            int obstructed=b.stage && acr_gen1_battle_shot_blocked(&b,0);
            
            acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
            if(obstructed) {++blocked; blocked_fire+=!!act[0].fire;}
            acr_gen1_battle_step(&b,in,act); walls(&b);
            int now=!!b.f[0].locked;
            if(!now && previous) ++lost;
            if(scenario==1 && stimulus && !cleared && !b.f[0].jam_ticks) cleared=t;
            if(now && !previous && ever) {++recovered; if(recovery_step<0 && cleared) recovery_step=t-cleared;}
            ever|=now; previous=now;
            if(cleared && b.gun_direct_hit[0][2]>before_hits) after_hits=b.gun_direct_hit[0][2]-before_hits;

        }
        printf("M91E scenario=%d seed=%u stimulus=%d cleared=%d blocked=%u blocked_fire=%u lost=%u recovered=%u recovery_steps=%d acquired=%u hits=%u barrel=%u after_hits=%u\n",scenario,seed,stimulus,cleared,blocked,blocked_fire,lost,recovered,recovery_step,b.gun_launch[0][2],b.gun_direct_hit[0][2],b.gun_launch[0][1],after_hits);
        EXPECT(stimulus>0 && b.gun_launch[0][2]>0 && b.gun_launch[0][1]==0);
        if(scenario==0) EXPECT(blocked>0 && blocked_fire==0 && after_hits>0);
        if(scenario==1) EXPECT(lost>0 && recovered>0 && recovery_step>=0 && after_hits>0);
        b.stage=NULL; acr_gen1_stage_free(&stage);
    }
    /* Modern AI issues ordinary camera-relative pad commands. A chassis
     * facing north, target east, must advance east after acquiring lock. */
    {
        setup(&b,1); b.f[0].modern = 1;
        acr_gen1_ac_spawn(&b.f[1].ac,&def,2500*64,b.f[0].ac.z,2048);
        acr_gen1_ai ai;
        acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],9);
        ai.think_ms=1000; ai.move=1; ai.strafe=0; ai.want_weapon=-1;
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
        EXPECT(act[0].hard_lock && in[0].stick_ly==127 && !in[0].stick_lx);
        acr_gen1_battle_step(&b,in,act);
        EXPECT(b.f[0].hard_lock && b.f[0].used.modern_heading==1025);
    }
    /* A ready alternate weapon is selected without overriding the shared
     * switch rules. An unaffordable energy weapon is not preferred. */
    for (int expensive=0; expensive<2; ++expensive) {
        setup(&b,1); b.f[0].modern=1; b.f[0].cooldown=20;
        if (expensive) { b.f[0].weapon[1].energy=1; b.f[0].weapon[1].energy_per_shot=30000; }
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],11);
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
        EXPECT(expensive ? !act[0].next_weapon : (act[0].next_weapon && ai.want_weapon==1));
        acr_gen1_battle_step(&b,in,act);
        EXPECT(expensive ? b.f[0].current==0 : (b.f[0].current==1 && b.f[0].stowed_cooldown[0]>0));
    }
    /* Only a predicted approaching projectile merits a quick boost. The
     * pilot may not evade on energy it does not have. */
    for (int mode=0; mode<4; ++mode) {
        setup(&b,1); b.f[0].modern=1;
        b.tick_phase=b.step_rate-b.gen1_rate;
        acr_gen1_fighter *f=&b.f[0];
        if (mode==3) f->ac.energy=1;
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->owner=1; q->weapon=0;
        q->x=f->ac.x; q->z=f->ac.z+600*64; q->y=f->ac.y-(mode==2?1000:110)*64;
        q->vz=mode==1?6400:-6400;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_EVASIVE],17);
        ai.think_ms=1000; ai.want_weapon=-1; ai.move=1; ai.strafe=1;
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        const int energy=f->ac.energy;
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
        EXPECT(f->ac.energy==energy && !f->ac.quick_ticks);
        EXPECT(mode==0 ? (in[0].quick && in[0].stick_lx && !in[0].stick_ly) : !in[0].quick);
        if (mode==0) {
            acr_gen1_battle_step(&b,in,act);
            EXPECT(f->ac.quick_ticks>0 && f->ac.energy<energy);
        }
    }
    /* M87: straight shots use a swept body with a narrow margin. Baseline
     * remains available, and homing/splash retains conservative behavior. */
    for (int mode=0; mode<11; ++mode) {
        setup(&b,1); b.f[0].modern=1;
        acr_gen1_fighter *f=&b.f[0];
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->owner=1; q->weapon=0;
        q->x=f->ac.x+(mode==1||mode==2||mode==6||mode==7?160*64:0);
        q->z=f->ac.z+(mode==3?1000:600)*64;
        q->y=f->ac.y-(mode==4?500:110)*64;
        q->vz=mode==5?6400:-6400;
        if (mode==6) q->missile=1;
        if (mode==7) b.f[1].weapon[0].blast_on=1;
        if (mode==8) f->ac.vx=100*64; /* moving out of the way */
        acr_gen1_stage stage={0};
        if (mode>=9) {
            int z=f->ac.z/64+300;
            const int32_t wall[4][3]={{-500,-500,z},{500,-500,z},{500,0,z},{-500,0,z}};
            EXPECT(acr_gen1_stage_add(&stage,wall,4));
            b.stage=&stage;
            if (mode==10) b.f[1].weapon[0].blast_on=1;
        }
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_EVASIVE],17);
        ai.energy_policy=mode==1?0:2; ai.think_ms=1000; ai.want_weapon=-1;
        ai.move=1; ai.strafe=1;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!!in.quick == (mode==0||mode==1||mode==3||mode==6||mode==7||mode==10));
        acr_gen1_stage_free(&stage);
    }
    /* M89: speculative guidance must match live guidance, including
     * ignition, leading, fuel exhaustion and expiry, without touching RNG. */
    for (int mode=0;mode<5;++mode) {
        setup(&b,1); b.step_rate=b.gen1_rate=22;
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->missile=1; q->owner=1; q->target=0; q->weapon=1;
        q->x=b.f[0].ac.x+900*64; q->y=b.f[0].ac.y-110*64;
        q->z=b.f[0].ac.z+3000*64; q->yaw=2048; q->vz=-100*64;
        q->flight=small_missile().flight; q->flight.lead=2; q->ignition=1;
        if (mode==1) q->ignition=5;
        if (mode==2) q->age=q->flight.fuel-1;
        if (mode==3) q->age=q->flight.life-1;
        if (mode==4) q->flags=2;
        acr_gen1_shot predicted=*q, before=*q;
        uint32_t rng=b.rng;
        int ok=acr_gen1_missile_forecast_tick(&predicted,&b.f[0].ac);
        EXPECT(ok==(mode!=4));
        EXPECT(!memcmp(q,&before,sizeof before)); EXPECT(b.rng==rng);
        if (!ok) { EXPECT(!memcmp(&predicted,&before,sizeof before)); continue; }
        acr_gen1_input pads[2]={{0},{0}}; acr_gen1_actions acts[2]={{0},{0}};
        acr_gen1_battle_step(&b,pads,acts);
        EXPECT(q->active==predicted.active); EXPECT(q->age==predicted.age);
        EXPECT(q->yaw==predicted.yaw && q->pitch==predicted.pitch);
        EXPECT(q->vx==predicted.vx && q->vy==predicted.vy && q->vz==predicted.vz);
        EXPECT(q->flags==predicted.flags);
    }
    /* M88: a distant straight shot can be avoided with ordinary movement;
     * an immediate shot or concurrent homing threat keeps quick boost.
     * No speculative simulation may modify the real AC. */
    for (int mode=0;mode<5;++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_fighter *f=&b.f[0];
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->owner=1; q->weapon=0;
        q->x=f->ac.x; q->z=f->ac.z+(mode==2?200:2100)*64; q->y=f->ac.y-110*64;
        q->vz=-6400;
        if (mode==3) { b.shot[1]=*q; b.shot[1].missile=1; b.shot[1].z=f->ac.z+400*64; }
        if (mode==4) f->ac.energy=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_EVASIVE],17);
        ai.energy_policy=mode==0?2:3; ai.think_ms=1000; ai.want_weapon=-1;
        ai.move=0; ai.strafe=1;
        acr_gen1_ac before=f->ac;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!memcmp(&before,&f->ac,sizeof before));
        printf("M88 mode %d quick %d ordinary %u movement %d %d\n",mode,in.quick,ai.ordinary_evasions,in.stick_lx,in.stick_ly);
        EXPECT(!!in.quick == (mode==0||mode==2||mode==3));
        EXPECT(!!ai.ordinary_evasions == (mode==1||mode==4));
        if (mode==1 || mode==4) {
            const int ap=f->ap;
            acr_gen1_input pads[2]={in,{0}};
            acr_gen1_actions commands[2]={act,{0}};
            for (int step=0;step<30 && q->active;++step)
                acr_gen1_battle_step(&b,pads,commands);
            EXPECT(f->ap==ap);
            EXPECT(f->ac.x!=before.x);
        }
    }
    /* M91L: automatic defense must match explicit ordinary evasion only
     * in expert modern two-AC fights, never in missions or at lower skill. */
    for (int mode=0;mode<4;++mode) {
        setup(&b,1); b.f[0].modern=(uint8_t)(mode!=3); b.f[0].hard_lock=1;
        if(mode==1) b.units=1;
        acr_gen1_fighter *f=&b.f[0];
        acr_gen1_shot *q=&b.shot[0]; q->active=1; q->owner=1; q->weapon=0;
        q->x=f->ac.x; q->z=f->ac.z+2100*64; q->y=f->ac.y-110*64; q->vz=-6400;
        acr_gen1_ai_profile p=prof[ACR_GEN1_AI_EVASIVE]; p.skill=mode==2?80:100;
        acr_gen1_ai a, explicit; acr_gen1_ai_init(&a,&p,17);
        a.think_ms=1000; a.want_weapon=-1; a.move=0; a.strafe=1;
        EXPECT(a.energy_policy==(mode==2?0:ACR_AI_DEFENSE_AUTO));
        explicit=a; explicit.energy_policy=mode==0?3:0;
        acr_gen1_input in={0}, other={0}; acr_gen1_actions act={0}, oa={0};
        acr_gen1_ai_step(&a,&b,0,ARENA,&in,&act);
        acr_gen1_ai_step(&explicit,&b,0,ARENA,&other,&oa);
        EXPECT(!memcmp(&in,&other,sizeof in) && !memcmp(&act,&oa,sizeof act));
        EXPECT(a.ordinary_evasions==explicit.ordinary_evasions);
        if(mode==0) EXPECT(a.ordinary_evasions==1 && !in.quick);
    }
    /* M91O: a timed shell passes wide of the body but bursts nearby.
     * At 22/60 the range counter advances 256 per simulation step. */
    for (int mode=0;mode<8;++mode) {
        setup(&b,1);
        acr_gen1_fighter *f=&b.f[0];
        f->modern=1; f->hard_lock=1;
        acr_gen1_weapon *w=&b.f[1].weapon[0];
        w->timed=mode!=3; w->blast_on=1;
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->owner=mode==4?0:1;
        q->x=f->ac.x+(mode==2?1400:600)*64;
        q->y=f->ac.y-110*64; q->z=f->ac.z+2560*64;
        q->vz=-256*64; q->travelled=500;
        q->fuse=mode==5?0:mode==6?6101:3060;
        if (mode==7) b.units=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_EVASIVE],17);
        ai.energy_policy=mode==0?ACR_AI_DEFENSE_AUTO:ACR_AI_DEFENSE_FUSE;
        ai.think_ms=1000; ai.want_weapon=-1; ai.strafe=1;
        const acr_gen1_shot before=*q;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!!in.quick==(mode==1));
        if (mode==1) EXPECT(in.stick_lx<0);
        EXPECT(!memcmp(&before,q,sizeof before));
    }
    /* M89: forecast an ordinary guided missile, but never suppress the
     * emergency response for immediate impacts or unsupported split flight. */
    for (int mode=0;mode<4;++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_fighter *f=&b.f[0];
        acr_gen1_shot *q=&b.shot[0];
        q->active=1; q->missile=1; q->owner=1; q->target=0; q->weapon=1;
        q->x=f->ac.x; q->y=f->ac.y-110*64; q->z=f->ac.z+(mode==2?150:2300)*64;
        q->yaw=2048; q->vz=-300*64; q->flight=small_missile().flight;
        q->flight.turn=1; q->flight.thrust=1; q->ignition=1;
        if (mode==3) { q->flight.kind=3; q->split=6; }
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_EVASIVE],17);
        ai.energy_policy=mode==0?3:4; ai.think_ms=1000; ai.want_weapon=-1;
        ai.move=0; ai.strafe=1;
        const acr_gen1_ac before=f->ac; const acr_gen1_shot missile=*q; uint32_t rng=b.rng;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!memcmp(&before,&f->ac,sizeof before)); EXPECT(!memcmp(&missile,q,sizeof missile)); EXPECT(b.rng==rng);
        printf("M89 mode %d quick %d ordinary %u movement %d %d\n",mode,in.quick,ai.ordinary_evasions,in.stick_lx,in.stick_ly);
        EXPECT(!!in.quick==(mode!=1)); EXPECT(!!ai.ordinary_evasions==(mode==1));
        if (mode==1) {
            const int ap=f->ap; acr_gen1_input pads[2]={in,{0}}; acr_gen1_actions commands[2]={act,{0}};
            for (int step=0;step<24;++step) acr_gen1_battle_step(&b,pads,commands);
            EXPECT(f->ap==ap); EXPECT(f->ac.x!=before.x);
        }
    }
    /* Energy budgeting is opt-in, assembly-dependent, and never changes
     * physical state. Reserve is for an emergency, not ordinary gunfire. */
    for (int mode=0; mode<5; ++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_fighter *f=&b.f[0];
        f->weapon[0].energy=mode!=4; f->weapon[0].energy_per_shot=mode==4?0:4000;
        f->weapon[0].lock_ms=0; f->locked=1;
        f->ac.energy=mode==2?28000:10000;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.energy_policy=mode!=0; ai.think_ms=100000; ai.want_weapon=0;
        ai.fire=1; ai.want_locks=0; ai.strafe=1;
        if (mode==3) {
            acr_gen1_shot *q=&b.shot[0];
            q->active=1; q->owner=1; q->weapon=0;
            q->x=f->ac.x; q->z=f->ac.z+600*64; q->y=f->ac.y-110*64;
            q->vz=-6400; ai.pl.dodge=100;
        }
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        const int energy=f->ac.energy;
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(f->ac.energy==energy);
        EXPECT(mode==1 || mode==3 ? !act.fire : act.fire);
        if (mode==1) EXPECT(ai.energy_fire_suppressed==1);
        if (mode==3) EXPECT(in.quick);
        if (mode==2) EXPECT(!ai.energy_recharging);
    }
    /* M90: budget only a new commitment competing with a queued quick
     * boost. No permanent reserve and no suppression of solid rounds. */
    for (int mode=0; mode<6; ++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_fighter *f=&b.f[0];
        const int cost=acr_gen1_quick_cost(f->def,0);
        f->weapon[0].energy=mode!=3; f->weapon[0].energy_per_shot=mode==3?0:9000;
        f->weapon[0].lock_ms=0; f->locked=1;
        f->ac.energy=cost+(mode==2?16000:8500);
        if (mode!=4) f->ac.quick_pending=1;
        if (mode==5) f->burst_left=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.energy_policy=mode==0?4:5; ai.think_ms=100000; ai.want_weapon=0;
        ai.fire=1; ai.want_locks=0; ai.strafe=1;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        const acr_gen1_ac before=f->ac;
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        printf("M90 mode %d cost %d fire %d suppressed %u\n",mode,cost,act.fire,ai.energy_fire_suppressed);
        EXPECT(!memcmp(&before,&f->ac,sizeof before));
        EXPECT(!!act.fire==(mode!=1));
        EXPECT(ai.energy_fire_suppressed==(unsigned)(mode==1));
    }
    /* Hold a deliberately stalled missile acquisition observation fixed:
     * the pilot must try movement, slow, reverse, then stabilize. */
    {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        b.f[0].current=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.think_ms=100000; ai.want_weapon=1; ai.want_locks=2;
        ai.move=0; ai.strafe=1; ai.fire=1;
        acr_gen1_input in[2]={{0}}; acr_gen1_actions act[2]={{0}};
        int seen=0;
        for (int t=0;t<240;++t) {
            acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
            EXPECT(act[0].track && !act[0].fire);
            seen |= 1 << ai.track_stage;
            if (ai.track_stage==0) EXPECT(in[0].stick_lx==127);
            if (ai.track_stage==1) EXPECT(in[0].stick_lx==64);
            if (ai.track_stage==2) EXPECT(in[0].stick_lx==-80);
            if (ai.track_stage==3) EXPECT(!in[0].move && !in[0].strafe);
        }
        EXPECT(seen==15);
        /* Real controller honors tracking without consuming ammunition. */
        b.f[0].ac.yaw=1024;
        ai.track_stage=0; ai.track_stall_ms=0;
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
        /* 60 Hz commands must reach a native 22 Hz turn tick. */
        for (int k=0;k<3;++k) {
            acr_gen1_ai_step(&ai,&b,0,ARENA,&in[0],&act[0]);
            acr_gen1_battle_step(&b,in,act);
        }
        EXPECT(b.f[0].ac.yaw<1024 && b.f[0].ac.yaw>0 && b.f[0].used.modern_heading && b.f[0].ammo[1]==40);
    }
    /* Competitive tactics follow actual AP scoring (not % of max AP).
     * An explicit timed objective is required; campaign input is unchanged. */
    for (int mode=0; mode<5; ++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        b.f[0].ap=mode==1?6000:7000; b.f[0].ap_max=12000;
        b.f[1].ap=6500; b.f[1].ap_max=6500;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.think_ms=100000; ai.want_weapon=0; ai.move=0; ai.strafe=1;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        if (mode==4) b.f[0].modern=0;
        acr_gen1_ai_step_timed(&ai,&b,0,ARENA,mode==2?-1:mode==3?60000:10000,&in,&act);
        if (mode==0) EXPECT(in.stick_ly<0);
        if (mode==1) EXPECT(in.stick_ly>0);
        if (mode==2 || mode==3) EXPECT(in.stick_ly==0);
        if (mode==4) EXPECT(in.stick_ly==0 && in.stick_lx==0);
    }
    /* Local damage differential is independent of overall AP lead. A
     * losing trade triggers a bounded change in lateral approach; even
     * and favorable trades do not. Untimed mode clears the memory. */
    for (int mode=0; mode<4; ++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.think_ms=100000; ai.want_weapon=0; ai.move=0; ai.strafe=1;
        ai.fire=1; ai.want_locks=0;
        ai.trade_disabled = mode==3;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        acr_gen1_ai_step_timed(&ai,&b,0,ARENA,60000,&in,&act);
        EXPECT(mode==3 ? !ai.trade_active : ai.trade_active && ai.trade_side==1);
        b.f[0].ap-=500; b.f[1].ap-=mode==0||mode==3?100:mode==1?500:800;
        for (int t=0;t<188;++t) acr_gen1_ai_step_timed(&ai,&b,0,ARENA,60000,&in,&act);
        if (mode==0) {
            EXPECT(ai.trade_reset_ms>0 && ai.trade_side==-1);
            EXPECT(act.track && in.stick_lx<0);
        } else EXPECT(ai.trade_reset_ms==0 && (mode==3 || ai.trade_side==1));
        EXPECT(ai.trade_resets==(unsigned)(mode==0));
        EXPECT(mode==0 ? ai.trade_requests>0 : !ai.trade_requests);
        for (int t=0;t<50;++t) acr_gen1_ai_step_timed(&ai,&b,0,ARENA,60000,&in,&act);
        EXPECT(ai.trade_reset_ms<=0);
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!ai.trade_active);
        acr_gen1_ai_step_timed(&ai,&b,0,ARENA,60000,&in,&act);
        EXPECT(mode==3 ? !ai.trade_active : ai.trade_active && ai.trade_reset_ms==0 && ai.trade_own_ap==b.f[0].ap);
    }
    /* Operations learn from completed exchange windows, then choose a
     * different range response. Late trailing pilots must not retreat. */
    for (int mode=0;mode<4;++mode) {
        setup(&b,1); b.f[0].modern=1; b.f[0].hard_lock=1;
        acr_gen1_ai ai; acr_gen1_ai_init(&ai,&prof[ACR_GEN1_AI_BALANCED],19);
        ai.think_ms=100000; ai.want_weapon=0; ai.move=0; ai.strafe=1;
        ai.fire=1; ai.want_locks=0;
        acr_gen1_input in={0}; acr_gen1_actions act={0};
        int ms=mode==1?10000:60000;
        ai.operations_disabled=mode==3;
        if (mode==2) b.f[1].ac.z=0;
        acr_gen1_ai_step_timed(&ai,&b,0,ARENA,ms,&in,&act);
        b.f[0].ap-=500; b.f[1].ap-=100;
        for(int t=0;t<188;++t) acr_gen1_ai_step_timed(&ai,&b,0,ARENA,ms,&in,&act);
        EXPECT(ai.operation==ACR_AI_OP_ORBIT && ai.operation_attempts[ACR_AI_OP_ORBIT]==1);
        b.f[0].ap-=900; b.f[1].ap-=100;
        for(int t=0;t<188;++t) acr_gen1_ai_step_timed(&ai,&b,0,ARENA,ms,&in,&act);
        EXPECT(ai.operation_results[ACR_AI_OP_ORBIT]==1 && ai.operation_value[ACR_AI_OP_ORBIT]<0);
        if (mode==2) { EXPECT(ai.operation==ACR_AI_OP_RETREAT && ai.operation_attempts[ACR_AI_OP_RETREAT]==1); EXPECT(in.stick_ly<0); }
        else if (mode==3) { EXPECT(ai.operation==ACR_AI_OP_ORBIT && ai.operation_attempts[ACR_AI_OP_ORBIT]==2); }
        else { EXPECT(ai.operation==ACR_AI_OP_PURSUIT && ai.operation_attempts[ACR_AI_OP_PURSUIT]==1); EXPECT(in.stick_ly>0); }
        acr_gen1_ai_step(&ai,&b,0,ARENA,&in,&act);
        EXPECT(!ai.trade_active);
    }
    /* Seeded fights use real combat rules, not direct AI state updates.
     * Repeat the same seed and verify reproducibility. */
    {
        setup(&b,1); b.f[0].modern=b.f[1].modern=1;
        const stats a=match(&b,&prof[ACR_GEN1_AI_AGGRESSOR],&prof[ACR_GEN1_AI_EVASIVE],2026,60);
        printf("modern duel: %d steps result %d AP %d/%d quick %d/%d switches %d/%d fire %d/%d ammo rifle %d/%d missile %d/%d\n",
            a.steps,a.result,b.f[0].ap,b.f[1].ap,a.quick[0],a.quick[1],a.switches[0],a.switches[1],a.fire[0],a.fire[1],
            b.f[0].ammo[0],b.f[1].ammo[0],b.f[0].ammo[1],b.f[1].ammo[1]);
        EXPECT(a.fire[0]>0 && a.fire[1]>0);
        EXPECT(b.f[0].ap<b.f[0].ap_max && b.f[1].ap<b.f[1].ap_max);
        EXPECT(a.quick[0]+a.quick[1]>0 && a.switches[0]+a.switches[1]>0);
        const int ap0=b.f[0].ap, ap1=b.f[1].ap, x0=b.f[0].ac.x, z1=b.f[1].ac.z;
        setup(&b,1); b.f[0].modern=b.f[1].modern=1;
        const stats c=match(&b,&prof[ACR_GEN1_AI_AGGRESSOR],&prof[ACR_GEN1_AI_EVASIVE],2026,60);
        EXPECT(a.steps==c.steps && a.result==c.result && ap0==b.f[0].ap && ap1==b.f[1].ap && x0==b.f[0].ac.x && z1==b.f[1].ac.z);
        EXPECT(a.quick[0]==c.quick[0] && a.quick[1]==c.quick[1] && a.switches[0]==c.switches[0] && a.switches[1]==c.switches[1]);
    }

    /* Side-swapped smoke tournament: no required win rate. This is evidence
     * for tuning, not a unit test that rewards destruction. */
    {
        int wins=0, losses=0, draws=0;
        for (int side=0;side<2;++side) for (int seed=1;seed<=4;++seed) {
            setup(&b,1); b.f[0].modern=b.f[1].modern=1;
            competitive_side=side;
            const stats a=match(&b,&prof[ACR_GEN1_AI_BALANCED],&prof[ACR_GEN1_AI_BALANCED],(uint32_t)seed,120);
            int winner=a.result>4?a.result-4:a.result;
            if (winner==side+1) ++wins; else if (winner==3) ++draws; else ++losses;
            printf("competitive smoke seed=%d side=%d result=%d AP=%d/%d\n",seed,side,a.result,b.f[0].ap,b.f[1].ap);
        }
        printf("competitive smoke summary: %d wins %d losses %d draws\n",wins,losses,draws);
        competitive_side=-1;
    }
    /* Both pilots use M82 score awareness; only one adapts to trades. */
    {
        int wins=0, losses=0, draws=0;
        competitive_side=2;
        for (int side=0;side<2;++side) for (int seed=1;seed<=4;++seed) {
            setup(&b,1); b.f[0].modern=b.f[1].modern=1;
            trades_side=side;
            const stats a=match(&b,&prof[ACR_GEN1_AI_BALANCED],&prof[ACR_GEN1_AI_BALANCED],(uint32_t)seed,120);
            const int winner=a.result>4?a.result-4:a.result;
            if (winner==side+1) ++wins; else if (winner==3) ++draws; else ++losses;
            printf("trade comparison seed=%d side=%d result=%d AP=%d/%d\n",seed,side,a.result,b.f[0].ap,b.f[1].ap);
        }
        printf("trade comparison summary: %d wins %d losses %d draws\n",wins,losses,draws);
        competitive_side=trades_side=-1;
    }
    {
        int wins=0,losses=0,draws=0;
        competitive_side=2;
        for (int side=0;side<2;++side) for (int seed=1;seed<=4;++seed) {
            setup(&b,1); b.f[0].modern=b.f[1].modern=1;
            operations_side=side;
            const stats a=match(&b,&prof[ACR_GEN1_AI_BALANCED],&prof[ACR_GEN1_AI_BALANCED],(uint32_t)seed,120);
            const int winner=a.result>4?a.result-4:a.result;
            if(winner==side+1) ++wins; else if(winner==3) ++draws; else ++losses;
            printf("operation comparison seed=%d side=%d result=%d AP=%d/%d\n",seed,side,a.result,b.f[0].ap,b.f[1].ap);
        }
        printf("operation comparison summary: %d wins %d losses %d draws\n",wins,losses,draws);
        competitive_side=operations_side=-1;
    }
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("gen1 ai: all passed\n");
    return 0;
}
