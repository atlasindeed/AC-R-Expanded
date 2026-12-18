# G4-S1N contact integration

The original S1N branch (`6341968`) is retained in history. Selectively
cherry-picked M53's shared collision commit `f866c33` (`fa317ad` here),
without merging the original campaign's mission-specific code. Dynamic
AC displacement now uses bounded collision-checked movement for blade
lunges, knockback and body separation.

The added test in `tests/test_gen1_stage.c` applies that same contact solver
to extended-coordinate geometry at approximately ±100,900 X, 39,999 Y and
−80,000 Z. Both mirror modes check wall clamping, preservation of a
fractional tangential component, synchronized interpolation positions,
and movement away from the wall. The existing hierarchy stays enabled
for new maps; original stages retain their own collision mode.

Validation: Release Linux headless build (`ACR_BUILD_GAME=OFF`,
`ACR_GEN2=OFF`). 76/77 passed initially with a 35-second trainer timeout;
that test passed when rerun with a longer timeout. Imported MoA stage
checks with `ACR_STAGE_DIR` pointing at locally imported stage assets
also passed, including the new synthetic wide-coordinate regression.
Phantasma stages were not imported during this pass. No Windows or
Game IV graphical battle validation in this pass. Logs are in
`validation/game4-s1n-contact/`. No private disc or imported assets are
included. This is a shared-engine integration checkpoint, not completion
of another Game IV systems milestone.
