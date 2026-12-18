# AC:R Expanded — Recovery R3

Basis: R2 (`4103733`), retaining current upstream's engine, 13 full MoA specs, and the prior recovery of MOA-16. The old Phase 04 and Phase 12 reports and corresponding source are the reference for this pass. No external research dependency or original disc asset was added.

## Recovered objectives

- **MOA-03 Destroy Cannon**: 6,600-tick timer begins with control; COM 29; four distinct original class-F4 empty watcher points 8–11 are completed by player proximity (provisional Phase 04 tolerance of 600 horizontal and 350 vertical game units). Each point is one-shot. All four are required before Toll-Keeper (record 5) is released. Completion requires a present, deployed, defeated Toll-Keeper; stop the clock, emit Raven 29 credit, and execute the existing end sequence. Failure at the 10-tick threshold remains. Provisional amber FX beacons indicate uncompleted contact points (no debug setting required); not original models or a rendered-gameplay verification.
- **MOA-05 Enemy Fortress**: threshold below 10 AP-bearing records (including dormant actors and prop 4), then a 20-tick delay before reinforcements 15–22. Below 2 after reinforcement deployment, COM 20 and 159-tick delay before Stalker (record 5). Victory requires actual deployment and defeat, with Raven 16 credit. Upstream combat metadata and controllers retained. Threshold semantics and timing taken from Phase 12; not an independent executable decode.

## Reusable changes

- Optional `scripted_records` array in the mission-spec parser sets the existing 256-ID delayed-placement mask. Invalid shape, excessive length, duplicate and out-of-range IDs reject the spec. This avoids assuming the original late flag is always available. Existing specs without the field retain their behavior. This does not validate record presence at import/load time.
- Class-F4 mode-1 watchers no longer mistake absent or out-of-range referenced points for destroyed ones. Retain upstream's contiguous reference-list interpretation. The cannon contact handler is restricted to MOA-03's four specific, valid, empty watcher records; unrelated empty lists remain incomplete.
- Renderer contact markers share the same eligibility test as the simulation. Existing upstream controls, radio, effects, and all 13 full specifications remain intact.

## Verification

- All 56 CTest targets pass, including synthetic contact, missing contact, missing boss, timeout, scripted release without disc late flag, beacon eligibility, reinforcement thresholds, exact authored delays, and missing watcher dependency fixtures. Existing turret test uses original turret record IDs (10/6), retaining its firing assertions.
- Linux SDL console build compiles the native game, importer and mission builder. Spec checker reports no missing condition/action support in the restored sequences; specialized drone/flyer types and cannon extra models remain open.
- No original game discs or extracted data were available to this build; no Windows or interactive graphical playthrough, co-op, or disc-backed import check. The restored outlines remain opt-in with `ACR_MISSION_SPECS=all`; no new default full-spec promotion.

## Recovery status

13 upstream full labels preserved, three of seven outstanding outline objective paths reconciled (MOA-03, MOA-05, MOA-16); four remain (MOA-06, MOA-07, MOA-13, MOA-19). This is not 16 certified complete original missions. Marine Lab paired doors/emergence, vehicle route motion, Seraph controller and alternate variant remain unresolved. Project Phantasma objective work has not yet begun. Next: recover shared route primitives against current coordinate/actor lifecycle, then MOA-07/13; reconcile MOA-06 and MOA-19. Keep recovered Phase 33 backlog as the functional recovery target. No claim of automatic or background progress.
