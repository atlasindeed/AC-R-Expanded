# G4-S1G — Consorts and allied combat

Parent S1F `755e439`. Architecture directive v0.2 remains authoritative. Reuse the native team and AI interface for this slice; it remains replaceable. New synthetic fixture v6 uses its own profile. No binding narrative decisions.

## Support contracts

`consort <contract-template> <stable-raven-id> <fee>` binds a single optional NPC Raven to a validated native squad/AC definition. The same stable identity, build and AI profile are used for the fixture's official match and wing assignment. The coordinator quotes support based on availability, current funds and contract eligibility. Acceptance freezes the pilot and fee; cancellation before deployment and technical rollback incur no fee. Terminal victory, failure and deliberate abort charge the fee once within the same durable transaction as mission settlement, world progression and consequences. The fee is reserved in staged settlement before native expenses, not charged during the briefing. Duplicate results return existing receipts; inconsistent results are rejected. `g4_consort_payment` projects the separate fee ledger. The debrief shows the final credits including the fee.

The native adapter validates the support model before beginning the action, assigns team 0 for the selected pilot, and omits the optional squad when flying solo. Native elimination objectives disregard allies. A scoped `player_required` rule fixes a shared defect in which a surviving ally could prevent a defeated player's mission ending; legacy co-op survival remains distinct. Support outcomes are survived (1), withdrew on deliberate abort (2), or AC downed (3). No automatic death is inferred. An authored `consort_result_is <raven-id> <outcome>` predicate can drive explicit fate, news, political or other consequences. For example fixture.wing_missing marks LYNX missing after an AC downing. Independent AI retreat is not yet implemented. Typed result/fee receipts feed history, correspondence, roster projections and snapshot validation.

## Native interface

Operations: select the wing offer (opens at tick 10); X/extra in its briefing toggles the quoted consort, A accepts/deploys. Directory profiles show support sorties and AC downings. The same native mission can be flown solo. C39 is a noncanonical joint assault, not an escort objective test. Outside Game IV the custom scenario retains its default squad behavior. Previous fixture versions retain their original snapshot wire layouts; v6 adds support fields. No automatic profile migration.

## Validation

Linux GCC Release, full SDL3 3.2.30 GLES build. CTest 78/78. The custom mission inventory regression now includes C39 and its three-minute duration; existing expectations retained. MoA Disc 1 and Project Phantasma imported locally; all 11 fixture templates passed stage-file preflight. No imported assets distributed.

Focused native headless tests (synthetic unit positions and builds) use ordinary AI/player controls, projectile damage and the native objective runner. Recruited LYNX completed the joint assault in 158 ticks using two rounds while player ammo remained at 200 and player AP 8000. Reward 18000 C, separate support fee 4000 C, net proceeds 14000 C with no player expenses. Solo victory in 149 ticks; voluntary abort; hostile fire generated a support AC downing without terminating the battle; hostile fire generated player defeat despite intact support. Tests cover availability, frozen terms, no fee for cancellation/recovery, duplicate payment, failed persistence, explicit missing fate, subsequent hiring rejection, same Arena identity, malformed team and receipt validation, and typed notification. These are not proof of imported-map victory or loss. See validation/game4-s1g/.

## Next gates

S6 still partial: multiple/dynamic consort choices, independent retreat/recovery, richer coordination and protect/escort objectives, agreements beyond one-cycle policy. S7 still needs true sponsor terms, prototype rewards and durable catalog registry. Continue imported gameplay wins/failures, scalable history, authoring, native UX, physical controller and Windows validation. Preserve MoA/E02 historical branches.

SDL offscreen Mesa smoke: a new profile advanced through ordinary terminal waits to tick 10 (80000 C), generated the wing contract, selected LYNX through the briefing toggle and launched C39 on imported map 15 with two additional native units. The persisted pending action bound LYNX; no fee was yet collected. The initial run was interrupted before a terminal outcome. Restarting recovered the interrupted action without penalty (tick 10, 80000 C unchanged), then accepted the wing offer again. The initial launch log uses the inherited “enemy AC” wording despite the team adapter setting the recruited actor to team 0; the final build corrects that diagnostic label. Full graphical combat settlement remains unverified. No new saves distributed.
