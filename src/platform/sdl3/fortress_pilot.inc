/* Enemy Fortress. Skip the departing carrier and attack the nearest
 * deployed defender. Distances are measured in stage units. */
static void fortress_input(const acr_gen1_battle *b, acr_gen1_input *pad, acr_gen1_actions *act) {
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    SDL_zero(*pad);
    SDL_zero(*act);
    int64_t best;
    int target=nearest_defender(b,5,22,&best);
    if (target<0) return;
    const acr_gen1_unit *u=&b->unit[target];
    int r=u->record, drone=r>=15;
    /* Intercept inbound drones inside the combat area. Climb over the
     * upper walls on long approaches to the elevated gun platforms. */
    int dx=(drone ? SDL_clamp(u->x/64,-13900,13900) : u->x/64)-x;
    int dz=(drone ? SDL_clamp(u->z/64,-12000,15000) : u->z/64)-z;
    walk_to(f,dx,dz,pad);
    pad->cruise=1;
    pad->boost=u->y/64-y< -250 || (!drone && r>=9 && best>1500*1500 && y> -2900);
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    act->hard_lock=(f->target==ACR_GEN1_UNIT(target))!=!!f->hard_lock;
    act->track=1;
    /* Save ammunition for moving targets and the recessed central guns. */
    int range=drone ? 3900 : r==5 ? 3200 : (r==9 || r==12) ? 4500 : 0;
    act->fire=act->require_gun_lock=best<range*range;
    act->blade=best<550*550;
}

static int fortress_evidence(const acr_gen1_battle *b, unsigned seen) {
    int reinforce=factory_event(b,"reinforce"), drones=factory_event(b,"drones");
    int armed=factory_event(b,"stalker"), arrival=factory_event(b,"stalker_arrival");
    int down=factory_event(b,"stalker_down"), win=factory_event(b,"win");
    unsigned defeated=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (u->record>=5 && u->record<=22 && u->ap<=0) defeated|=1u<<(u->record-4);
    }
    SDL_Log("Fortress ticks: reinforcement %d, drones %d, armed %d, arrival %d, down %d, win %d, seen %x, defeated %x",
            reinforce,drones,armed,arrival,down,win,seen,defeated);
    /* Records 5 through 22, excluding carrier 4. */
    const unsigned defenders=(1u<<19)-2u;
    return (seen&defenders)==defenders && defeated==defenders && reinforce>=0 &&
           drones==reinforce+20 && armed>=drones && arrival==armed+159 && down>arrival &&
           win==down+30 && b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}
