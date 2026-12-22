/* Restrict pursuit to a mission's hostile placement range. */
static int nearest_defender(const acr_gen1_battle *b, int first, int last, int64_t *distance2) {
    const acr_gen1_fighter *f=&b->f[0];
    int x=f->ac.x/64, y=f->ac.y/64, z=f->ac.z/64;
    int target=-1;
    int64_t best=INT64_MAX;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=&b->unit[i];
        if (!u->active || u->ap<=0 || u->record<first || u->record>last) continue;
        int64_t dx=u->x/64-x, dz=u->z/64-z, dy=u->y/64-y;
        int64_t d=dx*dx+dz*dz+dy*dy;
        if (d<best) {
            best=d;
            target=i;
        }
    }
    *distance2=best;
    return target;
}

/* Close on the nearest hostile, conserving rounds across long approaches. */
static void pursuit_input(const acr_gen1_battle *b, int last, int range,
                          acr_gen1_input *pad,
                          acr_gen1_actions *act) {
    SDL_zero(*pad);
    SDL_zero(*act);
    int64_t best;
    int k=nearest_defender(b,4,last,&best);
    if (k<0) return;
    const acr_gen1_unit *u=b->unit+k;
    const acr_gen1_fighter *f=b->f;
    if (best>0) {
        walk_to(f,u->x/64-f->ac.x/64,u->z/64-f->ac.z/64,pad);
        pad->cruise=1;
        if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    }
    act->track=1;
    act->hard_lock=(f->target==ACR_GEN1_UNIT(k))!=!!f->hard_lock;
    act->fire=act->require_gun_lock=best<range*range;
    act->blade=best<500*500;
}
