#ifndef ACR_GEN1_MARINE_H
#define ACR_GEN1_MARINE_H

#include "acr_gen1_battle.h"
#include <string.h>

/* Only the US mission's scripted film 3 owns this hold. Custom missions
 * using the same stage and the legacy fallback retain their own clocks. */
static inline int acr_gen1_marine_film(const acr_gen1_battle *b) {
    const acr_gen1_mission *m = &b->mission;
    return m->phase == 1 && m->run.on && m->spec && !m->spec->ours &&
           m->spec->slot == 6 && !strcmp(m->spec->game, "moa");
}
#endif
