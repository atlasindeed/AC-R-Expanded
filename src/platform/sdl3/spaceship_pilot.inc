/* Board Spaceship. Y grows downward. Reach the bottom of the central
 * shaft before crossing to the other side and climbing to the survivors.
 * Doorway ledges provide the energy for each long ascent. */
static void spaceship_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                            acr_gen1_actions *act) {
    enum { ENTER, FIRST_RISE, CROSS, REST, DROP, BOTTOM, CENTRE_RISE, TRANSFER,
           SECOND, SECOND_RISE, LEDGE, ALIGN, HATCH, SHELF, FINAL_RISE, RESCUE };
    static const int path[][2]={
        {-3800,-3240},{-3800,-3240},{-100,-2860},{-1500,-2860},
        {-50,-3600},{0,-390},{0,-390},{3750,-390},
        {3800,-3240},{3800,-3240},{3800,-1780},{3800,-2910},
        {4250,-2910},{4250,-4040},{4250,-4040},{4250,-200}
    };
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    int ready=f->ac.energy>51000;
    SDL_zero(*pad);
    SDL_zero(*act);
    switch (*wp) {
    case ENTER:       if (z< -2810) ++*wp; break;
    case FIRST_RISE:  if (y<19800) ++*wp; break;
    case CROSS:       if (x> -2400) ++*wp; break;
    case REST:        if (x> -1750 && ready) ++*wp; break;
    case DROP:        if (y>27200) ++*wp; break;
    case BOTTOM:      if (z> -650 && ready) ++*wp; break;
    case CENTRE_RISE: if (y<23800) ++*wp; break;
    case TRANSFER:    if (x>3380 && ready) ++*wp; break;
    case SECOND:      if (z< -2850) ++*wp; break;
    case SECOND_RISE: if (y<19500) ++*wp; break;
    case LEDGE:       if (z> -2000 && ready) ++*wp; break;
    case ALIGN:       if (z< -2800) ++*wp; break;
    case HATCH:       if (y<13200) ++*wp; break;
    case SHELF:       if (z< -3770 && ready) ++*wp; break;
    case FINAL_RISE:  if (y<8100) ++*wp; break;
    }
    int w=*wp;
    walk_to(f,path[w][0]-x-f->ac.vx/16,path[w][1]-z-f->ac.vz/16,pad);
    pad->cruise=w!=BOTTOM && !(w==TRANSFER && x>3350);
    pad->boost=w==FIRST_RISE || w==CENTRE_RISE || w==SECOND_RISE || w==HATCH ||
               w==FINAL_RISE || ((w==ENTER || w==SECOND) && y>23100) ||
               (w==CROSS && y>18700) || (w==ALIGN && z< -2290) || (w==LEDGE && y>17800);
    act->fire=act->require_gun_lock=1;
    if (w!=BOTTOM && pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
}

static int spaceship_evidence(const acr_gen1_battle *b) {
    int start=factory_event(b,"start"), radio=factory_event(b,"line49");
    int hold=factory_event(b,"win_hold"), win=factory_event(b,"win");
    SDL_Log("Spaceship ticks: start %d, radio %d, hold %d, win %d, William down %d",
            start,radio,hold,win,factory_event(b,"william_down"));
    return start>=0 && radio>start && hold>radio && win==hold+49 &&
           factory_event(b,"william_down")<0 && b->mission.result==ACR_GEN1_MISSION_DONE &&
           b->f[0].ap>0;
}
