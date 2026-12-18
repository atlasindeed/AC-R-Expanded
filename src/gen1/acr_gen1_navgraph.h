#ifndef ACR_GEN1_NAVGRAPH_H
#define ACR_GEN1_NAVGRAPH_H
#include "acr_gen1_stage.h"
#include "acr_gen1_sim.h"
/* Bounded, conservative ground connectivity over caller-supplied staging
 * candidates in engine coordinates (y down). Rebuild after geometry moves.
 * Not a flight planner; missing edges are not proof of impossibility. */
#define ACR_GEN1_NAVGRAPH_MAX 128
typedef struct { int32_t pos[3]; int area; unsigned supported; } acr_gen1_navnode;
typedef struct {
    unsigned count;
    acr_gen1_navnode node[ACR_GEN1_NAVGRAPH_MAX];
    uint32_t cost[ACR_GEN1_NAVGRAPH_MAX][ACR_GEN1_NAVGRAPH_MAX];
} acr_gen1_navgraph;
/* Returns 0 for unsupported input/import. Nodes snap to a nearby floor. */
int acr_gen1_navgraph_build(acr_gen1_navgraph *g, const acr_gen1_stage *s,
    const int32_t (*points)[3], unsigned count, unsigned max_link);
/* Discover supported staging contacts from original floor polygons around
 * an engine-space focus. Samples polygon centres and inset corners, not a
 * complete navmesh. Bounded polygon visits and output; truncated means
 * the search cannot establish that no other staging contacts exist. */
typedef struct { unsigned visited, probes, truncated; } acr_gen1_discovery_stats;
unsigned acr_gen1_navgraph_discover(const acr_gen1_stage *s,const int32_t focus[3],
    unsigned radius,unsigned max_polys,int32_t (*out)[3],unsigned capacity,
    acr_gen1_discovery_stats *stats);
/* Shortest sampled ground route, includes endpoints. 0 if unavailable or
 * output capacity insufficient. No partial route emitted. */
unsigned acr_gen1_navgraph_path(const acr_gen1_navgraph *g, unsigned start,
    unsigned goal, unsigned *out, unsigned capacity);
/* Candidate flight corridor: rise vertically, cross, descend to one unit
 * above supported destination. Caller supplies conservative travel bounds;
 * these are NOT a prediction of energy consumption or dynamic feasibility.
 * On failure out is unchanged. Recheck after moving geometry changes. */
typedef struct {
    unsigned max_rise, max_horizontal, max_drop, clearance;
} acr_gen1_flight_limits;
/* Shared altitude alternatives, preferred first; unique and bounded. */
unsigned acr_gen1_flight_clearances(unsigned preferred, unsigned out[4]);
typedef struct { int32_t point[4][3]; unsigned rise, horizontal, drop, lead; } acr_gen1_flight_candidate;
int acr_gen1_navgraph_flight(const acr_gen1_navgraph *g, const acr_gen1_stage *s,
    unsigned start, unsigned goal, const acr_gen1_flight_limits *limits,
    acr_gen1_flight_candidate *out);
/* Isolated ordinary-input rollout of a candidate, using fitted motion,
 * animation, generator and original collision. Starts stationary and aligned
 * at the candidate start with caller-supplied energy. No combat or moving
 * world updates; failure is not proof the transition is impossible. */
/* Shared feedback controller. Caller owns phase (initially zero), heading,
 * and termination; consumes observed state and produces ordinary inputs. */
uint16_t acr_gen1_flight_heading(const acr_gen1_flight_candidate *c);
acr_gen1_input acr_gen1_flight_input(const acr_gen1_flight_candidate *c,const acr_gen1_ac *a,
    const acr_gen1_ac_def *def,uint16_t yaw,unsigned *phase);
typedef struct {
    unsigned ticks, phase; /* 0 ascent, 1 crossing, 2 landing, 3 success */
    int32_t min_energy, max_ascent, final_pos[3];
    unsigned drained;
} acr_gen1_flight_trial;
int acr_gen1_navgraph_trial(const acr_gen1_stage *s, const acr_gen1_ac_def *def,
    const acr_gen1_flight_candidate *c, unsigned energy, unsigned max_ticks,
    acr_gen1_flight_trial *out);
/* Rollout from a real stationary, grounded AC. Uses its actual yaw, motion
 * phase, energy and animation state rather than spawning an ideal AC.
 * Initial feet must agree with the candidate's supported start. */
int acr_gen1_navgraph_trial_from(const acr_gen1_stage *s,const acr_gen1_ac_def *def,
    const acr_gen1_flight_candidate *c,const acr_gen1_ac *initial,unsigned max_ticks,acr_gen1_flight_trial *out);
/* Mixed routing over supported staging candidates. Each flight assumes a
 * stationary, aligned AC with the requested charge; live execution must
 * recharge, align and revalidate at every staging contact. Ground cost is
 * an estimated tick count, not a movement rollout. Search is bounded by the
 * number of corridor evaluations (including rejected ones). Output is only
 * published on success. No mutation of graph, stage or fighter. */
#define ACR_GEN1_MIXED_CLEARANCES 4
typedef struct { int32_t from[3], to[3]; } acr_gen1_failed_edge;
typedef struct {
    acr_gen1_flight_limits limits;
    unsigned clearances[ACR_GEN1_MIXED_CLEARANCES], clearance_count;
    unsigned energy, min_reserve, max_ticks, max_probes;
    unsigned ground_units_per_tick, flight_overhead;
    const acr_gen1_failed_edge *excluded;
    unsigned excluded_count;
} acr_gen1_mixed_policy;
typedef struct {
    unsigned from, to, flight, ticks, clearance;
    acr_gen1_flight_candidate candidate;
    acr_gen1_flight_trial trial;
} acr_gen1_mixed_leg;
typedef struct {
    unsigned count, estimated_ticks;
    acr_gen1_mixed_leg leg[ACR_GEN1_NAVGRAPH_MAX-1];
} acr_gen1_mixed_route;
typedef enum {
    ACR_GEN1_MIXED_INVALID=0, ACR_GEN1_MIXED_FOUND, ACR_GEN1_MIXED_NO_PATH,
    ACR_GEN1_MIXED_BUDGET, ACR_GEN1_MIXED_PENDING
} acr_gen1_mixed_status;
/* Caller-owned, zero-initialized search. Inputs must remain stable until terminal. */
typedef struct {
    unsigned initialized, used, u, v, k, best;
    unsigned supported[ACR_GEN1_NAVGRAPH_MAX], done[ACR_GEN1_NAVGRAPH_MAX];
    uint32_t d[ACR_GEN1_NAVGRAPH_MAX];
    acr_gen1_mixed_leg parent[ACR_GEN1_NAVGRAPH_MAX], edge;
} acr_gen1_mixed_search;
acr_gen1_mixed_status acr_gen1_navgraph_mixed_step(acr_gen1_mixed_search *q,unsigned slice,
    const acr_gen1_navgraph *g,const acr_gen1_stage *s,const acr_gen1_ac_def *def,unsigned start,
    const unsigned *goals,unsigned *selected,const acr_gen1_mixed_policy *p,acr_gen1_mixed_route *out,unsigned *probes);
/* One shared search to the cheapest settled supported goal. goals has
 * graph.count entries; selected and out change only on success. */
acr_gen1_mixed_status acr_gen1_navgraph_mixed_any(const acr_gen1_navgraph *g,
    const acr_gen1_stage *s, const acr_gen1_ac_def *def, unsigned start,
    const unsigned *goals, unsigned *selected, const acr_gen1_mixed_policy *policy,
    acr_gen1_mixed_route *out, unsigned *probes);
acr_gen1_mixed_status acr_gen1_navgraph_mixed(const acr_gen1_navgraph *g,
    const acr_gen1_stage *s, const acr_gen1_ac_def *def, unsigned start,
    unsigned goal, const acr_gen1_mixed_policy *policy, acr_gen1_mixed_route *out,
    unsigned *probes);
#endif
