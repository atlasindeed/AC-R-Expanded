#ifndef ACR_MISSION_CUES_H
#define ACR_MISSION_CUES_H
#include "../../gen1/acr_gen1_battle.h"
#include "../../gen1/acr_gen1_stage.h"
#include <string.h>
#include "../../gen1/acr_gen1_marine.h"
#include "../../gen1/acr_gen1_carrier.h"
#include "../../gen1/acr_gen1_film.h"

static inline int intruders_film(const acr_gen1_battle *b) {
    const acr_gen1_mission *m=&b->mission;
    const acr_gen1_mspec *s=m->spec;
    const int c=(int)m->run.actor_cut-1;
    return m->run.on && c>=0 && s && s->slot==16 && !s->ours && !strcmp(s->game,"moa") &&
           c<s->cuts && s->cut[c].n==0 && s->shot[c].record==30;
}

/* Object track 2 selects the player. Point 3 is in game axes,
 * placement 1 is already mirrored by the stage reader. Draw only. */
static inline int intruders_player(const acr_gen1_battle *b, const int32_t record1[3], float pos[3]) {
    if (!intruders_film(b)) return 0;
    if (b->mission.run.actor_tick<120) {
        if (!b->mission.sections || !b->mission.sections->point[3].used) return 0;
        const int16_t *v=b->mission.sections->point[3].pos;
        pos[0]=ACR_GX(v[0]); pos[1]=-v[1]; pos[2]=v[2];
    } else {
        pos[0]=(float)record1[0]; pos[1]=-(float)record1[1]; pos[2]=(float)record1[2];
    }
    return 1;
}

/* FDAT 084 track 3 opens section 24 and its partner, then closes
 * them at 240. Only displace the drawn panels during the combat hold. */
static inline const int32_t *intruders_panel(const acr_gen1_battle *b, const acr_gen1_door *d,
                                              int32_t draw[3]) {
    if ((d->game_area!=24 && d->game_area!=25) || !intruders_film(b)) return d->offset;
    const int t=b->mission.run.actor_tick;
    int distance=t<240 ? t*d->speed : d->distance-(t-240)*d->speed;
    if (distance<0) distance=0;
    if (distance>d->distance) distance=d->distance;
    draw[0]=d->game_area==24 ? distance : -distance;
    draw[1]=draw[2]=0;
    return draw;
}

/* Command 100D (US 207 at 80092284 and 80093570) follows the
 * placement origin. Its signed offsets do not rotate with the body. */
static inline int actor_camera(const acr_gen1_battle *b, float fraction, float eye[3], float look[3]) {
    const acr_gen1_actor_shot *shot = acr_gen1_film_actor(b,NULL);
    float base[3];
    if (!shot || !acr_gen1_film_actor_position(b,fraction,base)) return 0;
    base[0] = ACR_GX(base[0]);
    base[1] = -base[1];
    for (int k=0; k<3; ++k) {
        const int sign = k==0 ? ACR_GX(1) : k==1 ? -1 : 1;
        eye[k] = base[k] + sign*shot->eye[k];
        look[k] = base[k] + sign*shot->aim[k];
    }
    /* US FDAT 084 film 0. Hold the first eye through the initial
     * wait, then cut between two tracks looking at record 30. */
    if (intruders_film(b) && b->mission.sections) {
        const acr_gen1_point *p=b->mission.sections->point;
        const float t=b->mission.run.actor_tick+fraction;
        const int from=t<150 ? 10 : 13, to=t<150 ? 7 : 9;
        if (p[from].used && p[to].used) {
            for (int k=0;k<3;++k)
                eye[k]=acr_gen1_film_key(p[from].pos[k],p[to].pos[k],
                                          t<150 ? t-40 : t-150,t<150 ? 110 : 90);
            eye[0]=ACR_GX(eye[0]);
            eye[1]=-eye[1];
        }
    }
    return 1;
}

/* US FDAT 034 and 079, film 0. The player is stationary until
 * the ordinary start, so placement 0 follows the live spawn. */
static inline int opening_camera(const acr_gen1_battle *b, float fraction, float eye[3], float look[3]) {
    const acr_gen1_mission *m=&b->mission;
    const acr_gen1_mspec *s=m->spec;
    if (!m->run.on || !s || !s->held_intro || s->ours || strcmp(s->game,"moa") ||
        m->run.skip_start || m->run.tick || (s->slot!=6 && s->slot!=15)) return 0;
    const acr_gen1_ac *ac=&b->f[0].ac;
    look[0]=ac->x/64.f; look[1]=-ac->y/64.f; look[2]=ac->z/64.f;
    if (s->slot==6) {
        eye[0]=look[0]+ACR_GX(7000); eye[1]=look[1]+2000; eye[2]=look[2]-3000;
        return 1;
    }
    if (!m->sections) return 0;
    const acr_gen1_point *p=m->sections->point;
    const int elapsed=s->cut[s->held_intro-1].ticks-m->run.intro_left;
    const float t=elapsed>0 ? elapsed-1+fraction : 0;
    static const struct { int start, duration, from, to, target; } keys[]={
        {0,105,6,8,7}, {105,125,9,10,11}, {230,125,12,13,0}
    };
    const int i=t<105 ? 0 : t<230 ? 1 : 2;
    const int from=keys[i].from, to=keys[i].to, target=keys[i].target;
    if (!p[from].used || !p[to].used || (target && !p[target].used)) return 0;
    for (int k=0; k<3; ++k) {
        const int sign=k==0 ? ACR_GX(1) : k==1 ? -1 : 1;
        eye[k]=sign*acr_gen1_film_key(p[from].pos[k],p[to].pos[k],
                                     t-keys[i].start,keys[i].duration);
        if (target) look[k]=sign*p[target].pos[k];
    }
    return 1;
}

/* FDAT 099. The last shot tracks Seraph and holds the final eye
 * for twenty passes. Point zero is a valid camera key here. */
static inline int finale_camera(const acr_gen1_battle *b, float fraction, float eye[3], float look[3]) {
    const acr_gen1_mission *m=&b->mission;
    const int c=(int)m->run.finale_cut-1;
    if (!m->run.on || !m->spec || c<0 || c>=m->spec->cuts || !m->sections) return 0;
    static const struct { int eye0, eye1, aim0, aim1, duration; } key[]={
        {0,16,1,2,120}, {3,15,4,4,80}, {21,22,23,24,96}, {13,14,-1,-1,110}
    };
    const unsigned n=m->spec->cut[c].n;
    if (n>=4) return 0;
    const acr_gen1_point *p=m->sections->point;
    const int a=key[n].eye0, d=key[n].eye1, u=key[n].aim0, v=key[n].aim1;
    if (!p[a].used || !p[d].used || (u>=0 && (!p[u].used || !p[v].used))) return 0;
    const acr_gen1_unit *boss=NULL;
    if (u<0) {
        for (int i=0;i<b->units;++i)
            if (b->unit[i].record==4 && b->unit[i].active) boss=&b->unit[i];
        if (!boss) return 0;
        look[0]=boss->x/64.f; look[1]=280-boss->y/64.f; look[2]=boss->z/64.f;
    }
    const float t=m->run.finale_tick+fraction;
    for (int k=0;k<3;++k) {
        const int sign=k==0 ? ACR_GX(1) : k==1 ? -1 : 1;
        eye[k]=sign*acr_gen1_film_key(p[a].pos[k],p[d].pos[k],t,key[n].duration);
        if (u>=0) look[k]=sign*acr_gen1_film_key(p[u].pos[k],p[v].pos[k],t,key[n].duration);
    }
    return 1;
}

/* FDAT 024, film 0. Two linear keys and a wait at point 8. */
static inline int meteor_camera(const acr_gen1_battle *b, float fraction, float eye[3], float look[3]) {
    const acr_gen1_mission *m=&b->mission;
    const acr_gen1_mspec *s=m->spec;
    if (!m->run.on || !s || !s->intro_radio || s->ours || s->slot!=4 ||
        strcmp(s->game,"moa") || m->run.skip_start || !m->sections ||
        !m->sections->point[5].used || m->run.tick>470) return 0;
    for (int i=7;i<=9;++i) if (!m->sections->point[i].used) return 0;
    float t=m->run.tick ? (float)(m->run.tick-1)+fraction : 0;
    if (t>470) t=470;
    const int i=t<140 ? 7 : 8;
    const float elapsed = i == 7 ? t : t - 140;
    const acr_gen1_point *p=m->sections->point;
    for (int k=0;k<3;++k) {
        eye[k]=acr_gen1_film_key(p[i].pos[k],p[i+1].pos[k],elapsed,i==7 ? 120 : 330);
        look[k]=(float)p[5].pos[k];
    }
    eye[0]=ACR_GX(eye[0]); eye[1]=-eye[1];
    look[0]=ACR_GX(look[0]); look[1]=-look[1];
    /* Clear areas 140 and 135 along the low leg. */
    if (eye[1]<450) eye[1]=450;
    return m->run.fall.on ? 2 : 1;
}
/* Authored tracking shot. Close in as the ship brakes, then tilt
 * toward the lowering AC. Follow world X on either map side. */
static inline int tollkeeper_camera(const acr_gen1_battle *b, float eye[3], float look[3]) {
    if (!acr_gen1_tollkeeper_film(b)) return 0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *ship=&b->unit[i];
        if (ship->record!=4 || !ship->active || ship->down) continue;
        const int frame=b->mission.timer;
        const int approach=frame<180 ? 180-frame : 0;
        const int lower=frame<=280 ? 0 : frame<295 ? frame-280 : 15;
        look[0]=(float)ship->x/64;
        look[1]=-(float)ship->y/64+120-16*lower;
        look[2]=(float)ship->z/64;
        eye[0]=look[0]+ACR_GX(1450+approach*6);
        eye[1]=look[1]+450+approach*4;
        eye[2]=look[2]-2550-approach*7;
        return 1;
    }
    return 0;
}

static inline int convoy_camera(const acr_gen1_battle *b, float eye[3], float look[3]) {
    int p[3], q[3];
    if (!acr_gen1_convoy_camera(b,p,q)) return 0;
    eye[0]=(float)ACR_GX(p[0]); eye[1]=-(float)p[1]; eye[2]=(float)p[2];
    look[0]=(float)ACR_GX(q[0]); look[1]=-(float)q[1]; look[2]=(float)q[2];
    return 1;
}

/* The convoy placement lies on area 151. A ray starting exactly on
 * that road hits at t=0. Lift only the probe, preserving the aim. */
static inline void insertion_clip_origin(const acr_gen1_battle *b, const float look[3], float from[3]) {
    memcpy(from,look,3*sizeof(float));
    if (b->mission.run.actor_cut) {
        /* Keep the look point on the actor. Map 04 area 17 has a 13-unit lip. */
        from[1] += 16;
        return;
    }
    /* Point 5 is on the ground. Keep the probe above the impact site. */
    if (b->mission.spec && b->mission.spec->slot==4 && b->mission.spec->intro_radio &&
        b->mission.run.tick<=470) from[1]+=250;
    if (b->mission.spec && b->mission.spec->slot==13 && b->mission.run.tick<=100)
        from[1]+=1.0f;
}

enum { CUE_NONE, CUE_SMOKE, CUE_LIFT_BLAST, CUE_BREACH };

/* Authored framing. Cut on the point 12 -> 13 jump instead of sweeping
 * across the deck. Keep the normal chase rig running behind this view. */
static inline int marine_camera(const acr_gen1_battle *b, float eye[3], float look[3]) {
    if (!acr_gen1_marine_film(b)) return 0;
    for (int i=0; i<b->units; ++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->record!=6 || u->wait!=ACR_GEN1_WAIT_SHOWN) continue;
        const int frame=b->mission.timer;
        look[0]=(float)u->x/64;
        look[1]=-(float)u->y/64+250;
        if (look[1]<70) look[1]=70;
        look[2]=frame<=50 ? 11000.0f : (float)u->z/64;
        if (frame<=144) {
            eye[0]=look[0]+ACR_GX(2100-5*frame);
            eye[1]=look[1]+920-3*frame;
            eye[2]=look[2]+1700;
            return 1;
        }
        eye[0]=look[0]+ACR_GX(-1300+3*(frame-145));
        eye[1]=look[1]+500;
        eye[2]=look[2]+1200;
        return 2;
    }
    return 0;
}

/* Completed hook passes are [0, run.tick). Read immutable stage anchors so
 * the finale blast stays on the deck after the lift collider is retired. */
static inline int mission_cue(const acr_gen1_battle *b, uint32_t t, float p[3]) {
    const acr_gen1_mspec_run *run = &b->mission.run;
    const acr_gen1_mspec *s = b->mission.spec;
    if (!run->on || !s || s->ours || t >= run->tick || strcmp(s->game, "moa")) return CUE_NONE;
    /* The 34-tick ascent crosses sea level at climb frame 120.
     * Sample the actual crossing once, even on a batched render update. */
    if (s->slot == 6 && b->mission.sections) {
        for (int i=0; i<s->events; ++i) {
            if (!((run->fired >> i)&1) || t-run->fired_at[i]!=120 || strcmp(s->ev[i].id,"deck_open")) continue;
            const acr_gen1_point *a=&b->mission.sections->point[11], *z=a+1;
            if (!a->used || !z->used || a->pos[1]<=0 || z->pos[1]>=0) return CUE_NONE;
            float f=(float)a->pos[1]/(a->pos[1]-z->pos[1]);
            p[0]=ACR_GX(a->pos[0]+f*(z->pos[0]-a->pos[0]));
            p[1]=0;
            p[2]=a->pos[2]+f*(z->pos[2]-a->pos[2]);
            return CUE_BREACH;
        }
    }
    if (s->slot == 7 && b->mission.sections) {
        const acr_gen1_point *pt = &b->mission.sections->point[22 + (t & 1)];
        if (!pt->used) return CUE_NONE;
        p[0] = (float)ACR_GX(pt->pos[0]);
        p[1] = -(float)pt->pos[1];
        p[2] = (float)pt->pos[2];
        return CUE_SMOKE;
    }
    if (s->slot == 19) {
        for (int i = 0; i < s->events; ++i) {
            if (!((run->fired >> i) & 1) || run->fired_at[i] != t || strcmp(s->ev[i].id, "lift_blown")) continue;
            int k = acr_gen1_lift_find(&b->gim, 221);
            if (k < 0 || !b->gim.lift[k].removed) return CUE_NONE;
            const acr_gen1_lift *lift = &b->gim.lift[k];
            p[0] = (float)ACR_GX(lift->centre[0]);
            p[1] = -(float)lift->yb;
            p[2] = (float)lift->centre[2];
            return CUE_LIFT_BLAST;
        }
    }
    return CUE_NONE;
}
#endif
