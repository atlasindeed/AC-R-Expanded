# AC:R Expanded — Recovery R1

## Basis and provenance

- `upstream-original` / tag `upstream-3d661a324f`: original upstream snapshot.
- `phase14-recovered` / tag `phase-14-recovered`: preserved cumulative source, Phase 01–14 reports, fixtures and original verification logs. This is a separate branch, not a blind merge into the new upstream.
- `upstream-current` / tag `upstream-26d1837830`: supplied December 11 upstream snapshot (26d18378302b9da23f1ba0284e4509baadb36494).
- `expanded-r1`: updated upstream plus targeted recovery changes. Retains upstream MoA flow, mail, promotion rewards, original mission specs, mission builder, AI workbench and existing PP import. The recovered fork is available in Git for individual ports.

## Implemented in R1

- Shared limit header: 120 battle units, 256 byte-sized placement IDs, two 64-bit explosion tracking words. 4 fighter IDs + 120 unit IDs fit the existing signed byte target representation (max ID 123).
- Expanded renderer placement storage, animation blend slots and ship rider array.
- Full placement range in section-based spawn scheduling; initialize section bitset before use.
- Restore Phase 29 safeguard: reject malformed, empty or >16-item explicit all/any groups and >16 compiled condition keys. Avoid silently weakening objective predicates.
- Regression fixtures: 120 additions and rejection of the 121st, targeting slot 119, section scheduler across records 136–255 without a section map, cross-word blast damage (slots 0/64/119) and one-hit rule, malformed group and 17-item group rejection.

## Validation and limitations

- Linux headless configure/build and 56/56 CTest targets passed, including added fixtures.
- Linux SDL console build (`SDL_UNIX_CONSOLE_BUILD=ON`) of game, disc importer and graphical mission builder passed. The container lacks X11/Wayland development libraries; no interactive graphical run, Windows build, disc-backed validation or high-count co-op test was performed.
- The custom-mission format still uses 64-bit placement masks for exclusions/allies/late flags and its existing borrowed-record namespace. Those are NOT yet expanded; existing semantics preserved. Normal script numeric IDs and scheduling reach 255, not every custom authoring field.
- Battle pool expansion does not certify that 90/90 PP-07 records register against the actual disc. That requires original PP assets and importer/loader comparison. The restored parser does not constitute full Phase 29 mission restoration.
- No Phase 15–33 objective coverage is claimed recovered by this pass. Upstream has 13 full MoA specs and seven outlines; they need reconciliation against recovered Phase 14. Our previous 20/20 objective and 16/17 PP objective counts were experimental paths, not original-fidelity playthroughs.
- No compatibility guarantee with upstream multiplayer peers or replays after changes to battle capacity. Keep separate pilot/save backups for development.

## Next execution order

1. Finish record-addressing audit (custom format, import caps, missing required models, disc-backed PP-07 checker); preserve existing custom mission semantics and original map IDs.
2. Reconcile the seven upstream MoA outline specs with Phase 14 source and original evidence, using upstream full specs and MoA flow as the default. Port missing behaviors rather than replace newer implementations.
3. Integrate PP spec selection/import into the existing interpreter; reconstruct the 16 lost PP objective paths and PP-16 Destroy Secret Base from historical notes and actual disc-backed inputs. Reuse upstream actors, weapons, gimmicks and mission authoring infrastructure.
4. AC1 native content: use AC1_RE decoders, objective and actor-thread VM research, reference C models; validate against recompilation traces where feasible.
5. Unified campaign starting with AC1 Raven qualification, single pilot/garage, rotating six-category hub, chronology and postgame. Restore completionist access intentionally without erasing original progression evidence.

See `REFERENCES.md` for pinned external references. Prior recovery archive remains unchanged. The Git bundle is a portable local backup, not a remote push.
