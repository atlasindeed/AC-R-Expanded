/* Game IV career coordinator. Immutable, versioned definitions supplied by
 * host; only coordinator commits mutable state. No SDL, I/O or battle ticks. */
#ifndef ACR_GEN1_CAREER_H
#define ACR_GEN1_CAREER_H
#include "acr_gen1_missions.h"
#include <stdint.h>
#include <stddef.h>
#define G4_ID 48
#define G4_REGIONS 16
#define G4_ORGS 16
#define G4_TEMPLATES 64
#define G4_CONTRACTS 1024
#define G4_EVENTS 8192
#define G4_SCHEMA 1
#define G4_RULES 64
#define G4_RAVENS 32
#define G4_AGREEMENTS 16
#define G4_PRODUCTS 32
#define G4_RULE_TERMS 8
#define G4_NONE 0u
/* Bounds are explicit slice limits; capacity exhaustion rejects a whole
 * transaction. Long campaign retention/compaction is a later milestone. */
typedef enum { G4_OK, G4_INVALID, G4_STALE, G4_BUSY, G4_UNAVAILABLE,
               G4_CAPACITY, G4_IO, G4_CONFLICT, G4_SCHEMA_ERROR } g4_status;
typedef enum { G4_OFFERED=1, G4_ACCEPTED, G4_IN_PROGRESS, G4_SUCCEEDED,
               G4_FAILED, G4_ABORTED, G4_EXPIRED, G4_RESOLVED_ELSEWHERE,
               G4_WITHDRAWN } g4_contract_status;
typedef enum { G4_EV_OFFER=1, G4_EV_ACCEPT, G4_EV_LAUNCH, G4_EV_CANCEL,
               G4_EV_RESULT, G4_EV_CONTROL, G4_EV_EXPIRE, G4_EV_NPC,
               G4_EV_WITHDRAW, G4_EV_TICK, G4_EV_TRUST, G4_EV_GARAGE, G4_EV_TECH_ROLLBACK,
               G4_EV_RULE, G4_EV_FLAG, G4_EV_PHASE, G4_EV_ENDING,
               G4_EV_POLITICAL, G4_EV_NOTICE, G4_EV_ARENA_RESULT,
               G4_EV_RAVEN_FIELD, G4_EV_RAVEN_FATE, G4_EV_RAVEN_WORK, G4_EV_MESSAGE_READ, G4_EV_AGREEMENT, G4_EV_AGREEMENT_RESULT, G4_EV_AGREEMENT_PAY, G4_EV_PRODUCT, G4_EV_CONSORT_RESULT, G4_EV_CONSORT_FEE, G4_EV_BINDING, G4_EV_PROTOTYPE } g4_event_type;
/* A whitelisted, bounded rule language. Definitions are immutable; the
 * journal is authoritative for monotonic flags, once receipts and phase/end. */
typedef enum { G4_WHEN_TICK=1, G4_WHEN_WINS, G4_WHEN_TRUST,
    G4_WHEN_POLITICAL, G4_WHEN_CONTROL, G4_WHEN_CONTRACT, G4_WHEN_FLAG,
    G4_WHEN_PHASE, G4_WHEN_ENDING, G4_WHEN_CREDITS, G4_WHEN_EVENT,
    G4_EFFECT_FLAG, G4_EFFECT_PHASE, G4_EFFECT_ENDING, G4_EFFECT_TRUST,
    G4_EFFECT_POLITICAL, G4_EFFECT_CONTROL, G4_EFFECT_NOTICE,
    G4_WHEN_RAVEN_FATE, G4_WHEN_ARENA_WINS, G4_EFFECT_RAVEN_FATE, G4_WHEN_LICENSE, G4_WHEN_SPECIALTY, G4_WHEN_AGREEMENT, G4_WHEN_PRODUCT, G4_EFFECT_PRODUCT, G4_WHEN_CONSORT_RESULT } g4_rule_op;
typedef struct { uint32_t op; char subject[G4_ID], value[G4_ID]; int32_t number; } g4_rule_term;
typedef struct { char id[G4_ID]; uint32_t priority, n_when, n_effect;
    g4_rule_term when[G4_RULE_TERMS], effect[G4_RULE_TERMS]; } g4_rule;
typedef struct { char id[G4_ID]; uint32_t strength; } g4_org_def;
typedef struct { char id[G4_ID], owner[G4_ID]; } g4_region_def;
typedef enum { G4_RAVEN_ACTIVE=1, G4_RAVEN_MISSING, G4_RAVEN_INJURED,
    G4_RAVEN_DEAD, G4_RAVEN_RETIRED } g4_raven_fate;
typedef struct { char id[G4_ID], callsign[20], affiliation[G4_ID]; uint32_t order; } g4_raven_def;
typedef struct { uint32_t fate, rank, wins, losses, aborts, field, work, consort_jobs, consort_downed; } g4_raven_view;
typedef struct {
    char id[G4_ID], mission[ACR_GEN1_MISSION_ID], region[G4_ID], employer[G4_ID], operation[G4_ID];
    uint32_t opens, expires, duration, reward;
    uint32_t changes_control, trust_min; /* min nonnegative trust, 0 = public */
    int32_t trust_success, trust_failure, trust_abort;
} g4_template;
typedef enum { G4_AGREEMENT_AVAILABLE=0, G4_AGREEMENT_ACTIVE, G4_AGREEMENT_ENDED } g4_agreement_status;
typedef struct { char id[G4_ID], job[G4_ID]; uint32_t license, trust, bonus, breach; } g4_agreement_def;
typedef struct { char id[G4_ID], manufacturer[G4_ID]; uint32_t category, part, initial;
    /* Optional imported equipment binding and sponsorship rider. */
    char family[G4_ID], model[G4_ID], texture[G4_ID], mount[G4_ID];
    char agreement[G4_ID], award[G4_ID];
    uint32_t discount, max_weight, max_drain, interval;
 } g4_product_def;
typedef struct { uint32_t status, fulfilled, breaches, offer, due; } g4_agreement_view;
typedef struct {
    char id[G4_ID]; uint32_t version, orgs, regions, templates;
    g4_org_def org[G4_ORGS]; g4_region_def region[G4_REGIONS]; g4_template job[G4_TEMPLATES];
    uint32_t rules; g4_rule rule[G4_RULES];
    char gate[G4_TEMPLATES][G4_ID]; /* optional monotonic flag prerequisite */
    /* Optional career policy, 1=D through 5=S. Promotion uses distinct successful templates. */
    uint32_t promotion[6], license_min[G4_TEMPLATES], repeat_window[G4_TEMPLATES], repeat_cooldown[G4_TEMPLATES];
    char specialty[G4_TEMPLATES][G4_ID];
    uint32_t agreements, products; g4_agreement_def agreement[G4_AGREEMENTS]; g4_product_def product[G4_PRODUCTS];
    uint32_t ravens; g4_raven_def raven[G4_RAVENS];
    /* A native scenario binding is an adapter, not the persistent identity. */
    char arena_raven[G4_TEMPLATES][G4_ID], field_raven[G4_TEMPLATES][G4_ID];
    char consort_raven[G4_TEMPLATES][G4_ID]; uint32_t consort_fee[G4_TEMPLATES];
} g4_pack;
typedef enum { G4_SUPPORT_NONE=0, G4_SUPPORT_SURVIVED, G4_SUPPORT_WITHDREW, G4_SUPPORT_DOWNED } g4_support_result;
typedef struct { uint32_t outcome, ap_left, ap_max, ammo, addition, deduction, support; } g4_facts;
typedef struct {
    uint32_t id, status, created, variant, action, price, native_map;
    char native_name[40];
    char template_id[G4_ID];
    /* Frozen terms are copied, not recomputed at debrief. */
    g4_template terms;
    char consort[G4_ID]; uint32_t consort_fee;
    g4_facts facts; acr_gen1_mission_report report;
} g4_contract;
typedef struct {
    uint32_t id, tick, kind, action, instance;
    char subject[G4_ID], actor[G4_ID], related[G4_ID]; int32_t before, after;
} g4_event;
typedef struct { char id[G4_ID], controller[G4_ID]; } g4_region;
typedef struct { char id[G4_ID]; int32_t trust, political; } g4_org;
typedef struct {
    char campaign[G4_ID], profile[G4_ID];
    uint32_t schema, version, tick, revision, rng, next_action, pending, n_org, n_region, n_contract, n_event;
    uint32_t successes, failures, aborts;
    acr_gen1_hangar hangar;
    g4_org org[G4_ORGS]; g4_region region[G4_REGIONS];
    g4_contract contract[G4_CONTRACTS]; g4_event event[G4_EVENTS];
} g4_state;
/* Directory and standings are projections of stable definitions and journal.
 * Official bouts share the durable deployment envelope, not contract reliability.
 * Practice quote is a read-only operation; never accepts or settles an action. */
int g4_raven_get(const g4_state *, const g4_pack *, const char *id, g4_raven_view *);
uint32_t g4_arena_rank(const g4_state *, const g4_pack *);
const g4_template *g4_arena_quote(const g4_state *, const g4_pack *, const char *raven_id, uint32_t *prize);
const char *g4_activity_raven(const g4_pack *, const char *template_id, int arena);
/* Credentials and communications derive from durable facts, not UI state. */
uint32_t g4_license(const g4_state *, const g4_pack *);
uint32_t g4_qualifications(const g4_state *, const g4_pack *, const char *specialty);
/* 0=not a message, 1=news, 2=private correspondence. */
int g4_message_kind(const g4_state *, const g4_pack *, uint32_t event_id);
int g4_message_read(const g4_state *, uint32_t event_id);
/* A private letter refers to the immutable instance, never a row. */
uint32_t g4_message_offer(const g4_state *, const g4_pack *, uint32_t event_id);
/* Read-only projections. Empty string means no authored phase/ending yet. */
int g4_flag(const g4_state *, const char *id);
const char *g4_phase(const g4_state *);
const char *g4_ending(const g4_state *);
/* Caller supplies a durable snapshot writer. A failed callback leaves the
 * original in-memory state unchanged. A NULL writer is for headless tests. */
typedef int (*g4_persist)(const g4_state *, void *);
g4_status g4_arena_prepare(g4_state *, const g4_pack *, const char *raven_id, uint32_t revision, int assets_ready, g4_persist, void *);
g4_status g4_pack_validate(const g4_pack *, const acr_gen1_mission_list *);
g4_status g4_pack_read(g4_pack *, const char *text, char *error, size_t cap);
g4_status g4_state_validate(const g4_pack *, const g4_state *);
g4_status g4_new(g4_state *, const g4_pack *, const char *profile, uint32_t seed, const acr_gen1_hangar *, g4_persist, void *);
g4_status g4_accept(g4_state *, const g4_pack *, uint32_t id, uint32_t revision, g4_persist, void *);
/* Optional single consort, authored slot and quoted flat fee. */
const char *g4_consort_quote(const g4_state *, const g4_pack *, uint32_t instance, uint32_t *fee, int *available);
g4_status g4_accept_with_consort(g4_state *, const g4_pack *, uint32_t id, uint32_t revision, int hire, g4_persist, void *);
int32_t g4_consort_payment(const g4_state *, uint32_t instance);
g4_status g4_cancel(g4_state *, const g4_pack *, uint32_t revision, g4_persist, void *);
/* Native launch gate checks real catalogue/build and caller-confirmed asset
 * readiness; freezes price and assigns a durable action before deployment. */
g4_status g4_launch(g4_state *, const g4_pack *, uint32_t revision, const acr_gen1_catalog *, const acr_gen1_mission_list *, int assets_ready, g4_persist, void *);
typedef struct {
    uint32_t action, instance, seed, map, duration, reward, price;
    char mission[ACR_GEN1_MISSION_ID], name[40], consort[G4_ID]; uint32_t consort_fee;
    acr_gen1_hangar build;
} g4_launch_plan;
/* A read-only projection of the durable pending action. The coordinator
 * forbids garage changes while it is pending. */
g4_status g4_pending_plan(const g4_state *, g4_launch_plan *);
/* Explicit host-confirmed technical failure only, never a deliberate abort.
 * Leave history of the abandoned action; a new launch gets a fresh ID. */
g4_status g4_technical_rollback(g4_state *, const g4_pack *, uint32_t revision, uint32_t action, g4_persist, void *);
g4_status g4_submit(g4_state *, const g4_pack *, uint32_t action, const g4_facts *, acr_gen1_mission_report *, g4_persist, void *);
typedef enum { G4_BUY=1, G4_SELL, G4_FIT, G4_OPTION_ON, G4_OPTION_OFF } g4_garage_command;
/* Native garage commands are transactions, never advance time, and cannot
 * alter a frozen sortie. index is a native part/option ID, target is slot
 * for FIT or category for BUY/SELL. Native rejection is returned separately. */
g4_status g4_garage(g4_state *, const g4_pack *, uint32_t revision, const acr_gen1_catalog *, g4_garage_command, unsigned target, unsigned index, acr_gen1_result *, g4_persist, void *);
g4_status g4_read_message(g4_state *, const g4_pack *, uint32_t event_id, uint32_t revision, g4_persist, void *);
/* Standing business and product availability are durable journal projections. */
int g4_agreement_get(const g4_state *, const g4_pack *, const char *, g4_agreement_view *);
int g4_agreement_eligible(const g4_state *, const g4_pack *, const char *);
g4_status g4_agreement_change(g4_state *, const g4_pack *, const char *, uint32_t revision, int enroll, g4_persist, void *);
int g4_product_available(const g4_state *, const g4_pack *, const char *);
struct acr_gen1_weapon;
int g4_bind_equipment(const g4_pack *,const acr_gen1_hangar *,struct acr_gen1_weapon *,int count);
uint32_t g4_quote(const g4_state *, const g4_pack *, const acr_gen1_catalog *, unsigned category, unsigned part, int selling);
int g4_market_offers(const g4_state *, const g4_pack *, const acr_gen1_catalog *, unsigned category, unsigned part);
g4_status g4_catalog_validate(const g4_pack *, const acr_gen1_catalog *);
int32_t g4_agreement_payment(const g4_state *, uint32_t instance);
g4_status g4_wait(g4_state *, const g4_pack *, uint32_t revision, g4_persist, void *);
struct acr_gen1_battle;
/* Only terminal native results convert; open/technical error is not a loss. */
g4_status g4_native_facts(const struct acr_gen1_battle *, int time_up, int aborted, uint32_t addition, uint32_t deduction, g4_facts *);
/* Validate actor binding and native outcome before caching a retryable result. */
g4_status g4_native_action_facts(const g4_state *, const g4_pack *, uint32_t action, const struct acr_gen1_battle *, int time_up, int aborted, uint32_t addition, uint32_t deduction, g4_facts *);
g4_status g4_submit_native(g4_state *, const g4_pack *, uint32_t action, const struct acr_gen1_battle *, int time_up, int aborted, uint32_t addition, uint32_t deduction, acr_gen1_mission_report *, g4_persist, void *);
/* Portable versioned binary snapshot, no pointers/padding; checksum and
 * exact-length verification. Returns required bytes (0 on invalid input). */
size_t g4_snapshot_write(const g4_state *, void *, size_t);
g4_status g4_snapshot_read(g4_state *, const g4_pack *, const void *, size_t);
#endif
