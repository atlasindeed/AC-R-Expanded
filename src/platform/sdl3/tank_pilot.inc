/* Destroy Giant Tank. Pursue each surviving emplacement in 3D. */
static void tank_input(const acr_gen1_battle *b, acr_gen1_input *pad, acr_gen1_actions *act) {
    SDL_zero(*pad);
    SDL_zero(*act);
    int64_t distance2;
    int target=nearest_defender(b,4,10,&distance2);
    if (target<0) return;
    const acr_gen1_unit *u=&b->unit[target];
    const acr_gen1_fighter *f=&b->f[0];
    int dy=u->y/64-f->ac.y/64;
    walk_to(f,u->x/64-f->ac.x/64,u->z/64-f->ac.z/64,pad);
    pad->cruise=1;
    pad->boost=dy< -350;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    act->hard_lock=(f->target==ACR_GEN1_UNIT(target))!=!!f->hard_lock;
    act->track=1;
    act->fire=act->require_gun_lock=1;
    /* Start the swing earlier when descending onto the rear cannon. */
    int reach=u->record==6 && dy>400 ? 700 : 550;
    act->blade=distance2<reach*reach;
}

static int tank_evidence(const acr_gen1_battle *b, unsigned seen) {
    int intro=factory_event(b,"intro"), start=factory_event(b,"start"), win=factory_event(b,"win");
    unsigned destroyed=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->record>=4 && u->record<=10 && u->ap<=0) destroyed|=1u<<(u->record-4);
    }
    SDL_Log("Tank ticks: intro %d, start %d, win %d, seen %x, destroyed %x",
            intro,start,win,seen,destroyed);
    return intro>=0 && start>=intro && win>start && (seen&0x7f)==0x7f && destroyed==0x7f &&
           b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}
