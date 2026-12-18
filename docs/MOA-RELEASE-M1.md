# MoA campaign milestone M1 (R6)

Goal: normal playable Master of Arena campaign with modern input and reusable Expanded interface. Not a release candidate yet.

Changes from R5:
- Built-in MoA mission outlines now run by default; `ACR_MISSION_SPECS=full` restores the old full-only comparison path, `off` selects legacy rules. No outline has been relabelled full.
- Dual Analog is the default for fresh and pre-stick-scheme controls files; explicit saved classic settings remain honored. Experimental SP-MODERN physics remain disabled by upstream build default.
- Restore existing core Ex Arena gates and sub-arena completion before ranked MoA access in the UI. MoA is independent of whether PP data is installed; this intentionally avoids upstream's cross-title prerequisite. Existing rematches and custom ladder behavior remain; exact original menu/lock semantics still require review. Debug `ACR_ARENA_UNLOCK=1` remains available.
- Failed transition from Enter Factory into Final Mission records a failure rather than a false victory; factory remains retryable. No special recovery migration for saves already corrupted by the old behavior.

Evidence:
- 56/56 headless CTest targets passed (existing core regression tests, not direct tests of the new SDL-only changes).
- SDL game, importer, and mission builder linked on Linux using console/offscreen SDL configuration; all changed SDL translation units also compiled separately.
- Original user-supplied Disc 1 import: 20 missions, 41 stages, 158 arena opponents, 388 part models, 72 skeletons. No original assets are included in the distributable source.
- All 20 mission maps have sections.txt; all explicitly declared `scripted_records` and `required_records` were present in their imported object files. This is not a complete runtime actor-registration or objective audit.
- Offscreen GL startup: fresh hangar, first mail delivered. Audio used SDL dummy driver; actual sound output not tested.
- Direct test launches with ACR_MISSION and ACR_MISSIONS_ALL reached slots 00–08 with intended spec selection in log (including outlines 03,05,06,07). Batch timed out; not all produced final screenshots or exited normally. No forced mission wins used. This is not normal menu navigation or a completed playthrough.
- Imported map 19 enemy-acs.toml identifies Seraph record type 1 as legs_class=0, contrary to the earlier blanket class-3 assumption. Actual special behavior still not established. Check original handler and test combat before adding substitutions.

Release blockers: finish runtime launch sweep, full gameplay and failure/retry/settlement across all 20 missions, original Seraph transformation/combat and enhanced variant, exact original arena and progression semantics, audio and Disc 2 content, Windows and physical controller play, production rotating frontend. Keep PP and AC1 campaign work paused. Do not call M1 a complete playable campaign. Continue testing with original discs and separate saves.
