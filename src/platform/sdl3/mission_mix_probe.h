#ifndef ACR_MISSION_MIX_PROBE_H
#define ACR_MISSION_MIX_PROBE_H
#include "../../gen1/acr_gen1_battle.h"

/* Process-only offline check with the live battle as the only cue source. */
typedef struct {
    int rate, remainder, hatch_on, hatches, releases, engines, active;
    int map, impacts;
    uint16_t serial;
    int actor_on, actor_steps, actor_starts;
    float peak, actor_peak;
} mission_mix_probe;
int mission_mix_probe_begin(mission_mix_probe *p, const char *root, int rate, int map);
int mission_mix_probe_step(mission_mix_probe *p, const acr_gen1_battle *b);
int mission_mix_probe_end(mission_mix_probe *p, int interrupted);
#endif
