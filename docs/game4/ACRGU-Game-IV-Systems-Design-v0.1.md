# ACRGU — Generation I, Game IV
## Raven Career & Persistent Campaign: Production Systems Design

**Revision:** 0.1 | **Date:** 2026-12-13 | **Status:** implementation brief; narrative content pending  
**Audience:** AC:R Expanded engineering / Codex production pipeline  
**Scope:** standalone offline fourth Generation I campaign built on the existing native AC:R runtime.

> Build the systems that allow the narrative team to author a mercenary career inside an evolving political world. Do not write the final story, invent binding canon, replace the combat engine, or turn the project into a strategy game.

**Implementation precedence:** [Architecture directive v0.2](ARCHITECTURE-DIRECTIVE-v0.2.md) supersedes this document wherever legacy preservation constrains Game IV. All remaining campaign system and validation requirements retain their intent.

## 1. Product mandate

The campaign is the history of a civilization; the playthrough is the career of a Raven living through that history. The player starts as an independent contractor, not a chosen political protagonist. Contracts, equipment, Arena performance and relationships create a professional identity; the authored political story emerges through the opportunities and consequences of that career. The original Generation I combat, assembly, expenses, briefing and presentation remain recognizable.

### Requirements hierarchy

- **MUST:** regional operations; simultaneous public contracts; private offers; action-driven calendar and expiration; professional license and separate reputation dimensions; persistent regional control; news and correspondence; a persistent Raven directory; political consequence and branching; authored narrative tooling; save/resume; offline operation; original-game regression protection.
- **SHOULD:** standing service agreements, consort recruitment, manufacturer sponsorship and product releases, autonomous peer careers, continued employment after the authored ending. These are production targets, not disposable stretch ideas.
- **COULD:** contract negotiation, more detailed economic modeling, additional simulation granularity. Implement only after the main loop works.
- **MUST NOT:** require a faction/class choice at character creation, internet service, real-time waiting, survival chores, universal XP levels, mandatory Arena grinding, grand-strategy micromanagement or procedurally generated main plot.

### Player-visible loop

`Garage / terminal → review world, correspondence and contracts → choose assignment → validate AC and resources → deploy through native combat → debrief and settle → advance world → receive consequences and new opportunities → return to terminal.`

An Arena match, standing-contract assignment or strategic event may occupy the same loop. The player is free to read, plan, assemble, shop and inspect information without a clock running. Actions that spend campaign time must show their cost before commitment. There is always a distinction between a career action and a non-canonical practice/replay action.

## 2. Verified integration baseline

Source audit: `ACR-M50-Gameplay-14-full-source.zip`, SHA-256 `8275419b230e0c4966c5020c2763cb75c3a9bf02d3a14beed48c598f804e2c6d` (matches the corresponding published checksum). The later Gameplay 15 and 1.98-E01 checksum manifests exist, but their full source trees were not available for this audit. Treat the latest verified working checkout in the production pipeline as authoritative. Do not roll it back to Gameplay 14 to implement this document.

The audited Gameplay 14 milestone documentation reports a native build and 65 CTest tests passing, with an original-disc Transports rerun timing out; that is reported historical evidence, not a fresh build/test performed for this design document. Full standalone MoA completion must not be inferred.

| Existing foundation (audited paths) | Extension or reuse |
|---|---|
| `src/gen1/acr_gen1_missions.{h,c}` | Existing list, sortie validation, repair/ammunition economy, mission settlement and per-template record. Add contract-instance adapter; do not pay the same sortie twice. |
| `src/gen1/acr_gen1_mission.{h,c}`, `acr_gen1_mspec.*`, `acr_gen1_custom.*`, `acr_gen1_battle.*` | Existing combat, scripting, data-driven custom missions and objective runner. Add outcome tags and stable actor bindings, not another battle implementation. |
| `src/gen1/acr_gen1_moa_flow.*` | Existing MoA chapter, mission windows, mail, Arena gates, ending. Preserve unchanged behavior; build separate Game IV campaign rules. |
| `src/gen1/acr_gen1_garage.*` | Existing hangar, credits, equipment catalog, serialization and saved builds. Keep one source of truth for Game IV cash/inventory. |
| `src/gen1/acr_gen1_arena.*`, `acr_gen1_roster.*`, `acr_gen1_pilot.*`, `acr_gen1_ai.*` | Existing ladder, opponent records, AI and pilot facilities. Adapt to a Game IV roster; separate battle outcome from pilot fate. |
| `src/platform/sdl3/{missions,arena,garage,mail,main}.c`, `hub_ring.h` | Existing native terminal/menu and presentation surfaces. Extend navigation within Game IV. |
| `src/platform/sdl3/{save_loc,save_list,pref_path}.*`, `docs/SAVES.md` | Existing preference/save location policy. Add isolated campaign storage and crash-safe transactions. |
| `data/missions/acr/*.toml`, `data/missions/moa/*.json`, `data/maps/acr/*.toml` | Custom authored mission templates, disc-derived specs, kitbashed maps. Add regional location metadata and new Game IV content separately. |
| `tools/mission_builder`, `tools/headless`, `tools/acr_import`, `CMakeLists.txt`, `tests/` | Reuse builder, importer, headless harness and CTest infrastructure. Add validators, simulation fixture and end-to-end tests. |

Important limits in audited headers: mission list max 224, mission ID buffer 12 bytes, original ladder max 50 places, custom mission additions and event tables bounded. Game IV contract-instance IDs are not mission IDs. Never silently truncate IDs or exceed runner capacities; validate and fail clearly. Existing authored missions include imported/kitbashed stage ranges; not every map from every disc is necessarily usable as an original mission or supports every objective. Required assets and runtime capabilities must be checked at content validation and sortie.

## 3. Architecture and ownership

Use the project's established C core plus SDL3 presentation pattern, or the current checkout's equivalent. Names below are proposed logical modules, not claims that these files already exist. Prefer extending an equivalent implementation over creating a duplicate.

```
Game IV terminal (SDL3, controller + keyboard/mouse)
      | commands / queries
Campaign coordinator (one transactional state transition boundary)
      |-- Contract exchange / calendar / world resolution
      |-- Career / organizations / persistent Raven roster
      |-- Narrative rules / news / correspondence
      |-- Sponsorship / service agreements / availability
      |-- Persistence + event journal
      |
      +--> Native adapters: mission launch / battle result / garage / Arena
                  (existing engine, custom specs and imported assets)
```

Keep simulation free of SDL, wall clock, networking and disk I/O. Platform code handles persistence, rendering, input and loading imported assets. World rules operate only between committed actions, not on the combat frame loop. All meaningful state changes pass through the coordinator. UI reads projections; it does not directly change faction control, issue payment or advance time.

Recommended source/content placement (adapt at audit): `src/gen1/acr_gen1_career_*`, `data/campaigns/game4/`, `tests/test_gen1_career_*`, `docs/game4/`. Introduce a distinct mode/campaign ID with its own save and roster namespaces. Keep original MoA, PP, AC1 and existing free/custom modes behaviorally unchanged. A new mode should not depend on finishing MoA first; import prerequisites are separate from story progress.

### Data ownership

Static definitions are immutable, versioned and content-pack namespaced. Runtime state references stable IDs, not menu indices, filenames, raw pointers, rank positions or engine map indices as permanent identities. Use explicit adapters for legacy short IDs. Save a content version and schema version; validate foreign keys, references and feature requirements. Prefer existing TOML/JSON parsers and build embedding conventions, not new third-party infrastructure.

### Logical records

| Record | Required fields (minimum) |
|---|---|
| Campaign definition | ID/version, initial world, starting hangar policy, phase rules, endings, postgame rules, required content packs |
| Campaign state | UUID, schema/content version, tick, phase, seed/PRNG state, flags, ending, next event ID, state revision |
| Organization | ID, type, display name, ideology tags (authored), budget/resource bands, assets, relations, strategic goals, active status |
| Region | ID, name, category, owner/controller, contest status, infrastructure, economy, security, population band, military presence, adjacency |
| Location | ID, region, map/template refs, access rules, asset dependencies, supported variants |
| Contract template | ID, mission ID, employer rules, location, objectives, eligibility, payment terms, duration, availability window, tags, outcomes, weight, repeat/cooldown policy |
| Contract instance | Unique ID, template/version, employer, target, region, created/open/expiry tick, pay snapshot, status, conflict group, accepted assignment ID, variant seed, result ID |
| Raven definition/state | ID, callsign, AC build, AI profile, affiliations, availability, fate, rank, history, injury/recovery if enabled, commitments |
| Player career | License, reliability counters, specialization evidence, notoriety, per-client trust, per-faction political standing, distinctions, event references |
| Agreement | ID, client, terms, recurring interval, quota, next due, restrictions, breach/termination consequences |
| Manufacturer/product | IDs, catalog part refs, release gates, sponsor terms, exclusivity, market availability |
| Narrative event | ID, trigger predicate, priority, repeat policy, effects, message refs, choices, phase/ending eligibility |
| World event | Monotonic ID, tick, type, actors, causal action ID, before/after values, visibility, message template |
| Action / outcome | Action ID, mode, instance ID, frozen launch inputs, status, native result facts, settlement and effect IDs |

Use bounded values, explicit enums and checked integer arithmetic. Keep content text in definitions with runtime snapshots where necessary (accepted contract terms and historical news). Do not encode opinions as universal morality scores.

## 4. System requirements

### S01 — Campaign coordinator, calendar and deterministic world

**Priority:** MUST. The coordinator alone advances campaign time. Proposed initial tuning: integer operational ticks, one tick per ordinary sortie or official Arena match, configurable durations for other assignments. Narrative can label ticks as days/periods without establishing final dates. No real-time clock.

Commit order for every time-bearing action: validate current revision and availability; freeze action/terms and persist pending state; execute native activity; collect terminal result; apply settlement/record exactly once; apply direct consequences; advance each elapsed tick; expire incompatible offers, resolve competing NPC actions and scheduled effects; evaluate narrative rules; generate new offers/news; validate and atomically persist; publish UI projection. Player outcomes take precedence over competing same-operation resolution; deterministic event priority and ID ordering break other ties. Scheduled effects and newly eligible triggers use a documented evaluation order and bounded cascade; no infinite event loops.

Offer window semantics: open when `opens_at <= tick < expires_at`; acceptance locks the offer and its duration. Expired offers never vanish without the ledger recording why. An accepted assignment is not expired mid-sortie. Shop/assembly/reading do not advance ticks. Explicit time passage is permitted when no suitable work remains; never force a player to wait in real time. Use a saved deterministic seed and stable iteration order; previewing an offer cannot reroll it. Save/load reproduces the same next action outcomes.

### S02 — Geography and persistent world

**Priority:** MUST. Region selection precedes/filter contracts, not travel gameplay. Initial archetypes: population centers, industrial districts, surface reclamation territories, military installations, disputed infrastructure corridors, independent settlements, abandoned complexes. Start with named fixture regions; final geography is authored later.

Represent ownership/control separately from contested status; distinguish durable infrastructure assets (e.g., a power station) from region-level control. World actions transfer control, change security/economic bands, damage or restore assets, and activate/deactivate organizations. Resource bands are sufficient; no need for full supply-chain simulation. Neighbor relations support future operations, not player movement restrictions unless content explicitly specifies them. Locations survive multiple assignments and select compatible scenario variants. Reuse existing maps with changed objectives, unit placement, briefings and ownership context. Missing imports disable affected work with explanation and preserve viable alternatives.

NPC strategic simulation resolves unaccepted contracts and faction initiatives through authored rules or seeded probabilities based on resources, relative strength, available Ravens and operation priority. Resolve competing objectives once per conflict group. Use abstract outcomes between missions; do not run every AI battle in the background. Each significant event has a causal actor and recorded outcome. Avoid arbitrary reversal of the player's successful mission in the same tick.

### S03 — Contract exchange and lifecycle

**Priority:** MUST. Present at least these contract classes: public, private, standing, emergency, strategic (flags can overlap). Public work is open to eligible Ravens, private work is delivered through relationships, standing work is recurring, emergency work is time limited, strategic work has explicit political stakes.

Lifecycle: `offered → accepted → in_progress → succeeded / failed / aborted`. Unaccepted offers may become `expired / withdrawn / resolved_elsewhere`. Retry, if authored, creates a new instance; repeatable work uses a fresh instance and cooldown. Historical outcomes are immutable. Eligibility considers license, assets, relationships, world flags, operation exclusivity and narrative phase. Show locked strategic opportunities only when their visibility rule allows it; otherwise keep them hidden. Never show a selectable mission that cannot launch.

At acceptance snapshot client, objective, reward, costs/allowance, region, expiry, native mission template, variant and consort selection. Revalidate stale offers before committing; allow cancellation without penalty before confirmed deployment, with any reserved fee released. After launch, deliberate abort resolves as a real action with stated terms. Conflicting employers for the same objective share an operation ID. Once resolved, incompatible offers close and may produce counter-operations. Private mail links to a specific valid instance, not a stale row.

**Economic rules:** reuse native mission settlement (success reward, special additions/deductions, ammunition, AC repairs). Game IV adjustments are an explicit separate ledger (advance, support allowance, consort fee, sponsorship, penalties). Cash/inventory changes must be part of the same durable transaction as outcomes. Prepaid funds are not paid again at debrief. Existing credits bounds and shop validation remain enforced; do not silently change original modes. On failure, allow ordinary recovery work, affordable legal builds or explicit rescue terms; do not strand the player in unavoidable insolvency. No unlimited replay payout; recurring contracts can pay again only for genuinely new instances.

### S04 — Professional identity and access

**Priority:** MUST. No XP or stat upgrades to pilot combat abilities. Keep license (authorization), Arena rank (competitive result), reliability (contract record), specialization (task-specific evidence), notoriety (public recognition), organizational trust (client-specific) and political standing (observed allegiance) independent. No single score substitutes for all.

Proposed defaults: license tiers D/C/B/A/S, initial D or C as a campaign content parameter; license gates are explicit reviewed criteria (e.g., successful work, task credentials, reliability, qualifying exam). Arena prestige can support credentials but must not be a universal progression gate. Reliability is stored as counts with derived rate; no assignment yet displays 'unproven', not 0% failure. Specializations derive from contract outcome tags (escort, defense, AC interception, recon, assault, salvage). Cap repeatable low-risk farming via diminishing qualification credit/cooldowns. Trust and political standing use signed bounded scores with named UI bands; store reason/event references. A faction can trust a politically hostile professional. Refusing an ordinary offer is not a failure; active agreement breaches and explicitly consequential refusals may matter. Show access criteria, changes and reasons. Titles are earned, never chosen as classes.

### S05 — Raven directory and Arena continuity

**Priority:** MUST for persistent identity; SHOULD for evolving peer careers. Reuse native ladder match, prize and roster systems through a Game IV ladder adapter. IDs persist across Arena, field, private mail and consort appearances; a rank is never an identity. An opponent downed in sanctioned Arena combat does not die by default. Field outcome must explicitly specify confirmed fate (alive/withdrawn, missing, injured if implemented, dead, retired). Never infer death solely from zero AP. Dead/retired Ravens cannot accept contracts, appear as living consorts or enter ranked matches. Missing/injured pilots follow explicit recovery events; do not resurrect confirmed dead pilots. Rebalance ranks predictably without awarding unearned prizes. Game IV Arena wins only pay configured valid rewards, first-win prizes once; practice rematches cannot change world or career. Populate directory with AC card, current availability, competitive rank, work history and visible affiliations; private hidden state stays hidden. Use abstract NPC match/work scheduling with busy flags and conflict resolution. Designate protected narrative participants only through data rules with in-world escape/fate alternatives.

### S06 — News, correspondence and narrative causality

**Priority:** MUST. News derives from the event journal; private correspondence is recipient-specific and can carry contract links and authored choices. Separate factual world state from the viewpoint of a news source: political reporting may be biased without changing underlying simulation facts. Preserve timestamp, publisher/sender, read/unread, event ID and historical text. Emit news for significant control changes, infrastructure events, political declarations, notable Raven outcomes, product releases and campaign transitions. Batch routine events; no spam every tick. Present major developments even when the player was elsewhere. Never require reading a particular mail to prevent a hidden softlock unless it clearly presents a required response. Consequential choices use explicit confirm actions.

### S07 — Authored political campaign and endings

**Priority:** MUST. Story data controls phases, political actors, strategic events and branching. Working phase labels: reconstruction → competition → polarization → Deep Earth War → settlement. Do not hard-code dates, faction names, ideological positions, Leos Klein identity, canonical outcome or final subtitle. Opening work should establish normal mercenary life; strategic allegiance emerges through contracts and choices, not a character creation screen.

Support predicates over tick, phase, flag, region/asset control, organization status, trust, political standing, completed outcomes, career credentials, Raven fates, agreement status and prior choices. Support effects for flag/phase, ownership and resources, relations, offers, correspondence, faction activation, pilot status, item release, authored rewards and ending selection. Use a whitelisted typed rule language (no arbitrary script execution). Triggers specify once/repeat/cooldown, priority and mutually exclusive group. Validate contradictions, missing references, cycles, unreachable story gates and ending reachability with bounded path tests. Political outcomes must be materially different; historical compatibility does not force moral equivalence or a single secretly identical result. Narrative team specifies any long-term convergence separately. Allow unaffiliated progression and alternate fallback hooks; no mandatory endorsement of every major faction. Once an ending resolves, persist it once, archive completed strategic chains and enable authored postgame rules without resetting career or world.

### S08 — Consorts and subcontracting

**Priority:** SHOULD. Before sortie, show eligible support and quoted price/allowance, role, AC preview and restrictions. Launch assigns allies to native team and mission objectives, with a player-controlled AC and allied AI. Reuse existing AI controller/pilot research, but do not assume tester AI is immediately safe as a consort: audit team targeting, navigation, protect objectives, end conditions and friendly collision. First slice supports one allied Raven or MT detachment if the native runner supports it; expand only after runtime validation. Consort availability follows directory commitments/fate; freeze roster/build/fee at launch. Distinguish player actions and ally actions for rewards/objective credit. A consort dying must not automatically mean mission failure unless the objective says so. Track retreat/confirmed death separately. Contract fee applies once, including failure, with rules shown up front. If an ally cannot spawn correctly, block launch or offer solo before commit, not after charging.

### S09 — Manufacturers, sponsorship and recurring business

**Priority:** SHOULD. Manufacturer product lines link to the existing catalog and shop availability. Use stable part IDs and validate import/fit prerequisites. Release events make new parts available; prototypes can be awarded once via testing contracts before release. Withdrawal prevents new purchase but does not delete owned parts. Sponsorship terms are explicit (discounts, pay, prizes, equipment evaluation and restrictions); no hidden faction lock. Separate purchase inventory from ownership. Standing agreements store schedule, due windows, quota, benefits and termination rules; generate finite instance offers rather than paying for nothing. Missed obligations produce stated consequences; exit is possible on disclosed terms. Contract negotiation is optional after baseline economy works; proposed rule is bounded counteroffer with deterministic client acceptance, no reroll on refresh.

## 5. Mission and battle integration contract

The career system requests a sortie; it does not run combat. A launch adapter translates a frozen contract into an existing mission template + validated variant/actors/parameters. The result adapter translates battle facts back to the campaign. Proposed interface (language-neutral; match current C types):

```
prepare_sortie(contract_id, state_revision, selected_build, consort_ids)
  -> LaunchPlan | ValidationError
begin_action(LaunchPlan) -> PendingActionID   // durable before native launch
launch_native(LaunchPlan) -> native combat/briefing flow
submit_result(PendingActionID, NativeResultFacts) -> CampaignReceipt
```

LaunchPlan includes mode/campaign ID, instance ID, native mission ID, map/import refs, initial AC snapshot, actor bindings, reward/expense policy, duration, deterministic variant seed. Result facts include success/fail/abort, final AP/max AP, ammo counts/cost basis, native special tallies, objective results, actor outcomes, elapsed combat ticks and native error state. Campaign effects consume declared objective and fate tags, not guesses based on screen text. If the existing report mutates cash, invoke it on transaction-staged hangar state and commit once; do not also credit the report total. Legacy mission record may still record aggregate performance, but contract journal owns unique payouts and history. Native technical failure is not a fictional military defeat: retain recoverable pending action and allow retry or rollback without double charging/time. Multi-stage sorties remain a single contract until terminal result; no intermediate duplicated settlement. Preserve original MoA chained finale behavior outside this mode.

Mission authoring MUST support a controlled set of existing objective templates: eliminate/assault, defense, escort/protect, timed survival, interaction/demolition, recon/salvage as capabilities permit. Do not mark an objective supported until a native scenario actually succeeds and fails under test. Content may reference an existing mission or create a Game IV template using existing custom mission TOML and spec runner. New runtime objective capability is a separate engine task if missing. Do not implement an unlimited procedural map generator. Reuse and validate kitbash and placement logic.

## 6. Persistence and recovery

**Priority:** MUST. Use current save-location API; namespace Game IV profiles and all associated campaign records. A single atomic snapshot or transaction journal must commit hangar/credits, mission report, contract outcomes, world/calendar, roster, narrative and rewards together. Do not rely on independent best-effort saves of each subsystem. Use temporary file + validated replacement + last-known-good backup, or repository-native equivalent with platform-tested atomic semantics. Pending actions store enough data for deterministic resume or explicit recovery; mid-combat save is not required. Reload after settlement must never repay, rerun world advances or duplicate news. Use unique action and effect IDs; duplicate identical result is a no-op receipt, conflicting duplicate is rejected. Save version migration is explicit and tested. Unknown newer schema, corrupt file or missing content presents a recoverable error, never silently creates a new career over the old one. Original saves remain intact; no automatic story conversion. Optional imported AC builds are copies validated against catalog, not imported cash/reputation unless later approved. Practice/replay cannot mutate official career state. Save/load all mode-specific Arena and messages; existing global preferences may be shared.

## 7. Native presentation specification

Build actual navigable SDL3 screens, not a web dashboard, debug laboratory or separate launcher. Follow existing Gen I typography, input focus, menu transitions and controller conventions. Proposed menu labels are provisional.

| Terminal screen | Required actions / information |
|---|---|
| Operations | Region overview/control/status, open contracts, filters, clear availability/expiry and time cost; select -> briefing -> prepare -> launch |
| Briefing | Client, objective, location, exact terms, prerequisites, variant preview if known, risks, consort selection, accept/back |
| Garage / Marketplace | Existing assembly, parts and validation; availability/sponsor modifiers, purchase preview; return without spending time |
| Arena | Official ranks, available pilots, rewards/time, sanctioned vs practice distinction |
| Raven directory | Persistent records, known affiliations/fate, AC card, available consorts |
| Communications | Unread/private offers, sender, history, actionable response |
| News | Chronological significant world events and viewpoint attribution |
| Personnel record | License and promotion requirements, stats, specializations, trust and political standings, distinctions |
| Debrief | Native result and expense report, additional ledger, reputation changes, elapsed time, material world consequence; dismiss to updated terminal |
| System | Save/load/profile selection, content dependency status, settings, accessible controls; no production debugging menu required |

Keep common operations quick: no mandatory world-map inspection before every sortie, no unskippable routine exposition, no modal cascade after ordinary missions. Preserve scroll/focus on returning to lists, indicate stale offers, use readable text at target resolution, and support keyboard/controller throughout; mouse where current native UI supports it. Placeholder textual region view is sufficient for early milestones; polished geographic art can follow narrative geography.

## 8. Content authoring and validation pipeline

Implement a versioned declarative campaign pack and validator using the existing build/toolchain. Suggested structure: `manifest`, `regions`, `locations`, `organizations`, `ravens`, `contracts`, `events`, `messages`, `agreements`, `manufacturers`, `endings`, `fixtures`. Reuse native mission templates under their existing format; store only references/overrides in career content. Use explicit namespaces, stable IDs, import requirements, human-readable diagnostics with source location and fail on invalid content before release. No final story data should be written into C conditionals.

Provide a content author guide with one example of each: public contract, private gate, opposed contracts, standing agreement, optional consort, manufacturer release, faction event, phase transition, two distinct endings. Provide headless simulation and a compact event trace showing which predicates fired and why offers were generated, with reproducible seed and action list. These are developer tools, not a replacement for the playable game. Keep synthetic fixtures clearly separate from shipped narrative. Do not add or redistribute disc assets; continue the existing local asset import model and verify applicable reuse permissions for new assets.

### Minimal illustrative fixture (not canon; not literal existing schema)

```toml
id = "fixture.power.defend"
mission_template = "<verified-native-defense-template>"
region = "fixture.industrial"
location = "fixture.power_station"
employer = "fixture.civil_authority"
class = ["public", "emergency"]
operation = "fixture.power_control"
license_min = "D"
reward = 48000
open_tick = 0
expiry_tick = 2
duration_ticks = 1
on_success = ["fixture.keep_civil_control", "fixture.client_trust_gain"]
on_failure = ["fixture.power_contested"]
```

Create opposing seizure offer, unrelated escort, alternate NPC resolution and news rules. With identical starting state, defense success preserves civil control; seizure success transfers it; choosing unrelated work permits NPC resolution. A failed defense produces its separately authored result, not the success branch. The fixture proves player choice and world independence without defining actual Game IV politics.

## 9. Implementation milestones and dependencies

Use milestone IDs `G4-S0` etc. so existing AC:R milestones remain intact. Build in dependency order, with recoverable commits, regression tests and release notes at every gate. Do not stop after creating placeholders or a design-only UI.

| Milestone | Deliverable | Gate |
|---|---|---|
| G4-S0 | Audit latest checkout; map existing equivalents, runtime limits, save/settlement ownership, import coverage and test commands. Baseline regression report. | Verified source identity and reproducible baseline; identify integration seam and missing native capabilities. |
| G4-S1 | Separate Game IV mode, data/schema validator, deterministic coordinator, clock, journal and isolated save/load. | Headless fixture roundtrip; repeat seed yields identical state; original modes unchanged. |
| G4-S2 | Regions, contracts, opposed operations, native launch/result adapter, credits ledger and expiration. | Real native mission success/failure/abort -> debrief -> changed world -> next mission; no double payout. |
| G4-S3 | Native terminal screens, news/mail, career dimensions and license gates. | Controller-driven career loop with usable contract filtering, locked-state explanations and persistent records. |
| G4-S4 | Persistent Raven roster, Game IV Arena, official/practice separation and NPC peer activity. | Same Raven across Arena and field; fate changes directory/availability; no unintended original-ladder mutation. |
| G4-S5 | Authored rule engine, political standing, phase/ending selection and postgame. | At least two materially different fixture endings reachable; unaffiliated route; continued work after ending. |
| G4-S6 | Consort runtime integration and standing agreements. | Native ally survives/retreats/dies as specified; correct fees, recurring offers and termination; no ally targeting regressions. |
| G4-S7 | Manufacturer release/sponsorship, career balancing and content author tools. | Prototype unlock/payout exactly once, valid catalog and owned-part persistence; documented content creation. |
| G4-S8 | Production integration, full fixture campaign, performance/recovery/UX pass and handoff. | End-to-end test suite, native play evidence, full recoverable package, remaining blockers documented; narrative team can author without core code edits. |

S1/S2 are the critical path. S3 UI may be developed alongside headless logic after interfaces stabilize. S4 and S5 can proceed in parallel once S2 is stable. S6/S7 must not delay the core playable career. Existing MoA completion work remains protected; if a native gameplay blocker affects both, fix and validate in shared runtime, do not hide it with a simulated result. Do not modify tester AI solely to inflate fixture clearance rates. Use existing AI for smoke tests, but human/native controls and real gameplay behavior remain essential.

## 10. Acceptance matrix and release evidence

All tests below are required for the relevant milestone; exact tuning thresholds are proposed defaults, not approved balance targets.

| ID | Test and expected result |
|---|---|
| T01 | New Game IV profile starts with valid hangar, multiple eligible contracts and no forced faction/class choice. |
| T02 | Inspect menus, refit and shop: campaign tick unchanged; official sortie/Arena advances declared time once. |
| T03 | Two opposing contracts share operation; taking one closes incompatible work. Choosing unrelated work resolves conflict via seeded NPC logic. |
| T04 | At `tick == expiry`, unaccepted offer cannot launch; accepted frozen terms remain valid until resolution. |
| T05 | Native win/fail/abort produce correct ledger and distinct consequences; ammunition/repair calculations match native baseline. |
| T06 | Duplicate result, repeated debrief, reload and retry after write interruption never duplicate cash, items, ticks or story events. |
| T07 | Corrupt/newer save and absent imports produce recoverable errors; original modes/saves remain unchanged. |
| T08 | Two seeds diverge where expected; same initial seed + actions (including reload) produce identical semantic state/event hash. |
| T09 | Separate trust and political stance permit trusted dissident; qualifications unlock appropriate public/private work; no forced Arena rank gate. |
| T10 | Arena opponent survives regulated loss; confirmed field death removes directory availability and match eligibility; no unearned prize. |
| T11 | Actual ownership change generates matching news and new valid work; no stale private mail launch. |
| T12 | Narrative fixture has at least two materially different endings plus viable unaffiliated path, and postgame employment preserves prior outcome. |
| T13 | Consort correct team/objective behavior, quote/fee, unavailable or dead rejection, accurate fate; test solo parity. |
| T14 | Agreement recurrence, missed due window, voluntary termination and sponsorship release/withdrawal follow declared rules. |
| T15 | Invalid references, ID collisions, excessive placements, unsupported objectives, contradictory endings and cyclic triggers are caught before content release. |
| T16 | Practice/free replay cannot advance career, unlock prizes, kill persistent actors or alter official world. |
| T17 | Controller-only terminal walkthrough, keyboard navigation, return focus, readable debrief, and no inaccessible required UI. |
| T18 | Run original game's existing test suite and representative native missions/arena/save paths; compare against recorded baseline and report any regression. |
| T19 | Long headless run (proposed 1,000 actions; at least 20 deterministic seeds) remains bounded, produces valid states and offers, no overflow, deadlock or duplicate event IDs. |
| T20 | No campaign simulation work in combat tick; measure pre/post combat performance and terminal action latency on available reference hardware. Target <100 ms ordinary between-action simulation on reference desktop, excluding I/O/asset loading; measure rather than assert. |

### Vertical slice definition of done

A player can start a fresh career; choose between at least three work offers across two regions (including a competing operation); fly a real existing native mission; receive native expenses plus career changes; see another Raven/faction resolve work they ignored; return to an updated regional board; accept a private follow-up; fight an official Arena match; save, exit and reload with the same world. The complete milestone series additionally supports consorts, sponsorships, standing agreements, authored endings and postgame. Suggested final fixture scale: 3–5 regions, 3 organizations, 6–10 persistent NPC Ravens and 12–20 distinct templates/variants as needed to prove all systems. These are test content targets, not a final campaign size commitment.

### Deliverable per milestone

- Source changes committed with a clear checkpoint and description of reused code vs new implementation.
- Native build, CTest results, new focused tests, relevant runtime traces/screenshots and explicit blocked/untested cases. Record platform/compiler, seed, content version and asset dependencies.
- Full source archive and full recoverable Git bundle; offline source package with pinned build dependencies where the existing release pipeline provides it; SHA-256 manifest. Preserve source completeness, do not substitute a patch-only archive. No disc assets or secrets. Check archive integrity, contents and Git bundle verification before release.
- Update project roadmap, known issues, authoring docs and migration instructions. No claim that a feature works solely because it compiles or has a menu entry.

## 11. Narrative handoff and open decisions

Engineering may proceed using synthetic, replaceable data. Narrative planning retains authority over the following: exact chronology and geography; Raven successor institution name, legitimacy and rules; organizations, ideology, named characters and manufacturers; political developments and causes; intended endings and later historical convergence; final campaign length, content quantity and official subtitle. No binding decision about those is needed to implement the platform.

Implementation defaults chosen for this brief (subject to tuning): action-based integer ticks, license letters, bounded strategic resource bands, seeded off-screen resolution, one initial consort, separate Game IV profile, transaction ordering, and test fixture scale. They are reversible, data-driven wherever practical. If the latest checkout already implements an equivalent system, adapt the document's requirements to it rather than replacing functioning code.

## 12. Production kickoff instruction

> Read this specification alongside the latest verified project decisions, milestone history, backlog and source. Perform G4-S0, then implement the highest-priority uncompleted milestone. Reuse native Gen I systems and preserve original-game behavior. Work through actual source modifications, compile, CTest, native runtime validation and correction, with recoverable checkpoints. Use clearly marked synthetic campaign content until final narrative definitions are supplied. Continue through substantive milestones within the execution budget; report only demonstrated results and actual blockers. Do not redesign the existing combat engine, substitute mock results for gameplay, or commit final lore without approval. Deliver the complete recoverable source and Git history as established for this project.
