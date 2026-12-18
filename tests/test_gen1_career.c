/* Cross-system vertical slice using the real mission runner, player FIRE
 * action, native projectile impacts and native economy. The unit layout
 * and build are synthetic; this is not a claim of an original-disc sortie. */
#include "acr_gen1_career.h"
#include "acr_game4_store.h"
#include "acr_gen1_battle.h"
#include "acr_gen1_custom.h"
#include "acr_gen1_ai.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);} }while(0)
static g4_pack pack;
static g4_state s, reload, other;
static acr_gen1_catalog cat;
static acr_gen1_mission_list list;
static acr_gen1_hangar start;
static acr_gen1_battle b;
static acr_gen1_ac_def def;
static acr_gen1_mspec spec;
static unsigned char saved[2*1024*1024], compare[2*1024*1024];
static size_t saved_n;
static int fail_io;
static int save(const g4_state *state,void *ctx){(void)ctx;if(fail_io)return 0;saved_n=g4_snapshot_write(state,saved,sizeof saved);return saved_n>0;}
/* Explicitly requested QA handoff only, never overwrite a profile. */
static void export_snapshot(const char *variable){
    const char *path=getenv(variable);
    if(!path)return;
    FILE *f=fopen(path,"wbx");CHECK(f);
    CHECK(fwrite(saved,1,saved_n,f)==saved_n);CHECK(fclose(f)==0);
}
static void boot(uint32_t seed){CHECK(g4_new(&s,&pack,"fixture.profile",seed,&start,save,NULL)==G4_OK);CHECK(s.n_contract==3&&s.tick==0&&s.hangar.credits==80000);}
static void snapshot(void){CHECK(g4_snapshot_read(&reload,&pack,saved,saved_n)==G4_OK);size_t n=g4_snapshot_write(&reload,compare,sizeof compare);CHECK(n==saved_n&&!memcmp(saved,compare,n));s=reload;}
static uint32_t get(const char *id){for(unsigned i=0;i<s.n_contract;i++)if(!strcmp(s.contract[i].template_id,id))return s.contract[i].id;return 0;}
static void launch(const char *id){uint32_t i=get(id);CHECK(i);CHECK(g4_accept(&s,&pack,i,s.revision,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,0,save,NULL)==G4_UNAVAILABLE);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);snapshot();CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_FIT,ACR_GEN1_SLOT_HAND,ACR_GEN1_NO_PART,NULL,save,NULL)==G4_BUSY);}
static g4_facts play(int win,int abort){
    acr_gen1_custom custom;char err[128];g4_launch_plan plan;CHECK(g4_pending_plan(&s,&plan)==G4_OK);CHECK(acr_gen1_custom_find(plan.mission,&custom));CHECK(plan.map==8||plan.map==54);CHECK(acr_gen1_custom_builtin_spec(&custom,&spec,err,sizeof err));
    memset(&b,0,sizeof b);memset(&def,0,sizeof def);def.stats.energy_capacity=28000;def.stats.thrust=32;def.stats.thrust_80=25;def.stats.thrust_120=38;def.stats.turn_accel=22;def.stats.turn_speed=41;acr_gen1_motion_from_stats(&def.stats,&def.motion);
    b.step_ms=45;b.count=1;acr_gen1_fighter *f=&b.f[0];f->def=&def;f->intercept_shot=-1;f->target=-1;f->team=0;acr_gen1_ac_spawn(&f->ac,&def,0,0,0);f->ap=f->ap_max=8000;f->shell_factor=27;f->energy_factor=32;f->weapons=1;acr_gen1_weapon *w=&f->weapon[0];w->kind=ACR_GEN1_GUN;w->attack=1000;w->ammo=200;w->range=8500;w->lock_ms=1;w->box_w=w->box_h=240;w->inner_w=w->inner_h=200;w->lock_value=60;w->interval=5;w->speed=700;w->shots=1;w->solid=1;w->ammo_price=7;f->ammo[0]=200;
    w->slot=ACR_GEN1_SLOT_HAND;w->part=plan.build.fitted[ACR_GEN1_SLOT_HAND];
    CHECK(g4_bind_equipment(&pack,&plan.build,w,1));
    if(pack.version==7&&w->part==2){
        CHECK(w->interval==7);
        printf("registry sortie: hand=%u interval=%u\n",w->part,w->interval);
    }
    for(int i=0;i<(plan.map==8?6:10);i++){acr_gen1_unit u={0};u.active=1;u.team=1;u.brain=ACR_GEN1_BRAIN_NONE;u.z=(3000+i*400)*64;u.yaw=2048;u.ap=u.ap_max=100;u.half=125;u.height=175;u.record=(uint8_t)((plan.map==8?5:50)+i);u.type=(uint8_t)(plan.map==8?2:6);CHECK(acr_gen1_battle_add_unit(&b,&u)==i);}
    acr_gen1_mission_start_spec(&b,(int)plan.map,&spec,NULL);acr_gen1_input in[4]={{0}};acr_gen1_actions act[4]={{0}};act[0].fire=(uint8_t)win;
    g4_facts facts;CHECK(g4_native_facts(&b,0,0,0,0,&facts)==G4_UNAVAILABLE);
    unsigned steps=0;for(;steps<(abort?20u:12000u)&&!acr_gen1_battle_result(&b,0);steps++)acr_gen1_battle_step(&b,in,act);
    int result=acr_gen1_battle_result(&b,0);printf("native fixture: steps=%u result=%d ammo_used=%d ap=%d\n",steps,result,200-f->ammo[0],f->ap);CHECK(abort?result==0:result==(win?1:2));CHECK(g4_native_facts(&b,0,abort,0,0,&facts)==G4_OK);if(win)CHECK(facts.ammo>0);return facts;
}
/* Same two-fighter native runner as graphical C36-C38. Synthetic builds and
 * close flat placement keep the test bounded; AP changes only through fire. */
static g4_facts play_raven(int win,int abort){
    acr_gen1_custom custom;char err[128];g4_launch_plan plan;CHECK(g4_pending_plan(&s,&plan)==G4_OK);CHECK(acr_gen1_custom_find(plan.mission,&custom)&&custom.squad==1);CHECK(acr_gen1_custom_builtin_spec(&custom,&spec,err,sizeof err));
    memset(&b,0,sizeof b);memset(&def,0,sizeof def);def.stats.energy_capacity=28000;def.stats.thrust=32;def.stats.thrust_80=25;def.stats.thrust_120=38;def.stats.turn_accel=22;def.stats.turn_speed=41;acr_gen1_motion_from_stats(&def.stats,&def.motion);
    b.step_ms=45;b.count=2;for(int i=0;i<2;i++){acr_gen1_fighter *f=&b.f[i];f->def=&def;f->intercept_shot=-1;f->target=-1;f->team=(uint8_t)i;acr_gen1_ac_spawn(&f->ac,&def,0,i?3000*64:0,i?2048:0);f->ap=f->ap_max=i?1200:8000;f->shell_factor=27;f->energy_factor=32;f->weapons=1;acr_gen1_weapon *w=&f->weapon[0];w->kind=ACR_GEN1_GUN;w->attack=1000;w->ammo=200;w->range=8500;w->lock_ms=1;w->box_w=w->box_h=240;w->inner_w=w->inner_h=200;w->lock_value=60;w->interval=5;w->speed=700;w->shots=1;w->solid=1;w->ammo_price=7;f->ammo[0]=200;}
    acr_gen1_mission_start_spec(&b,(int)plan.map,&spec,NULL);acr_gen1_input in[4]={{0}};acr_gen1_actions act[4]={{0}};act[0].fire=(uint8_t)win;
    unsigned steps=0;for(;steps<(abort?20u:12000u)&&!acr_gen1_battle_result(&b,0);steps++)acr_gen1_battle_step(&b,in,act);
    int result=acr_gen1_battle_result(&b,0);printf("native raven %s: steps=%u result=%d ammo_used=%d opponent_ap=%d\n",plan.mission,steps,result,200-b.f[0].ammo[0],b.f[1].ap);CHECK(abort?result==0:result==(win?1:2));g4_facts facts;CHECK(g4_native_facts(&b,0,abort,0,0,&facts)==G4_OK);if(win)CHECK(facts.ammo>0&&b.f[1].ap<=0);return facts;
}
static uint32_t arena_launch(const char *id){CHECK(g4_arena_prepare(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);snapshot();return s.contract[s.pending-1].action;}
/* Native ally receives the same input-generating AI as the SDL battle.
 * Flat synthetic layout: player stays idle while the hired pilot engages. */
static void support_battle(int hire,int scenario){
    g4_launch_plan plan;CHECK(g4_pending_plan(&s,&plan)==G4_OK);CHECK(!strcmp(plan.mission,"C39")&&!!plan.consort[0]==hire);
    acr_gen1_custom custom;char err[128];CHECK(acr_gen1_custom_find(plan.mission,&custom));CHECK(acr_gen1_custom_builtin_spec(&custom,&spec,err,sizeof err));
    memset(&b,0,sizeof b);memset(&def,0,sizeof def);def.stats.energy_capacity=28000;def.stats.thrust=32;def.stats.thrust_80=25;def.stats.thrust_120=38;def.stats.turn_accel=22;def.stats.turn_speed=41;acr_gen1_motion_from_stats(&def.stats,&def.motion);
    b.step_ms=45;b.count=hire?2:1;
    for(int i=0;i<b.count;i++){acr_gen1_fighter *f=&b.f[i];f->def=&def;f->intercept_shot=-1;f->target=-1;f->team=0;acr_gen1_ac_spawn(&f->ac,&def,i?(scenario==3?9000*64:0):(scenario==3?0:-1800*64),0,0);f->ap=f->ap_max=(scenario==2&&i==1)||(scenario==3&&i==0)?100:8000;f->shell_factor=27;f->energy_factor=32;f->weapons=1;acr_gen1_weapon *w=&f->weapon[0];w->kind=ACR_GEN1_GUN;w->attack=1000;w->ammo=200;w->range=8500;w->lock_ms=1;w->box_w=w->box_h=240;w->inner_w=w->inner_h=200;w->lock_value=60;w->interval=5;w->speed=700;w->shots=1;w->solid=1;w->ammo_price=7;f->ammo[0]=200;}
    for(int i=0;i<2;i++){acr_gen1_unit u={0};u.active=1;u.team=1;u.brain=ACR_GEN1_BRAIN_NONE;u.x=(hire?0:-1800)*64;u.z=(3000+i*400)*64;if(scenario>=2){u.brain=ACR_GEN1_BRAIN_TURRET;u.attack=1000;}u.yaw=2048;u.ap=u.ap_max=100;u.half=125;u.height=175;u.record=(uint8_t)(50+i);u.type=6;CHECK(acr_gen1_battle_add_unit(&b,&u)==i);}
    acr_gen1_mission_start_spec(&b,(int)plan.map,&spec,NULL);b.mission.player_required=hire;
    acr_gen1_ai_profile profile;acr_gen1_ai ai;acr_gen1_ai_preset(&profile,ACR_GEN1_AI_BALANCED);acr_gen1_ai_init(&ai,&profile,9123);
    acr_gen1_input in[4]={{0}};acr_gen1_actions act[4]={{0}};acr_gen1_battle_retarget(&b);
    if(hire){int target=acr_gen1_battle_target_any(&b,1);CHECK(target>=ACR_GEN1_MAX_FIGHTERS);}
    unsigned steps=0;for(;steps<(scenario==1?20u:12000u)&&!acr_gen1_battle_result(&b,0)&&!(scenario==2&&b.f[1].ap<=0);steps++){
        if(hire&&scenario==0)acr_gen1_ai_step(&ai,&b,1,14300,&in[1],&act[1]);
        if(!hire)act[0].fire=1;
        acr_gen1_battle_step(&b,in,act);
    }
    printf("native support: hired=%d scenario=%d steps=%u result=%d player ammo=%u ally ammo=%u player AP=%d ally AP=%d\n",hire,scenario,steps,acr_gen1_battle_result(&b,0),b.f[0].ammo[0],b.f[1].ammo[0],b.f[0].ap,b.f[1].ap);
    CHECK(scenario==1||scenario==2?acr_gen1_battle_result(&b,0)==0:acr_gen1_battle_result(&b,0)==(scenario==3?2:1));
    if(scenario==2)CHECK(b.f[1].ap<=0&&b.f[0].ap>0);
    if(scenario==3)CHECK(b.f[0].ap<=0&&b.f[1].ap>0);
    if(hire&&scenario==0)CHECK(b.f[0].ammo[0]==200&&b.f[1].ammo[0]<200&&b.f[1].ap>0);
}
static uint32_t wing_offer(void){boot(42);while(s.tick<10)CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);uint32_t id=get("fixture.wing");CHECK(id&&s.contract[id-1].status==G4_OFFERED);return id;}
/* Opt-in soak. Replay each seed from scratch and compare complete wire bytes.
 * Timings cover the wait transaction and its two state validations, without disk I/O. */
static void soak(void){
    static unsigned char reference[sizeof saved];
    CHECK(pack.version==7);
    puts("seed,replica,actions,events,contracts,bytes,cpu_ms_first100,cpu_ms_last100,cpu_ms_total");
    for(unsigned seed=1;seed<=20;seed++){
        size_t bytes=0;
        for(unsigned replica=0;replica<2;replica++){
            boot(seed);
            clock_t begin=clock(),early=begin,late=begin;
            for(unsigned i=1;i<=1000;i++){
                CHECK(g4_wait(&s,&pack,s.revision,NULL,NULL)==G4_OK);
                if(i==100)early=clock();
                if(i==900)late=clock();
            }
            clock_t end=clock();
            CHECK(s.tick==1000&&s.hangar.credits==start.credits&&!s.pending&&!s.successes);
            CHECK(!memcmp(&s.hangar,&start,sizeof start));
            CHECK(save(&s,NULL));snapshot();
            if(!replica){bytes=saved_n;memcpy(reference,saved,bytes);}
            else CHECK(bytes==saved_n&&!memcmp(reference,saved,bytes));
            printf("%u,%u,%u,%u,%u,%zu,%.3f,%.3f,%.3f\n",seed,replica,s.tick,s.n_event,s.n_contract,saved_n,
                1000.0*(early-begin)/CLOCKS_PER_SEC,1000.0*(end-late)/CLOCKS_PER_SEC,1000.0*(end-begin)/CLOCKS_PER_SEC);
            fflush(stdout);
        }
    }
}
int main(int argc,char **argv){CHECK(argc==2||(argc==3&&!strcmp(argv[2],"--soak")));FILE *fp=fopen(argv[1],"rb");CHECK(fp);char text[16384];size_t n=fread(text,1,sizeof text-1,fp);CHECK(feof(fp));fclose(fp);text[n]=0;char err[128];CHECK(g4_pack_read(&pack,text,err,sizeof err)==G4_OK);CHECK(acr_gen1_missions_build(&list,NULL)==0);CHECK(g4_pack_validate(&pack,&list)==G4_OK);
    g4_pack bad=pack;strcpy(bad.job[0].region,"missing");CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);strcpy(bad.job[0].region,pack.job[0].region);strcpy(bad.job[0].mission,"MISSING");CHECK(g4_pack_validate(&bad,&list)==G4_UNAVAILABLE);CHECK(g4_pack_read(&bad,"campaign broken 1\norg xx 1\nregion x missing\n",err,sizeof err)==G4_INVALID);
    uint8_t parts[ACR_GEN1_SLOT_COUNT];memset(parts,ACR_GEN1_NO_PART,sizeof parts);const int needed[]={ACR_GEN1_SLOT_CORE,ACR_GEN1_SLOT_BOOSTER,ACR_GEN1_SLOT_HEAD,ACR_GEN1_SLOT_ARMS,ACR_GEN1_SLOT_HAND,ACR_GEN1_SLOT_GENERATOR,ACR_GEN1_SLOT_FCS,ACR_GEN1_SLOT_LEGS};for(unsigned i=0;i<sizeof needed/sizeof *needed;i++){acr_gen1_slot slot=(acr_gen1_slot)needed[i];parts[slot]=0;acr_gen1_catalog_part *p=&cat.part[acr_gen1_slot_category(slot)][0];p->present=p->for_sale=p->stats.present=1;p->price=50000;p->stats.weight=100;p->stats.energy_drain=10;p->stats.carry_limit=5000;if(slot==ACR_GEN1_SLOT_GENERATOR)p->stats.energy_drain=5000;}cat.sell_percent=100;acr_gen1_hangar_new(&start,parts,0,80000);CHECK(acr_gen1_garage_check(&start,&cat,NULL)==0);
    if(argc==3){soak();return 0;}
    boot(42);cat.part[ACR_GEN1_CAT_HAND][1]=cat.part[ACR_GEN1_CAT_HAND][0];acr_gen1_result shop;CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,1,&shop,save,NULL)==G4_OK&&shop==ACR_GEN1_OK&&s.tick==0&&s.hangar.credits==30000);snapshot();CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_SELL,ACR_GEN1_CAT_HAND,1,&shop,save,NULL)==G4_OK&&s.tick==0);boot(42);CHECK(g4_accept(&s,&pack,1,0,save,NULL)==G4_STALE);fail_io=1;CHECK(g4_accept(&s,&pack,1,s.revision,save,NULL)==G4_IO&&s.pending==0&&s.revision==1);fail_io=0;
    CHECK(g4_accept(&s,&pack,1,s.revision,save,NULL)==G4_OK);CHECK(g4_cancel(&s,&pack,s.revision,save,NULL)==G4_OK&&s.tick==0);launch("fixture.defend");uint32_t abandoned=s.contract[s.pending-1].action;CHECK(g4_technical_rollback(&s,&pack,s.revision,abandoned,save,NULL)==G4_OK&&s.tick==0&&s.pending==0&&s.hangar.credits==80000);launch("fixture.defend");CHECK(s.contract[s.pending-1].action!=abandoned);g4_facts facts=play(1,0);CHECK(g4_submit(&s,&pack,abandoned,&facts,NULL,save,NULL)==G4_UNAVAILABLE);uint32_t a=s.contract[s.pending-1].action;acr_gen1_mission_report receipt, native;acr_gen1_hangar expected=start;acr_gen1_mission_settle(&expected,&native,1,48000,0,(int32_t)facts.ammo,acr_gen1_mission_repair_cost((int32_t)facts.ap_max,(int32_t)facts.ap_left,400000),0);
    fail_io=1;CHECK(g4_submit(&s,&pack,a,&facts,&receipt,save,NULL)==G4_IO&&s.tick==0&&s.hangar.credits==80000&&s.pending);fail_io=0;snapshot();CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK);CHECK(s.tick==1&&s.successes==1&&s.hangar.credits==expected.credits&&receipt.balance==native.balance);CHECK(s.contract[1].status==G4_WITHDRAWN&&get("fixture.followup")&&s.org[0].trust==5&&!strcmp(s.region[0].controller,"fixture.civil"));snapshot();uint32_t rev=s.revision;CHECK(g4_submit(&s,&pack,a,&facts,&receipt,save,NULL)==G4_OK&&s.revision==rev);g4_facts altered=facts;altered.ammo++;CHECK(g4_submit(&s,&pack,a,&altered,NULL,save,NULL)==G4_CONFLICT);
    launch("fixture.followup");facts=play(0,1);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&s.aborts==1&&s.tick==2&&receipt.reward==0);snapshot();
    boot(42);launch("fixture.seize");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&!strcmp(s.region[0].controller,"fixture.commercial")&&s.contract[0].status==G4_WITHDRAWN);CHECK(!get("fixture.followup"));snapshot();
    boot(42);launch("fixture.defend");facts=play(0,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.failures==1&&s.tick==1&&receipt.reward==0&&s.org[0].trust==-3);CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&s.contract[1].status==G4_RESOLVED_ELSEWHERE&&!strcmp(s.region[0].controller,"fixture.commercial"));
    boot(42);launch("fixture.patrol");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.tick==2&&s.successes==1);CHECK(s.contract[0].status==G4_RESOLVED_ELSEWHERE||s.contract[1].status==G4_RESOLVED_ELSEWHERE);CHECK(get("fixture.recovery"));unsigned npc=0;for(unsigned j=0;j<s.n_event;j++){const g4_event *e=&s.event[j];CHECK(e->id==j+1);if(e->kind==G4_EV_NPC){CHECK(e->action==a&&e->tick==2);npc++;}if(e->kind==G4_EV_OFFER&&e->tick==2)CHECK(e->action==a);if(e->kind==G4_EV_NPC||e->kind==G4_EV_CONTROL||e->kind==G4_EV_OFFER)printf("journal: id=%u tick=%u kind=%u action=%u subject=%s actor=%s previous=%s\n",e->id,e->tick,e->kind,e->action,e->subject,e->actor,e->related); }CHECK(npc==1);snapshot();
    boot(123);CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);snapshot();CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);CHECK(s.tick==2&&(s.contract[0].status==G4_RESOLVED_ELSEWHERE||s.contract[1].status==G4_RESOLVED_ELSEWHERE));other=s;size_t m=g4_snapshot_write(&other,compare,sizeof compare);CHECK(m==saved_n&&!memcmp(saved,compare,m));boot(123);CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);CHECK(m==saved_n&&!memcmp(saved,compare,m));CHECK(g4_snapshot_read(&reload,&pack,saved,saved_n-1)==G4_INVALID);saved[100]^=1;CHECK(g4_snapshot_read(&reload,&pack,saved,saved_n)==G4_INVALID);saved[100]^=1;saved[4]=99;CHECK(g4_snapshot_read(&reload,&pack,saved,saved_n)==G4_SCHEMA_ERROR);saved[4]=1;CHECK(g4_snapshot_read(&reload,&pack,saved,saved_n)==G4_OK);/* Real disk persistence with isolated profile file, backup and rejection of stale/corrupt state. */
    const char *path="g4-test-isolated.sav";remove(path);remove("g4-test-isolated.sav.bak");remove("g4-test-isolated.sav.tmp");remove("g4-test-isolated.sav.bak.tmp");
    g4_store store={&pack,path,G4_OK};CHECK(g4_store_load(&store,0,&reload)==G4_UNAVAILABLE);
    CHECK(g4_new(&s,&pack,"fixture.disk",123,&start,g4_store_commit,&store)==G4_OK);
    CHECK(g4_store_load(&store,0,&reload)==G4_OK&&reload.revision==1);other=reload;
    CHECK(g4_accept(&s,&pack,1,s.revision,g4_store_commit,&store)==G4_OK);
    CHECK(g4_store_load(&store,1,&reload)==G4_OK&&reload.revision==1&&reload.pending==0);
    CHECK(g4_store_load(&store,0,&reload)==G4_OK&&reload.revision==2&&reload.pending==1);
    CHECK(g4_wait(&other,&pack,other.revision,g4_store_commit,&store)==G4_IO&&other.tick==0&&store.last_error==G4_CONFLICT);
    CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,g4_store_commit,&store)==G4_OK);
    CHECK(g4_store_load(&store,0,&reload)==G4_OK&&reload.contract[0].status==G4_IN_PROGRESS);
    facts=play(1,0);a=reload.contract[0].action;CHECK(g4_submit(&reload,&pack,a,&facts,&receipt,g4_store_commit,&store)==G4_OK);CHECK(g4_store_load(&store,0,&s)==G4_OK&&s.tick==1&&s.hangar.credits==expected.credits);
    CHECK(g4_submit(&s,&pack,a,&facts,&receipt,g4_store_commit,&store)==G4_OK&&s.tick==1);
    FILE *corrupt=fopen(path,"wb");CHECK(corrupt);fputs("corrupt",corrupt);fclose(corrupt);CHECK(g4_store_load(&store,0,&reload)==G4_INVALID);CHECK(g4_store_load(&store,1,&reload)==G4_OK&&reload.contract[0].status==G4_IN_PROGRESS);CHECK(g4_new(&other,&pack,"fixture.disk",1,&start,g4_store_commit,&store)==G4_IO&&store.last_error==G4_INVALID);
    CHECK(g4_store_restore_backup(&store,&reload)==G4_OK&&reload.contract[0].status==G4_IN_PROGRESS);CHECK(g4_store_restore_backup(&store,&other)==G4_CONFLICT);CHECK(g4_submit(&reload,&pack,a,&facts,&receipt,g4_store_commit,&store)==G4_OK&&reload.hangar.credits==expected.credits&&reload.tick==1);remove(path);CHECK(g4_new(&other,&pack,"fixture.disk",1,&start,g4_store_commit,&store)==G4_IO&&store.last_error==G4_CONFLICT);remove("g4-test-isolated.sav.bak");
    if(pack.rules){
        /* Rule content version 2: native outcomes, economy, politics, world,
         * ending and postgame all roundtrip through the same transaction. */
        boot(42);CHECK(!strcmp(g4_phase(&s),"fixture.employment")&&!*g4_ending(&s)&&!get("fixture.postwork"));
        CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,1,&shop,save,NULL)==G4_OK);
        CHECK(g4_flag(&s,"fixture.maintenance_record")&&s.tick==0);snapshot();
        CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_SELL,ACR_GEN1_CAT_HAND,1,&shop,save,NULL)==G4_OK);
        unsigned notices=0;for(unsigned i=0;i<s.n_event;i++)notices+=s.event[i].kind==G4_EV_NOTICE&&!strcmp(s.event[i].subject,"fixture.maintenance_notice");CHECK(notices==1);
        launch("fixture.defend");facts=play(1,0);a=s.contract[s.pending-1].action;
        fail_io=1;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_IO&&!g4_flag(&s,"fixture.civil_record")&&s.org[0].political==0);fail_io=0;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&g4_flag(&s,"fixture.civil_record")&&s.org[0].political==15&&s.org[0].trust==5&&!*g4_ending(&s));snapshot();
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&!strcmp(g4_ending(&s),"fixture.civil_settlement")&&g4_flag(&s,"fixture.postgame")&&get("fixture.postwork"));snapshot();
        CHECK(!strcmp(s.region[0].controller,"fixture.civil"));
        launch("fixture.postwork");facts=play(1,0);a=s.contract[s.pending-1].action;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.tick==3&&s.successes==2&&!strcmp(g4_ending(&s),"fixture.civil_settlement"));snapshot();
        rev=s.revision;CHECK(g4_submit(&s,&pack,a,&facts,&receipt,save,NULL)==G4_OK&&s.revision==rev);
        printf("rule path: %s postgame tick=%u credits=%d political=%d\n",g4_ending(&s),s.tick,s.hangar.credits,s.org[0].political);
        boot(42);launch("fixture.seize");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.org[1].political==15&&!strcmp(s.region[0].controller,"fixture.commercial"));CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&!strcmp(g4_ending(&s),"fixture.commercial_settlement"));snapshot();printf("rule path: %s\n",g4_ending(&s));
        boot(42);launch("fixture.patrol");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&!strcmp(g4_ending(&s),"fixture.independent_settlement")&&s.org[0].political==0&&s.org[1].political==0);snapshot();printf("rule path: %s\n",g4_ending(&s));
        bad=pack;strcpy(bad.gate[0],"fixture.unknown");CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);
        bad=pack;bad.rule[3].n_when=2;CHECK(g4_pack_validate(&bad,&list)==G4_INVALID); /* ending must guard against an existing ending */
        bad=pack;bad.rule[0].n_effect=G4_RULE_TERMS+1;CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);
        bad=pack;strcpy(bad.rule[1].id,bad.rule[0].id);CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);
        /* Stable priority and tie order do not depend on definition order. */
        other=s;g4_rule swap=pack.rule[0];pack.rule[0]=pack.rule[7];pack.rule[7]=swap;CHECK(g4_state_validate(&pack,&other)==G4_OK);
    }
    if(pack.ravens){
        const char *ash="fixture.raven.ash", *lynx="fixture.raven.lynx";g4_raven_view av,lv;uint32_t prize;
        boot(42);CHECK(g4_arena_rank(&s,&pack)==3&&g4_raven_get(&s,&pack,ash,&av)&&av.fate==G4_RAVEN_ACTIVE&&av.rank==1);
        CHECK(g4_arena_quote(&s,&pack,ash,&prize)&&prize==10000);rev=s.revision;size_t before=saved_n;memcpy(compare,saved,before);CHECK(g4_arena_quote(&s,&pack,ash,&prize)&&s.revision==rev&&saved_n==before&&!memcmp(compare,saved,before));
        CHECK(g4_arena_prepare(&s,&pack,ash,s.revision,0,save,NULL)==G4_UNAVAILABLE);CHECK(g4_arena_prepare(&s,&pack,ash,s.revision,1,save,NULL)==G4_OK);CHECK(g4_cancel(&s,&pack,s.revision,save,NULL)==G4_OK&&s.tick==0&&s.hangar.credits==80000&&s.contract[3].status==G4_WITHDRAWN);
        a=arena_launch(ash);CHECK(g4_technical_rollback(&s,&pack,s.revision,a,save,NULL)==G4_OK&&s.tick==0&&s.hangar.credits==80000);snapshot();
        a=arena_launch(ash);facts=play_raven(1,0);fail_io=1;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_IO&&s.pending&&s.tick==0&&s.hangar.credits==80000);fail_io=0;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&receipt.reward==10000&&receipt.ammo==0&&receipt.repair==0&&s.hangar.credits==90000&&s.tick==1&&s.successes==0);
        CHECK(g4_raven_get(&s,&pack,ash,&av)&&av.fate==G4_RAVEN_ACTIVE&&av.wins==1&&av.rank==3&&g4_arena_rank(&s,&pack)==2&&get("fixture.ash_field")&&g4_flag(&s,"fixture.ash_field_open"));snapshot();rev=s.revision;
        CHECK(g4_submit(&s,&pack,a,&facts,&receipt,save,NULL)==G4_OK&&s.revision==rev&&receipt.reward==10000);CHECK(g4_arena_quote(&s,&pack,ash,&prize)&&prize==0);
        a=arena_launch(ash);facts=play_raven(1,0);CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&receipt.reward==0&&s.hangar.credits==90000&&s.tick==2&&s.successes==0);snapshot();
        CHECK(g4_raven_get(&s,&pack,ash,&av)&&av.wins==2&&av.fate==G4_RAVEN_ACTIVE);unsigned work=0;for(unsigned i=0;i<pack.ravens;i++){g4_raven_view v;CHECK(g4_raven_get(&s,&pack,pack.raven[i].id,&v));work+=v.work;}CHECK(work==1);
        launch("fixture.ash_field");a=s.contract[s.pending-1].action;facts=play_raven(1,0);CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.successes==1&&s.tick==3&&receipt.reward==24000&&receipt.ammo<0);
        CHECK(g4_raven_get(&s,&pack,ash,&av)&&av.fate==G4_RAVEN_DEAD&&av.rank==0&&av.field==1&&av.wins==2&&!g4_arena_quote(&s,&pack,ash,&prize));CHECK(g4_arena_prepare(&s,&pack,ash,s.revision,1,save,NULL)==G4_UNAVAILABLE);snapshot();
        CHECK(g4_raven_get(&s,&pack,lynx,&lv)&&lv.fate==G4_RAVEN_ACTIVE&&lv.rank==1);printf("roster: ASH survived two sanctioned losses, then explicit field fate=%u; player rank=%u; NPC work=%u\n",av.fate,g4_arena_rank(&s,&pack),work);
        a=arena_launch(lynx);facts=play_raven(0,1);CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&s.tick==4&&s.aborts==0&&receipt.reward==0);CHECK(g4_raven_get(&s,&pack,lynx,&lv)&&lv.aborts==1&&lv.fate==G4_RAVEN_ACTIVE);snapshot();
        a=arena_launch(lynx);facts=play_raven(0,0);CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.tick==5&&s.failures==0&&receipt.reward==0);CHECK(g4_raven_get(&s,&pack,lynx,&lv)&&lv.losses==1&&lv.fate==G4_RAVEN_ACTIVE);snapshot();
        /* Corrupt actor identity or resurrect a confirmed death: rejected. */
        other=s;for(unsigned i=0;i<other.n_event;i++)if(other.event[i].kind==G4_EV_ARENA_RESULT){strcpy(other.event[i].subject,lynx);break;}CHECK(g4_state_validate(&pack,&other)==G4_INVALID);
        other=s;for(unsigned i=0;i<other.n_event;i++)if(other.event[i].kind==G4_EV_RAVEN_FATE){other.event[i].after=G4_RAVEN_ACTIVE;break;}CHECK(g4_state_validate(&pack,&other)==G4_INVALID);
        bad=pack;strcpy(bad.raven[0].callsign,"WRONG");CHECK(g4_pack_validate(&bad,&list)==G4_UNAVAILABLE);
        bad=pack;strcpy(bad.field_raven[8],lynx);CHECK(g4_pack_validate(&bad,&list)==G4_UNAVAILABLE);
    }
    if(pack.version>=4){
        boot(42);CHECK(g4_license(&s,&pack)==1&&!g4_qualifications(&s,&pack,NULL));
        launch("fixture.defend");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK);
        CHECK(g4_license(&s,&pack)==2&&g4_qualifications(&s,&pack,"defense")==1&&get("fixture.followup"));uint32_t letter=0,notice=0;
        for(unsigned i=0;i<s.n_event;i++){if(g4_message_offer(&s,&pack,i+1)==get("fixture.followup"))letter=i+1;if(!strcmp(s.event[i].subject,"fixture.defense_credential"))notice=i+1;}
        CHECK(letter&&notice&&g4_message_kind(&s,&pack,letter)==2&&g4_message_kind(&s,&pack,notice)==2&&!g4_message_read(&s,letter));
        fail_io=1;CHECK(g4_read_message(&s,&pack,letter,s.revision,save,NULL)==G4_IO&&!g4_message_read(&s,letter));fail_io=0;
        CHECK(g4_read_message(&s,&pack,letter,s.revision,save,NULL)==G4_OK&&s.tick==1&&g4_message_read(&s,letter));snapshot();rev=s.revision;CHECK(g4_read_message(&s,&pack,letter,rev,save,NULL)==G4_OK&&s.revision==rev);
        launch("fixture.followup");facts=play(0,1);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&!g4_message_offer(&s,&pack,letter)&&g4_message_read(&s,letter));
        CHECK(g4_flag(&s,"fixture.postgame"));uint32_t first=get("fixture.postwork");CHECK(first&&s.contract[first-1].terms.expires==5);
        launch("fixture.postwork");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.tick==3&&receipt.reward==12000&&g4_qualifications(&s,&pack,"patrol")==1&&g4_license(&s,&pack)==2);
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&s.tick==4);uint32_t second=0;for(unsigned i=first;i<s.n_contract;i++)if(!strcmp(s.contract[i].template_id,"fixture.postwork"))second=s.contract[i].id;
        CHECK(second>first&&s.contract[second-1].status==G4_OFFERED&&s.contract[second-1].terms.expires==7);snapshot();CHECK(g4_accept(&s,&pack,first,s.revision,save,NULL)==G4_UNAVAILABLE);
        CHECK(g4_accept(&s,&pack,second,s.revision,save,NULL)==G4_OK&&g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.tick==5&&receipt.reward==12000&&g4_license(&s,&pack)==2&&g4_qualifications(&s,&pack,"patrol")==1);snapshot();
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&s.tick==6);uint32_t third=0;for(unsigned i=second;i<s.n_contract;i++)if(!strcmp(s.contract[i].template_id,"fixture.postwork"))third=s.contract[i].id;CHECK(third>second);
        for(unsigned i=0;i<3;i++){CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);}
        CHECK(s.contract[third-1].status==G4_EXPIRED);CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);CHECK(s.contract[s.n_contract-1].id>third&&s.contract[s.n_contract-1].status==G4_OFFERED);snapshot();
        bad=pack;bad.repeat_window[0]=3;bad.repeat_cooldown[0]=1;CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);bad=pack;bad.promotion[3]=1;CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);
        printf("career credentials: distinct evidence=%u license=%u; recurring IDs %u,%u,%u; read/expired correspondence retained\n",g4_qualifications(&s,&pack,NULL),g4_license(&s,&pack),first,second,third);
        /* Long-running offer churn, not a substitute for 1000 combat sorties. */
        boot(42);for(unsigned i=0;i<1000;i++){CHECK(g4_wait(&s,&pack,s.revision,NULL,NULL)==G4_OK);}
        CHECK(s.tick==1000&&s.n_contract>250&&s.n_event>1000&&!strcmp(g4_ending(&s),"fixture.independent_settlement"));
        CHECK(save(&s,NULL));snapshot();printf("1000 operational waits: %u contracts, %u journal events, %zu snapshot bytes\n",s.n_contract,s.n_event,saved_n);
    }
    if(pack.agreements){
        const char *agreement="fixture.retainer", *product="fixture.test_weapon";g4_agreement_view av;
        boot(42);CHECK(g4_catalog_validate(&pack,&cat)==G4_UNAVAILABLE);
        cat.part[ACR_GEN1_CAT_HAND][2]=cat.part[ACR_GEN1_CAT_HAND][1];cat.part[ACR_GEN1_CAT_HAND][2].for_sale=0;cat.part[ACR_GEN1_CAT_HAND][2].price=1000;
        CHECK(g4_catalog_validate(&pack,&cat)==G4_OK&&!g4_product_available(&s,&pack,product));
        CHECK(!g4_agreement_eligible(&s,&pack,agreement)&&g4_agreement_change(&s,&pack,agreement,s.revision,1,save,NULL)==G4_UNAVAILABLE);
        CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_UNAVAILABLE);
        launch("fixture.defend");facts=play(1,0);a=s.contract[s.pending-1].action;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&g4_agreement_eligible(&s,&pack,agreement));
        /* Optional explicit export for SDL smoke testing: qualified by native fire above, not a fabricated success. */
        export_snapshot("G4_TEST_EXPORT_QUALIFIED");
        rev=s.revision;fail_io=1;CHECK(g4_agreement_change(&s,&pack,agreement,rev,1,save,NULL)==G4_IO&&s.revision==rev&&!get("fixture.retainer_work"));fail_io=0;
        CHECK(g4_agreement_change(&s,&pack,agreement,rev,1,save,NULL)==G4_OK&&s.tick==1);CHECK(g4_agreement_get(&s,&pack,agreement,&av)&&av.status==G4_AGREEMENT_ACTIVE&&av.offer&&av.due==4);snapshot();
        CHECK(g4_agreement_change(&s,&pack,agreement,rev,1,save,NULL)==G4_STALE);
        if(pack.version==7){
            other=s;
            CHECK(g4_accept(&s,&pack,av.offer,s.revision,save,NULL)==G4_OK);
            cat.part[ACR_GEN1_CAT_HAND][2].present=0;
            CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_UNAVAILABLE);
            cat.part[ACR_GEN1_CAT_HAND][2].present=1;
            CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);
            a=s.contract[s.pending-1].action;facts=play(0,0);
            CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK);
            CHECK(!s.hangar.owned[ACR_GEN1_CAT_HAND][2]&&!g4_product_available(&s,&pack,product));
            s=other;CHECK(save(&s,NULL));snapshot();
        }
        uint32_t first=av.offer;launch("fixture.retainer_work");a=s.contract[s.pending-1].action;facts=play(1,0);fail_io=1;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_IO&&s.pending==first&&!g4_product_available(&s,&pack,product)&&!g4_agreement_payment(&s,first));fail_io=0;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&receipt.reward==10000&&g4_agreement_payment(&s,first)==3000&&s.hangar.credits==receipt.credits+3000&&g4_product_available(&s,&pack,product));snapshot();
        rev=s.revision;CHECK(g4_submit(&s,&pack,a,&facts,&receipt,save,NULL)==G4_OK&&s.revision==rev&&g4_agreement_payment(&s,first)==3000);
        if(pack.version==7){
            export_snapshot("G4_TEST_EXPORT_AWARDED");
            unsigned awards=0;
            other=s;
            for(unsigned j=0;j<s.n_event;j++)if(s.event[j].kind==G4_EV_PROTOTYPE){
                awards++;CHECK(s.event[j].action==a&&s.event[j].instance==first);
                other.event[j].after++;
            }
            CHECK(awards==1&&g4_state_validate(&pack,&other)==G4_INVALID);
            CHECK(s.hangar.owned[ACR_GEN1_CAT_HAND][2]==1);
            CHECK(g4_quote(&s,&pack,&cat,ACR_GEN1_CAT_HAND,2,0)==800);
            CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_FIT,ACR_GEN1_SLOT_HAND,2,&shop,save,NULL)==G4_OK);
            snapshot();
            CHECK(!g4_bind_equipment(&pack,&s.hangar,b.f[0].weapon,0));
            int32_t cash=s.hangar.credits;
            CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_SELL,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_OK);
            CHECK(s.hangar.credits==cash+800);
            fail_io=1;
            CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_IO);
            CHECK(!s.hangar.owned[ACR_GEN1_CAT_HAND][2]&&s.hangar.credits==cash+800);
            fail_io=0;
            bad=pack;bad.product[0].discount=101;CHECK(g4_pack_validate(&bad,NULL)==G4_INVALID);
            bad=pack;bad.product[0].interval=0;CHECK(g4_pack_validate(&bad,NULL)==G4_INVALID);
            bad=pack;bad.product[0].max_weight=1;CHECK(g4_catalog_validate(&bad,&cat)==G4_UNAVAILABLE);
            bad=pack;bad.product[0].part=3;
            strcpy(bad.product[0].model,"moa.hand.3");strcpy(bad.product[0].texture,"moa.hand.3");
            CHECK(g4_pack_validate(&bad,NULL)==G4_OK&&g4_state_validate(&bad,&s)==G4_INVALID);
        }
        CHECK(g4_market_offers(&s,&pack,&cat,ACR_GEN1_CAT_HAND,2));CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_OK&&s.hangar.owned[ACR_GEN1_CAT_HAND][2]==1&&!cat.part[ACR_GEN1_CAT_HAND][2].for_sale);snapshot();
        if(pack.version==7){
            CHECK(s.hangar.credits==receipt.credits+3000);
            CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_FIT,ACR_GEN1_SLOT_HAND,2,&shop,save,NULL)==G4_OK);
            snapshot();
        }
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&g4_agreement_get(&s,&pack,agreement,&av)&&av.offer>first);uint32_t second=av.offer;
        if(pack.version==7){
            /* Branch the same snapshot to exercise a second real win as well as expiry. */
            other=s;
            CHECK(g4_accept(&s,&pack,second,s.revision,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[s.pending-1].action;
            facts=play(1,0);
            CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK);
            snapshot();
            unsigned count=0;
            for(unsigned i=0;i<s.n_event;i++)count+=s.event[i].kind==G4_EV_PROTOTYPE;
            CHECK(count==1&&g4_agreement_payment(&s,second)==3000);
            s=other;CHECK(save(&s,NULL));snapshot();
        }
        int32_t trust=s.org[2].trust;while(s.tick<av.due){CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);}
        CHECK(s.contract[second-1].status==G4_EXPIRED&&s.org[2].trust==trust-4&&g4_agreement_get(&s,&pack,agreement,&av)&&av.fulfilled==1&&av.breaches==1);snapshot();
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&g4_agreement_get(&s,&pack,agreement,&av)&&av.offer>second);uint32_t third=av.offer;
        CHECK(g4_accept(&s,&pack,third,s.revision,save,NULL)==G4_OK&&g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[s.pending-1].action;facts=play(0,1);CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&!g4_agreement_payment(&s,third));CHECK(g4_agreement_get(&s,&pack,agreement,&av)&&av.breaches==2);snapshot();
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK&&g4_agreement_get(&s,&pack,agreement,&av)&&av.offer>third);uint32_t fourth=av.offer;
        trust=s.org[2].trust;CHECK(g4_agreement_change(&s,&pack,agreement,s.revision,0,save,NULL)==G4_OK&&s.contract[fourth-1].status==G4_WITHDRAWN&&s.org[2].trust==trust&&!g4_product_available(&s,&pack,product)&&s.hangar.owned[ACR_GEN1_CAT_HAND][2]==1);snapshot();
        if(pack.version==7){
            CHECK(s.hangar.fitted[ACR_GEN1_SLOT_HAND]==2);
            CHECK(g4_quote(&s,&pack,&cat,ACR_GEN1_CAT_HAND,2,1)==800);
            printf("sponsor: first success award, replay, 800 C buy/sell, abort and fitted withdrawal verified\n");
        }
        CHECK(g4_agreement_get(&s,&pack,agreement,&av)&&av.status==G4_AGREEMENT_ENDED&&av.fulfilled==1&&av.breaches==2&&!av.offer);
        CHECK(!g4_market_offers(&s,&pack,&cat,ACR_GEN1_CAT_HAND,2)&&g4_agreement_change(&s,&pack,agreement,s.revision,1,save,NULL)==G4_UNAVAILABLE);
        if(pack.version<7)CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_FIT,ACR_GEN1_SLOT_HAND,2,&shop,save,NULL)==G4_OK);
        CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_SELL,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_OK&&s.hangar.stock[ACR_GEN1_CAT_HAND][2]>0);
        CHECK(g4_garage(&s,&pack,s.revision,&cat,G4_BUY,ACR_GEN1_CAT_HAND,2,&shop,save,NULL)==G4_UNAVAILABLE);snapshot();
        other=s;for(unsigned i=0;i<other.n_event;i++)if(other.event[i].kind==G4_EV_AGREEMENT_PAY){other.event[i].after++;break;}CHECK(g4_state_validate(&pack,&other)==G4_INVALID);
        bad=pack;strcpy(bad.agreement[0].job,"missing");CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);bad=pack;bad.product[0].part=ACR_GEN1_PART_MAX;CHECK(g4_pack_validate(&bad,&list)==G4_INVALID);
        printf("business: standing work %u fulfilled, %u breaches; release, ownership retention, withdrawal and no duplicate bonus passed\n",av.fulfilled,av.breaches);
    }
    if(pack.version>=6){
        const char *lynx="fixture.raven.lynx";g4_raven_view v;uint32_t fee=0;int avail=0;
        uint32_t id=wing_offer();CHECK(!strcmp(g4_consort_quote(&s,&pack,id,&fee,&avail),lynx)&&avail&&fee==4000);
        CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);snapshot();CHECK(g4_cancel(&s,&pack,s.revision,save,NULL)==G4_OK&&!s.contract[id-1].consort[0]&&s.hangar.credits==80000);
        CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;snapshot();CHECK(g4_technical_rollback(&s,&pack,s.revision,a,save,NULL)==G4_OK&&!s.contract[id-1].consort[0]&&s.hangar.credits==80000);
        CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;snapshot();
        support_battle(1,0);CHECK(g4_native_action_facts(&s,&pack,a,&b,0,0,0,0,&facts)==G4_OK&&facts.support==G4_SUPPORT_SURVIVED&&facts.ammo==0);
        b.f[1].team=1;CHECK(g4_native_action_facts(&s,&pack,a,&b,0,0,0,0,&facts)==G4_CONFLICT);b.f[1].team=0;
        fail_io=1;CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_IO&&s.pending==id&&s.hangar.credits==80000&&!g4_consort_payment(&s,id));fail_io=0;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&receipt.reward==18000&&g4_consort_payment(&s,id)==4000&&s.hangar.credits==94000&&s.tick==11);
        CHECK(g4_raven_get(&s,&pack,lynx,&v)&&v.consort_jobs==1&&v.fate==G4_RAVEN_ACTIVE);CHECK(g4_arena_quote(&s,&pack,lynx,NULL));snapshot();rev=s.revision;
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.revision==rev&&s.hangar.credits==94000);
        other=s;for(unsigned i=0;i<other.n_event;i++)if(other.event[i].kind==G4_EV_CONSORT_FEE){other.event[i].after++;break;}CHECK(g4_state_validate(&pack,&other)==G4_INVALID);
        int notice=0;for(unsigned i=0;i<s.n_event;i++)if(!strcmp(s.event[i].subject,"fixture.wing_success")&&s.event[i].kind==G4_EV_NOTICE)notice++;CHECK(notice==1);
        id=wing_offer();CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;support_battle(1,1);
        CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&s.contract[id-1].facts.support==G4_SUPPORT_WITHDREW&&s.hangar.credits==76000&&g4_consort_payment(&s,id)==4000);snapshot();
        id=wing_offer();CHECK(g4_accept(&s,&pack,id,s.revision,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;support_battle(0,0);
        CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.contract[id-1].facts.support==0&&!g4_consort_payment(&s,id));snapshot();
        /* Hostile native turret fire downs the hired AC while the player stays alive. */
        id=wing_offer();CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;support_battle(1,2);
        CHECK(g4_submit_native(&s,&pack,a,&b,0,1,0,0,&receipt,save,NULL)==G4_OK&&s.contract[id-1].facts.support==G4_SUPPORT_DOWNED);
        CHECK(g4_raven_get(&s,&pack,lynx,&v)&&v.fate==G4_RAVEN_MISSING&&v.consort_downed==1&&!g4_arena_quote(&s,&pack,lynx,NULL));snapshot();
        CHECK(g4_wait(&s,&pack,s.revision,save,NULL)==G4_OK);uint32_t next=0;for(unsigned i=id;i<s.n_contract;i++)if(!strcmp(s.contract[i].template_id,"fixture.wing"))next=s.contract[i].id;CHECK(next>id&&g4_consort_quote(&s,&pack,next,&fee,&avail)&&!avail&&g4_accept_with_consort(&s,&pack,next,s.revision,1,save,NULL)==G4_UNAVAILABLE);
        id=wing_offer();CHECK(g4_accept_with_consort(&s,&pack,id,s.revision,1,save,NULL)==G4_OK);CHECK(g4_launch(&s,&pack,s.revision,&cat,&list,1,save,NULL)==G4_OK);a=s.contract[id-1].action;support_battle(1,3);CHECK(g4_submit_native(&s,&pack,a,&b,0,0,0,0,&receipt,save,NULL)==G4_OK&&s.contract[id-1].status==G4_FAILED&&s.contract[id-1].facts.support==G4_SUPPORT_SURVIVED&&g4_consort_payment(&s,id)==4000);snapshot();
        printf("consorts: native allied AI win, solo win, abort, fee replay/rollback, combat-generated casualty and player defeat verified\n");
    }
    printf("career fixture: cross-system branches, native settlement, pending replay and deterministic snapshots passed\n");return 0;
}
