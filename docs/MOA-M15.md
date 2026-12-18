# MoA M15 — Desktop distribution isolation and sustained combat

Baseline: M14 (85ed62c). No game rules, weapons, or mission scripts changed.

## Distribution

- The native updater is replaced with inert functions. No download/install code is linked. The update menu is removed and the legacy self-test reports disabled. Manual releases only.
- Per-user saves/settings use SDL preference organization `ACR-Expanded`, app `Armored-CoreR-Expanded`. On Windows, use `expanded-portable.txt` to put saves/settings in `expanded-saves` beside the executable. The legacy `portable.txt` is ignored. The Documents export directory is also distinct. No automatic migration from upstream or old development saves. Explicit `ACR_PREF_DIR` and `ACR_SAVE` overrides remain supported for testing and intentional migration; choose a separate folder. Install Expanded in a separate game directory, not over upstream. Back up saves before copying any prior Expanded progress.
- Relay defaults to empty, including when an old CMake cache contains the inherited public endpoint. The known upstream relay URL is rejected at runtime; a dedicated relay may be explicitly configured. The manual Community Arena fetch also requires a non-upstream endpoint. No private relay is deployed. Existing local Community Arena data remains.
- Desktop handshake version 8 separates divergent Expanded simulation from upstream version 7; actual netplay compatibility has not been tested. The executable filename is retained for launcher compatibility.
- CI now builds and tests Windows/Linux and uploads artifacts only; inherited release publishing, community refresh, relay deployment, and traffic workflows removed. CI has not been run remotely. Android configuration is blocked pending distinct app ID and updater; this does not certify an Android release.

## Validation

Native Linux Release compilation: game, importer, mission builder. CTest: 62/62 (59 previous + three no-network isolation targets). Default/explicit save path, default relay, inherited relay rejection, explicit private relay normalization, inert updater. CLI self-test reported disabled updater and no relay. Windows portable mode and networking remain untested on target platform. New CI definition is unexecuted. No Windows executable is supplied.

Original-disc direct-launch QA with legal seeded heavy biped/GBG-XR, normal input pilot and accelerated simulation (no damage or outcome injection). This bypasses campaign story offers. The first three 14-second capture runs exited 0: MOA-04 and MOA-16 incomplete; MOA-17 defeated five initial defenders, no settlement. Longer MOA-17 run with final M15 executable defeated all six defenders and boss, reached DONE at or before the last recorded sample, AP 8734/9986, ammo 2/50, save shows one sortie and one success and MOA-17 completed. Host tool timed out after screenshot and saved victory, so clean process exit was not verified for longer run. No full campaign completion claimed. Logs and settlement extracts in validation/moa-m15. Original assets not bundled.
