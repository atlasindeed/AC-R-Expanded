/* Destroy Cannon. Spiral down the tower. Odd waypoints take the pilot
 * off each ledge before turning in toward the next charge controller. */
static void cannon_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                         acr_gen1_actions *act, int step) {
    static const int path[][3]={
        {-1500,-7250,0},{-1600,-4875,1600},{0,-4875,1500},
        {1600,-2500,1600},{1500,-2500,0},{1600,-125,-1600},{0,-125,-1500}
    };
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (*wp>=7) {
        for (int i=0;i<b->units;++i) {
            const acr_gen1_unit *u=&b->unit[i];
            if (u->record!=5 || !u->active || u->ap<=0) continue;
            int dx=u->x/64-x, dz=u->z/64-z;
            walk_to(f,dx,dz,pad);
            pad->cruise=1;
            if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
            act->track=1;
            act->hard_lock=(f->target==ACR_GEN1_UNIT(i))!=!!f->hard_lock;
            act->fire=act->require_gun_lock=1;
            act->blade=(int64_t)dx*dx+(int64_t)dz*dz<550*550;
            return;
        }
        return;
    }
    int dx=path[*wp][0]-x, dz=path[*wp][2]-z;
    walk_to(f,dx-f->ac.vx/20,dz-f->ac.vz/20,pad);
    pad->cruise=1;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    if (*wp%2) {
        if (y>path[*wp][1]-2100) ++*wp;
    } else {
        if (dx*dx+dz*dz<300*300 && SDL_abs(y-path[*wp][1])<350) act->blade=step%2;
        if (b->mission.run.points_gone[0] & (1u<<(11-*wp/2))) ++*wp;
    }
}

static int cannon_evidence(const acr_gen1_battle *b, unsigned seen) {
    int clock=factory_event(b,"clock"), armed=factory_event(b,"bombs_4");
    int arrival=factory_event(b,"arrival"), down=factory_event(b,"down"), win=factory_event(b,"win");
    SDL_Log("Cannon ticks: clock %d, four charges %d, arrival %d, Toll-Keeper down %d, win %d",
            clock,armed,arrival,down,win);
    return (seen&2) && (b->mission.run.points_gone[0]&0xf00)==0xf00 &&
           clock>=0 && armed>clock && arrival==armed+360 && down>arrival && win==down+219 &&
           factory_event(b,"cannon")<0 && factory_event(b,"failed")<0 &&
           b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}
