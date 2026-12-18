# M68 — original mission vertical slice, foundation gate 1

Baseline: Game IV `11a20e8`, MoA campaign checkpoint `04fd175` remains
independently recoverable. This is a shared-engine improvement and readiness
assessment, not a new mission or completion of the overall vertical slice.

## Target deliverable and order

An original, fully playable sortie that demonstrates player control feel,
credible ordinary enemies, encounter progression and a concluding fight against
an actual player-compatible AC. Existing imported assets are acceptable during
private development. The mission must remain reusable content. Do not create
mission-specific substitutes for common engine systems. Complete the gates in
order; use synthetic fixtures to isolate individual mechanics, then require
real desktop play and a real native settlement before accepting the mission.

## Source-grounded readiness assessment

| Area | Present implementation/evidence | Remaining acceptance gate |
| --- | --- | --- |
| Core battle | `acr_gen1_battle.c`, `acr_gen1_sim.c`, `acr_gen1_stage.c`; existing headless tests, wide-world collision hierarchy | Demonstrate player movement, obstacle collision, boost/energy, weapons and native damage in one playable environment; measure visual/controller feel. |
| Control profiles | `modern_input`, `read_modern`, `modern_of`; `ACR_GEN1_MODERN_ENABLED` defaults to 0. Old modern mode is tied to SP-MODERN and requires a pad. Existing dual-analog and keyboard/mouse profiles are separate. | Expose a deliberate player control profile independent of garage equipment; no silent changes to legacy or network modes. Tune camera, responsiveness and targeting; validate device behavior. |
| Enemy targeting | `view_of`, `acr_gen1_battle_target_any`, FCS and missile functions; modern control previously used fighter-only `acr_gen1_battle_target`. | M68 corrects the shared target path and tests lock/fire/release for ordinary units and full ACs. Graphical HUD/device validation still needed. |
| Ordinary enemies | Native mission units, original and newer AI paths (`acr_gen1_battle.c`, `acr_gen1_ai.c`, `acr_gen1_ai_orig.c`); existing unit, AI and stage tests. | Verify movement around authored geometry, engagement range, cover/flanking where applicable, and no persistent stuck or unreachable objective states. |
| Full enemy AC | Custom `squad` uses card parts, normal `demo_load`, actual battle fighters and AI presets in `main.c`; `ac_unit` uses separate unit representation. `squad_ap`/`squad_damage` can scale stats. | Keep the concluding enemy a real fighter with normal build/AP/weapon/energy accounting. Don't use stat multipliers for difficulty without an explicit design reason. Verify a complete native duel. |
| Encounter phases | Custom mission `wave` compiles placement masks; `acr_gen1_mspec.c` counts hostile full fighters in all-destroyed and field-left conditions. Full `squad` fighters spawn at start. | Generalized staged entry for full fighters, with inactive fighters absent from target selection, AI, collision and field-left counts but pending objectives preventing premature success. Validate activation exactly once, terminal outcomes and save/rollback implications. |
| Environment | `tools/maps/tinkercad_stage.py`, custom stage test; imported and kitbashed stages, stage loading and collision support. | Prove original map can be selected by a custom mission in the desktop game, with consistent mesh, collision, spawn, perimeter and navigation. Stage-only AC TEST is not sufficient. |
| Authoring and outcomes | `acr_gen1_custom.c`, `acr_gen1_mspec.c`, custom TOML, Game IV career adapter and settlement tests. | Validate complete mission authoring, briefing, objectives, completion/failure/abort, briefing/report consistency; no forced victory or direct AP overrides. |
| Distribution | Private imported content and SDL dependency; original asset render integration remains incomplete. | Keep imported content separate from source delivery. Test on Windows/controller before declaring the mission ready. No proprietary content release approval implied. |

## M68 implementation

The modern controller now resolves its selected target through the existing
shared target view, rather than interpreting all targets as fighter indices.
The lock keeps either kind of live hostile even when the target leaves the FCS
box. Unit aim uses actual target height instead of a full AC's fixed centre
height. A destroyed, inactive or ghost target cannot sustain a modern lock.
Legacy mode does not change its selection or control behavior. No change to
part data, control availability, input wire format or save format.

The new `test_gen1_battle` mixed-target regression uses the real battle step:
acquire an ordinary hostile, move it outside the initial cone, retain lock,
fire native projectiles until AP drops and ammunition is consumed, release on
destruction, reacquire a second unit, release on deactivation, acquire a full
AC fighter, and reject out-of-range acquisition for either representation.
The pre-existing team/fighter control tests remain active. The fixture directly
positions units and makes a rival available to isolate targeting; it is not a
playable mission, a complete wave implementation or a successful full AC duel.

## Next gate

Control-profile activation and input/device feel, followed by shared combat
and enemy behavior tests. Build a generalized full-AC staged encounter before
constructing mission content. No requirement to finish the five unvalidated
MoA side missions before proceeding on this branch.

## Reproduce headless

    cmake -S . -B build-headless -G Ninja -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=OFF -DACR_GEN2=OFF
    cmake --build build-headless --parallel
    ctest --test-dir build-headless --output-on-failure

Recorded logs are under `validation/game4-m68/`. Baseline and modified headless
runs each passed all 77 tests. Imported disc files are not available in this
session; import-dependent skips are not native campaign passes. No graphical
playtesting or physical controller testing has been performed.

## Desktop recovery

The supplied M67 offline ZIP had no central directory and ended in an SDL
example image. Recovered 1,979 complete SDL files from its local ZIP headers,
checking every recovered length and CRC. The recovered SDL tree is sufficient
for the Linux console desktop build; it is not asserted to be a complete
upstream release. Configure with `ACR_BUILD_GAME=ON`, `ACR_GEN2=OFF`,
`FETCHCONTENT_SOURCE_DIR_SDL3` pointing to the recovered SDL tree,
`SDL_UNIX_CONSOLE_BUILD=ON`, `SDL_X11=OFF`, `SDL_WAYLAND=OFF`,
`SDL_TEST_LIBRARY=OFF`, `SDL_TESTS=OFF`. The OpenGL desktop executable links.
The same new targeting regression linked against the baseline battle source
fails six assertions, whereas the modified implementation passes.
The desktop-configured CTest suite passed 81/81.
