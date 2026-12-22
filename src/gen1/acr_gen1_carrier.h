#ifndef ACR_GEN1_CARRIER_H
#define ACR_GEN1_CARRIER_H
#include "acr_gen1_battle.h"
#include <string.h>

/* Game coordinates, Y down. Returns zero outside the convoy insertion. */
int acr_gen1_convoy_camera(const acr_gen1_battle *b, int eye[3], int look[3]);
enum { ACR_TOLLKEEPER_PASSES=310 };

static inline int acr_gen1_tollkeeper_film(const acr_gen1_battle *b) {
    const acr_gen1_mission *m=&b->mission;
    return m->phase==1 && m->run.on && m->spec && !m->spec->ours &&
           m->spec->slot==3 && !strcmp(m->spec->game,"moa");
}
#endif
