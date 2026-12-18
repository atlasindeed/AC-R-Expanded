# MoA M7/M8 — ordinary-input endgame boss victories

Baseline M6 (9952b39). Includes the previously uncommitted M7 campaign pilot observation and accelerated QA loop, with mission-unit target selection and regression fixtures. The opt-in pilot uses normal control input; the accelerated loop runs extra simulation steps per presentation frame. No combat stat or outcome adjustments were made for M8.

## Reproduction

Use the original US MoA Disc 1 import, native Linux SDL executable, and a separate preference directory. Copy an initial save from `validation/moa-m8` to a writable location. Run with `ACR_SAVE` pointing to that copy, `ACR_PREF_DIR` pointing to the separate directory, `ACR_MISSION=MOA-19 ACR_MISSION_PILOT=evasive ACR_MISSION_PILOT_FAST=1 ACR_MISSION_WATCH=1 ACR_MISSION_WATCH_UNITS=1 ACR_NO_INTRO=1 ACR_WINDOW=640x480`, and pass the import directory as the executable's positional argument. Original position and stats are unchanged. Linux testing used offscreen SDL video, dummy audio and software GL. The `check-build.c` helper uses the actual imported catalogue, garage fitting check and demo load; link with the SDL frontend demo_data object and core/import/gen1/gen2/SDL libraries.

## Results

- Heavy biped (XCH-01, B-T001, HD-GRY-NX, ANKS-1A46J, blade 0, KARASAWA, no back weapons, GBG-10000, TRYX-QUAD, LN-3001C): fitting mask 0, 9986 AP, 34000 energy; 5544 carried of 7100, surplus 4546. Standard Seraph defeated via normal controls with 7919 AP left, 18 rifle rounds spent. Enhanced Seraph defeated with 2315 AP left, 26 rifle rounds spent. Both reach native mission DONE, exit 0 and save success. Enhanced fixture seeds previous mission completions and chapter 21, not an organically progressed save. The test inventory is seeded, not purchased/earned during a campaign; legality is fitting legality, not proof of progression availability. No Human PLUS or SP-MODERN option fitted.
- Plasma assault: legal, reaches boss AP 1296 with player AP 692 at last sample. Process timed out (124); save records failure. Not a win.
- Tank: legal fitting/compile only; not flown.
- All 56 CTest targets passed on the existing compiled M7 test tree (15.97s). Native game binary built during M7 is the one used for these tests; M8 adds evidence and a standalone fitting-check helper, no further engine changes. No Windows, physical controller, audio output or multiplayer checks.
- Direct launch is a QA shortcut, not the normal offered factory-to-final chain. Mission win persists but `moa_finished` and `moa_cleared` remain zero, consistent with direct launch not exercising the offered-story ending. No end-to-end campaign completion claim. Next target: normal offered factory-to-final chain including ending and reopen save; then ordinary mission playability, UI and audio.
