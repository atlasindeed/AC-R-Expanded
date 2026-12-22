#include "acr_gen1_film.h"
#include "acr_gen1_stage.h"
#include "acr_gen1_carrier.h"

int acr_gen1_film_holds_combat(const acr_gen1_battle *b) {
    return (b->mission.run.on && (b->mission.run.actor_cut || b->mission.run.finale_cut ||
            (b->mission.run.intro_left && !b->mission.run.skip_start))) || acr_gen1_tollkeeper_film(b);
}

const acr_gen1_actor_shot *acr_gen1_film_actor(const acr_gen1_battle *b, const acr_gen1_unit **unit) {
    if (unit) *unit = NULL;
    if (!b || !b->mission.run.on || !b->mission.run.actor_cut) return NULL;
    const acr_gen1_mspec *s = b->mission.spec;
    const int c = b->mission.run.actor_cut - 1;
    if (!s || c >= s->cuts || b->mission.run.actor_tick >= s->cut[c].ticks) return NULL;
    for (int i = 0; i < b->units; ++i) {
        const acr_gen1_unit *u = &b->unit[i];
        if (u->record == s->shot[c].record && u->active && !u->down) {
            if (unit) *unit = u;
            return &s->shot[c];
        }
    }
    return NULL;
}

static int32_t floor_shift(int32_t x, unsigned bits) {
    if (x >= 0) return x >> bits;
    return -1 - ((-1 - x) >> bits);
}

/* US EXE 80014714 -> 80028FD4. Normalize once using the top byte
 * after an even leading-zero shift. The reciprocal square root used
 * by the vector unit is floor(32768 / sqrt(index)). Compute it by
 * integer bisection instead of shipping a copy of the disc table. */
int acr_gen1_film_velocity(const int16_t from[3], const int16_t to[3], unsigned speed, int16_t step[3]) {
    if (!speed || speed > 32767) return 0;
    int32_t delta[3];
    uint32_t sq = 0;
    for (int k = 0; k < 3; ++k) {
        delta[k] = (int32_t)to[k] - from[k];
        if (delta[k] < -32768 || delta[k] > 32767) return 0;
        sq += (uint32_t)(delta[k] * delta[k]);
    }
    if (!sq || sq > INT32_MAX) return 0;
    unsigned shift = 15;
    while (sq < (1u << 30)) { sq <<= 2; --shift; }
    const unsigned index = sq >> 24;
    unsigned lo = 0, hi = 4097;
    while (hi - lo > 1) {
        const unsigned m = (lo + hi) / 2;
        if (m * m * index <= (1u << 30)) lo = m;
        else hi = m;
    }
    for (int k = 0; k < 3; ++k) {
        const int32_t unit = floor_shift(delta[k] * (int32_t)lo, shift);
        const int32_t stride = floor_shift(unit * (int32_t)speed, 12);
        if (stride < INT16_MIN || stride > INT16_MAX) return 0;
        step[k] = (int16_t)stride;
    }
    return 1;
}

/* US FDAT 020 800A3878 and FDAT 207 8008AD24. The mover probes the
 * proposed center with a 384 half-width and 512 height, mask 6.
 * Stage collision uses feet, so offset the center by half the height.
 * The caller keeps the proposed contact rather than the push-out. */
int acr_gen1_meteor_contact(const acr_gen1_battle *b, int32_t center[3]) {
    const acr_gen1_fall *f = &b->mission.run.fall;
    if (!b->stage || !f->meteor || !f->on || f->left >= f->ticks) return 0;
    const int age = f->ticks - f->left;
    for (int k = 0; k < 3; ++k) center[k] = f->from[k] + age * f->step[k];
    int32_t step[3] = { ACR_GX(f->step[0]), f->step[1], f->step[2] };
    const int32_t pos[3] = { ACR_GX(center[0]) - step[0], center[1] - step[1] + 256, center[2] - step[2] };
    return acr_gen1_stage_try(b->stage, pos, step, 384, 512, 6);
}

/* FDAT 207 80092980, US executable 80029254. The track's elapsed
 * fraction is truncated to 12 bits before mixing signed positions. */
static int32_t key_sample(int16_t from, int16_t to, unsigned tick, unsigned duration) {
    const int32_t w = (int32_t)((uint64_t)tick * 4096 / duration);
    return floor_shift((4096-w)*from + w*to, 12);
}

float acr_gen1_film_key(int16_t from, int16_t to, float elapsed, unsigned duration) {
    if (!duration || elapsed >= duration) return (float)to;
    if (!(elapsed > 0)) return (float)from;
    const unsigned t = (unsigned)elapsed;
    const int32_t start = key_sample(from, to, t, duration);
    const int32_t end = key_sample(from, to, t+1, duration);
    return (float)start + (elapsed-t) * (end-start);
}

/* Command 1003 copies the actor origin to the track (80092570).
 * Command 0 retains it as the previous key and records a destination
 * (80091F1C). The live battle resumes at that destination. */
int acr_gen1_film_actor_position(const acr_gen1_battle *b, float fraction, float pos[3]) {
    const acr_gen1_unit *u;
    const acr_gen1_actor_shot *shot = acr_gen1_film_actor(b,&u);
    if (!shot) return 0;
    const acr_gen1_mspec_run *r = &b->mission.run;
    const int32_t end[] = { ACR_GX(u->x/64), u->y/64, u->z/64 };
    const float t = r->actor_tick + (fraction < 0 ? 0 : fraction > 1 ? 1 : fraction);
    const unsigned duration = b->mission.spec->cut[r->actor_cut-1].ticks;
    for (int k=0; k<3; ++k)
        pos[k] = shot->travel ? acr_gen1_film_key(r->actor_from[k],(int16_t)end[k],t,duration) : (float)end[k];
    return 1;
}

/* FDAT 020 800A3BA0 and 800A3D58, additive white, clamped to 255. */
uint8_t acr_gen1_meteor_flash(unsigned elapsed, int clearing) {
    if (clearing) return elapsed >= 18 ? 0 : elapsed <= 2 ? 255 : (uint8_t)((18-elapsed)*16);
    return elapsed >= 32 ? 255 : (uint8_t)(elapsed*8);
}

float acr_gen1_film_fraction(const acr_gen1_battle *b, float alpha) {
    float a = alpha;
    if (b->step_rate && b->gen1_rate)
        a = ((float)(acr_gen1_film_holds_combat(b) ? b->mission.run.film_phase : b->tick_phase) +
             alpha * b->gen1_rate) / b->step_rate;
    return a < 0 ? 0 : a > 1 ? 1 : a;
}

static void model_init(acr_gen1_film_model *p, uint8_t slot) {
    p->slot = slot;
    p->opacity = 255;
    p->roll = 0;
    for (int k = 0; k < 3; ++k) {
        p->scale[k] = 1;
        p->rgb[k] = 128;
    }
}

/* FDAT 020 800A36B0. The disc uses a fresh 12-bit draw on every
 * pass. Give each segment its own stable sequence so frame rate,
 * rewind and skipped draws have no effect on the combat RNG. */
static float trail_width(unsigned index, unsigned age, float fraction) {
    uint32_t seed = (index + 1u) * 2654435761u;
    float w = 4096;
    for (unsigned i = 0; i <= age; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const int change = floor_shift(-96 * (int32_t)(seed >> 20), 12);
        w += change * (i == age ? fraction : 1);
    }
    return (w < 256 ? 256 : w) / 4096;
}

/* FDAT 020 800A3878 emits one trail section at the previous position
 * before the terrain probe. Contact replaces the body with a growing
 * surface wave (800A35A8 and 800A34E0). The tail finishes independently. */
int acr_gen1_film_models(const acr_gen1_battle *b, float fraction, acr_gen1_film_model *out, int capacity) {
    const acr_gen1_mspec_run *r = &b->mission.run;
    const acr_gen1_fall *f = &r->fall;
    if (!r->on || !out || capacity < 1 || (!f->on && !f->meteor)) return 0;
    const float a = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
    int n = 0;
    if (f->on) {
        int slot;
        if (acr_gen1_mspec_fall(b, a, out->pos, &slot, out->forward)) {
            model_init(out, (uint8_t)slot);
            /* Keep generic falls spinning, tied to simulation time. */
            if (f->meteor) {
                for (int k = 0; k < 3; ++k) out->forward[k] = (float)f->step[k];
            } else out->roll = (f->ticks - f->left + a) * (1.0f / 8.8f);
            ++n;
        }
    }
    if (!f->meteor || r->tick <= f->launch || n == capacity) return n;
    const uint32_t now = r->tick - 1;
    const unsigned moves = f->ticks - f->left;
    const unsigned since = now - f->launch - moves;
    if (since >= 64) return n;
    if (f->contact && now >= f->contact && now - f->contact < 40) {
        acr_gen1_film_model *p = &out[n++];
        model_init(p, 73);
        const unsigned age = now - f->contact;
        const float scale = (1024 + 12.0f * age * (age - 1.0f + 2 * a)) / 4096;
        const uint16_t yaw = (uint16_t)((f->launch * 1777u) & 4095u);
        p->pos[0] = (float)f->center[0];
        p->pos[1] = 0;
        p->pos[2] = (float)f->center[2];
        p->forward[0] = (float)acr_gen1_sin(yaw) / 4096;
        p->forward[1] = 0;
        p->forward[2] = (float)acr_gen1_cos(yaw) / 4096;
        for (int k = 0; k < 3; ++k) p->scale[k] = scale;
    }
    for (unsigned i = 0; i < moves && since + i < 64 && n < capacity; ++i) {
        const unsigned j = moves - i - 1, age = since + i;
        acr_gen1_film_model *p = &out[n++];
        model_init(p, 75);
        for (int k = 0; k < 3; ++k) {
            p->pos[k] = f->from[k] + (float)j * f->step[k];
            p->forward[k] = (float)f->step[k];
            p->rgb[k] = (uint8_t)((k ? 2 : 3) * (64.0f - age - a));
        }
        p->scale[0] = p->scale[1] = trail_width(j, age, a);
        p->scale[2] = 0.25f;
        p->opacity = 64;   /* texture page E5, additive quarter foreground */
    }
    return n;
}
