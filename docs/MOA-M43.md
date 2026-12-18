# M43 — avoid repeating failed generated edges

Baseline M42 (3b6c5cf). The navigator records up to 16 directed failed staging edges in engine coordinates, retaining the planned source across generated leg advancement. Mixed routing excludes exact matching edges before evaluating ground or flight transitions. The exclusions survive retry and rollback, and clear when the authored objective advances. This is conservative: both traversal modes are excluded for the exact pair, not nearby contacts or reverse edges. It is not a permanent world blacklist. The existing bounded search can still fail or choose a nearby equivalent edge.

The AC1_RE AI_PATHS reference distinguishes authored scripted interpolation from collision-aware route followers; this change remains in the independent collision-aware navigator, not the authored mission VM. No original-disc runtime comparison was performed.

Validation: headless build and all 61 CTest targets passed. Stage regression checks recorded failure and avoidance when a replacement is found. Native SDL/Windows and original-disc sortie not validated (OpenGL development headers and disc assets absent). Existing warnings remain.
