/* Reusable deterministic waypoint navigation for AC pilots. No platform I/O,
 * no world mutation. Coordinates are original world units (y down).
 * A caller owns one independent route state per controlled fighter. */
#ifndef ACR_GEN1_NAV_H
#define ACR_GEN1_NAV_H
#include "acr_gen1_ai.h"
#include "acr_gen1_navgraph.h"
#define ACR_GEN1_NAV_MAX_POINTS 128
typedef struct { int x,y,z,r,h,use,combat; unsigned confirm_point; /* 0: position only; otherwise event point ID + 1 */ unsigned flight_clearance; /* preferred flight clearance, 0 = legacy */ unsigned ground_link; /* planned ground-only leg */ } acr_gen1_nav_point;
typedef enum {
    ACR_GEN1_NAV_RUNNING=0, ACR_GEN1_NAV_WAIT_OBJECTIVE,
    ACR_GEN1_NAV_MISSING_OBJECTIVE, ACR_GEN1_NAV_STALLED_MOVE,
    ACR_GEN1_NAV_STALLED_OBJECTIVE, ACR_GEN1_NAV_COMPLETE,
    ACR_GEN1_NAV_RECOVERING, ACR_GEN1_NAV_FLIGHT_PREP,
    ACR_GEN1_NAV_FLYING, ACR_GEN1_NAV_FLIGHT_FAILED, ACR_GEN1_NAV_FLIGHT_GROUND
} acr_gen1_nav_status;
typedef enum { ACR_GEN1_FLIGHT_NONE=0, ACR_GEN1_FLIGHT_CONFIG, ACR_GEN1_FLIGHT_PREP_TIMEOUT,
    ACR_GEN1_FLIGHT_GEOMETRY, ACR_GEN1_FLIGHT_TRIAL, ACR_GEN1_FLIGHT_HEADING,
    ACR_GEN1_FLIGHT_LANDING, ACR_GEN1_FLIGHT_BUDGET, ACR_GEN1_FLIGHT_DRAINED } acr_gen1_flight_failure;
typedef struct {
    acr_gen1_nav_point p[ACR_GEN1_NAV_MAX_POINTS]; unsigned count,next,steps;
    /* Optional budget in navigation-owned ticks, zero disables the limit.
     * A caller can retry or replace a stalled route without changing the world. */
    unsigned stall_limit, idle_steps, tracked_point;
    double best_error;
    int32_t best_recharge_energy; /* per-waypoint high water mark while preparing ascent */
    acr_gen1_nav_status status;
    /* Optional bounded backtracking to the last grounded route contact.
     * No objective is replayed or skipped. Zero recovery_limit disables it. */
    unsigned recovery_limit, recovery_attempts, anchor_point, recovering;
    acr_gen1_nav_point anchor; /* actual observed ground contact, not waypoint center */
    /* Optional sortie-wide budget: inserted prefixes cannot replenish it. */
    unsigned replan_limit, replan_attempts, replan_successes, replan_probes, replan_blocked;
    acr_gen1_mixed_status replan_result;
    acr_gen1_navgraph search_graph;
    acr_gen1_mixed_search search;
    unsigned search_goals[ACR_GEN1_NAVGRAPH_MAX], search_active;
    unsigned combat_ticks, navigation_ticks;
    unsigned prefix_end, prefix_rollbacks; /* exclusive end of active inserted transit */
    acr_gen1_failed_edge failed_edges[16];
    unsigned failed_count;
    int32_t prefix_start[3];
    acr_gen1_flight_candidate flight;
    unsigned flight_active, flight_phase, flight_ticks, flight_tries, flight_selected_clearance;
    uint16_t flight_yaw;
    acr_gen1_flight_failure flight_failure;
    acr_gen1_flight_trial flight_trial;
} acr_gen1_nav;
/* Insert a validated mixed-route prefix before the current authored objective.
 * Keeps the objective and remaining route intact. Engine-coordinate graph
 * nodes are converted to route coordinates. No mutation on rejection. */
int acr_gen1_nav_insert_mixed(acr_gen1_nav *r,const acr_gen1_battle *b,int me,
    const acr_gen1_navgraph *g,unsigned start,unsigned goal,const acr_gen1_mixed_route *plan);
void acr_gen1_nav_retry(acr_gen1_nav *r);
const char *acr_gen1_nav_status_name(acr_gen1_nav_status status);
const char *acr_gen1_flight_failure_name(acr_gen1_flight_failure failure);
/* Read-only objective confirmation: -1 unavailable, 0 pending, 1 retired. */
int acr_gen1_nav_point_status(const acr_gen1_battle *b, unsigned point);
/* Returns 1 when navigation owns this tick, 0 when no valid waypoint remains.
 * On 0, input/action outputs are left untouched. */
int acr_gen1_nav_step(acr_gen1_nav *r, const acr_gen1_battle *b, int me, acr_gen1_input *in, acr_gen1_actions *act);
/* Preserve QA combat arbitration: permit visible, vertically close targets
 * to interrupt a combat-enabled route point. The view is for the same pilot. */
int acr_gen1_nav_combat(const acr_gen1_nav *r);
int acr_gen1_nav_combat_priority(const acr_gen1_nav *r, const acr_gen1_ai_view *view);
int acr_gen1_nav_combat_window(acr_gen1_nav *r, const acr_gen1_ai_view *view);
#endif
