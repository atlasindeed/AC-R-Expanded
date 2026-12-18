# AC:R Expanded — Recovery R2

## Basis

R1 (`aab7ced`, `expanded-recovery-r1`), retaining December 11 upstream engine and Phase 14 in separate Git history. This is a functional recovery pass, not a declaration that original Phase 33 coverage has been recovered.

## Changes

- `acr_gen1_placement_mask` stores four 64-bit words for placement IDs 0–255, independent of the 120 live actor slots. The TOML custom-mission exclusion, wreck, ally, defend, held reinforcement and wave paths use bounded placement helpers; the generated specification, battle mission setup, renderer and mission builder use the same representation. Custom targets and spawn/destroy trigger record references accept IDs through 255.
- Preserve original custom-added IDs 50–63 and existing limits on added actors, waves, target count, per-trigger list size and global spec capacity. No custom mission data was changed. The existing custom runtime treats records >=50 as additions for initial activation; resolving the original-versus-added namespace (including collisions on crowded maps) remains necessary before shipping authored layouts with high original IDs. This pass changes addressing, not those allocation policies.
- Reject numeric lists that overflow the spec's byte-sized count or total number storage, instead of silently wrapping. Guard accumulation of repeated custom target lists. The bounded custom-spec JSON buffer now accommodates the expanded masks; the existing interpreter's condition/event/action limits still apply and large defend groups can be rejected.
- Recover Phase 10 MOA-16 Eliminate Intruders objective sequence (door 24, deploy placement 30, provisional COM 64–66, defeat, COM 69–70, completion). Preserve upstream unit metadata and controller, rather than replace with Phase 14's older combat logic. Restore the generic `deployed_destroyed` condition: a record must actually exist, be deployed, and satisfy the existing destruction predicate. The condition rejects empty or out-of-range record lists. Upstream `destroyed` semantics remain unchanged for optional scenery.
- MOA-16 stays `outline`, selectable via `ACR_MISSION_SPECS=all`; original AI, animations, radio durations, actual disc layout and interactive combat remain unverified. No default legacy route is replaced by the outline. Phase 14 weapon profiles are not blindly copied into an incompatible parser.

## Verification

- All 56 headless CTest targets pass (including new high-ID mask, wave, protected-ally and required-record fixtures). Boundary tests exercise IDs 63/64, 127/128, 192 and 255, negative and 256 lookup rejection, and numeric count overflow. MOA-16 tests exercise missing boss, delayed deployment, required boss defeat and mission completion using synthetic door/actor state.
- Linux SDL console configuration compiles game, importer and graphical mission builder. No windowed, Windows, disc-backed, full playthrough or network compatibility test.
- `acr-mspec-check` inventories 13 upstream full MoA specs and seven outlines; MOA-16 has five events and no reported unsupported conditions/actions. Tool output does not certify actual fidelity.

## References and next steps

ACG1PLUS public repository identified at https://github.com/Hatdagger/ACG1PLUS (December 11 web inspection). Source not present locally and not needed by this build. Upstream already incorporates a subset of its research. Archive can be obtained at https://github.com/Hatdagger/ACG1PLUS/archive/refs/heads/main.zip if desired.

Reconcile the six remaining outlines (03, 05, 06, 07, 13, 19) against Phase 14, focusing on reusable environmental and route behaviors. Keep full upstream specs intact. Then implement native PP spec selection and objective paths. Required imported record validation, placement ID allocation, and disc-backed PP-07 registration remain open. No PP objective coverage is claimed recovered in R2. Continue toward original Phase 33 functionality or better, not mechanical reproduction of superseded code.
