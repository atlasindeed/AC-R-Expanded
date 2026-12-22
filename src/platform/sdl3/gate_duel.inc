/* In-memory MoA arena. Use the diagnostic player's actual garage
 * and roster equipment, native target selection and untimed KO rules. */
#include "acr_gen1_ai.h"

/* Short-range pursuit for the third-ranked opponent. The two pilots
 * start their blade approaches at different distances. */
static void duel_pursuit(const acr_gen1_battle *b, int rate, acr_gen1_input *pad,
                         acr_gen1_actions *act) {
    const acr_gen1_fighter *f=b->f, *u=b->f+1;
    int dx=(u->ac.x-f->ac.x)/64, dz=(u->ac.z-f->ac.z)/64;
    int64_t dist=(int64_t)dx*dx+(int64_t)dz*dz;
    walk_to(f,dx,dz,pad);
    pad->cruise=1;
    if (pad->stick_ly<126) pad->turn=pad->stick_lx>=0 ? 1 : -1;
    act->track=1;
    act->hard_lock=!f->hard_lock;
    act->fire=act->require_gun_lock=dist<2200*2200;
    int reach=rate==22 ? 450 : 750;
    act->blade=dist<reach*reach;
}

static int gate_duel(const char *root, int rate, int arena, const acr_gen1_rogue_foe *foe) {
    static demo_stage stage;
    static demo_ac ac[2];
    static acr_gen1_battle b;
    acr_gen1_ai ai[2];
    int result=0, steps=0;
    SDL_zero(b);
    SDL_zero(stage);
    SDL_zeroa(ac);
    if (!demo_stage_load(root,arena,&stage)) return -1;
    b.stage=&stage.collision;
    b.step_rate=(uint16_t)rate;
    b.gen1_rate=22;
    b.step_ms=(uint16_t)(1000/rate);
    b.count=2;
    b.rng=1;
    for (int k=0;k<2;++k) {
        int parts[SLOT_COUNT];
        for (int j=0;j<SLOT_COUNT;++j) parts[j]=k ? foe->parts[j] : M.h->fitted[j];
        uint16_t options=k ? foe->options : M.h->options;
        acr_gen1_fighter *f=&b.f[k];
        demo_ac *d=&ac[k];
        if (!check_equip(root,d,f,parts,options)) {
            demo_stage_free(&stage);
            return -1;
        }
        d->def.stage=b.stage;
        d->def.step_rate=b.step_rate;
        d->def.gen1_rate=22;
        if (k && foe->ai.rebel) acr_gen1_human_plus_energy(&d->def.stats,foe->ai.rebel);
        f->def=&d->def;
        f->team=(uint8_t)k;
        f->modern=!k;
        f->human_plus=k && foe->ai.rebel;
        f->jammer=(options&ACR_GEN1_OPTION_JAMMER)!=0;
        f->intercept_shot=f->target=f->swing_target=-1;
        const int32_t *p=stage.start[k];
        acr_gen1_ac_spawn(&f->ac,&d->def,p[0]*64,p[2]*64,(uint16_t)p[3]);
        f->ac.y=f->ac.py=f->ac.sy=p[1]*64;
        acr_gen1_ai_profile profile=foe->ai;
        if (!k) {
            acr_gen1_ai_preset(&profile,ACR_GEN1_AI_BALANCED);
            profile.skill=100;
        }
        profile.brain=k ? ACR_GEN1_BRAIN_ORIGINAL : ACR_GEN1_BRAIN_UTILITY;
        acr_gen1_ai_init(&ai[k],&profile,1u^(0x1234u+(unsigned)k*977u));
    }
    acr_gen1_battle_retarget(&b);
    int half=SDL_min(b.stage->hi[0]-b.stage->lo[0],b.stage->hi[2]-b.stage->lo[2])*7/20;
    while (steps<rate*240 && !result) {
        acr_gen1_input pads[2]={{0}};
        acr_gen1_actions actions[2]={{0}};
        if (foe->rank==3) duel_pursuit(&b,rate,pads,actions);
        else acr_gen1_ai_step_timed(&ai[0],&b,0,half,-1,pads,actions);
        acr_gen1_ai_step_timed(&ai[1],&b,1,half,-1,&pads[1],&actions[1]);
        acr_gen1_battle_step(&b,pads,actions);
        ++steps;
        result=acr_gen1_battle_result(&b,0);
    }
    SDL_Log("Gate duel %d Hz: opponent %d, arena %d, steps %d, AP %d vs %d, result %d",
            rate,foe->rank,arena,steps,b.f[0].ap,b.f[1].ap,result);
    demo_stage_free(&stage);
    return result;
}

static int check_gate(const char *root, int rate, acr_gen1_arena *ladder,
                      const acr_gen1_arena_world *world) {
    enum { MOA=ACR_GEN1_ARENA_MOA };
    typedef struct { int place, opponent, result, rank, points; } trial;
    static const trial first[]={
        {29,29,1,29,30}, {30,29,1,29,30}, {28,28,2,29,30}, {25,25,1,28,32}
    };
    /* Unbeaten opponents below the player remain eligible after the
     * story promotion. Their first wins pay without moving the player. */
    static const trial second[]={
        {31,30,1,28,50}, {33,32,1,28,52}, {36,35,1,28,54}
    };
    /* Wolf stays above the player as his hidden place shifts upward.
     * Each victory advances exactly one rank, even across the gap. */
    static const trial ranked[]={
        {13,13,1,14,60}, {12,12,1,13,62}, {11,11,1,12,64},
        {10,10,1,11,66}, {9,9,1,10,68}
    };
    static const trial top_ten[]={
        {8,8,1,9,74}, {7,7,1,8,76}, {6,6,1,7,78}
    };
    static const trial top_seven[]={
        {5,5,1,6,84}, {4,4,1,5,86}, {3,3,1,4,88}
    };
    static const trial last[]={
        {2,2,1,3,94}, {1,1,1,2,96}
    };
    /* The Wolf returns above the player after the ending. The rank-one
     * prize must come from this fight, without advancing the story. */
    static const trial champion[]={ {1,14,1,1,100} };
    static const struct {
        int chapter, rank, offer, required_rank;
        unsigned sorties, count;
        const trial *trials;
    } routes[]={
        {7,30,6,0,7,SDL_arraysize(first),first},
        {12,28,9,0,11,SDL_arraysize(second),second},
        {14,15,17,10,12,SDL_arraysize(ranked),ranked},
        {16,10,12,7,13,SDL_arraysize(top_ten),top_ten},
        {18,7,16,4,14,SDL_arraysize(top_seven),top_seven},
        {20,4,18,2,15,SDL_arraysize(last),last},
        {22,2,-1,0,20,SDL_arraysize(champion),champion}
    };
    const int chapter=g_record.moa.chapter;
    unsigned route=0;
    while (route<SDL_arraysize(routes) && routes[route].chapter!=chapter) ++route;
    CHAIN_CHECK(route<SDL_arraysize(routes));
    const trial *trials=routes[route].trials;
    const unsigned count=routes[route].count, sorties=routes[route].sorties;
    static char save[65536];
    const acr_gen1_moa_gate gate=acr_gen1_moa_requirement(&g_record.moa);
    const int finished=chapter==22;
    CHAIN_CHECK(!!g_record.moa.finished==finished && !!ladder->moa_cleared==finished);
    CHAIN_CHECK(gate.next==(finished ? 0 : chapter+1) && gate.points==(chapter==7 ? 32 : chapter==12 ? 54 : 0));
    CHAIN_CHECK(gate.rank==routes[route].required_rank);
    CHAIN_CHECK(acr_gen1_arena_rank(ladder,MOA)==routes[route].rank);
    /* A mission defeat removes a Raven even if already beaten in the
     * arena. William and Barrel survive this route. */
    const acr_gen1_arena_ladder *main_ladder=&ladder->a[MOA];
    for (int disc=1;disc<main_ladder->places;++disc) {
        int removed=disc==22 || disc==17 || disc==16 || (chapter>=12 && disc==29) ||
                    (chapter>=14 && disc==14);
        if (finished) removed=disc==1;
        CHAIN_CHECK(!!main_ladder->hidden[disc-1]==removed);
    }
    for (unsigned i=0;i<count;++i) {
        int place=trials[i].place;
        int disc=acr_gen1_arena_holder(ladder,MOA,place);
        CHAIN_CHECK(disc==trials[i].opponent);
        const acr_gen1_rogue_foe *foe=acr_gen1_arena_foe(world,MOA,disc);
        CHAIN_CHECK(foe);
        acr_gen1_fit_build fit;
        acr_gen1_garage_build(M.h,M.cat,&fit);
        CHAIN_CHECK(acr_gen1_arena_can_challenge(ladder,MOA,place,ACR_GEN1_ARENA_LEGS_HUMANOID,
                    acr_gen1_fit_check(&fit,NULL))==ACR_GEN1_ARENA_OK);
        int beaten=ladder->a[MOA].beaten[disc-1];
        if (finished) CHAIN_CHECK(!beaten);
        if (gate.rank || finished)
            CHAIN_CHECK(place==acr_gen1_arena_next_up(ladder,MOA,acr_gen1_arena_rank(ladder,MOA)));
        int arena=27;
        if (disc==13 || disc==10) arena=28;
        if (chapter>=16) arena=disc==3 ? 32 : 22;
        int result=gate_duel(root,rate,arena,foe);
        CHAIN_CHECK(result==1 || result==2);
        acr_gen1_arena_payout pay;
        int credits=M.h->credits;
        CHAIN_CHECK(acr_gen1_arena_result(ladder,world,MOA,place,result==1,&pay));
        if (pay.won) acr_gen1_arena_pay(M.h,&pay);
        int rank=acr_gen1_arena_rank(ladder,MOA);
        missions_arena_done(rank,pay.won && !beaten);
        SDL_Log("Gate settlement: rank %d, rematch %d, prize %u, credits %d, points %d, chapter %d",
                rank,pay.rematch,(unsigned)pay.money,M.h->credits,g_record.moa.points,g_record.moa.chapter);
        CHAIN_CHECK(result==trials[i].result && pay.won==(result==1) && pay.rematch==(chapter==7 && i==1));
        CHAIN_CHECK(pay.money==(pay.won && !beaten ? foe->prize_money : 0));
        CHAIN_CHECK(M.h->credits==credits+(int)pay.money);
        if (!pay.won || beaten) CHAIN_CHECK(pay.prize_id<0);
        uint8_t hidden[ACR_GEN1_ARENA_PLACES];
        SDL_memcpy(hidden,ladder->a[MOA].hidden,sizeof hidden);
        size_t n=acr_gen1_arena_write(ladder,save,sizeof save);
        CHAIN_CHECK(n && n<sizeof save);
        SDL_zero(*ladder);
        CHAIN_CHECK(acr_gen1_arena_read(ladder,save));
        CHAIN_CHECK(!SDL_memcmp(hidden,ladder->a[MOA].hidden,sizeof hidden));
        CHAIN_CHECK(acr_gen1_arena_rank(ladder,MOA)==trials[i].rank);
        CHAIN_CHECK(!!ladder->a[MOA].beaten[disc-1]==!!(beaten || pay.won));
        n=acr_gen1_mission_record_write(&g_record,save,sizeof save);
        CHAIN_CHECK(n && n<sizeof save);
        SDL_zero(g_record);
        acr_gen1_mission_record_read(&g_record,save);
        int unlocked=!finished && i+1==count;
        CHAIN_CHECK(g_record.moa.points==trials[i].points && g_record.moa.chapter==chapter+unlocked);
        CHAIN_CHECK(g_record.sorties==sorties && g_record.successes==sorties && !g_record.failures);
        acr_gen1_moa_marks marks;
        acr_gen1_moa_marks_of(&g_record,marks);
        for (int slot=0;slot<ACR_GEN1_MOA_SLOTS;++slot)
            CHAIN_CHECK(acr_gen1_moa_offered(&g_record.moa,&M.moa_t,marks,slot)==
                        (finished || (unlocked && slot==routes[route].offer)));
    }
    return 0;
}
