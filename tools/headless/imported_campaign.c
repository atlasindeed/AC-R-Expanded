/* Real imported campaign/arena metadata, production progression rules.
 * Combat outcomes are scripted, not victories achieved by the pilot. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo_data.h"
#include "demo_data_posix.h"
#include "acr_gen1_arena.h"
#include "acr_gen1_missions.h"
#include "acr_gen1_mspec.h"

static acr_gen1_catalog cat;
static acr_gen1_rogue_foe foes[512];
static acr_gen1_mission_list list;
static acr_gen1_moa_mail mail[ACR_GEN1_MOA_MAILS];
static acr_gen1_moa_tables tables;
static acr_gen1_mspec spec;
static acr_gen1_arena_world world;
static unsigned killed[20][50];
static char savebuf[65536];

static int roundtrip(acr_gen1_mission_record *rec, acr_gen1_arena *arena) {
    static acr_gen1_mission_record r;
    acr_gen1_arena a;
    size_t n = acr_gen1_mission_record_write(rec, savebuf, sizeof savebuf);
    if (n >= sizeof savebuf) return 0;
    acr_gen1_mission_record_read(&r, savebuf);
    if (r.sorties != rec->sorties || r.successes != rec->successes || r.failures != rec->failures ||
        memcmp(&r.moa, &rec->moa, sizeof r.moa)) return 0;
    acr_gen1_moa_marks m1,m2; acr_gen1_moa_marks_of(&r,m1); acr_gen1_moa_marks_of(rec,m2);
    if (memcmp(m1,m2,sizeof m1)) return 0;
    n=acr_gen1_arena_write(arena,savebuf,sizeof savebuf);
    if(n>=sizeof savebuf || !acr_gen1_arena_read(&a,savebuf) || acr_gen1_arena_sync(&a,&world) || memcmp(&a,arena,sizeof a)) return 0;
    *rec=r; *arena=a; return 1;
}
static int fight(acr_gen1_mission_record *rec, acr_gen1_arena *arena, int a, int target, int *wins) {
    const int disc=acr_gen1_arena_holder(arena,a,target);
    if(disc<1 || acr_gen1_arena_can_challenge(arena,a,target,a>=1&&a<=4?a:0,0)!=ACR_GEN1_ARENA_OK) return 0;
    int first=!arena->a[a].beaten[disc-1];
    acr_gen1_arena_payout p;
    if(!acr_gen1_arena_result(arena,&world,a,target,1,&p)||!p.won) return 0;
    if(a==0) acr_gen1_moa_after_arena(&rec->moa,acr_gen1_arena_rank(arena,0),first);
    ++*wins; return 1;
}
static int target(const acr_gen1_arena *a,int ladder,int below) {
    int me=acr_gen1_arena_rank(a,ladder), legs=ladder>=1&&ladder<=4?ladder:0;
    for(int r=me-1;r>=1;--r) if(acr_gen1_arena_can_challenge(a,ladder,r,legs,0)==ACR_GEN1_ARENA_OK) return r;
    if(below) for(int r=me+1;r<=a->a[ladder].places;++r)
        if(!acr_gen1_arena_defeated(a,ladder,r)&&acr_gen1_arena_can_challenge(a,ladder,r,legs,0)==ACR_GEN1_ARENA_OK) return r;
    return 0;
}
static int route(int high,int hide,int middle,unsigned *coverage) {
    static acr_gen1_mission_record rec;
    memset(&rec,0,sizeof rec); acr_gen1_arena arena; acr_gen1_arena_new(&arena,&world);
    int wins=0, missions=0, gifts=0, final=0, ok=1;
    unsigned booked=0;
    printf("route policy=%s raven_actions=%d chapter4=%s\n",high?"highest":"lowest",hide,middle?"11":"default");
    for(int i=0;i<200 && !rec.moa.finished;++i) {
        acr_gen1_moa_marks marks; acr_gen1_moa_marks_of(&rec,marks);
        acr_gen1_moa_mail_deliver(&rec.moa,&tables,marks,NULL,0);
        int slot=-1;
        for(int k=0;k<20;++k) if(acr_gen1_moa_offered(&rec.moa,&tables,marks,k)){slot=k;if(!high)break;}
        /* Lowest and highest always skip the middle of the three offers. */
        if(middle && rec.moa.chapter==4) {
            if(!acr_gen1_moa_offered(&rec.moa,&tables,marks,11)) return 0;
            slot=11;
        }
        if(slot<0) {
            int r=target(&arena,0,1);
            if(!r || !fight(&rec,&arena,0,r,&wins)) {ok=0;break;}
            printf(" arena win -> chapter=%d points=%u rank=%d\n",rec.moa.chapter,rec.moa.points,acr_gen1_arena_rank(&arena,0));
        } else {
            if(acr_gen1_moa_offered(&rec.moa,&tables,marks,19) ||
               (booked & (1u<<slot))) return 0;
            int before=rec.moa.chapter;
            if(hide) for(int d=1;d<50;++d) if(killed[slot][d]) acr_gen1_arena_mission_kill(&arena,d);
            if(slot==18) {
                if(acr_gen1_moa_chain(slot,1)!=19 || acr_gen1_moa_chain(slot,0)!=-1 ||
                   acr_gen1_moa_chain(19,1)!=-1 || acr_gen1_moa_has_report(slot) ||
                   acr_gen1_moa_has_report(19)) return 0;
                /* Simulate a failed chained finale, then a successful retry. */
                acr_gen1_mission_book(&rec,"MOA-18",0);
                acr_gen1_moa_after_mission(&rec.moa,0,acr_gen1_arena_rank(&arena,0),NULL);
                acr_gen1_moa_marks_of(&rec,marks);
                if(!acr_gen1_moa_offered(&rec.moa,&tables,marks,18)||acr_gen1_moa_ending_pending(&rec.moa,marks)||!roundtrip(&rec,&arena)){ok=0;break;}
                if(rec.moa.chapter!=before || marks[18]!=ACR_GEN1_MISSION_FAILED_BIT ||
                   marks[19] || rec.failures!=1 || rec.sorties!=rec.successes+1) return 0;
                final=1;
            }
            char id[16];snprintf(id,sizeof id,"MOA-%02d",slot);
            acr_gen1_mission_book(&rec,id,1);
            acr_gen1_moa_gift gift;acr_gen1_moa_after_mission(&rec.moa,1,acr_gen1_arena_rank(&arena,0),&gift);
            if(before!=rec.moa.chapter) acr_gen1_arena_story_rank(&arena,rec.moa.chapter);
            booked |= 1u<<slot;
            gifts+=gift.credits; ++missions;
            printf(" mission %02d -> chapter=%d points=%u rank=%d\n",slot,rec.moa.chapter,rec.moa.points,acr_gen1_arena_rank(&arena,0));
            acr_gen1_moa_marks_of(&rec,marks);
            if(!(marks[slot]&ACR_GEN1_MISSION_DONE_BIT) || marks[19]) return 0;
            if(slot==18 && (!(marks[18]&ACR_GEN1_MISSION_FAILED_BIT) ||
                !acr_gen1_moa_ending_pending(&rec.moa,marks))) return 0;
            if(acr_gen1_moa_ending_pending(&rec.moa,marks)) {
                if(!roundtrip(&rec,&arena)){ok=0;break;}
                acr_gen1_moa_finish(&rec.moa);acr_gen1_arena_game_end(&arena);
            }
        }
        acr_gen1_moa_marks_of(&rec,marks); acr_gen1_moa_mail_deliver(&rec.moa,&tables,marks,NULL,0);
        if(!roundtrip(&rec,&arena)){ok=0;break;}
    }
    printf(" story %s chapter=%d missions=%d arena_wins=%d rank=%d gifts=%d mail=%u\n",ok&&rec.moa.finished?"complete":"BLOCKED",rec.moa.chapter,missions,wins,acr_gen1_arena_rank(&arena,0),gifts,rec.moa.mails);
    if(!ok||!rec.moa.finished||!final||gifts!=100000) return 0;
    acr_gen1_moa_marks marks; acr_gen1_moa_marks_of(&rec,marks);
    for(int k=0;k<20;++k) if(!acr_gen1_moa_offered(&rec.moa,&tables,marks,k)) return 0;
    if(rec.moa.chapter!=22 || rec.successes!=16 || rec.failures!=1 || rec.sorties!=17 ||
       (middle && !(booked & (1u<<11))) || acr_gen1_moa_ending_pending(&rec.moa,marks)) return 0;
    *coverage |= booked;
    int exwins=0;
    for(int a=0;a<=8;++a) {
        if(acr_gen1_arena_open(&arena,a)!=ACR_GEN1_ARENA_OK){printf(" EX BLOCKED arena=%d main_rank=%d\n",a,acr_gen1_arena_rank(&arena,0));return 0;}
        for(int i=0;i<100&&acr_gen1_arena_rank(&arena,a)>1;++i) {
            int r=target(&arena,a,0);if(!r||!fight(&rec,&arena,a,r,&exwins))break;
        }
        if(acr_gen1_arena_rank(&arena,a)!=1){printf(" LADDER BLOCKED arena=%d rank=%d\n",a,acr_gen1_arena_rank(&arena,a));return 0;}
        if(!roundtrip(&rec,&arena))return 0;
        printf(" ladder %d topped\n",a);
    }
    printf(" PASS all nine ladders topped; postgame wins=%d\n",exwins);return 1;
}
int main(int argc,char **argv) {
    if(argc!=2){fprintf(stderr,"usage: acr-imported-campaign <import-root>\n");return 2;}
    char path[4096];snprintf(path,sizeof path,"%s/missions/missions.toml",argv[1]);char *m=SDL_LoadFile(path,NULL);
    snprintf(path,sizeof path,"%s/missions/mail-moa.toml",argv[1]);char *t=SDL_LoadFile(path,NULL);
    if(!m||!t||acr_gen1_missions_build(&list,m)!=20||!acr_gen1_moa_mail_read(t,&tables,mail)||!demo_catalog(argv[1],&cat,NULL)){fprintf(stderr,"missing campaign inputs\n");free(m);free(t);return 2;}
    free(m);free(t);acr_gen1_moa_windows(&list,&tables);
    world.foe=foes;world.foes=demo_rogue_roster(argv[1],foes,512,NULL);world.cat=&cat;
    if(world.foes!=158){fprintf(stderr,"expected stock MoA roster, got %d\n",world.foes);return 2;}
    for(int k=0;k<20;++k){size_t n=0;const char *j=acr_gen1_mspec_builtin("moa",k,&n);char err[256]={0};
        if(!j||!acr_gen1_mspec_parse(j,n,&spec,err,sizeof err)){fprintf(stderr,"spec %d: %s\n",k,err);return 2;}
        for(int i=0;i<spec.acts;++i) if(spec.act[i].op==ACR_MSA_RAVEN_BEATEN&&spec.act[i].a>0&&spec.act[i].a<50) killed[k][spec.act[i].a]=1;
    }
    puts("Scripted progression only. No combat was flown.");
    unsigned coverage=0;
    int ok=1;
    for(int middle=0;middle<2;++middle)
        for(int h=0;h<2;++h)
            for(int d=0;d<2;++d)
                if(!route(h,d,middle,&coverage)) ok=0;
    printf("scripted story booking mask=%05x expected=7ffff (19 is chained)\n",coverage);
    if(coverage!=0x7ffffu) ok=0;
    return ok?0:1;
}
