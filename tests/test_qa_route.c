#include "../src/platform/sdl3/qa_route.h"
static int failures;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); ++failures; } } while (0)
static int parse_text(qa_route *r, const char *text) {
    FILE *f=tmpfile(); if (!f) return 0;
    fputs(text,f); rewind(f); int ok=qa_route_parse(r,f); fclose(f); return ok;
}
int main(void) {
    qa_route r;
    static acr_gen1_battle b;
    acr_gen1_input in;
    acr_gen1_actions act;
    EXPECT(parse_text(&r,"# route\n0 0 1000 100 100 0 0\n0 -1000 1000 100 100 20 1\n"));
    EXPECT(r.count==2 && !qa_route_combat(&r));
    b.f[0].ac.yaw=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move==1 && !in.turn && !act.fire);
    b.f[0].ac.z=1000*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1 && qa_route_combat(&r));
    b.f[0].ac.state=ACR_GEN1_GROUND;
    b.f[0].ac.gb_held=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.boost && !in.move && act.blade && r.next==1);
    b.f[0].ac.gb_held=0; r.steps=11;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.boost && !in.move && !act.blade);
    b.f[0].ac.y=-1000*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==2 && qa_route_combat(&r));
    EXPECT(!qa_route_step(&r,&b,&in,&act));
    EXPECT(!parse_text(&r,"0 0 1000 10 100 0 0\n") && r.count==0);
    EXPECT(!parse_text(&r,"999999999999999999999 0 0 100 100 0 0\n") && r.count==0);
    EXPECT(parse_text(&r,"100000 40000 -80000 100 100 0 0\n") && r.p[0].x==100000 && r.p[0].y==40000 && r.p[0].z==-80000);
    EXPECT(!parse_text(&r,"262145 0 0 100 100 0 0\n") && r.count==0);
    EXPECT(!parse_text(&r,"0 0 0 100 100 0 2\n") && r.count==0);
    EXPECT(!parse_text(&r,"0 0 0 100 100 0 0\n0 0 0 100 100 0 0 junk\n") && r.count==0);
    EXPECT(parse_text(&r,"1000 0 0 100 100 0 0"));
    memset(&b,0,sizeof b);
    int mirror=acr_gen1_world_mirror;
    acr_gen1_world_mirror=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.turn==1 && !in.move);
    acr_gen1_world_mirror=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.turn==-1 && !in.move);
    /* Recover on the ground instead of walking into an elevated wall. */
    static acr_gen1_ac_def def;
    def.stats.energy_capacity=48000;
    b.f[0].def=&def;
    b.f[0].ac.energy=10000;
    EXPECT(parse_text(&r,"0 -3000 0 100 100 0 0\n0 -3000 2000 100 100 0 0\n"));
    r.steps=11;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && !in.turn && !in.boost);
    b.f[0].ac.energy=48000; b.f[0].ac.drained=1; r.steps=11;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && !in.boost);
    b.f[0].ac.drained=0; b.f[0].ac.yaw=1024; r.steps=11;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.turn==-1 && !in.move && !in.boost);
    b.f[0].ac.yaw=0; r.steps=11;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.turn && !in.move && in.boost);
    b.f[0].ac.state=ACR_GEN1_CROUCH;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.boost);
    b.f[0].ac.state=ACR_GEN1_LANDING;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && !in.boost);
    /* Separate ACs can fly distinct routes without mutating simulation state. */
    memset(&b,0,sizeof b); b.count=3;
    acr_gen1_nav a_route, c_route;
    EXPECT(parse_text(&a_route,"0 0 1000 100 100 0 0\n"));
    EXPECT(parse_text(&c_route,"0 0 1000 100 100 0 1\n"));
    b.f[2].ac.z=1000*64;
    static acr_gen1_battle before; before=b;
    EXPECT(acr_gen1_nav_step(&a_route,&b,0,&in,&act) && in.move==1 && a_route.next==0);
    EXPECT(acr_gen1_nav_step(&c_route,&b,2,&in,&act) && c_route.next==1 && !in.move);
    EXPECT(a_route.steps==1 && c_route.steps==0 && !memcmp(&before,&b,sizeof b));
    in.move=1; act.fire=1;
    EXPECT(!acr_gen1_nav_step(&a_route,&b,-1,&in,&act) && in.move && act.fire);
    EXPECT(!acr_gen1_nav_step(&a_route,&b,3,&in,&act) && a_route.steps==1);
    EXPECT(!acr_gen1_nav_step(&c_route,&b,2,&in,&act) && in.move && act.fire);
    acr_gen1_ai_view view={0}; view.target_alive=1;
    EXPECT(!acr_gen1_nav_combat_priority(&a_route,&view));
    a_route.p[0].combat=1;
    EXPECT(acr_gen1_nav_combat_priority(&a_route,&view));
    view.blocked=1; EXPECT(!acr_gen1_nav_combat_priority(&a_route,&view));
    view.blocked=0; view.target_height=1800; EXPECT(!acr_gen1_nav_combat_priority(&a_route,&view));
    view.y=-1; EXPECT(acr_gen1_nav_combat_priority(&a_route,&view));
    view.target_alive=0; EXPECT(!acr_gen1_nav_combat_priority(&a_route,&view));
    view.target_alive=1; view.target_height=0;
    for (int i=0;i<60;++i) EXPECT(acr_gen1_nav_combat_window(&a_route,&view));
    for (int i=0;i<120;++i) EXPECT(!acr_gen1_nav_combat_window(&a_route,&view));
    EXPECT(acr_gen1_nav_combat_window(&a_route,&view));
    a_route.search_active=1; EXPECT(!acr_gen1_nav_combat_window(&a_route,&view));
    a_route.search_active=0; a_route.flight_active=1; EXPECT(!acr_gen1_nav_combat_window(&a_route,&view));
    a_route.flight_active=0; a_route.p[0].confirm_point=9; EXPECT(!acr_gen1_nav_combat_window(&a_route,&view));
    a_route.p[0].confirm_point=0; a_route.p[0].use=20; EXPECT(!acr_gen1_nav_combat_window(&a_route,&view));
    EXPECT(acr_gen1_nav_combat_window(&c_route,&view));
    /* A contact coordinate is not proof that its objective was accepted. */
    static acr_gen1_sections sections;
    static acr_gen1_mspec spec;
    memset(&b,0,sizeof b); b.mission.run.on=1; b.mission.spec=&spec; b.mission.sections=&sections;
    sections.point[8].used=1;
    EXPECT(parse_text(&r,"0 0 0 100 100 2 0 8\n0 0 1000 100 100 0 0\n"));
    EXPECT(r.p[0].confirm_point==9 && acr_gen1_nav_point_status(&b,8)==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && act.blade && r.next==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && act.blade && r.next==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && !act.blade && r.next==0);
    sections.point[8].used=0; b.mission.run.points_gone[0]=1u<<8;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !act.blade && r.next==0);
    sections.point[8].used=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !act.blade && r.next==1 && r.steps==0);
    /* A world-confirmed objective invalidates remaining generated transit,
     * but never interrupts a flight before stable ground contact. */
    EXPECT(parse_text(&r,"0 0 1000 100 50 0 0\n0 0 0 100 100 2 0 8\n0 0 2000 100 100 0 0\n"));
    r.p[0].ground_link=1; r.prefix_end=1; r.replan_attempts=2; r.failed_count=1;
    b.f[0].ac.state=ACR_GEN1_GROUND;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.count==2 && r.next==1 && !r.prefix_end);
    EXPECT(r.replan_attempts==2 && !r.failed_count && !act.blade && !in.move);
    EXPECT(r.p[1].z==2000);
    /* M50x: the failed-edge table is bounded but never drops the newest
     * failure, and a repeated edge is recorded once. */
    EXPECT(parse_text(&r,"0 0 1000 100 50 0 0\n0 0 2000 100 100 0 0\n"));
    r.p[0].ground_link=1; r.prefix_end=1; r.replan_limit=8; r.replan_attempts=1;
    r.status=ACR_GEN1_NAV_STALLED_MOVE;
    for(unsigned i=0;i<16;++i) {
        r.failed_edges[i]=(acr_gen1_failed_edge){{(int)i+1,0,0},{(int)i+1,0,1}};
    }
    r.failed_count=16;
    r.prefix_start[0]=77; r.prefix_start[1]=0; r.prefix_start[2]=0;
    b.f[0].ac.state=ACR_GEN1_GROUND;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.count==1 && r.prefix_rollbacks==1);
    EXPECT(r.failed_count==16 && r.failed_edges[0].from[0]==2);
    EXPECT(r.failed_edges[15].from[0]==77 && r.failed_edges[15].to[2]==1000);
    /* Same directed edge again: no duplicate, no eviction. */
    r.p[1]=r.p[0]; r.p[0]=(acr_gen1_nav_point){0,0,1000,100,50,0,0,0,0,1};
    r.count=2; r.next=0; r.prefix_end=1; r.replan_attempts=1; r.status=ACR_GEN1_NAV_STALLED_MOVE;
    r.prefix_start[0]=77; r.prefix_start[1]=0; r.prefix_start[2]=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.prefix_rollbacks==2);
    EXPECT(r.failed_count==16 && r.failed_edges[0].from[0]==2 && r.failed_edges[15].from[0]==77);
    EXPECT(!parse_text(&r,"0 0 0 100 100 2 0 128\n"));
    EXPECT(!parse_text(&r,"0 0 0 100 100 2 0 -1\n"));
    EXPECT(!parse_text(&r,"0 0 0 100 100 2 0 8 junk\n"));
    EXPECT(parse_text(&r,"0 0 0 100 100 2 0 0\n") && r.p[0].confirm_point==1);
    EXPECT(acr_gen1_nav_point_status(&b,128)==-1);
    EXPECT(parse_text(&r,"1950 -2500 0 100 50 0 0 -1 200\n") && r.p[0].flight_clearance==200 && !r.p[0].confirm_point);
    EXPECT(!parse_text(&r,"1950 -2500 0 100 50 0 1 -1 200\n"));
    EXPECT(!parse_text(&r,"1950 -2500 0 100 50 1 0 -1 200\n"));
    EXPECT(!parse_text(&r,"1950 -2500 0 100 50 0 0 8 200\n"));
    EXPECT(!parse_text(&r,"1950 -2500 0 100 50 0 0 -1 4097\n"));
    EXPECT(parse_text(&r,"0 0 0 100 100 2 0\n"));
    EXPECT(qa_route_step(&r,&b,&in,&act) && act.blade && r.next==1);
    /* A bounded retry budget belongs to one pilot, not to the world. */
    memset(&b,0,sizeof b);
    EXPECT(parse_text(&r,"0 0 1000 100 100 0 0\n"));
    r.stall_limit=2;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move && r.status==ACR_GEN1_NAV_RUNNING);
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move && r.idle_steps==1);
    b.f[0].ac.z=64*100;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move && r.idle_steps==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move);
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && r.status==ACR_GEN1_NAV_STALLED_MOVE && r.next==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && r.status==ACR_GEN1_NAV_STALLED_MOVE);
    acr_gen1_nav_retry(&r);
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move && r.status==ACR_GEN1_NAV_RUNNING && r.idle_steps==0);
    b.f[0].ac.z=64*1000;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_COMPLETE);
    memset(&b,0,sizeof b); b.mission.run.on=1; b.mission.spec=&spec; b.mission.sections=&sections;
    sections.point[8].used=1;
    EXPECT(parse_text(&r,"0 0 0 100 100 2 0 8\n")); r.stall_limit=2;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_WAIT_OBJECTIVE && act.blade);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_WAIT_OBJECTIVE);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_OBJECTIVE && !act.blade && r.next==0);
    b.mission.run.points_gone[0]=1u<<8;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_COMPLETE && r.next==1);
    EXPECT(parse_text(&r,"0 0 0 100 100 2 0 8\n")); r.stall_limit=1;
    sections.point[8].used=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_MISSING_OBJECTIVE && !act.blade);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.idle_steps==0);
    sections.point[8].used=1; b.mission.run.points_gone[0]=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_WAIT_OBJECTIVE && r.idle_steps==0);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_OBJECTIVE);
    acr_gen1_nav_retry(&r);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_WAIT_OBJECTIVE);
    /* Energy recovery before an ascent is real progress, but repeatedly
     * draining and recovering the same amount must not defeat the budget. */
    memset(&b,0,sizeof b); b.f[0].def=&def;
    EXPECT(parse_text(&r,"0 -3000 0 100 100 0 0\n")); r.stall_limit=2;
    b.f[0].ac.energy=1000;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_RUNNING);
    for (int i=0;i<4;++i) {
        b.f[0].ac.energy+=1000;
        EXPECT(qa_route_step(&r,&b,&in,&act) && r.idle_steps==0 && !in.boost);
    }
    b.f[0].ac.energy=4000;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.idle_steps==1);
    b.f[0].ac.energy=5000;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_MOVE);
    acr_gen1_nav_retry(&r);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_RUNNING && r.idle_steps==0);
    /* Recovery is opt-in and bounded. It revisits a physically reached
     * contact without replaying its Use action or skipping the goal. */
    memset(&b,0,sizeof b);
    EXPECT(parse_text(&r,"0 0 0 100 100 1 0\n0 0 1000 100 100 0 0\n"));
    r.stall_limit=1; r.recovery_limit=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1 && r.anchor_point==1 && act.blade);
    b.f[0].ac.z=400*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_RECOVERING && r.recovery_attempts==1);
    b.f[0].ac.yaw=2048;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move && !act.blade && r.next==1);
    b.f[0].ac.z=0; b.f[0].ac.yaw=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !r.recovering && r.recovery_attempts==1 && !act.blade);
    b.f[0].ac.z=400*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_MOVE && r.recovery_attempts==1);
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && r.next==1);
    acr_gen1_nav_retry(&r);
    EXPECT(r.recovery_attempts==0 && r.anchor_point==1);
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.recovering);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_RECOVERING);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_MOVE && r.recovering);
    EXPECT(qa_route_step(&r,&b,&in,&act) && !in.move && !in.turn && r.recovery_attempts==1);
    /* A remotely retired objective is not a physically visited anchor. */
    memset(&b,0,sizeof b); b.mission.run.on=1; b.mission.spec=&spec; b.mission.sections=&sections;
    b.mission.run.points_gone[0]=1u<<8;
    EXPECT(parse_text(&r,"0 0 5000 100 100 1 0 8\n0 0 1000 100 100 0 0\n"));
    r.stall_limit=1; r.recovery_limit=2;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1 && !r.anchor_point);
    EXPECT(qa_route_step(&r,&b,&in,&act) && in.move);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_STALLED_MOVE && !r.recovery_attempts);
    /* Objective confirmation during retreat wins over recovery. */
    b.mission.run.points_gone[0]=0;
    EXPECT(parse_text(&r,"0 0 0 100 100 1 0\n0 0 1000 100 100 1 0 8\n"));
    r.stall_limit=1; r.recovery_limit=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1);
    b.f[0].ac.z=1000*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && act.blade);
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.recovering && !act.blade);
    b.mission.run.points_gone[0]=1u<<8;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.status==ACR_GEN1_NAV_COMPLETE && !r.recovering && !act.blade);
    /* Fly-throughs preserve the real grounded staging contact, even when
     * the first waypoint center was above the actual feet position. */
    memset(&b,0,sizeof b);
    EXPECT(parse_text(&r,"0 -200 0 100 300 0 0\n0 -1000 500 100 100 0 0\n0 -2000 1000 100 100 0 0\n"));
    r.stall_limit=1; r.recovery_limit=1;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1 && r.anchor_point==1 && r.anchor.y==0);
    b.f[0].ac.state=ACR_GEN1_AIR; b.f[0].ac.y=-1000*64; b.f[0].ac.z=500*64;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==2 && r.anchor_point==1 && r.anchor.y==0);
    EXPECT(qa_route_step(&r,&b,&in,&act));
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.recovering && r.anchor_point==1);
    b.f[0].ac.y=-20*64; b.f[0].ac.z=0;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.recovering && r.next==2 && !act.blade);
    b.f[0].ac.y=0; b.f[0].ac.state=ACR_GEN1_LANDING;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.recovering && r.next==2);
    b.f[0].ac.state=ACR_GEN1_GROUND;
    EXPECT(qa_route_step(&r,&b,&in,&act) && !r.recovering && r.next==2 && r.recovery_attempts==1);
    /* No grounded contact means no fabricated recovery anchor. */
    EXPECT(parse_text(&r,"0 0 0 100 100 0 0\n0 0 1000 100 100 0 0\n"));
    r.stall_limit=1; r.recovery_limit=1; b.f[0].ac.state=ACR_GEN1_AIR;
    EXPECT(qa_route_step(&r,&b,&in,&act) && r.next==1 && !r.anchor_point);
    EXPECT(qa_route_step(&r,&b,&in,&act));
    EXPECT(qa_route_step(&r,&b,&in,&act) && !r.recovering && r.status==ACR_GEN1_NAV_STALLED_MOVE);
    acr_gen1_world_mirror=mirror;
    return failures?1:0;
}
