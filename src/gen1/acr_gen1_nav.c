#include "acr_gen1_nav.h"
#include "acr_gen1_stage.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int acr_gen1_nav_combat(const acr_gen1_nav *r) {
    return !r || r->count>ACR_GEN1_NAV_MAX_POINTS || r->next>=r->count || (!r->p[r->next].flight_clearance && !r->p[r->next].ground_link && r->p[r->next].combat);
}
int acr_gen1_nav_combat_priority(const acr_gen1_nav *r, const acr_gen1_ai_view *view) {
    if (!view || !acr_gen1_nav_combat(r) || !view->target_alive || view->blocked) return 0;
    const int64_t separation=(int64_t)view->y+view->target_height;
    return separation>-1800 && separation<1800;
}

int acr_gen1_nav_point_status(const acr_gen1_battle *b, unsigned point) {
    if (!b || point>=ACR_GEN1_POINTS || !b->mission.run.on || !b->mission.spec ||
        !b->mission.sections || !b->mission.sections->point[point].used) return -1;
    return (b->mission.run.points_gone[point >> 5] >> (point & 31)) & 1u;
}

const char *acr_gen1_nav_status_name(acr_gen1_nav_status status) {
    switch (status) {
    case ACR_GEN1_NAV_RUNNING: return "moving";
    case ACR_GEN1_NAV_WAIT_OBJECTIVE: return "waiting for objective";
    case ACR_GEN1_NAV_MISSING_OBJECTIVE: return "missing objective record";
    case ACR_GEN1_NAV_STALLED_MOVE: return "movement stalled";
    case ACR_GEN1_NAV_STALLED_OBJECTIVE: return "interaction stalled";
    case ACR_GEN1_NAV_COMPLETE: return "complete";
    case ACR_GEN1_NAV_RECOVERING: return "recovering via grounded contact";
    case ACR_GEN1_NAV_FLIGHT_PREP: return "preparing predicted flight";
    case ACR_GEN1_NAV_FLYING: return "executing predicted flight";
    case ACR_GEN1_NAV_FLIGHT_FAILED: return "predicted flight failed";
    case ACR_GEN1_NAV_FLIGHT_GROUND: return "correcting grounded landing";
    default: return "unknown";
    }
}
static void reset_leg(acr_gen1_nav *r) {
    r->search_active=0;
    r->steps=0; r->idle_steps=0; r->tracked_point=0;
    r->best_error=0; r->best_recharge_energy=0; r->status=ACR_GEN1_NAV_RUNNING;
    r->flight_active=r->flight_phase=r->flight_ticks=r->flight_tries=r->flight_selected_clearance=0;
    r->flight_failure=ACR_GEN1_FLIGHT_NONE;
    memset(&r->flight_trial,0,sizeof r->flight_trial);
}
void acr_gen1_nav_retry(acr_gen1_nav *r) {
    if (!r) return;
    r->recovering=0; r->recovery_attempts=0; r->replan_blocked=0;
    reset_leg(r);
}
static int grounded(const acr_gen1_ac *a) {
    return a->state==ACR_GEN1_GROUND && !a->gb && !a->coast && !a->quick_ticks;
}
int acr_gen1_nav_insert_mixed(acr_gen1_nav *r,const acr_gen1_battle *b,int me,
        const acr_gen1_navgraph *g,unsigned start,unsigned goal,const acr_gen1_mixed_route *plan) {
    if(!r || !b || !g || !plan || me<0 || me>=acr_gen1_battle_fighters(b) ||
       r->count>ACR_GEN1_NAV_MAX_POINTS || r->next>=r->count || r->recovering || r->flight_active ||
       r->p[r->next].ground_link || r->p[r->next].flight_clearance ||
       g->count>ACR_GEN1_NAVGRAPH_MAX || start>=g->count || goal>=g->count || !plan->count ||
       plan->count>=ACR_GEN1_NAVGRAPH_MAX || plan->count>ACR_GEN1_NAV_MAX_POINTS-r->count) return 0;
    const acr_gen1_ac *a=&b->f[me].ac;
    const acr_gen1_ac_def *def=b->f[me].def;
    if(!def || !def->stage || b->f[me].modern || !grounded(a) || !g->node[start].supported ||
       hypot((double)g->node[start].pos[0]-a->x/64.0,(double)g->node[start].pos[2]-a->z/64.0)>100 ||
       fabs((double)g->node[start].pos[1]-a->y/64.0)>50) return 0;
    acr_gen1_nav_point prefix[ACR_GEN1_NAVGRAPH_MAX];
    unsigned from=start;
    for(unsigned i=0;i<plan->count;++i) {
        const acr_gen1_mixed_leg *leg=&plan->leg[i];
        if(leg->from!=from || leg->to>=g->count || leg->to==from || !g->node[leg->to].supported ||
           leg->flight>1 || !leg->ticks) return 0;
        const int32_t *q=g->node[leg->to].pos;
        for(unsigned k=0;k<3;++k) if(q[k]<-28000 || q[k]>28000) return 0;
        if(leg->flight) {
            if(!leg->clearance || leg->clearance>4096 || leg->trial.phase!=3 || leg->trial.drained) return 0;
        } else if(!g->cost[from][leg->to]) return 0;
        prefix[i]=(acr_gen1_nav_point){ACR_GX(q[0]),q[1],q[2],100,50,0,0,0,
            leg->flight?leg->clearance:0,!leg->flight};
        from=leg->to;
    }
    if(from!=goal) return 0;
    memmove(&r->p[r->next+plan->count],&r->p[r->next],(r->count-r->next)*sizeof r->p[0]);
    memcpy(&r->p[r->next],prefix,plan->count*sizeof prefix[0]);
    r->count+=plan->count;
    r->prefix_end=r->next+plan->count;
    memcpy(r->prefix_start,g->node[start].pos,sizeof r->prefix_start);
    acr_gen1_nav_retry(r);
    return 1;
}
static void advance(acr_gen1_nav *r, int reached, const acr_gen1_ac *a) {
    /* A fly-through must never displace the last grounded staging contact.
     * Store the actual feet position, not the possibly airborne waypoint center. */
    if (reached && grounded(a)) {
        r->anchor_point=r->next+1;
        r->anchor=(acr_gen1_nav_point){ACR_GX(a->x/64),a->y/64,a->z/64,100,50,0,0,0,0,0};
    }
    if(r->prefix_end) {
        const acr_gen1_nav_point *p=&r->p[r->next];
        r->prefix_start[0]=ACR_GX(p->x);r->prefix_start[1]=p->y;r->prefix_start[2]=p->z;
    }
    ++r->next;
    if(r->prefix_end && r->next>=r->prefix_end) r->prefix_end=0;
    else if(!r->prefix_end) r->failed_count=0;
    acr_gen1_nav_retry(r);
    if (r->next>=r->count) r->status=ACR_GEN1_NAV_COMPLETE;
}
static int stalled(acr_gen1_nav *r, double error, int at_objective, int32_t recharge_energy) {
    /* Track progress towards the tolerance volume, not the center. A
     * 32-unit improvement resets the timer; entering the volume always
     * counts, even if the final movement is smaller. Combat-owned ticks
     * do not call this routine and therefore cannot consume the budget. */
    if (r->tracked_point!=r->next+1) r->best_recharge_energy=0;
    const int charge_progress=recharge_energy>r->best_recharge_energy;
    if (charge_progress) r->best_recharge_energy=recharge_energy;
    if (r->tracked_point!=r->next+1 || r->status==ACR_GEN1_NAV_MISSING_OBJECTIVE ||
        (at_objective && r->status==ACR_GEN1_NAV_RUNNING) ||
        r->best_error-error>=32.0) {
        r->tracked_point=r->next+1; r->best_error=error; r->idle_steps=0;
    } else if (charge_progress) r->idle_steps=0;
    else if (r->idle_steps < ~0u) ++r->idle_steps;
    r->status=at_objective?ACR_GEN1_NAV_WAIT_OBJECTIVE:ACR_GEN1_NAV_RUNNING;
    if (r->stall_limit && r->idle_steps>=r->stall_limit) {
        r->status=at_objective?ACR_GEN1_NAV_STALLED_OBJECTIVE:ACR_GEN1_NAV_STALLED_MOVE;
        return 1;
    }
    return 0;
}
const char *acr_gen1_flight_failure_name(acr_gen1_flight_failure failure) {
    switch(failure) {
    case ACR_GEN1_FLIGHT_CONFIG: return "unsupported pilot/waypoint configuration";
    case ACR_GEN1_FLIGHT_PREP_TIMEOUT: return "preparation budget exhausted";
    case ACR_GEN1_FLIGHT_GEOMETRY: return "unsupported or obstructed corridor";
    case ACR_GEN1_FLIGHT_TRIAL: return "no successful landing predicted";
    case ACR_GEN1_FLIGHT_HEADING: return "heading mismatch";
    case ACR_GEN1_FLIGHT_LANDING: return "landed outside goal";
    case ACR_GEN1_FLIGHT_BUDGET: return "execution budget exhausted";
    case ACR_GEN1_FLIGHT_DRAINED: return "generator over-discharge";
    default: return "none";
    }
}
static int flight_fail(acr_gen1_nav *r, acr_gen1_flight_failure reason) {
    r->flight_active=0; r->status=ACR_GEN1_NAV_FLIGHT_FAILED; r->flight_failure=reason;
    return 1;
}
/* Explicit flight waypoints are landing-only: no combat arbitration or Use
 * until the observed landing is complete. Failure is latched for caller retry. */
static int flight_step(acr_gen1_nav *r,const acr_gen1_battle *b,int me,acr_gen1_input *in) {
    const acr_gen1_ac *a=&b->f[me].ac;
    const acr_gen1_ac_def *def=b->f[me].def;
    const acr_gen1_nav_point *p=&r->p[r->next];
    if(r->status==ACR_GEN1_NAV_FLIGHT_FAILED) return 1;
    if(!def || !def->stage || b->f[me].modern || p->confirm_point || p->use || p->combat || p->flight_clearance>4096) return flight_fail(r,ACR_GEN1_FLIGHT_CONFIG);
    const double dx=(double)ACR_GX(p->x)-a->x/64.0, dz=(double)p->z-a->z/64.0;
    const int landed=hypot(dx,dz)<=p->r && fabs((double)p->y-a->y/64.0)<=p->h;
    if(landed && grounded(a)) { advance(r,1,a); return 1; }
    /* A supported off-center touchdown is useful only if there is a
     * collision-checked ground route to the original landing goal. Never
     * advance simply because the altitude is correct. */
    if(r->status==ACR_GEN1_NAV_FLIGHT_GROUND) {
        if(++r->flight_ticks>512) return flight_fail(r,ACR_GEN1_FLIGHT_BUDGET);
        if(a->state!=ACR_GEN1_GROUND && a->state!=ACR_GEN1_LANDING) return flight_fail(r,ACR_GEN1_FLIGHT_LANDING);
        if(!grounded(a)) return 1;
        if(fabs((double)p->y-a->y/64.0)>p->h) return flight_fail(r,ACR_GEN1_FLIGHT_LANDING);
        const int32_t points[2][3]={{a->x/64,a->y/64,a->z/64},{ACR_GX(p->x),p->y,p->z}};
        acr_gen1_navgraph graph;
        if(!acr_gen1_navgraph_build(&graph,def->stage,points,2,1024) || !graph.cost[0][1])
            return flight_fail(r,ACR_GEN1_FLIGHT_LANDING);
        const int yaw=(int)lround(atan2(dx,dz)*4096.0/6.283185307179586);
        const int err=((yaw-(int)a->yaw+2048)&4095)-2048;
        const int carry=abs(a->turn_rate)+def->motion.turn_accel;
        if(abs(err)>carry/2+6) in->turn=err>0?1:-1;
        if(abs(err)<160) in->move=1;
        return 1;
    }
    if(r->flight_active) {
        if(r->flight_phase>=1 && (a->state==ACR_GEN1_GROUND || a->state==ACR_GEN1_LANDING)) {
            if(!landed) {
                if(fabs((double)p->y-a->y/64.0)>p->h) return flight_fail(r,ACR_GEN1_FLIGHT_LANDING);
                r->flight_active=0;
                r->flight_ticks=0;
                r->status=ACR_GEN1_NAV_FLIGHT_GROUND;
                return 1;
            }
            if(++r->flight_ticks>512) return flight_fail(r,ACR_GEN1_FLIGHT_BUDGET);
            return 1; /* let the landing finish before the next waypoint */
        }
        if(a->drained) return flight_fail(r,ACR_GEN1_FLIGHT_DRAINED);
        if(++r->flight_ticks>512) return flight_fail(r,ACR_GEN1_FLIGHT_BUDGET);
        /* A hit can change heading; this fixed-heading maneuver is no longer
         * valid rather than blindly steering using the old heading. */
        if(abs((((int)a->yaw-r->flight_yaw+2048)&4095)-2048)>32) return flight_fail(r,ACR_GEN1_FLIGHT_HEADING);
        *in=acr_gen1_flight_input(&r->flight,a,def,r->flight_yaw,&r->flight_phase);
        return 1;
    }
    r->status=ACR_GEN1_NAV_FLIGHT_PREP;
    if(++r->flight_ticks>2048) return flight_fail(r,ACR_GEN1_FLIGHT_PREP_TIMEOUT);
    if(!grounded(a) || a->drained || a->energy<def->stats.energy_capacity || a->boost_was_down || a->gb_held) return 1;
    const int yaw=(int)lround(atan2(dx,dz)*4096.0/6.283185307179586);
    const int err=((yaw-(int)a->yaw+2048)&4095)-2048;
    const int carry=abs(a->turn_rate)+def->motion.turn_accel;
    if(abs(err)>carry/2+6) { in->turn=err>0?1:-1; return 1; }
    if(a->turn_rate || a->vx || a->vy || a->vz || a->quick_pending) return 1;
    /* Build from current feet, not the old authored starting waypoint. */
    acr_gen1_navgraph graph;
    const int32_t points[2][3]={{a->x/64,a->y/64,a->z/64},{ACR_GX(p->x),p->y,p->z}};
    if(!acr_gen1_navgraph_build(&graph,def->stage,points,2,1)) return flight_fail(r,ACR_GEN1_FLIGHT_GEOMETRY);
    const unsigned preferred=p->flight_clearance;
    unsigned clearances[4];
    const unsigned clearance_count=acr_gen1_flight_clearances(preferred,clearances);
    unsigned valid_corridors=0;
    /* Preserve the ordinary vertical-first trial. If every clearance
     * fails, test an earlier crossing during ascent. Replay each option
     * from the live stationary AC, including collision and energy drain.
     * At most four clearances times three control profiles. */
    for(unsigned profile=0;profile<3 && !r->flight_selected_clearance;++profile) {
        for(unsigned i=0;i<clearance_count;++i) {
            const unsigned clearance=clearances[i];
            if(!clearance || clearance>4096) continue;
            ++r->flight_tries;
            const acr_gen1_flight_limits limits={16000,16000,16000,clearance};
            if(!acr_gen1_navgraph_flight(&graph,def->stage,0,1,&limits,&r->flight)) continue;
            ++valid_corridors;
            if(profile) {
                if(r->flight.rise<=clearance || !r->flight.horizontal) continue;
                r->flight.lead=r->flight.rise*(profile==1?4:2)/5;
            }
            memset(&r->flight_trial,0,sizeof r->flight_trial);
            if(!acr_gen1_navgraph_trial_from(def->stage,def,&r->flight,a,512,&r->flight_trial) || r->flight_trial.drained) continue;
            const int32_t *end=r->flight_trial.final_pos;
            if(hypot((double)end[0]-ACR_GX(p->x),(double)end[2]-p->z)>p->r ||
               fabs((double)end[1]-p->y)>p->h) continue;
            r->flight_selected_clearance=clearance;
            break;
        }
    }
    if(!r->flight_selected_clearance) return flight_fail(r,valid_corridors?ACR_GEN1_FLIGHT_TRIAL:ACR_GEN1_FLIGHT_GEOMETRY);
    r->flight_yaw=a->yaw;
    r->flight_active=1; r->flight_phase=0; r->flight_ticks=0;
    r->status=ACR_GEN1_NAV_FLYING;
    *in=acr_gen1_flight_input(&r->flight,a,def,r->flight_yaw,&r->flight_phase);
    return 1;
}
/* Mixed-route ground legs are intentionally stricter than legacy waypoints:
 * no jumping, interaction or completion while airborne. Revalidate the
 * remaining segment against live geometry; a failed plan stays latched. */
static int planned_ground_step(acr_gen1_nav *r,const acr_gen1_battle *b,int me,acr_gen1_input *in) {
    const acr_gen1_ac *a=&b->f[me].ac;
    const acr_gen1_ac_def *def=b->f[me].def;
    const acr_gen1_nav_point *p=&r->p[r->next];
    if(r->status==ACR_GEN1_NAV_FLIGHT_FAILED || r->status==ACR_GEN1_NAV_STALLED_MOVE) return 1;
    if(!def || !def->stage || p->use || p->combat || p->confirm_point) return flight_fail(r,ACR_GEN1_FLIGHT_CONFIG);
    if(++r->flight_ticks>2048) return flight_fail(r,ACR_GEN1_FLIGHT_BUDGET);
    if(!grounded(a)) return 1;
    const double dx=(double)ACR_GX(p->x)-a->x/64.0,dz=(double)p->z-a->z/64.0;
    if(hypot(dx,dz)<=p->r && fabs((double)p->y-a->y/64.0)<=p->h) {advance(r,1,a);return 1;}
    const int32_t points[2][3]={{a->x/64,a->y/64,a->z/64},{ACR_GX(p->x),p->y,p->z}};
    acr_gen1_navgraph graph;
    if(!acr_gen1_navgraph_build(&graph,def->stage,points,2,4096) || !graph.cost[0][1])
        return flight_fail(r,ACR_GEN1_FLIGHT_GEOMETRY);
    if(stalled(r,hypot(dx,dz),0,0)) return 1;
    const int yaw=(int)lround(atan2(dx,dz)*4096.0/6.283185307179586);
    const int err=((yaw-(int)a->yaw+2048)&4095)-2048;
    const int carry=abs(a->turn_rate)+def->motion.turn_accel;
    if(abs(err)>carry/2+6) in->turn=err>0?1:-1;
    if(abs(err)<160) in->move=1;
    return 1;
}
/* Conservative local detour from observed grounded feet to the current
 * authored waypoint. A synchronous, opt-in bounded query; no objective
 * mutation and no search while airborne or during an interaction stall. */
static int auto_replan(acr_gen1_nav *r,const acr_gen1_battle *b,int me) {
    const acr_gen1_ac *a=&b->f[me].ac;
    const acr_gen1_ac_def *def=b->f[me].def;
    const acr_gen1_nav_point *p=&r->p[r->next];
    if(!r->replan_limit || (!r->search_active && r->replan_attempts>=r->replan_limit) ||
       r->status!=ACR_GEN1_NAV_STALLED_MOVE || r->recovering ||
       p->ground_link || p->flight_clearance || !grounded(a) || !def ||
       !def->stage || b->f[me].modern || a->drained || !def->stats.energy_capacity) return 0;
    /* One search per stall/attempt; failure remains latched. The caller can
     * explicitly retry, but the sortie-wide budget never resets. */
    if(r->search_active && (a->x/64!=r->search_graph.node[0].pos[0] || abs(a->y/64-r->search_graph.node[0].pos[1])>50 || a->z/64!=r->search_graph.node[0].pos[2])) {r->search_active=0;return 0;}
    if(!r->search_active && r->replan_blocked) return 0;
    if(!r->search_active) {
    r->replan_blocked=1;
    ++r->replan_attempts;
    int32_t points[24][3]={{a->x/64,a->y/64,a->z/64},{ACR_GX(p->x),p->y,p->z}};
    unsigned n=2;
    /* Sample inside the authored tolerance, leaving room for landing error. */
    const int lim = def->stage->wide_world ? ACR_GEN1_STAGE_WIDE_LIMIT : 28000;
    if(p->r>100 && p->h>=50 && points[1][0]>=-lim && points[1][0]<=lim && p->z>=-lim && p->z<=lim) {
        int d=(p->r-100)/2; if(d>1000) d=1000;
        static const int offsets[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
        for(unsigned i=0;i<4 && d;++i) {
            points[n][0]=points[1][0]+d*offsets[i][0];
            points[n][1]=p->y; points[n][2]=p->z+d*offsets[i][1]; ++n;
        }
    }
    n+=acr_gen1_navgraph_discover(def->stage,points[0],1800,256,points+n, (24-n)/2,NULL);
    n+=acr_gen1_navgraph_discover(def->stage,points[1],1800,256,points+n,24-n,NULL);
    acr_gen1_navgraph *graph=&r->search_graph;
    if(!acr_gen1_navgraph_build(graph,def->stage,points,n,1024)) return 0;
    memset(r->search_goals,0,sizeof r->search_goals);
    for(unsigned i=1;i<n;++i) {
        const acr_gen1_navnode *q=&graph->node[i];
        r->search_goals[i]=q->supported && hypot((double)q->pos[0]-points[1][0],(double)q->pos[2]-p->z)<=p->r && fabs((double)q->pos[1]-p->y)<=p->h;
    }
    memset(&r->search,0,sizeof r->search);r->search_active=1;r->replan_probes=0;
    }
    acr_gen1_mixed_route plan;
    acr_gen1_mixed_policy policy={0};
    policy.limits=(acr_gen1_flight_limits){4000,5000,3000,200};
    policy.clearance_count=acr_gen1_flight_clearances(policy.limits.clearance,policy.clearances);
    policy.energy=def->stats.energy_capacity;policy.min_reserve=policy.energy/8;
    policy.excluded=r->failed_edges;policy.excluded_count=r->failed_count;
    policy.max_ticks=512;policy.max_probes=2048;policy.ground_units_per_tick=20;policy.flight_overhead=30;
    unsigned goal=0;
    r->replan_result=acr_gen1_navgraph_mixed_step(&r->search,16,&r->search_graph,def->stage,def,0,r->search_goals,&goal,&policy,&plan,&r->replan_probes);
    if(r->replan_result==ACR_GEN1_MIXED_PENDING) return 1;
    r->search_active=0;
    if(r->replan_result!=ACR_GEN1_MIXED_FOUND) return 0;
    if(!acr_gen1_nav_insert_mixed(r,b,me,&r->search_graph,0,goal,&plan)) {
        r->replan_result=ACR_GEN1_MIXED_INVALID;return 0;
    }
    ++r->replan_successes;
    return 1;
}
/* Remember a directed edge that failed in live execution. The table is
 * bounded; a repeated edge is recorded once, and when full the oldest entry
 * is evicted so the newest failure is never silently dropped (which would
 * let the planner regenerate the same route). Order is deterministic. */
static void record_failed_edge(acr_gen1_nav *r) {
    const size_t cap=sizeof r->failed_edges/sizeof r->failed_edges[0];
    acr_gen1_failed_edge e;
    memcpy(e.from,r->prefix_start,sizeof e.from);
    e.to[0]=ACR_GX(r->p[r->next].x);e.to[1]=r->p[r->next].y;e.to[2]=r->p[r->next].z;
    if(r->failed_count>cap) r->failed_count=(unsigned)cap;
    for(unsigned i=0;i<r->failed_count;++i)
        if(!memcmp(&r->failed_edges[i],&e,sizeof e)) return;
    if(r->failed_count==cap) {
        memmove(&r->failed_edges[0],&r->failed_edges[1],(cap-1)*sizeof r->failed_edges[0]);
        --r->failed_count;
    }
    r->failed_edges[r->failed_count++]=e;
}
/* Discard only unexecuted generated transit after a failed maneuver.
 * Preserve completed contacts and the authored suffix, and never refund
 * the sortie-wide planning budget. Authored flight legs are not eligible. */
static int rollback_prefix(acr_gen1_nav *r,const acr_gen1_ac *a) {
    if(!r->replan_limit || r->replan_attempts>=r->replan_limit ||
       r->prefix_end<=r->next || r->prefix_end>=r->count || !grounded(a) ||
       (r->status!=ACR_GEN1_NAV_FLIGHT_FAILED && r->status!=ACR_GEN1_NAV_STALLED_MOVE)) return 0;
    record_failed_edge(r);
    unsigned removed=r->prefix_end-r->next;
    memmove(&r->p[r->next],&r->p[r->prefix_end],(r->count-r->prefix_end)*sizeof r->p[0]);
    r->count-=removed;
    r->prefix_end=0;
    ++r->prefix_rollbacks;
    acr_gen1_nav_retry(r);
    r->status=ACR_GEN1_NAV_STALLED_MOVE;
    r->tracked_point=r->next+1;
    return 1;
}
int acr_gen1_nav_step(acr_gen1_nav *r, const acr_gen1_battle *b, int me, acr_gen1_input *in, acr_gen1_actions *act) {
    if (!r || !b || !in || !act || me<0 || me>=acr_gen1_battle_fighters(b) ||
        r->count>ACR_GEN1_NAV_MAX_POINTS || r->next>=r->count) return 0;
    const acr_gen1_ac *a=&b->f[me].ac;
    /* A generated approach can enter the interaction volume before its
     * final transit leg. Once grounded, discard obsolete transit if the
     * world has already confirmed the authored objective. */
    if (r->prefix_end>r->next && r->prefix_end<r->count && grounded(a) &&
        r->p[r->prefix_end].confirm_point &&
        acr_gen1_nav_point_status(b,r->p[r->prefix_end].confirm_point-1)>0) {
        unsigned removed=r->prefix_end-r->next;
        memmove(&r->p[r->next],&r->p[r->prefix_end],(r->count-r->prefix_end)*sizeof r->p[0]);
        r->count-=removed;
        r->prefix_end=0;
        acr_gen1_nav_retry(r);
    }
    const acr_gen1_nav_point *goal=&r->p[r->next];
    const double goal_d=hypot((double)ACR_GX(goal->x)-a->x/64.0,(double)goal->z-a->z/64.0);
    const int goal_reached=goal_d<=goal->r && fabs((double)goal->y-a->y/64.0)<=goal->h;
    memset(in,0,sizeof *in); memset(act,0,sizeof *act);
    if(rollback_prefix(r,a)) return 1;
    if(goal->flight_clearance) return flight_step(r,b,me,in);
    if(goal->ground_link) return planned_ground_step(r,b,me,in);
    if (goal->confirm_point) {
        const int status=acr_gen1_nav_point_status(b,goal->confirm_point-1);
        if (status>0) { advance(r,goal_reached,a); return 1; }
        if (status<0) { r->status=ACR_GEN1_NAV_MISSING_OBJECTIVE; return 1; }
    }
    if(!goal_reached && auto_replan(r,b,me)) return 1;
    /* Recovery can only revisit a previously reached route point. Never
     * issue Use on the retreat leg, even if that point was an objective. */
    if (r->recovering && (!r->anchor_point || r->anchor_point>r->next)) {
        r->recovering=0; r->status=ACR_GEN1_NAV_STALLED_MOVE; return 1;
    }
    const acr_gen1_nav_point *p=r->recovering?&r->anchor:goal;
    const double dx=(double)ACR_GX(p->x)-a->x/64.0, dz=(double)p->z-a->z/64.0;
    const double dy=(double)p->y-a->y/64.0, d=hypot(dx,dz);
    const int at_target=d<=p->r && fabs(dy)<=p->h;
    if (at_target && r->recovering && grounded(a)) {
        r->recovering=0;
        reset_leg(r);
        return 1;
    }
    if (at_target && !r->recovering && !p->confirm_point) {
        /* Preserve legacy position-only waypoint's last Use pulse. */
        ++r->steps;
        if (p->use && (r->steps==1 || r->steps%(unsigned)p->use==0)) act->blade=1;
        advance(r,1,a); return 1;
    }
    if (r->tracked_point==r->next+1 && (r->status==ACR_GEN1_NAV_STALLED_MOVE ||
        r->status==ACR_GEN1_NAV_STALLED_OBJECTIVE)) return 1;
    const double error=hypot(fmax(0.0,d-p->r), fmax(0.0,fabs(dy)-p->h));
    /* Charging is productive work while preparing a climb. Credit only a
     * new energy high-water mark on this waypoint, so repeating the same
     * drain/recharge cycle cannot indefinitely postpone a stall. */
    const int preparing_climb=dy < -p->h &&
        (a->state==ACR_GEN1_GROUND || a->state==ACR_GEN1_LANDING) &&
        b->f[me].def && (a->drained || a->energy < b->f[me].def->stats.energy_capacity);
    if (stalled(r,error,at_target && !r->recovering,preparing_climb?a->energy:0)) {
        if (!r->recovering && r->recovery_attempts<r->recovery_limit &&
            r->anchor_point && r->anchor_point<=r->next) {
            const acr_gen1_nav_point *anchor=&r->anchor;
            const double ad=hypot((double)ACR_GX(anchor->x)-a->x/64.0,(double)anchor->z-a->z/64.0);
            const double ay=fabs((double)anchor->y-a->y/64.0);
            if (ad>anchor->r || ay>anchor->h || !grounded(a)) {
                ++r->recovery_attempts; r->recovering=1;
                reset_leg(r); r->status=ACR_GEN1_NAV_RECOVERING;
            }
        }
        return 1;
    }
    if (r->recovering) r->status=ACR_GEN1_NAV_RECOVERING;
    ++r->steps;
    /* The ordinary use/blade button works through the engine's contact
     * checks, never through a direct door command. */
    if (!r->recovering && p->use && (r->steps==1 || r->steps%(unsigned)p->use==0)) act->blade=1;
    if (at_target) return 1; /* retry ordinary Use until the world confirms retirement */
    /* Prepare a climb on the ground, where turning and charging are free
     * of flight energy costs.  The old route waited until the top of a
     * vertical waypoint to turn toward the next corridor, then spent its
     * remaining energy turning in midair.  It also kept walking into the
     * wall while drained.  Only the selected pilot input stream is affected. */
    const int climb = dy < -p->h;
    if (climb && (a->state == ACR_GEN1_GROUND || a->state == ACR_GEN1_LANDING)) {
        const acr_gen1_ac_def *def=b->f[me].def;
        if (a->drained || (def && a->energy < def->stats.energy_capacity)) return 1;
        if (a->state == ACR_GEN1_LANDING) return 1;
        double tx=dx, tz=dz;
        if (d<=p->r && (r->recovering || r->next+1<r->count)) {
            const acr_gen1_nav_point *q=r->recovering?goal:&r->p[r->next+1];
            tx=(double)ACR_GX(q->x)-a->x/64.0;
            tz=(double)q->z-a->z/64.0;
        }
        if (hypot(tx,tz)>p->r) {
            const int yaw=(int)lround(atan2(tx,tz)*4096.0/6.283185307179586);
            const int err=((yaw-(int)a->yaw+2048)&4095)-2048;
            const int carry=abs(a->turn_rate)+(def?def->motion.turn_accel:1);
            if (abs(err)>carry/2+6) { in->turn=err>0?1:-1; return 1; }
            if (a->turn_rate) return 1;
        }
        if (!a->gb && !a->gb_held && !a->vx && !a->vz && !a->boost_was_down && r->steps % 12 == 0)
            in->boost=1;
        return 1;
    }
    if (d>p->r) {
        const int yaw=(int)lround(atan2(dx,dz)*4096.0/6.283185307179586);
        int err=(yaw-(int)a->yaw+2048)&4095; err-=2048;
        const int carry=abs(a->turn_rate)+(b->f[me].def?b->f[me].def->motion.turn_accel:1);
        if (abs(err)>carry/2+6) in->turn=err>0?1:-1;
        if (abs(err)<160) in->move=1;
    }
    if (!a->drained && (dy < -p->h || (a->state==ACR_GEN1_AIR && d>p->r && dy<200 && a->vy>0))) {
        if (a->state == ACR_GEN1_CROUCH || a->state == ACR_GEN1_AIR) in->boost=1;
    }
    return 1;
}

/* Bound combat interruptions and protect committed navigation operations. */
int acr_gen1_nav_combat_window(acr_gen1_nav *r, const acr_gen1_ai_view *view) {
    if (!r || r->next>=r->count || r->count>ACR_GEN1_NAV_MAX_POINTS) return 1;
    if (r->navigation_ticks) { --r->navigation_ticks; return 0; }
    if (r->search_active || r->flight_active || r->recovering ||
        r->p[r->next].use || r->p[r->next].confirm_point ||
        !acr_gen1_nav_combat_priority(r,view)) return 0;
    if (++r->combat_ticks>=60) { r->combat_ticks=0; r->navigation_ticks=120; }
    return 1;
}
