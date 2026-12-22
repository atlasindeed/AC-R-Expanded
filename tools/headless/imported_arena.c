/* Imported-data headless pilot benchmark. Uses production demo_data's
 * part/animation/roster compilation and native battle, without rendering.
 * Optional standing-pose weapon geometry uses the production online path. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo_data.h"
#include "demo_data_posix.h"
#include "demo_combat_geometry.h"
#include <math.h>
#include "acr_gen1_ai.h"
#include "acr_gen1_stage.h"
#include "acr_replay.h"

static demo_ac ac[2];
static acr_gen1_battle b;
static acr_gen1_ai ai[2];
static acr_gen1_catalog cat;
static acr_gen1_rogue_foe roster[512];
static const int builds[3][SLOT_COUNT]={{0,0,5,1,0,1,0,40,0,0,3},{0,4,5,2,0,16,0,40,4,2,6},{2,7,5,7,0,25,255,255,5,4,12}};
static const uint16_t masks[]={0,392,3976};
typedef struct pilot_metrics {
    unsigned fire_steps, blade_steps, boost_steps, quick_requests, drained_steps, air_steps, switch_requests;
    uint64_t distance_sum, energy_sum;
    unsigned ammo_start, ammo_end;
    unsigned muzzle_count, barrel_count, tube_count, intercept, blade_origin;
    unsigned gun_steps, missile_steps, gun_inner_steps, gun_lock_steps, missile_lock_steps, jam_steps, acquisition_reset_steps, actual_switches;
    unsigned selected_ranged_steps, selected_in_range_steps, any_in_range_steps, no_ranged_ammo_steps;
} pilot_metrics;
static const char *tiers[]={"stock","mid","meta"};
static int load_stage(const char *root,int id,acr_gen1_stage *s,int32_t start[2][4]){
    char path[1024]; snprintf(path,sizeof path,"%s/stages/%02d/collision.obj",root,id);char *o=SDL_LoadFile(path,NULL);
    snprintf(path,sizeof path,"%s/stages/%02d/collision.txt",root,id);char *g=SDL_LoadFile(path,NULL);
    snprintf(path,sizeof path,"%s/stages/%02d/stage.toml",root,id);char *t=SDL_LoadFile(path,NULL);
    int ok=o&&g&&t&&acr_gen1_stage_parse(o,s)&&acr_gen1_stage_parse_game(g,s);
    for(int k=0;ok&&k<2;k++){char key[32];snprintf(key,sizeof key,"start_%d = [",k+1);char *p=strstr(t,key);
        ok=p&&sscanf(p+strlen(key),"%d, %d, %d, %d",&start[k][0],&start[k][1],&start[k][2],&start[k][3])==4;}
    const char *p=t?strstr(t,"\nout_of_area = ["):NULL;
    if(ok&&p){p=strchr(p+1,'\n');if(!p)ok=0;else {++p;
        while(s->bounds<ACR_GEN1_STAGE_BOUNDS){int v[7];while(*p==' '||*p=='\n'||*p=='\r')++p;if(*p==']')break;
            if(sscanf(p,"[%d, %d, %d, %d, %d, %d, %d]",v,v+1,v+2,v+3,v+4,v+5,v+6)!=7||v[6]<0||v[6]>7){ok=0;break;}
            acr_gen1_stage_bound *bb=&s->bound[s->bounds++];for(int k=0;k<3;k++){bb->lo[k]=v[k];bb->hi[k]=v[k+3];}bb->bit=(uint8_t)v[6];
            p=strchr(p,'\n');if(!p){ok=0;break;}++p;
        }}}
    free(o);free(g);free(t);return ok;
}
/* One companion CSV row per equipped weapon. The normal match CSV stays stable. */
static void weapon_report(int tier,int stage,int modern,unsigned seed,int swap){
    for(int k=0;k<2;++k){
        const acr_gen1_fighter *f=&b.f[k];
        for(int j=0;j<f->weapons;++j){
            const acr_gen1_weapon *w=&f->weapon[j];
            const acr_gen1_weapon_metrics *m=&b.metrics[k][j];
            fprintf(stderr,"weapon-v1,%s,%d,%s,%u,%d,%d,%d,\"",tiers[tier],stage,
                    modern?"modern":"legacy",seed,swap,k,j);
            for(size_t n=0;n<sizeof w->name && w->name[n];++n){
                unsigned char c=w->name[n];
                if(c=='"')fputc('"',stderr);
                fputc(c>=32 && c<127 ? c : '?',stderr);
            }
            fprintf(stderr,"\",%d,%d,%d,%u,%u,%u,%u,%u,%u,%u\n",f->ap_max,w->ammo,f->ammo[j],
                    m->launches,m->children,m->contacts,m->direct_ap,m->blast_ap,m->melee_ap,m->self_ap);
        }
    }
}

static int run(const char *root,acr_gen1_stage *s,int32_t start[2][4],const acr_gen1_rogue_foe *foe,int tier,int modern,int swap,unsigned seed,int seconds,int id,int geometry,int policy,int foe_policy,int timed_objective,int defense,int foe_defense){
    int parts[2][SLOT_COUNT];memcpy(parts[0],builds[tier],sizeof parts[0]);for(int k=0;k<SLOT_COUNT;k++)parts[1][k]=foe->parts[k];
    acr_gen1_hangar h={0};for(int k=0;k<SLOT_COUNT;k++)h.fitted[k]=(uint8_t)parts[0][k];h.options=masks[tier];
    acr_gen1_fit_build fit; acr_gen1_garage_build(&h,&cat,&fit);
    if(acr_gen1_fit_repair(&fit,ACR_GEN1_SLOT_COUNT)||acr_gen1_fit_check(&fit,NULL)){fprintf(stderr,"illegal player build %s\n",tiers[tier]);return 0;}
    pilot_metrics met[2]={{0}};
    memset(&b,0,sizeof b);b.count=2;b.stage=s;b.step_rate=60;b.gen1_rate=22;b.step_ms=1000/60;b.rng=seed;
    for(int k=0;k<2;k++){
        char err[256]="";unsigned options=k?foe->options:masks[tier];
        if(!demo_load_options(root,parts[k],(uint16_t)options,&ac[k],err,sizeof err)){fprintf(stderr,"load: %s\n",err);return 0;}
        demo_ac *d=&ac[k];acr_gen1_fighter *f=&b.f[k];d->def.stage=s;d->def.step_rate=60;d->def.gen1_rate=22;
        if(k&&foe->ai.rebel)acr_gen1_human_plus_energy(&d->def.stats,foe->ai.rebel);
        f->def=&d->def;f->ap=f->ap_max=d->ap;f->shell_factor=d->shell_factor;f->energy_factor=d->energy_factor;
        demo_model model={0};
        if(geometry){
            if(d->model<0||!demo_model_load(root,d->model,parts[k],NULL,&model)){
                fprintf(stderr,"missing model for %s fighter %d set %d\n",tiers[tier],k,d->model);return 0;
            }
            if(demo_core_single_booster(d->names[SLOT_CORE]))demo_model_single_booster(&model);
            demo_weapon_muzzles(&model,d);
        }
        f->weapons=(uint8_t)d->weapons;for(int w=0;w<d->weapons;w++){f->weapon[w]=d->weapon[w];f->ammo[w]=d->weapon[w].ammo;}
        if(geometry){
            demo_fighter_tubes(&model,f);demo_fighter_intercept(&model,f);demo_fighter_blade(&model,f);
            demo_model_free(&model);
        }
        for(int w=0;w<f->weapons;w++){
            const acr_gen1_weapon *wp=&f->weapon[w];
            if(id==11 && seed==1 && !swap && !modern)fprintf(stderr,"%s side %d weapon %d %s kind %d range %d lock_range %d box %d/%d inner %d/%d lock_value %d attack %d\n",tiers[tier],k,w,wp->name,wp->kind,wp->range,wp->lock_range,wp->box_w,wp->box_h,wp->inner_w,wp->inner_h,wp->lock_value,wp->attack);
            met[k].ammo_start+=f->ammo[w];met[k].muzzle_count+=!!wp->muzzle_ok;
            for(int q=0;q<4;q++)met[k].barrel_count+=!!(wp->barrel_ok&(1u<<q));
            if(wp->tubes_posed)met[k].tube_count+=wp->tubes[0]+wp->tubes[1];
        }
        met[k].intercept=f->intercept_at_ok;met[k].blade_origin=f->blade_at_ok;
        if(geometry&&!met[k].muzzle_count){fprintf(stderr,"no model-derived muzzle for fighter %d\n",k);return 0;}
        f->intercept_shot=f->swing_target=f->last_missile=-1;f->target=-1;f->team=(uint8_t)k;f->modern=(uint8_t)(!k||modern);
        f->legs=(uint8_t)(parts[k][SLOT_LEGS]>=27?ACR_GEN1_LEGS_TRACKS:parts[k][SLOT_LEGS]>=21?ACR_GEN1_LEGS_FOUR:ACR_GEN1_LEGS_TWO);
        d->def.cruise_pct=(uint8_t)(f->legs==ACR_GEN1_LEGS_TWO?ACR_GEN1_CRUISE_PCT:ACR_GEN1_CRUISE_HEAVY_PCT);
        f->human_plus=(uint8_t)(k&&foe->ai.rebel);f->stealth=d->stealth;f->noise_canceler=d->noise_canceler;f->jammer=(options&ACR_GEN1_OPTION_JAMMER)!=0;
        const int32_t *st=start[k^swap];acr_gen1_ac_spawn(&f->ac,&d->def,st[0]*64,st[2]*64,(uint16_t)st[3]);f->ac.y=f->ac.py=f->ac.sy=st[1]*64;
        acr_gen1_ai_profile prof;if(k)prof=foe->ai;else acr_gen1_ai_preset(&prof,ACR_GEN1_AI_BALANCED);
        prof.brain=k&&!modern?ACR_GEN1_BRAIN_ORIGINAL:ACR_GEN1_BRAIN_UTILITY;if(!k||modern)prof.skill=100;
        acr_gen1_ai_init(&ai[k],&prof,seed^(0x1234u+(unsigned)k*977u));
        ai[k].acquisition_policy=(uint8_t)(k?foe_policy:policy);
        ai[k].energy_policy=(uint8_t)(k?foe_defense:defense);
    }
    acr_gen1_battle_retarget(&b);const int hx=(s->hi[0]-s->lo[0])/2,hz=(s->hi[2]-s->lo[2])/2;int half=(hx<hz?hx:hz)*7/10;
    unsigned prev_weapon[2]={b.f[0].current,b.f[1].current}, prev_progress[2]={0,0};
    int min_en[2]={b.f[0].ac.energy,b.f[1].ac.energy},lock[2]={0},steps=0,result=0;
    for(;steps<seconds*60&&!result;){acr_gen1_input in[2]={{0}};acr_gen1_actions act[2]={{0}};
        for(int k=0;k<2;k++)acr_gen1_ai_step_timed(&ai[k],&b,k,half,timed_objective?(seconds*60-steps)*1000/60:-1,&in[k],&act[k]);
        acr_gen1_battle_step(&b,in,act);++steps;
        const double dx=((double)b.f[0].ac.x-b.f[1].ac.x)/64.0,dz=((double)b.f[0].ac.z-b.f[1].ac.z)/64.0;
        const unsigned distance=(unsigned)sqrt(dx*dx+dz*dz);
        for(int k=0;k<2;k++){
            const acr_gen1_fighter *f=&b.f[k];pilot_metrics *m=&met[k];
            lock[k]+=!!f->locked;if(f->ac.energy<min_en[k])min_en[k]=f->ac.energy;
            m->fire_steps+=!!act[k].fire;m->blade_steps+=!!act[k].blade;
            m->boost_steps+=!!in[k].boost;m->quick_requests+=!!in[k].quick;m->switch_requests+=!!act[k].next_weapon;
            m->drained_steps+=!!f->ac.drained;m->air_steps+=f->ac.state==ACR_GEN1_AIR;
            int any_ammo=0,any_in_range=0;
            for(int w=0;w<f->weapons;w++){
                const acr_gen1_weapon *wp=&f->weapon[w];
                if(wp->kind==ACR_GEN1_BLADE||(wp->ammo&&!f->ammo[w]))continue;
                any_ammo=1;
                const int reach=wp->lock_range&&wp->lock_range<wp->range?wp->lock_range:wp->range;
                const int in_range=reach>0&&distance<=(unsigned)reach;
                any_in_range|=in_range;
                if(w==f->current){m->selected_ranged_steps++;m->selected_in_range_steps+=in_range;}
            }
            if(f->current<f->weapons){
                const acr_gen1_weapon *w=&f->weapon[f->current];
                if(w->kind==ACR_GEN1_GUN){
                    ++m->gun_steps; m->gun_lock_steps+=!!f->locked;
                    acr_gen1_weapon inner=*w;
                    inner.box_w=w->inner_w?w->inner_w:w->box_w;
                    inner.box_h=w->inner_h?w->inner_h:w->box_h;
                    m->gun_inner_steps+=!!acr_gen1_in_lock_box(&b,k,&inner);
                }else if(w->kind==ACR_GEN1_MISSILE){++m->missile_steps;m->missile_lock_steps+=f->locks>0;}
                unsigned progress=f->lock_wait+f->lock_lead+f->lock_count+f->locks;
                m->acquisition_reset_steps+=prev_progress[k]>0&&!progress;
                prev_progress[k]=progress;
            }
            m->actual_switches+=prev_weapon[k]!=f->current;prev_weapon[k]=f->current;
            m->jam_steps+=!!f->jam_ticks;
            m->any_in_range_steps+=any_in_range;m->no_ranged_ammo_steps+=!any_ammo;
            m->distance_sum+=distance;m->energy_sum+=f->ac.energy>0?(unsigned)f->ac.energy:0;
        }
        result=acr_gen1_battle_result(&b,0);
    }
    const char *metrics=getenv("ACR_WEAPON_METRICS");
    if(metrics && !strcmp(metrics,"1"))weapon_report(tier,id,modern,seed,swap);
    int timed=!result;if(timed)result=acr_gen1_battle_result(&b,1);
    printf("%s,%d,%s,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u",tiers[tier],id,modern?"modern":"legacy",seed,swap,steps,timed,result,b.f[0].ap,b.f[1].ap,min_en[0],min_en[1],lock[0],lock[1],b.gun_launch[0][2],b.gun_direct_hit[0][2],b.gun_launch[0][1],b.gun_direct_hit[0][1],b.gun_launch[1][2],b.gun_direct_hit[1][2],b.gun_launch[1][1],b.gun_direct_hit[1][1]);
    printf(",%s",geometry?"posed":"standin");
    for(int k=0;k<2;k++){
        pilot_metrics *m=&met[k];for(int w=0;w<b.f[k].weapons;w++)m->ammo_end+=b.f[k].ammo[w];
        printf(",%u,%u,%u,%u,%u,%u,%u,%llu,%llu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u",m->fire_steps,m->blade_steps,m->boost_steps,m->quick_requests,m->switch_requests,m->drained_steps,m->air_steps,(unsigned long long)(m->distance_sum/steps),(unsigned long long)(m->energy_sum/steps),m->ammo_start,m->ammo_end,m->muzzle_count,m->barrel_count,m->tube_count,m->intercept,m->blade_origin,m->selected_ranged_steps,m->selected_in_range_steps,m->any_in_range_steps,m->no_ranged_ammo_steps);
    }
    for(int k=0;k<2;k++){
        pilot_metrics *m=&met[k];
        printf(",%u,%u,%u,%u,%u,%u,%u,%u",m->gun_steps,m->missile_steps,m->gun_inner_steps,m->gun_lock_steps,m->missile_lock_steps,m->jam_steps,m->acquisition_reset_steps,m->actual_switches);
    }
    putchar('\n');fflush(stdout);return 1;
}
/* Parse one ASCII field through its required terminator, including the
 * final NUL. The cutoff check also handles single-digit limits. */
static int decimal(const char *s, char end, int low, int high, int *out){
    int value=0;
    if(*s<'0'||*s>'9')return 0;
    do {
        int digit=*s++-'0';
        if(value>high/10||(value==high/10&&digit>high%10))return 0;
        value=value*10+digit;
    } while(*s>='0'&&*s<='9');
    if(*s!=end||value<low)return 0;
    *out=value;
    return 1;
}

static int number(const char *s,const char *name,int low,int high,int *out){
    if(decimal(s,'\0',low,high,out))return 1;
    fprintf(stderr,"invalid %s (expected decimal %d..%d)\n",name,low,high);
    return 0;
}

int main(int argc,char **argv){
    if(argc<2||argc>12){fprintf(stderr,"usage: acr-imported-arena <import> [stage=11] [seconds=120] [seeds=1] [posed|standin] [player_policy=5] [foe_policy=5] [timed|untimed] [player_defense=6] [foe_defense=6] [arena:rank=8:17]\n");return 2;}
    int id=11,seconds=120,seeds=1,arena=8,rank=17;
    int policy=ACR_AI_ACQ_STANDOFF,foe_policy=ACR_AI_ACQ_STANDOFF;
    int defense=ACR_AI_DEFENSE_AUTO,foe_defense=ACR_AI_DEFENSE_AUTO;
    if(argc>2&&!number(argv[2],"stage",0,40,&id))return 2;
    if(argc>3&&!number(argv[3],"seconds",1,300,&seconds))return 2;
    if(argc>4&&!number(argv[4],"seeds",1,20,&seeds))return 2;
    int geometry=argc<6||!strcmp(argv[5],"posed");
    if(!geometry&&strcmp(argv[5],"standin")){
        fprintf(stderr,"invalid geometry (expected posed or standin)\n");return 2;
    }
    if(argc>6&&!number(argv[6],"player policy",0,ACR_AI_ACQ_PRESSURE,&policy))return 2;
    if(argc>7&&!number(argv[7],"foe policy",0,ACR_AI_ACQ_PRESSURE,&foe_policy))return 2;
    int timed_objective=argc<9||!strcmp(argv[8],"timed");
    if(!timed_objective&&strcmp(argv[8],"untimed")){
        fprintf(stderr,"invalid objective (expected timed or untimed)\n");return 2;
    }
    if(argc>9&&!number(argv[9],"player defense",0,ACR_AI_DEFENSE_FUSE,&defense))return 2;
    if(argc>10&&!number(argv[10],"foe defense",0,ACR_AI_DEFENSE_FUSE,&foe_defense))return 2;
    if(argc>11){
        const char *colon=strchr(argv[11],':');
        if(!colon||!decimal(argv[11],':',0,8,&arena)||!decimal(colon+1,'\0',1,255,&rank)){
            fprintf(stderr,"invalid opponent selector (expected arena:rank, 0..8:1..255)\n");return 2;
        }
    }
    if(!demo_catalog(argv[1],&cat,NULL)){fprintf(stderr,"missing catalogue\n");return 2;}
    int n=demo_rogue_roster(argv[1],roster,512,NULL);const acr_gen1_rogue_foe *foe=NULL;
    for(int k=0;k<n;k++)if(roster[k].arena==arena&&roster[k].rank==rank){
        if(foe){fprintf(stderr,"ambiguous imported opponent %d:%d\n",arena,rank);return 2;}
        foe=&roster[k];
    }
    if(!foe || (argc<=11 && strcmp(foe->pilot,"EX300"))){fprintf(stderr,"opponent %d:%d not imported\n",arena,rank);return 2;}
    fprintf(stderr,"opponent %d:%d %s\n",arena,rank,foe->pilot);
    acr_gen1_stage s={0};int32_t start[2][4];if(!load_stage(argv[1],id,&s,start)){fprintf(stderr,"stage load failed\n");acr_gen1_stage_free(&s);return 2;}
    /* One versioned JSON line in the companion log. Keep CSV and legacy diagnostics intact. */
    fprintf(stderr,"{\"schema\":\"acr-imported-arena/v1\",\"replay_rules\":%d,"
            "\"stage\":%d,\"seconds\":%d,\"seeds\":%d,\"geometry\":\"%s\",\"objective\":\"%s\","
            "\"player_policy\":%d,\"foe_policy\":%d,\"player_defense\":%d,\"foe_defense\":%d,"
            "\"arena\":%d,\"rank\":%d}\n",
            ACR_REPLAY_RULES,id,seconds,seeds,geometry?"posed":"standin",timed_objective?"timed":"untimed",
            policy,foe_policy,defense,foe_defense,arena,rank);
    fprintf(stderr,"player policy %d, foe policy %d, objective %s, defense %d/%d\n",policy,foe_policy,timed_objective?"timed":"untimed",defense,foe_defense);
    fprintf(stderr,"imported stage %d: %u polygons, %u areas, %u bounds; roster %d; opponent options %u plus %u\n",id,s.polys,s.areas,s.bounds,n,foe->options,foe->ai.rebel);
    printf("tier,stage,opponent,seed,swap,steps,timed,result,ap_player,ap_foe,min_energy_player,min_energy_foe,lock_steps_player,lock_steps_foe,acquired_launch_player,acquired_hit_player,barrel_launch_player,barrel_hit_player,acquired_launch_foe,acquired_hit_foe,barrel_launch_foe,barrel_hit_foe,geometry");
    const char *fields[]={"fire_steps","blade_steps","boost_steps","quick_requests","switch_requests","drained_steps","air_steps","mean_distance","mean_energy","ammo_start","ammo_end","muzzles","barrels","posed_tubes","intercept_origin","blade_origin","selected_ranged_steps","selected_in_range_steps","any_in_range_steps","no_ranged_ammo_steps"};
    for(int k=0;k<2;k++)for(unsigned j=0;j<sizeof fields/sizeof fields[0];j++)printf(",%s_%s",fields[j],k?"foe":"player");
    const char *detail[]={"gun_steps","missile_steps","gun_inner_steps","gun_lock_steps","missile_lock_steps","jam_steps","acquisition_reset_steps","actual_switches"};
    for(int k=0;k<2;k++)for(unsigned j=0;j<sizeof detail/sizeof detail[0];j++)printf(",%s_%s",detail[j],k?"foe":"player");
    putchar('\n');
    for(int tier=0;tier<3;tier++)for(int mode=0;mode<2;mode++)for(int seed=1;seed<=seeds;seed++)for(int swap=0;swap<2;swap++)if(!run(argv[1],&s,start,foe,tier,mode,swap,(unsigned)seed,seconds,id,geometry,policy,foe_policy,timed_objective,defense,foe_defense)){acr_gen1_stage_free(&s);return 2;}
    acr_gen1_stage_free(&s);return 0;
}
