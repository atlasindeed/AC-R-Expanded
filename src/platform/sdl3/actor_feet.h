#ifndef ACR_ACTOR_FEET_H
#define ACR_ACTOR_FEET_H
#include <string.h>

#include "../../render/acr_render.h"
#include "../../gen1/acr_gen1_film.h"
#include "../../gen1/acr_gen1_stage.h"

/* Per draw, in render coordinates. No persistent particles, clock or RNG.
 * Piece numbers belong to the currently drawn unit, not the player rig. */
typedef struct {
    float lo[3], hi[3];
    int seen;
} actor_bounds;

typedef struct {
    int piece[2], trace;
    actor_bounds foot[2];
} actor_feet;

static inline int actor_feet_begin(actor_feet *f, const acr_gen1_battle *b,
                                   const acr_gen1_unit *u, const char *mode, int pieces) {
    const acr_gen1_unit *actor;
    *f = (actor_feet){0};
    if (!mode || !acr_gen1_film_actor(b, &actor) || actor != u) return 0;
    if (strcmp(mode, "trace") == 0) {
        f->trace = 1;
        return 1;
    }
    for (int k = 0; k < 2; ++k) {
        if (*mode < '0' || *mode > '9') return 0;
        int id = 0;
        do {
            id = id * 10 + (*mode++ - '0');
            if (id >= pieces) return 0;
        } while (*mode >= '0' && *mode <= '9');
        if (*mode != (k ? '\0' : ',')) return 0;
        if (!k) ++mode;
        f->piece[k] = id;
    }
    return f->piece[0] != f->piece[1];
}

/* Consume only triangles actually submitted, after pose, yaw and translation. */
static inline void actor_measure(actor_bounds *box, const acr_vtx *v, int count) {
    for (int i = 0; i < count; ++i) {
        const float p[3] = {v[i].x, v[i].y, v[i].z};
        for (int k = 0; k < 3; ++k) {
            if (!box->seen || p[k] < box->lo[k]) box->lo[k] = p[k];
            if (!box->seen || p[k] > box->hi[k]) box->hi[k] = p[k];
        }
        box->seen = 1;
    }
}

enum { ACTOR_FEET_VERTICES = 24 };

/* Two diagnostic light cones. Withhold both on missing or hidden geometry. */
static inline int actor_feet_mesh(const actor_feet *f, acr_vtx out[ACTOR_FEET_VERTICES]) {
    if (!f->foot[0].seen || !f->foot[1].seen) return 0;
    static const int rim[4][2] = {{9,0},{0,9},{-9,0},{0,-9}};
    int n = 0;
    for (int k = 0; k < 2; ++k) {
        const actor_bounds *box = &f->foot[k];
        const float x = (box->lo[0] + box->hi[0]) * 0.5f, y = box->lo[1],
                    z = (box->lo[2] + box->hi[2]) * 0.5f;
        for (int i = 0; i < 4; ++i) {
            for (int j = i; j <= i + 1; ++j) {
                out[n++] = (acr_vtx){x+rim[j%4][0], y, z+rim[j%4][1], 140,210,255,210, 0,0};
            }
            out[n++] = (acr_vtx){x, y-32, z, 32,90,255,0, 0,0};
        }
    }
    return n;
}

/* Pass the current shot returned by acr_gen1_film_actor. */
static inline int actor_spray_enabled(const acr_gen1_battle *b, const acr_gen1_actor_shot *shot) {
    if (!shot || b->mission.spec->slot != 4 ||
        b->mission.spec->ours || strcmp(b->mission.spec->game, "moa") || b->mission.result ||
        shot->record != 4 || shot->animation != 48 || !shot->travel ||
        b->mission.spec->cut[b->mission.run.actor_cut-1].n != 1) return 0;
    return 1;
}

/* FDAT 207, 8009317C / 8007DF0C / 8008B5A0. Rebuild the short
 * wake at integer film ticks. A redraw or seek has no side effects.
 * The two independent variations substitute for shared random draws. */
enum { ACTOR_SPRAY_TICKS = 9 };
static inline int actor_spray_size(unsigned tick, unsigned foot, unsigned age, int *width, int *height) {
    if (age >= ACTOR_SPRAY_TICKS) return 0;
    unsigned seed = (tick * 2u + foot + 1u) * 2654435769u;
    const int h = 300 + (int)((seed >> 16) & 127);
    const int n = (int)age, pairs = n * (n - 1) / 2;
    *width = 160 + n * 40 - pairs * 5;
    *height = h + n * (h / 4) - pairs * ((h + 7) / 8);
    return *height >= h / 4;
}

static inline int actor_spray_origin(const acr_gen1_battle *b, const acr_gen1_unit *actor,
                                     unsigned tick, float origin[3]) {
    const acr_gen1_mspec_run *run = &b->mission.run;
    if (!run->on || !run->actor_cut || !b->stage || tick > run->actor_tick) return 0;
    const unsigned duration = b->mission.spec->cut[run->actor_cut-1].ticks;
    const int16_t end[3] = {(int16_t)ACR_GX(actor->x/64), (int16_t)(actor->y/64), (int16_t)(actor->z/64)};
    int32_t pos[3], water;
    for (int i = 0; i < 3; ++i)
        pos[i] = (int32_t)acr_gen1_film_key(run->actor_from[i], end[i], (float)tick, duration);
    pos[0] = ACR_GX(pos[0]);
    if (!acr_gen1_stage_water_probe(b->stage,pos,actor->half,actor->height,&water) ||
        water > pos[1] || water < pos[1] - actor->height) return 0;
    origin[0] = (float)pos[0];
    origin[1] = -(float)water;
    origin[2] = (float)pos[2];
    return 1;
}

#endif
