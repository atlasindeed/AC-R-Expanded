/* Cavern Invasion. All height checks use the game's downward-positive Y.
 * Repeated waypoints centre the pilot for a vertical shaft transition. */
static void cavern_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                         acr_gen1_actions *act) {
    enum { CLIMB=2, DROP=6, FIGHT=8, LEAVE=9, RETURN_CLIMB=11, RETURN_DROP=15, EVAC=16 };
    static const int path[][2]={
        {-3750,-8750},{-3750,-1250},{-3750,-1250},{3750,-1250},{3750,3750},
        {6250,3750},{6250,3750},{11000,3750},{11000,-2000},{11000,3700},
        {6250,3750},{6250,3750},{3750,3750},{3750,-1250},{-3750,-1250},
        {-3750,-1250},{-3750,-8300}
    };
    const acr_gen1_fighter *f=&b->f[0];
    const int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    const int dx=path[*wp][0]-x, dz=path[*wp][1]-z;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (*wp==FIGHT && y>600) {
        for (int i=0;i<b->units;++i) {
            const acr_gen1_unit *u=&b->unit[i];
            if (u->record!=4) continue;
            if (u->ap<=0) {
                *wp=LEAVE;
                return;
            }
            int a=u->x/64-x, c=u->z/64-z;
            walk_to(f,a,c,pad);
            pad->cruise=1;
            if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
            act->hard_lock=(f->target==ACR_GEN1_UNIT(i))!=!!f->hard_lock;
            act->track=1;
            act->fire=act->require_gun_lock=1;
            act->blade=(int64_t)a*a+(int64_t)c*c<550*550;
            return;
        }
        return;
    }
    if (*wp==LEAVE && y> -870) {
        /* Move clear of the lip before spending energy on the ascent. */
        if (y>4500 && (SDL_abs(x-12500)>1300 || z> -500)) {
            walk_to(f,12500-x,-2000-z,pad);
            pad->cruise=1;
            return;
        }
        if (y<900) walk_to(f,11000-x,1850-z,pad);
        pad->boost=pad->cruise=1;
        return;
    }
    if ((*wp==CLIMB && y> -6100) || (*wp==RETURN_CLIMB && y> -5300)) {
        if (*wp==RETURN_CLIMB && y> -1650 && f->ac.energy<34000) return;
        walk_to(f,dx-f->ac.vx/16,dz-f->ac.vz/16,pad);
        pad->cruise=pad->boost=1;
        return;
    }
    if ((*wp==DROP && y< -1800) || (*wp==RETURN_DROP && y< -1300)) return;
    if (SDL_abs(dx)<150 && SDL_abs(dz)<150 && *wp!=FIGHT && *wp<EVAC) ++*wp;
    walk_to(f,dx,dz,pad);
    pad->cruise=1;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
}

static int cavern_evidence(const acr_gen1_battle *b, unsigned seen) {
    int zone=factory_event(b,"zone_radio"), down=factory_event(b,"ek_down");
    int line=factory_event(b,"ek_line"), win=factory_event(b,"win");
    SDL_Log("Cavern ticks: zone %d, Evil Kiss down %d, radio %d, evacuation %d",zone,down,line,win);
    if (!(seen&1) || zone<0 || down<=zone || line!=down+19 || win<=line) return 0;
    for (int i=0;i<b->units;++i)
        if (b->unit[i].record==4 && b->unit[i].ap<=0)
            return b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
    return 0;
}
