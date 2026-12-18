# G4-S1A — career coordinator / early S2 adapter

Parent G4-S0. This is an intermediate checkpoint: S1 and S2 gates remain open. The original SDL runtime is unchanged; the new C core and native result adapter are exercised by headless tests. No final narrative or additional disc assets are included.

## Implemented and reused

- `acr_gen1_career`: immutable pack definitions, stable namespaced IDs, unique monotonically allocated numeric instance/action/event IDs scoped to a profile, saved deterministic xorshift state, revision checks, bounded records, contract acceptance/cancellation/launch, explicit technical rollback, native result submission, elapsed tick processing, conflict resolution, regional controller and per-organization trust state, private trust-gated offers, typed events. Opposed offers share a stable operation ID; the fixture resolves ignored strategic work once at expiration by seeded strength-weighted selection. Success transfers or preserves control as defined; failure/abort do not automatically transfer control. The opposing offer can still resolve later. Offers and terms remain frozen; a resolved template is not reissued yet. Trust deltas are fixture data, not hard-coded C narrative. Political standing field exists separately but no political rules implemented.
- Core is free of SDL, filesystem and wall time. The coordinator stages the whole state, validates, calls a persistence callback, and publishes only on success. Garage buy/sell/refit/option commands use the existing garage API and never advance time. A pending action locks the hangar; its launch projection supplies native mission, map, frozen name, build, price, seed, duration and reward. Host must bind actual native activity to action ID; `g4_submit_native` checks matching custom spec name/map and reads battle result/AP/ammunition via existing functions. `g4_submit` compares duplicate facts and returns the stored report, rejecting conflicting duplicates. The native settlement function is the sole economic computation. No speculative second payout.
- `acr_gen1_career_save`: explicit little-endian snapshot encoding, version/content checks, byte length and FNV-1a checksum (accidental corruption detection, not authentication). Encodes hangar, frozen terms, result/report, region and org state, RNG, revision, pending and typed journal. No raw struct dumps. No implicit schema migration; v1 is the initial experimental format. Keep content pack version immutable across saves.
- `acr_game4_store`: host-side standalone profile file, previous valid `.bak`, `.tmp` file + file flush + atomic replacement, explicit backup restore only when primary absent/corrupt. Stale writers rejected by revision/profile check (single writer per profile, no concurrent-process locking). Missing primary with existing backup does not create new career. POSIX parent directory sync is best effort after rename. Windows replacement implementation uses MoveFileExA but is untested; Unicode path/desktop save-location integration and crash/power-loss testing still pending. Host must supply a separate Game IV path; existing native saves are never opened by this core.
- `acr-game4-check`: schema parser + native mission/spec cross-check and optional shallow primary/borrowed-stage file preflight. Checks references and ID lengths; does not certify all models, textures, unit placements, actor bindings or actual graphical launch. Fixture uses existing C1 and C10 templates as adapters; two opposed contracts share C1 until authoring supplies distinct variant content.

## Cross-system contract

All future systems read the same `g4_state` and journal. Use stable IDs, not legacy short IDs or array positions as durable identities. Core commands create events in order; UI should project these rather than modify state. In particular:

| Producer | Shared outputs | Future consumers |
|---|---|---|
| Native battle/settlement | Terminal result, report, action ID, tick, employer | Career/reliability, credentials, Arena/Raven fate adapters, narrative, agreements, debrief |
| Contract exchange | Instance ID, frozen terms, availability, conflict closure | Briefing, mail links, consort eligibility, agreements, sponsor gates |
| Calendar/strategic resolution | Tick, causal action, NPC operation resolution, control event | News, faction effects, roster scheduling, product releases, expiry, endings |
| Regional control | Region ID, controller ID, previous controller ID (`related`), causal action | Eligibility predicates, news, author rules, map variants |
| Trust | Organization ID, before/after values, action ID | Private offers, sponsorship, contract eligibility, narrative |
| Garage | Authoritative native hangar and typed change event | Sortie validation, availability, products, prototypes, fees |
| Persistence | Pending plan, revision, complete snapshot, immutable receipts | All subsystems; duplicate action returns receipt, not a fresh event |

Next add declarative generalized predicates/effects with a single bounded evaluation pass after direct consequences and per elapsed tick. Don't add local cash, mail, fate or faction state to screens. Existing typed events are an initial seam, not full S05/S06/S07 rule implementation. Add stable actor and objective tags to native results before attaching pilot fate or authored consequences. Arena and practice require separate explicit action types; neither is routed through these commands yet. Replay practice must not call official settlement.

## Validation and reproduction

```
cmake -S . -B build -G Ninja -DACR_BUILD_GAME=OFF -DACR_GEN2=OFF
cmake --build build
ctest --test-dir build --output-on-failure
build/acr-game4-check data/campaigns/game4/fixture.g4 /path/to/import
```

`test_gen1_career` uses built-in C1/C10 custom mission specs, synthetic player/build and unit placements (not actual imported placements), native player FIRE controls and projectile simulation. It does not assign enemy AP to zero to force results. Observed C1 wins in 175 ticks/23 rounds used; C1 timeout loss after 10,697 ticks; deliberate abort after 20; C10 win in 202 ticks/28 rounds used. Tests settle with native expense/reward helpers, check world control alternatives, follow-up unlock through trust, unrelated patrol allowing seeded NPC operation resolution, recovery offer, stale revision rejection, build lock, failed persistence rollback, save/load deterministic snapshots, duplicate and conflicting receipt submission, interrupted technical rollback, corrupt/unknown schema rejection, file backup recovery and actual disk transactions. No human SDL play or graphical disc mission completion in this checkpoint. See `validation/game4-s1a/` for exact results; optional imported stage regression exercises native geometry/AI independently, not integrated career deployment. No change to original battle/mission/garage/arena logic.

## Outstanding milestones and limits

- S1 finish: selectable native mode and profile path namespace using `acr_save_path`, native host dispatch, authored schema identity/migrations, recovery UI. Current C API uses a distinct campaign/profile ID and isolated file, but no SDL entry point. Pack v1 is a deliberately narrow line-oriented schema, not the final content pack. One-time templates only; 16 orgs, 16 regions, 64 templates, 256 retained contracts and 2,048 events; fail transaction cleanly on bounds; long-run retention and bounded archive strategy still required. Content version check is explicit, not a content hash. No final canon.
- S2 finish: native SDL launch/result ownership (dispatch before legacy settlement), verify actual import/build readiness, native imported full mission win/fail/abort and debrief through Game IV terminal. Add location records, contract classes, actor bindings/outcome tags, full mission record/expense adjustments, conflicts/cooldowns/recurrence, richer eligibility and insolvency recovery. Existing public/private fixture trust gate is not full class/license implementation. No standalone mode claim.
- S3–S8 remain on G4-S0 backlog; do not start narrative binding until these foundations are stable. S4 directory/official Arena, S5 generalized political rules and endings, S6 consorts/agreements, S7 releases/sponsors/authoring, S8 long-run, performance and controller tests are unimplemented. Preserve MoA branch and continue E03 independently. A shared engine fix must be regression-tested before merging across tracks.

The design document and full acceptance matrix are checked in. The full suite is the regression baseline; no new assertion of comprehensive Master of Arena parity.
