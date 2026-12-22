/* Diagnostic pilot for the stock solo Factory pair. Only pad and action
 * outputs reach the simulation. Coordinates use the default world mirror. */
#include "demo_combat_geometry.h"
#include "acr_gen1_arena.h"

typedef struct factory_report {
    int32_t ap, maximum, ammo_cost;
    int evade, start_only, let_car_escape;
    acr_gen1_arena *ladder;
} factory_report;

static const int factory_parts[SLOT_COUNT] = {0,2,5,2,0,16,255,255,8,2,6};

static int factory_fit(const char *root, acr_gen1_hangar *h) {
    static acr_gen1_catalog cat;
    if (!demo_catalog(root,&cat,NULL)) return 0;
    M.cat=&cat;
    for (int k=0;k<SLOT_COUNT;++k) h->fitted[k]=(uint8_t)factory_parts[k];
    const unsigned options[] = {3,7,8};
    for (unsigned i=0;i<SDL_arraysize(options);++i) {
        const unsigned bit=options[i];
        h->owned[ACR_GEN1_CAT_OPTION][bit]=1;
        if (acr_gen1_garage_option(h,&cat,bit,1)!=ACR_GEN1_OK) return 0;
    }
    acr_gen1_fit_build fit;
    acr_gen1_garage_build(h,&cat,&fit);
    return !acr_gen1_fit_repair(&fit,ACR_GEN1_SLOT_COUNT) && !acr_gen1_fit_check(&fit,NULL);
}

static int check_equip(const char *root, demo_ac *d, acr_gen1_fighter *f,
                       const int *parts, uint16_t options) {
    char err[256]={0};
    if (!demo_load_options(root,parts,options,d,err,sizeof err)) {
        SDL_Log("Diagnostic loadout failed: %s",err);
        return 0;
    }
    demo_model model={0};
    if (!demo_model_load(root,d->model,parts,NULL,&model)) return 0;
    if (demo_core_single_booster(d->names[SLOT_CORE])) demo_model_single_booster(&model);
    demo_weapon_muzzles(&model,d);
    f->modern=1;
    f->legs=parts[SLOT_LEGS]>=27 ? ACR_GEN1_LEGS_TRACKS :
            parts[SLOT_LEGS]>=21 ? ACR_GEN1_LEGS_FOUR : ACR_GEN1_LEGS_TWO;
    d->def.cruise_pct=f->legs==ACR_GEN1_LEGS_TWO ? ACR_GEN1_CRUISE_PCT : ACR_GEN1_CRUISE_HEAVY_PCT;
    f->ap=f->ap_max=d->ap;
    f->shell_factor=d->shell_factor; f->energy_factor=d->energy_factor;
    f->last_missile=-1; f->stealth=d->stealth; f->noise_canceler=d->noise_canceler;
    f->weapons=(uint8_t)d->weapons;
    for (int j=0;j<d->weapons;++j) {
        f->weapon[j]=d->weapon[j];
        f->ammo[j]=d->weapon[j].ammo;
    }
    demo_fighter_tubes(&model,f);
    demo_fighter_intercept(&model,f);
    demo_fighter_blade(&model,f);
    demo_model_free(&model);
    return f->weapons && f->weapon[0].muzzle_ok;
}

static int factory_equip(const char *root, demo_ac *d, acr_gen1_fighter *f) {
    return check_equip(root,d,f,factory_parts,M.h->options);
}

static int factory_event(const acr_gen1_battle *b, const char *id) {
    const acr_gen1_mission *m=&b->mission;
    for (int i=0;i<m->spec->events;++i)
        if ((m->run.fired & (1u<<i)) && !SDL_strcmp(m->spec->ev[i].id,id))
            return (int)m->run.fired_at[i];
    return -1;
}

enum { SHAFT_ENTRY, SHAFT_CENTRE, SHAFT_EXIT, CORE, OUTER_LIFT, HALL, ALIGN_EXIT, INNER_LIFT };

static void factory_input(const acr_gen1_battle *b, int *waypoint, int *engaged,
                          acr_gen1_input *pad, acr_gen1_actions *act) {
    static const int route[][2]={
        {2500,-4250},{0,-3500},{-5625,-3125},{-5625,2500},
        {-5625,11875},{-5625,24600},{-5625,22375},{0,22375}
    };
    const acr_gen1_fighter *f=&b->f[0];
    const int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    int w=*waypoint;
    int dx=route[w][0]-x, dz=route[w][1]-z;
    SDL_zero(*pad);
    SDL_zero(*act);
    /* Hold the open centre during ascent. Lead drift by four ticks so
     * the AC clears the projecting ledges before crossing to the exit. */
    if (w==SHAFT_EXIT && y> -8200) {
        dx=-x-f->ac.vx/16;
        dz=-3500-z-f->ac.vz/16;
    }
    if (w<HALL && (w!=SHAFT_EXIT || x< -5000) && SDL_abs(dx)<100 && SDL_abs(dz)<100) ++w;
    if (w==HALL && z>=22000) *engaged=1;
    if (*engaged && factory_event(b,"acs_down")>=0) {
        *engaged=0;
        w=ALIGN_EXIT;
        dx=route[w][0]-x;
        dz=route[w][1]-z;
    }
    if (w==ALIGN_EXIT && SDL_abs(dz)<75) w=INNER_LIFT;
    *waypoint=w;
    if (*engaged) {
        if (!f->locked) pad->strafe=1;
        act->hard_lock=!f->hard_lock;
        act->fire=act->require_gun_lock=1;
    } else if (w>=ALIGN_EXIT) {
        /* After hard lock the camera no longer faces world +Z. */
        const int sn=acr_gen1_sin(f->look_yaw), cs=acr_gen1_cos(f->look_yaw);
        const int lx=dx*cs-dz*sn, ly=dx*sn+dz*cs;
        const int len=SDL_max(SDL_abs(lx),SDL_abs(ly));
        if (len>45*4096) {
            pad->move=(ly>0)-(ly<0);
            pad->strafe=(lx>0)-(lx<0);
            pad->stick_lx=(int8_t)((int64_t)lx*127/len);
            pad->stick_ly=(int8_t)((int64_t)ly*127/len);
        }
    } else {
        pad->move=(dz>50)-(dz< -50);
        pad->strafe=(dx>50)-(dx< -50);
        pad->cruise=pad->boost=w==SHAFT_EXIT && y> -8300;
    }
}

static int factory_evidence(const acr_gen1_battle *b, int map, unsigned deployed) {
    static const char *const factory[]={"core_zone","door68","acs_down","open_92_93","lift96","win"};
    static const char *const finale[]={"descent","cut0","cut1","cut2","lift_down","lift_blown",
                                      "cut3","radio_ready","intro","boss_down","fade","win"};
    const char *const *events=map==18 ? factory : finale;
    const int count=map==18 ? SDL_arraysize(factory) : SDL_arraysize(finale);
    int previous=-1;
    for (int i=0;i<count;++i) {
        const int tick=factory_event(b,events[i]);
        SDL_Log("map %d event %s tick %d",map,events[i],tick);
        if (tick<0 || tick<previous) return 0;
        previous=tick;
    }
    if (map==19) {
        const int blown=factory_event(b,"lift_blown"), down=factory_event(b,"boss_down");
        if (factory_event(b,"descent")!=0 || factory_event(b,"cut0")!=120 ||
            factory_event(b,"cut1")!=180 || factory_event(b,"cut2")!=340 ||
            blown-factory_event(b,"lift_down")!=30 || factory_event(b,"cut3")-blown!=120 ||
            factory_event(b,"intro")-factory_event(b,"radio_ready")!=20 ||
            factory_event(b,"fade")-down!=32 || factory_event(b,"win")-down!=72) return 0;
    }
    unsigned defeated=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if ((u->record==4 || u->record==5) && u->ap<=0) defeated|=1u<<(u->record-4);
    }
    const unsigned required=map==18 ? 3u : 1u;
    return (deployed & defeated & required)==required &&
           b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0 &&
           b->f[0].ammo[0]<b->f[0].weapon[0].ammo;
}
