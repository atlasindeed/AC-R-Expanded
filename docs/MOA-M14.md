# MoA M14 — Original epilogue

Baseline M13 (3744c6b). Restored uncommitted M14 working tree; no additional gameplay changes.

- MENU_TIM entry 874 exports regional TIM artwork into missions/ending-moa.png. US uses TIM 1, JP TIM 0. The US overlay sprite records at 0x800D5780 select regions 256x64 and 256x32 at v=0 and v=64. Fade cues are frames 10 and 300; modulation rises by 4 to 200. The SDL alpha mapping, assumed 60 Hz timeline and final fade are adaptations. JP holds the first panel rather than fading into a blank region; regional timing is unverified.
- Importer validates CLUT bounds, and tests cover the regional image export and malformed input. The native frontend links successfully. Full native Release CTest: 59/59 passed (validation/moa-m14/ctest-release.log).
- Original-disc offscreen runtime from seeded interrupted-ending save: screenshot captured first panel and a crossfade containing both panels. Separate capture intended for panel 2 still showed panel 1, so isolated second-panel appearance is not visually verified. Complete run exited 0 and logged return to hub; save flags moa_finished and moa_cleared changed from 0 to 1 with sortie count unchanged. This is not an end-to-end campaign clear.
- Original game artwork and disc data are excluded from distribution. Remaining gates: exact ending timing and presentation, full factory-to-final chain, sustained mission tests, Disc 2, Windows and physical input/audio validation. PP/AC1 remain paused.
