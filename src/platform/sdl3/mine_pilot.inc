/* Enter Abandoned Mine. Coordinates in stage units, positive Y down.
 * Brake into each shaft and reserve boost for the two ascending ledges. */
static void mine_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                       acr_gen1_actions *act, int step) {
    static const int path[][2]={
        {-1750,-21700},{6100,-17900},{-950,-8700},{4400,-6500},
        {-3850,13700},{-400,11400},{2900,7500},{6100,15900},
        {-7100,19800},{2600,28000}
    };
    enum { SHAFT=9, CONTAINER=10 };
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (*wp==SHAFT && y>21400) {
        for (int k=0;k<b->units;++k) {
            const acr_gen1_unit *u=b->unit+k;
            if (u->record!=4) continue;
            if (u->ap<=0) {
                *wp=CONTAINER;
                return;
            }
            int dx=u->x/64-x, dz=u->z/64-z;
            walk_to(f,dx,dz,pad);
            pad->cruise=1;
            if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
            act->track=1;
            act->hard_lock=(f->target==ACR_GEN1_UNIT(k))!=!!f->hard_lock;
            act->fire=act->require_gun_lock=1;
            act->blade=dx*dx+dz*dz<350*350;
            return;
        }
    }
    if (*wp==CONTAINER) {
        /* Align before entering the narrow passage. Tap use for door 169
         * and again facing the container beyond it. */
        act->blade=step%2;
        if (x< -5820) {
            int d=((3072-f->look_yaw+2048)&4095)-2048;
            if (SDL_abs(d)>47) pad->turn=d>0 ? 1 : -1;
            return;
        }
        int target=x> -1344 && SDL_abs(z+2293)>90 ? -1150 : -6120;
        walk_to(f,target-x,-2293-z-f->ac.vz/16,pad);
        pad->cruise=1;
    } else {
        int dx=path[*wp][0]-x;
        walk_to(f,dx-f->ac.vx/16,-z-f->ac.vz/16,pad);
        pad->cruise=!((*wp==4 && y> -4000) || (*wp==7 && y>8500));
        pad->boost=(*wp==8 && y>16000) || (*wp==SHAFT && x< -6300 && y>19860) ||
                   (*wp==5 && (y>13730 || (x> -950 && y>11200))) ||
                   (*wp==6 && x>2350 && y>7900);
        act->fire=act->require_gun_lock=1;
        if ((*wp==3 && y> -6800) ||
            (*wp<SHAFT && SDL_abs(dx)<230 && SDL_abs(path[*wp][1]-y)<240)) ++*wp;
    }
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
}

static int mine_evidence(const acr_gen1_battle *b, unsigned seen) {
    int zone=factory_event(b,"wolf_zone"), down=factory_event(b,"wolf_down");
    int door=factory_event(b,"door"), win=factory_event(b,"win");
    SDL_Log("Mine ticks: zone %d, Wolf down %d, door %d, container %d",zone,down,door,win);
    if (!(seen&1) || zone<0 || down<=zone || door<down || win<=door ||
        factory_event(b,"line46")!=zone+19 || factory_event(b,"line47")!=zone+139 ||
        factory_event(b,"line48")!=door+19) return 0;
    for (int i=0;i<b->units;++i)
        if (b->unit[i].record==4 && b->unit[i].ap<=0)
            return b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
    return 0;
}
