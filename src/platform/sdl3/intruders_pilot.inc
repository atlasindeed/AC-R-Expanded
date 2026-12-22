/* Eliminate Intruders. Targets are stage X/Z, with positive Y down.
 * Only pad and action inputs reach the battle. Lift IDs are game sections. */
static void intruders_input(const acr_gen1_battle *b, int *wp, acr_gen1_input *pad,
                            acr_gen1_actions *act, int step) {
    static const int path[][2]={
        {0,-2400},{-1525,1320},{-2500,1940},{-2500,1940},
        {-2500,600},{-2175,-1820},{-1250,-2440},{-1250,-2440},
        {-3750,2330},{-3750,4050},{-3750,7313},{-300,7313},
        {1950,7313},{3475,6350},{4438,5750},{4438,5750},
        {4440,7313},{1280,7313},{-1250,7313},{-1250,-812},
        {-250,-812},{1938,-812},{1938,2000},{1938,2000},
        {1938,-2050},{1938,-4500}
    };
    enum { FIRST=3, SECOND=7, THIRD=15, DESCENT=23 };
    const acr_gen1_fighter *f=b->f;
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64, w=*wp;
    SDL_zero(*pad);
    SDL_zero(*act);
    if (w>=(int)SDL_arraysize(path)) {
        pursuit_input(b,30,3000,pad,act);
        return;
    }
    int dx=path[w][0]-x, dz=path[w][1]-z;
    int tap=step%2;
    if (w>FIRST && w!=DESCENT) act->fire=act->require_gun_lock=1;
    if (w==SECOND-1) {
        /* Clear close attackers before waiting for the second car. */
        int64_t distance;
        if (nearest_defender(b,4,5,&distance)>=0 && distance<3200*3200) {
            pursuit_input(b,5,3200,pad,act);
            act->blade=distance<900*900;
            return;
        }
        if (x< -1600) dz=-1500-z;
    }
    int section=w<=FIRST ? 33 : w<=SECOND ? 32 : w<=THIRD ? 36 : 38;
    int index=acr_gen1_lift_find(&b->gim,section);
    if (index<0) return;
    const acr_gen1_lift *lift=&b->gim.lift[index];
    int top=lift->centre[1]+lift->offset[1]-lift->size_y;
    if ((w==FIRST-1 && top<9700) || (w==SECOND-1 && top<4100) ||
        (w==THIRD-1 && top< -2100)) {
        act->blade=!lift->way && tap;
        if (w==THIRD-1 && lift->way) {
            /* Shelter in the shaft, then step clear of the arriving car. */
            int target=top< -4000 ? 5750 : 6270;
            walk_to(f,4440-x-f->ac.vx/16,target-z-f->ac.vz/16,pad);
        }
        return;
    }
    if (w==DESCENT) {
        act->blade=!lift->way && tap;
        if (y> -4100) ++*wp;
        return;
    }
    if (w==FIRST || w==SECOND || w==THIRD) {
        act->blade=lift->way && tap;
        if (w==FIRST && top>4300) return;
        if (w==SECOND && top<= -1900) { ++*wp; return; }
        walk_to(f,dx-f->ac.vx/16,dz-f->ac.vz/16,pad);
        if (w==FIRST) {
            if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
            if (y>4400) pad->boost=1;
            else ++*wp;
        } else if (w==THIRD && y< -8100) ++*wp;
        return;
    }
    walk_to(f,dx-f->ac.vx/16,dz-f->ac.vz/16,pad);
    pad->cruise=w>SECOND && w!=THIRD-1;
    /* Hop the equipment in front of the descending lift. */
    pad->boost=w==DESCENT-1 && z>0 && z<1430;
    if (!w && z> -4220 && z< -3500) act->blade=tap;
    int yaw=-1;
    switch (w) {
    case 9:  yaw=0;    act->blade=z<3100 && tap; break;
    case 12: yaw=1024; act->blade=x<510 && tap; break;
    case 18: yaw=3072; act->blade=x<1200 && x>400 && tap; break;
    case 21: yaw=1024; act->blade=x> -200 && x<600 && tap; break;
    case 25: yaw=2048; act->blade=z< -2210 && z> -3000 && tap; break;
    }
    if (yaw>=0) {
        int d=((yaw-f->look_yaw+2048)&4095)-2048;
        if (SDL_abs(d)>(w<THIRD ? 55 : 50)) pad->turn=d>0 ? 1 : -1;
    } else if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    int tolerance=w<SECOND ? 150 : w<THIRD ? 180 : 160;
    if (SDL_abs(dx)<tolerance && SDL_abs(dz)<(w==THIRD-1 ? 130 : tolerance)) ++*wp;
}

static int intruders_evidence(const acr_gen1_battle *b, unsigned seen) {
    int door=factory_event(b,"door"), down=factory_event(b,"defeat"), win=factory_event(b,"win");
    SDL_Log("Intruders ticks: door %d, Nine-Ball down %d, win %d",door,down,win);
    if (!(seen&(1u<<26)) || door<0 || down<=door || win!=down+299 ||
        factory_event(b,"line69")!=down+39 || factory_event(b,"line70")!=down+159) return 0;
    for (int i=0;i<b->units;++i)
        if (b->unit[i].record==30 && b->unit[i].ap<=0)
            return b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
    return 0;
}
