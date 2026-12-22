/* Three pairs followed by Hustler One. Sustained fire during the
 * cross-map approaches can exhaust the magazine before the last pair.
 * Use the shorter tested engagement range for the modern pilot. */
static int laboratory_evidence(const acr_gen1_battle *b, unsigned seen) {
    int second=factory_event(b,"wave2"), third=factory_event(b,"wave3");
    int boss=factory_event(b,"hustler"), hit=factory_event(b,"hustler_hit");
    int win=factory_event(b,"win");
    SDL_Log("Laboratory ticks: second %d, third %d, Hustler %d, hit %d, win %d, seen %x",
            second,third,boss,hit,win,seen);
    if ((seen&127)!=127 || factory_event(b,"begin")!=0 || second<=0 || third<=second ||
        boss<=third || hit<boss || win<=hit) return 0;
    unsigned defeated=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=b->unit+i;
        if (u->record<4 || u->record>10 || u->ap>0) continue;
        if (u->record==10 && !(u->active && u->keep && u->frozen)) return 0;
        defeated|=1u<<(u->record-4);
    }
    return defeated==127 && b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}

/* Assist MTs assigns 4..9 to the attacking force and 10..12 to allies. */
static int assist_evidence(const acr_gen1_battle *b, unsigned seen) {
    unsigned defeated=0;
    int allies=0;
    for (int i=0;i<b->units;++i) {
        const acr_gen1_unit *u=b->unit+i;
        if (u->record>=4 && u->record<=9 && u->ap<=0) defeated|=1u<<(u->record-4);
        if (u->record>=10 && u->record<=12 && u->active && u->ap>0) ++allies;
    }
    int radio=factory_event(b,"radio_101"), win=factory_event(b,"win");
    SDL_Log("Assist MTs ticks: radio %d, win %d, seen %x, defeated %x, allies %d",
            radio,win,seen,defeated,allies);
    return (seen&511)==511 && defeated==63 && allies>0 && radio>=0 && win>radio &&
           factory_event(b,"lost")<0 && b->mission.result==ACR_GEN1_MISSION_DONE && b->f[0].ap>0;
}
