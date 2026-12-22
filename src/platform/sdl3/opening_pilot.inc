/* Eliminate Fugitive. Navigate in world space with camera-relative stick
 * input. The only outputs of this pilot are ordinary controls. */
typedef struct opening_route {
    int generator, left, right, garage;
    int broken, unlocked, reached;
} opening_route;

static int opening_start(const acr_gen1_gimmicks *g, opening_route *r) {
    r->generator=acr_gen1_breakable_find(g,285);
    r->left=acr_gen1_door_find(g,153);
    r->right=acr_gen1_door_find(g,154);
    r->garage=acr_gen1_door_find(g,290);
    return r->generator>=0 && r->left>=0 && r->right>=0 && r->garage>=0 &&
           g->breakable[r->generator].hp==3000 && !g->door[r->garage].state &&
           g->door[r->left].radio==159 && g->door[r->right].radio==159;
}

static void opening_observe(const acr_gen1_gimmicks *g, opening_route *r, int step) {
    if (!r->broken && !g->breakable[r->generator].hp) r->broken=step;
    if (!r->unlocked && !g->door[r->left].radio && !g->door[r->right].radio) r->unlocked=step;
    if (!r->reached && g->door[r->garage].state==1) r->reached=step;
}

static int opening_evidence(const acr_gen1_battle *b, const opening_route *r) {
    int live=0;
    for (int i=0;i<b->units;++i)
        if (b->unit[i].record>=6 && b->unit[i].active && b->unit[i].ap>0) ++live;
    int win=factory_event(b,"win");
    SDL_Log("Opening: generator %d, unlocked %d, garage %d (steps), win tick %d, live MTs %d",
            r->broken,r->unlocked,r->reached,win,live);
    return r->broken && r->broken<=r->unlocked && r->unlocked<r->reached && win>=0 &&
           b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0 && live>0;
}

static void walk_to(const acr_gen1_fighter *f, int dx, int dz, acr_gen1_input *pad) {
    int sn=acr_gen1_sin(f->look_yaw), cs=acr_gen1_cos(f->look_yaw);
    int lx=dx*cs-dz*sn, ly=dx*sn+dz*cs;
    int len=SDL_max(SDL_abs(lx),SDL_abs(ly));
    if (len<40*4096) return;
    pad->move=(ly>0)-(ly<0);
    pad->strafe=(lx>0)-(lx<0);
    pad->stick_lx=(int8_t)((int64_t)lx*127/len);
    pad->stick_ly=(int8_t)((int64_t)ly*127/len);
}
static void opening_input(const acr_gen1_battle *b,int *wp,acr_gen1_input *pad,acr_gen1_actions *act,int generator) {
    enum { GENERATOR=14 };
    static const int path[][2]={
        {-22500,12500},{-17500,7500},{-17500,0},{-22500,-5000},{-22500,-12500},
        {-15000,-20000},{-7500,-20000},{-5000,-17500},{-5000,-15000},{0,-10000},
        {0,-5000},{5000,0},{5000,10000},{0,15000},{-2500,16000},
        {0,15000},{5000,10000},{5000,0},{0,-5000},{0,-10000},{2500,-12500},
        {2500,-17500},{5000,-20000},{20000,-20000},{22500,-17500},{22500,-10000},
        {15000,-2500},{15000,7500},{12500,10000},{12500,12500},{22500,22500},{22500,24500}
    };
    const acr_gen1_fighter *f=&b->f[0];
    SDL_zero(*pad);
    SDL_zero(*act);
    int x=f->ac.x/64,z=f->ac.z/64,dx=path[*wp][0]-x,dz=path[*wp][1]-z;
    /* Drop target lock and manually aim down +Z at the control device. */
    int tolerance=*wp==GENERATOR ? 120 : 350;
    int arrived=SDL_abs(dx)<tolerance && SDL_abs(dz)<tolerance;
    if (*wp==GENERATOR && arrived && b->gim.breakable[generator].hp) {
        if (f->hard_lock) {
            act->hard_lock=1;
            return;
        }
        int delta=((2048-f->look_yaw)&4095)-2048;
        if (SDL_abs(delta)>46) pad->turn=(delta>0)?1:-1;
        if (SDL_abs(((2048-f->ac.yaw)&4095)-2048)<100) act->fire=1;
        return;
    }
    if (arrived && *wp+1<(int)SDL_arraysize(path)) ++*wp;
    walk_to(f,dx,dz,pad);
    pad->cruise=1;
    pad->quick=(!f->ac.quick_ticks && !f->ac.quick_cool && f->ac.energy>12000 && (SDL_abs(dx)>1100 || SDL_abs(dz)>1100));
    int t=acr_gen1_battle_target_any(b,0);
    int engage=0;
    if (t>=ACR_GEN1_UNIT(0)){
        const acr_gen1_unit *u=&b->unit[t-ACR_GEN1_UNIT(0)];
        int a=u->x/64-x,c=u->z/64-z;
        engage=a*a+c*c<2700*2700 && u->record>=6;
    }
    act->hard_lock=(engage!=!!f->hard_lock);
    act->fire=act->require_gun_lock=engage;
    /* Reserve rifle rounds for the generator. */
    if (*wp<=GENERATOR && f->ammo[0]<35)act->fire=0;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0?1:-1;
}

/* Close on the nearest hovercraft. Fire only on a locked target in
 * range. Against Regulon keep closing for blade attacks. */
static void meteor_input(const acr_gen1_battle *b,acr_gen1_input *pad,acr_gen1_actions *act) {
    const acr_gen1_fighter *f=&b->f[0];
    SDL_zero(*pad);
    SDL_zero(*act);
    int dx=0,dz=0;
    int64_t nearest=INT64_MAX;
    int x=f->ac.x/64,z=f->ac.z/64;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (!u->active || u->ap<=0) continue;
        int a=u->x/64-x,c=u->z/64-z;
        int64_t d=(int64_t)a*a+(int64_t)c*c;
        if (d<nearest) {
            dx=a; dz=c; nearest=d;
        }
    }
    if (!dx && !dz) return;
    if (nearest>600*600) {
        walk_to(f,dx,dz,pad);
        pad->cruise=1;
        if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0?1:-1;
    }
    act->hard_lock=!f->hard_lock;
    int t=acr_gen1_battle_target_any(b,0);
    if (t>=ACR_GEN1_UNIT(0)) {
        const acr_gen1_unit *u=&b->unit[t-ACR_GEN1_UNIT(0)];
        int a=u->x/64-x,c=u->z/64-z;
        int64_t distance2=(int64_t)a*a+(int64_t)c*c;
        int regulon=u->record==4;
        if (regulon) {
            SDL_zero(*pad);
            walk_to(f,a,c,pad);
            pad->cruise=1;
        }
        /* Conserve ammunition against lateral hover movement at 60 Hz. */
        int range=regulon ? 2000 : b->step_rate==60 ? 2800 : 3000;
        int reach=regulon ? 1100 : 600;
        act->blade=distance2<reach*reach;
        act->track=1;
        act->fire=act->require_gun_lock=distance2<range*range;
    }
    /* Turn back inside the warning band. Do not lunge after a hover
     * crossing the mission boundary, even while locked on. */
    const int32_t pos[]={ACR_GX(x),f->ac.y/64,z};
    if ((acr_gen1_mspec_area_bits(b,pos)&7)==5) {
        SDL_zero(*pad);
        walk_to(f,-x,-z,pad);
        pad->cruise=1;
        act->blade=0;
    }
}

static int meteor_evidence(const acr_gen1_battle *b, unsigned seen) {
    int crater=factory_event(b,"crater"), down=factory_event(b,"units_down");
    int boss=factory_event(b,"regulon"), win=factory_event(b,"win"), end=factory_event(b,"end");
    SDL_Log("Meteorite: deployed %x, crater %d, units down %d, Regulon %d, win %d, end %d",
            seen,crater,down,boss,win,end);
    return seen==0x3f && b->eacs==1 && crater>=0 && crater<down && down<boss &&
           boss<win && win<end && b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}

/* Retrieve Secret Files. Follow the underground passage via the side
 * lane, use the two doors, then rise through the shaft to the lift. */
static void files_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                        acr_gen1_actions *act) {
    enum { WEST_DOOR=5, SHAFT=8, PURSUIT=9 };
    static const int path[][2]={
        {19125,-3438},{11625,-3438},{11625,-10938},{16625,-10938},{16625,-18438},
        {7590,-18438},{7590,-3450},{8125,-3450},{8125,5700}
    };
    const acr_gen1_fighter *f=&b->f[0];
    const int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (factory_event(b,"chase")>=0) {
        /* Let energy recover on the moving platform before committing. */
        if (y>0) {
            if (f->ac.energy>40000 || (y<2300 && f->ac.energy>28000) || *wp==PURSUIT) {
                *wp=PURSUIT;
                pad->boost=pad->cruise=1;
            }
            return;
        }
        *wp=PURSUIT;
        for (int i=0;i<b->units;++i) {
            const acr_gen1_unit *u=&b->unit[i];
            if (u->record!=5) continue;
            int dx=u->x/64-x, dz=u->z/64-z;
            walk_to(f,dx,dz,pad);
            pad->cruise=1;
            if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0?1:-1;
            act->switch_target=f->target!=ACR_GEN1_UNIT(i);
            act->hard_lock=!f->hard_lock;
            /* Keep tracking while cycling past escorts. */
            act->track=1;
            act->fire=act->require_gun_lock=!act->switch_target;
            act->blade=(int64_t)dx*dx+(int64_t)dz*dz<800*800;
            break;
        }
        return;
    }
    int dx=path[*wp][0]-x, dz=path[*wp][1]-z;
    if (SDL_abs(dx)<170 && SDL_abs(dz)<170 && *wp<SHAFT) ++*wp;
    walk_to(f,dx,dz,pad);
    pad->cruise=1;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0?1:-1;
    if (*wp==SHAFT && z>3600) {
        if (y>0) {
            SDL_zero(*pad);
            walk_to(f,8125-x-f->ac.vx/16,5650-z-f->ac.vz/16,pad);
            pad->cruise=pad->boost=y<2450 || f->ac.energy>24000;
        } else {
            pad->boost=y> -350;
            act->hard_lock=!f->hard_lock;
            pad->turn=0;
        }
    }
    act->blade=(*wp==WEST_DOOR && SDL_abs(x-10000)<600) ||
               (*wp==SHAFT && SDL_abs(z-3062)<600);
    act->fire=act->require_gun_lock=1;
}

static int files_evidence(const acr_gen1_battle *b, unsigned seen) {
    int parked=factory_event(b,"car_parked"), chase=factory_event(b,"chase");
    int win=factory_event(b,"win"), escape=factory_event(b,"escape");
    SDL_Log("Files: parked %d, chase %d, win %d, escape %d",parked,chase,win,escape);
    if (!(seen&2) || parked!=0 || chase<=parked || win<=chase || escape>=0) return 0;
    for (int i=0;i<b->units;++i)
        if (b->unit[i].record==5 && b->unit[i].ap<=0)
            return b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
    return 0;
}
