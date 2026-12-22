#ifndef ACR_CARRIER_SCENE_H
#define ACR_CARRIER_SCENE_H
#include "../../gen1/acr_gen1_battle.h"
#include "../../model/acr_model.h"
#include <string.h>

/* US 015 800A191C..199C: commands 1/2 and 3/4 play two clips
 * forward/backward. A repeated command on a velocity key does not
 * restart playback (207 80054AC8). Time is in completed script passes. */
static inline int carrier_pose(const acr_gen1_battle *b, const acr_gen1_unit *u,
                               const acr_anim_set *set, int *an, float *frame) {
    if (!b || !u || !u->active || u->down || !u->anim || u->anim>4) return 0;
    const acr_gen1_mspec_run *r=&b->mission.run;
    const acr_gen1_mspec *s=b->mission.spec;
    if (!r->on || !r->tick || !s || s->ours || strcmp(s->game,"moa") ||
        (s->slot!=3 && s->slot!=5 && s->slot!=13)) return 0;
    const int enemy=s->slot==3 && u->record==4 && u->type==2;
    if (!enemy && (r->skip_start || !r->carrier_record || r->carrier_record!=u->record)) return 0;
    static const int start[]={0,140,301,220,281};
    const int clip=u->anim<=2 ? 1 : 2;
    /* Enemy lowering lasts 15 passes instead of one. Both later
     * reverse commands start 14 passes later (US 015 800AB0F8). */
    const int pass=enemy ? (int)u->age-1 : (int)r->tick-1-(s->slot==13 ? 100 : 0);
    const int elapsed=pass-start[u->anim]-(enemy && !(u->anim & 1) ? 14 : 0);
    if (elapsed<0 || !set->anim[clip].frames) return 0;
    const float end=(float)set->anim[clip].ticks;
    float t=(float)elapsed;
    if (t>end) t=end;
    *an=clip;
    *frame=(u->anim & 1) ? t : end-t;
    return 1;
}
#endif
