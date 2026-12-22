/* Defend Submarine. Board the moving cruiser, clear its batteries and
 * return to the submarine before repairs finish. Y increases downward. */
static void submarine_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                            acr_gen1_actions *act) {
    enum { WAIT_SHIP, BOARD, FIGHT, RETURN_SUB, HOLD };
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    SDL_zero(*pad);
    SDL_zero(*act);
    int guns[3]={-1,-1,-1};
    for (int i=0;i<b->units;++i) {
        int r=b->unit[i].record;
        if (r>=10 && r<=12) guns[r-10]=i;
    }
    if (guns[0]<0 || guns[1]<0 || guns[2]<0) return;
    int bow=b->unit[guns[0]].x/64;
    if (*wp==WAIT_SHIP && bow>5100) *wp=BOARD;
    if (*wp==BOARD) {
        /* Brake across the narrow deck while following its longitudinal motion. */
        walk_to(f,bow-1150-x,-7500-z-f->ac.vz/8,pad);
        pad->cruise=1;
        pad->boost=z> -4100;
        if (z> -5200 && pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
        if (z< -7200 && y> -900) *wp=FIGHT;
    } else if (*wp==FIGHT) {
        int gun=0;
        while (gun<3 && b->unit[guns[gun]].ap<=0) ++gun;
        if (gun==3) {
            *wp=RETURN_SUB;
            return;
        }
        int i=guns[gun];
        int dx=b->unit[i].x/64-x, dz=b->unit[i].z/64-z;
        /* Clear the superstructure before translating toward the stern. */
        if (gun && dx< -2500 && y> -2300) {
            pad->boost=pad->cruise=1;
            return;
        }
        if (gun && dx< -1050) {
            walk_to(f,dx,dz-f->ac.vz/8,pad);
            pad->cruise=1;
            return;
        }
        acr_gen1_input aim={0};
        walk_to(f,dx,dz,&aim);
        if (aim.stick_ly<126) pad->turn=aim.stick_lx>=0 ? 1 : -1;
        act->hard_lock=(f->target==ACR_GEN1_UNIT(i))!=!!f->hard_lock;
        act->blade=gun!=0;
        act->track=1;
        act->fire=act->require_gun_lock=1;
    } else if (*wp==RETURN_SUB) {
        walk_to(f,7400-x-f->ac.vx/8,-z-f->ac.vz/8,pad);
        pad->cruise=1;
        pad->boost=z< -3500;
        if (z< -1900 && pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
        if (z> -300 && y> -650) *wp=HOLD;
    }
}

static int submarine_evidence(const acr_gen1_battle *b, unsigned seen) {
    int down=factory_event(b,"attackers_down"), soon=factory_event(b,"repairs_soon");
    int repaired=factory_event(b,"repairs_done"), win=factory_event(b,"win");
    SDL_Log("Submarine ticks: batteries down %d, repair notice %d, repaired %d, win %d",
            down,soon,repaired,win);
    if ((seen&0x1c0u)!=0x1c0u || down<0 || soon!=down+100 || repaired!=down+660 ||
        win<repaired || factory_event(b,"fall")>=0 || factory_event(b,"hull_broken")>=0 ||
        factory_event(b,"hull_lost")>=0) return 0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->record>=10 && u->record<=12 && u->ap>0) return 0;
    }
    return b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}
