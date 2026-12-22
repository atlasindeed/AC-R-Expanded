/* Destroy Berserk MTs. Observe lock circuits, production shutdown and
 * individual deployments without writing to the simulation. */
typedef struct berserk_route {
    int floor, west, east, first, last, line;
    int dropped, west_open, east_open, crossed, entered, stopped;
    unsigned respawning, disabled;
    int reenabled;
    uint64_t deployed;
} berserk_route;

static int berserk_start(const acr_gen1_gimmicks *g, berserk_route *r) {
    r->floor=acr_gen1_breakable_find(g,18);
    r->west=acr_gen1_breakable_find(g,69);
    r->east=acr_gen1_breakable_find(g,70);
    r->line=acr_gen1_breakable_find(g,143);
    r->first=acr_gen1_door_find(g,72);
    r->last=acr_gen1_door_find(g,141);
    return r->floor>=0 && r->west>=0 && r->east>=0 && r->line>=0 &&
           r->first>=0 && r->last>=0 && g->breakable[r->floor].hp==500 && g->breakable[r->line].hp==3000 &&
           g->breakable[r->west].hp==2000 && g->breakable[r->east].hp==2000 &&
           g->door[r->first].radio==159 && g->door[r->last].radio==159;
}

static void berserk_observe(const acr_gen1_battle *b, berserk_route *r, int step) {
    const acr_gen1_gimmicks *g=&b->gim;
    const acr_gen1_ac *ac=&b->f[0].ac;
    if (!r->dropped && !g->breakable[r->floor].hp && ac->y/64>1500) r->dropped=step;
    if (!r->west_open && !g->breakable[r->west].hp && !g->door[r->last].radio &&
        g->door[r->first].radio==159) r->west_open=step;
    if (!r->east_open && !g->breakable[r->east].hp && !g->door[r->first].radio) r->east_open=step;
    if (!r->crossed && ac->z/64>0 && ac->y/64>1500) r->crossed=step;
    if (!r->entered && ac->x/64> -5900 && ac->z/64>19900 && ac->y/64<1000) r->entered=step;
    if (!r->stopped && !g->breakable[r->line].hp) r->stopped=step;
    unsigned enabled=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->active && u->ap>0 && u->record>=4 && u->record<=52)
            r->deployed|=UINT64_C(1)<<u->record;
        if (u->record>=9 && u->record<=12 && (u->pflags & ACR_GEN1_RECORD_RESPAWN))
            enabled|=1u<<(u->record-9);
    }
    if (!r->stopped) r->respawning=enabled;
    if (factory_event(b,"line_stopped")>=0) {
        if (enabled) r->reenabled=1;
        else r->disabled=r->respawning;
    }
}

static int berserk_evidence(const acr_gen1_battle *b, const berserk_route *r) {
    SDL_Log("Berserk steps: drop %d, lock 69 %d, lock 70 %d, crossed 72 %d",
            r->dropped,r->west_open,r->east_open,r->crossed);
    const int stop=factory_event(b,"line_stopped"), radio=factory_event(b,"line_said");
    const int down=factory_event(b,"all_down"), win=factory_event(b,"win");
    int defeated=0;
    uint64_t remaining=r->deployed;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->record<4 || u->record>52 || u->ap>0 || (u->pflags & ACR_GEN1_RECORD_RESPAWN)) continue;
        const uint64_t bit=UINT64_C(1)<<u->record;
        if (remaining & bit) ++defeated;
        remaining&=~bit;
    }
    SDL_Log("Berserk: entered 141 step %d, broke 143 step %d, respawn mask %x, defeated %d",
            r->entered,r->stopped,r->respawning,defeated);
    SDL_Log("Berserk ticks: stop %d, radio %d, all down %d, win %d",stop,radio,down,win);
    return r->dropped && r->dropped<r->west_open && r->west_open<r->east_open &&
           r->east_open<r->crossed && r->crossed<r->entered && r->entered<r->stopped &&
           r->disabled==15 && !r->reenabled && (b->mission.run.points_gone[0] & (1u<<3)) &&
           defeated==31 && b->units==31 && stop>=0 && radio==stop+39 && down>radio &&
           win==down+29 && b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}

/* Chase only targets in the current room. Other floors overlap in X/Z.
 * Each sweep ends when no live target remains within reach of this route. */
enum berserk_waypoint {
    LINE_ROOM=23, LINE_EXIT=24, RAMP_RETURN=25, LOWER_ROOM=31,
    EAST_TUNNEL=41, EAST_ROOM=44, WEST_RETURN=54, GATE_RETURN=55,
    ENTRY_HALL=56, LOWER_BAY=58, ASCEND=59, UPPER_BAY=60
};

static int berserk_target(const acr_gen1_unit *u, int waypoint) {
    const int x=u->x/64, y=u->y/64, z=u->z/64;
    if (!u->active || u->ap<=0) return 0;
    switch (waypoint) {
    case LOWER_ROOM: return y>=4800 && y<=5000;
    case EAST_TUNNEL: return y>=2650 && y<=3000;
    case EAST_ROOM: return y>=2000 && y<=2200 && (u->record>=31 || u->record==7);
    case WEST_RETURN: return y>=2000 && y<=2200 && x<= -1250 && z>=2500;
    case GATE_RETURN: return y>=2000 && y<=2200 && z>= -1320 && z<=2000;
    case ENTRY_HALL: return y>=2000 && y<=2200 && z<=0;
    case LOWER_BAY: return y>=2350 && y<=2600;
    case UPPER_BAY: return y>= -100 && y<=100;
    default: return 0;
    }
}

static int berserk_hunt(const acr_gen1_battle *b, int waypoint,
                        acr_gen1_input *pad, acr_gen1_actions *act) {
    const acr_gen1_fighter *f=&b->f[0];
    int dx=0,dz=0,dist=100000000;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (!berserk_target(u,waypoint)) continue;
        int a=(u->x-f->ac.x)/64,c=(u->z-f->ac.z)/64;
        if (SDL_abs(a)>9000 || SDL_abs(c)>9000) continue;
        if (a*a+c*c<dist) {
            dx=a;
            dz=c;
            dist=a*a+c*c;
        }
    }
    if (dist==100000000) return 0;
    walk_to(f,dx,dz,pad);
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    int sn=acr_gen1_sin(f->ac.yaw), cs=acr_gen1_cos(f->ac.yaw);
    act->blade=dist<500*500 && dx*sn+dz*cs>SDL_abs(dx*cs-dz*sn);
    return 1;
}

static void berserk_input(const acr_gen1_battle *b, const berserk_route *r, int *wp,
                          acr_gen1_input *pad, acr_gen1_actions *act) {
    enum { DROP=4, EXIT=5, WEST=8, EAST=13, GATE=17 };
    static const int path[][2]={
        {938,-7500},{938,-6200},{938,-5500},{0,-5570},{0,-4750},{0,-2500},
        {-3370,-2500},{-3370,-5000},{-5200,-5000},{-3400,-5000},{-3400,-2500},
        {3400,-2500},{3400,-5000},{5250,-5000},{3400,-5000},{3400,-2500},
        {0,-2500},{0,500},{0,3250},{-3850,3250},{-3875,9700},{-7125,9750},{-7125,20350},{-5100,20350},
        {-7125,20350},{-7125,9750},{-3875,9750},{-3875,5600},{-3875,3250},{0,3250},
        /* Lower room, east tunnel and east room. */
        {0,22500},{0,26000},{0,3250},{3860,3250},{3875,9550},{5875,9750},
        {5875,11100},{5875,12874},{5875,18600},{4000,18600},{5875,18600},
        {5875,12874},{7875,12874},{7875,7600},{5440,6000},{7875,7600},
        {7875,12874},{5875,12874},{5875,11100},{5875,9750},{3875,9550},
        /* Sweep back through the entrance and climb to the upper bay. */
        {3875,3250},{0,3250},{-3300,3250},{0,3250},{0,-2500},{-2200,-2500},
        {0,-2500},{0,-4750},{0,-4750},{0,-5000}
    };
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    int dx=path[*wp][0]-x, dz=path[*wp][1]-z;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (*wp>GATE) {
        if (*wp==ASCEND && y> -300) {
            /* Correct drift so the AC clears the rim of the broken floor. */
            walk_to(f,-x-f->ac.vx/16,-4750-z-f->ac.vz/16,pad);
            pad->boost=pad->cruise=1;
            return;
        }
        if ((*wp!=GATE_RETURN || z<100) && (*wp!=LOWER_BAY || y>2300) &&
            berserk_hunt(b,*wp,pad,act)) return;
        if (*wp==LINE_ROOM && !b->gim.breakable[r->line].hp) { ++*wp; return; }
        if (*wp==LINE_ROOM && SDL_abs(dx)<140) {
            int d=((1024-f->look_yaw+2048)&4095)-2048;
            if (SDL_abs(d)>47) pad->turn=d>0 ? 1 : -1;
            else act->fire=1;
            return;
        }
        int w=*wp;
        if (SDL_abs(dx)<(w==LINE_EXIT?45:100) && SDL_abs(dz)<100 &&
            w!=LINE_ROOM && (w!=LOWER_BAY || y>2300) && w+1<(int)SDL_arraysize(path)) ++*wp;
        walk_to(f,dx,dz,pad);
        if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
        int door=-1,aim=0,dist=0;
        switch (*wp) {
        case 19: door=90; aim=3072; dist=x+1438; if (x> -1750) walk_to(f,-1750-x,3250-z,pad); break;
        case 22: door=137; dist=z-19687; break;
        case LINE_ROOM: door=141; aim=1024; dist=x+6063; break;
        case LINE_EXIT: door=141; aim=3072; dist=x+6063; break;
        case RAMP_RETURN: if (z>19600) walk_to(f,-7125-x,19200-z,pad); door=137; aim=2048; dist=z-19687; break;
        case 29: door=90; aim=1024; dist=x+1438; break;
        case 33: door=88; aim=1024; dist=x-1438; break;
        case 43: door=115; aim=2048; dist=z-9186; break;
        case 46: door=115; dist=z-9186; break;
        case 52: door=88; aim=3072; dist=x-1438; break;
        case 53: door=90; aim=3072; dist=x+1438; break;
        case WEST_RETURN: door=90; aim=1024; dist=x+1438; break;
        case GATE_RETURN: door=72; aim=2048; dist=z+1375; break;
        }
        if (door>=0) {
            int d=((aim-f->look_yaw+2048)&4095)-2048;
            pad->turn=SDL_abs(d)>47?(d>0?1:-1):0;
            int index=acr_gen1_door_find(&b->gim,door);
            act->blade=SDL_abs(dist)<(door==141?550:440) && !pad->turn && index>=0 && !b->gim.door[index].state;
        }
        if (*wp>=RAMP_RETURN) {
            for (int i=0;i<b->units;i++) {
                const acr_gen1_unit *u=&b->unit[i];
                if (!u->active || u->ap<=0 || SDL_abs(u->y/64-y)>220)continue;
                int a=u->x/64-x,c=u->z/64-z;
                if (SDL_abs(a)>500 || SDL_abs(c)>500) continue;
                int sn=acr_gen1_sin(f->ac.yaw),cs=acr_gen1_cos(f->ac.yaw);
                if (a*sn+c*cs>SDL_abs(a*cs-c*sn)) act->blade=1;
            }
        }
        return;
    }
    if (*wp==GATE && z>225) ++*wp;
    /* Face the control box and fire manually until it breaks. */
    if ((*wp==WEST || *wp==EAST) && SDL_abs(dx)<150 && SDL_abs(dz)<150 &&
        b->gim.breakable[*wp==WEST ? r->west : r->east].hp) {
        int aim=*wp==WEST ? 3072 : 2048;
        int delta=((aim-f->look_yaw+2048)&4095)-2048;
        if (SDL_abs(delta)>47) pad->turn=delta>0 ? 1 : -1;
        else act->fire=1;
        return;
    }
    if (SDL_abs(dx)<145 && SDL_abs(dz)<145 && *wp<GATE && (*wp!=DROP || y>1500)) ++*wp;
    walk_to(f,dx,dz,pad);
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    act->fire=act->require_gun_lock=1;
    /* Clear the raised rim and then climb out of the lower bay. */
    if ((*wp==DROP && y> -275 && y<=0 && z< -5150) ||
        (*wp==EXIT && z< -3200 && y>1930)) pad->boost=pad->cruise=1;
    if (*wp==EXIT && y<2210) act->require_gun_lock=0;
    /* On the return leg, face each manual door before using it. */
    int returning=*wp==WEST+1 || *wp==EAST+1;
    int facing=*wp==WEST+1 ? 1024 : 3072;
    act->blade=(*wp==GATE && z< -1350) ||
               (SDL_abs(SDL_abs(x)-4500)<550 && (!returning || SDL_abs(f->look_yaw-facing)<150));
}
