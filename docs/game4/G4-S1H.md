# G4-S1H — sponsored equipment trials

Game IV fixture v7 adds a disposable trial program. The source is based on
39d4c79926978272e50aa969445a048e7e1159c6. Gameplay checkpoint
1b020a737d6f995e55638f330b89e0130b05c584 and QA checkpoint
44656eb6f884893e20d29733c6365ba1916fb83c are on game4/career.
See validation/game4-s1h for logs and changes. This advances S7. Final
manufacturers, story, economics and equipment balance remain open.

## Player route

Start a separate v7 profile with --game4. A successful defense earns the
first credential. From Operations use INFO, X and the retainer confirmation.
The independent client offers standing work with a commercial sponsor.
The assignment window is three ticks. Success earns the normal settlement
and 3000 C bonus. Failure, abort or expiry costs four client trust.
On the first successful assignment the sponsor supplies the trial part
if absent. Find the receipt in communications and the part in the hand
slot in the garage. The released variant costs 20% less during service.
The sponsor covers only this product. It imposes no faction lock or forced
loadout. Ending service is permanent, withdraws the product and leaves
owned copies and the current build intact. There is no automatic v6 migration.

## Authoring and boundaries

The fixture extends the existing product entry with two declarations in order.

    product fixture.test_weapon fixture.commercial 5 2 0
    equipment fixture.test_weapon fixture.trial moa.hand.2 moa.hand.2 hand.rigid 5000 5000 7
    sponsor fixture.test_weapon fixture.retainer fixture.trial_award 20

Equipment fields are product ID, family, model and texture aliases, attachment,
maximum weight, maximum energy drain and native refire interval (1–255 ticks).
The MoA adapter resolves both aliases through the same imported hand index.
They must match moa.hand.N. This first capability is a rigid hand attachment.
It reuses the installed model, texture and base statistics and replaces the
refire interval for Game IV players on fresh load. No new mesh is included.
The ACG1PLUS reference moa_parts.h uses a different category order. Use
acr_gen1_category at this boundary, never the research enum. The SDL loader
matches both slot and part before deployment. Failure cancels without penalty.
No changes to legacy battle ticks or saves.

Sponsor fields are product, service agreement, unique award ID and integer
percentage (1–90). One rider per agreement. Use agreement license, trust,
bonus, due window and breach terms. Bind release and withdrawal through the
existing rule language. The first successful payment requires an adjacent
prototype receipt (event 32) with matching instance, action, maker and award.
Subsequent successes pay the service bonus only. Selling does not reset history.
An existing copy consumes the award without increasing the count. The coordinator
stages award, bonus, availability and native settlement together. The shop
uses the shared quote function and a private catalog copy. Sale proceeds
cannot exceed the lowest discounted price for the same catalog, even after exit.

New profiles record product, maker, family, category and index in binding
events (31). Reordering product definitions is safe. Removed or remapped
bindings fail validation without overwriting old profiles. Retain old entries
and disable sales through rules. Version packs for changed stats or terms.
Native indices remain in the existing hangar wire format. Cross-import content
fingerprints, independent meshes, extra slots and automatic migration remain
open. The current adapter substitutes a variant at one index. It cannot offer
the base and variant side by side. A missing catalog entry or out-of-range
stats blocks the first trial launch and purchase. This does not verify
individual texture files or detect every same-index asset replacement.

## Reproduction

Linux x86-64, GCC 14.2, CMake 4.5.1, Ninja 1.13.2, Release, SDL 3.2.30.
From the offline archive root with compiler, tools and EGL/GLES headers and
libraries installed, run the following. Use the full source path for SRC.

    SRC="$PWD/source"
    cmake -S "$SRC" -B h -G Ninja -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=OFF -DACR_GEN2=OFF
    cmake --build h --parallel 2
    ctest --test-dir h --output-on-failure
    cmake -S "$SRC" -B g -G Ninja -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=ON -DACR_GEN2=OFF -DACR_RENDER_GLES=ON -DFETCHCONTENT_SOURCE_DIR_SDL3="$PWD/SDL-release-3.2.30" -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF
    cmake --build g --parallel 2
    ctest --test-dir g --output-on-failure
    cd source
    ../h/test_gen1_career data/campaigns/game4/fixture-sponsor.g4 --soak
    python3 tools/game4/sponsor_smoke.py ../g

The SDL run uses two independent native test snapshots and temporary synthetic
catalog and motion files. It drives terminal commands and inspects durable
results, then stops the open menu. It does not fly a graphical mission.
The headless runner uses real projectile impacts and objective evaluation
with synthetic positions, opponents and base stats. After fitting, the
variant won a repeated assignment in 220 steps with 23 rounds. A separate
branch exercised expiry and abort. First-assignment defeat took 10697 steps.
The 20-seed run replays 1000 waits twice per seed and checks byte equality
and unchanged hangar. Median CPU time for 1000 waits was 743 ms. The median
first and last 100 waits took 49 and 103 ms respectively under shared CPU
load. History growth still matters. This measures coordinator work without
disk writes, not frame performance or 1000 combat actions.

Disc attachments exceeded the workspace transfer cap. Stage assets, graphical
combat and debrief on imported maps, Windows, physical controls, longer
mixed career simulation and rendering performance require separate evidence.
