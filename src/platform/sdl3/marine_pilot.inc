/* Assist Marine Lab. Records 4 and 5 are Barrel and the initial prop. */
static void marine_input(const acr_gen1_battle *b, acr_gen1_input *pad, acr_gen1_actions *act) {
    SDL_zero(*pad);
    SDL_zero(*act);
    const int cleared=factory_event(b,"mts_down");
    if (cleared>=0 && factory_event(b,"deck_open")<0) {
        /* Let the 60 Hz pilot coast after the last kill before boosting over
         * the central structure. Tap Use on the deck by the paired panels. */
        if (b->step_rate==60 && b->mission.run.tick<=(uint32_t)(cleared+61)) return;
        const acr_gen1_fighter *f=&b->f[0];
        int dx=ACR_GX(1375)-f->ac.x/64, dz=312-f->ac.z/64;
        walk_to(f,dx,dz,pad);
        pad->boost=SDL_abs(dx)>1200 && f->ac.y/64> -3100;
        pad->cruise=1;
        act->blade=SDL_abs(dx)<600 && SDL_abs(dz)<600 && (b->tick_count&1);
        return;
    }
    if (b->mission.phase==1) return;
    int64_t best;
    int target=nearest_defender(b,6,11,&best);
    if (target<0) return;
    const acr_gen1_unit *u=&b->unit[target];
    const acr_gen1_fighter *f=&b->f[0];
    int big=u->record==6;
    int x=u->x/64, z=u->z/64;
    /* Clear the central obstacle when
     * crossing to the eastern MT. Back away from the large MT's guns. */
    walk_to(f,(big ? SDL_clamp(x,-13900,13900) : x)-f->ac.x/64,
              (big ? SDL_clamp(z,-12000,7300) : z)-f->ac.z/64,pad);
    pad->cruise=1;
    pad->boost=u->record==9 && best>1600*1600 && f->ac.y/64> -1900;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    const int retreat=b->step_rate==60 ? 3300 : 2350;
    if (big && best<retreat*retreat) {
        pad->move=-1;
        pad->strafe=1;
        pad->stick_lx=90;
        pad->stick_ly=-90;
    }
    act->hard_lock=(f->target==ACR_GEN1_UNIT(target))!=!!f->hard_lock;
    act->track=1;
    act->fire=act->require_gun_lock=1;
    act->blade=best<550*550;
    if (big && b->step_rate!=60) {
        int surfaced=factory_event(b,"surfaced");
        if (surfaced>=0 && b->mission.run.tick<(uint32_t)(surfaced+30)) act->fire=0;
    }
}

static int marine_evidence(const acr_gen1_battle *b, unsigned seen) {
    int mts=factory_event(b,"mts_down"), deck=factory_event(b,"deck_open");
    int big=factory_event(b,"big_down"), departure=factory_event(b,"barrel_departure");
    int fade=factory_event(b,"ending_fade"), win=factory_event(b,"win");
    SDL_Log("Marine ticks: MTs %d, deck %d, big MT %d, departure %d, fade %d, win %d, seen %x",
            mts,deck,big,departure,fade,win,seen);
    /* Require all six enemies and a live Barrel, then his departure ending. */
    return (seen&0xfdu)==0xfdu && mts>=0 && deck>mts && factory_event(b,"surfaced")==deck+271 && big>=deck+271 && departure>=big &&
           fade==departure+29 && win==departure+60 && factory_event(b,"barrel_down")<0 &&
           factory_event(b,"win_barrel_down")<0 && b->mission.result==ACR_GEN1_MISSION_DONE &&
           b->f[0].ap>0;
}
