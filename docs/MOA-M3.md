# MoA M3 — area-blade combat checkpoint

Based on M2. Imported enemy AC area-blade fields are parsed, including hit flags, impact, cooldown and animation frame windows. Ground attacks use the decoded eligibility checks and animation 0x38; hit registration is once per target per swing, with a two-word mask. A hurt interruption cancels the swing. The body-centred spherical contact and stationary swing are provisional; the original blade mover/contact handler is not yet decoded. Directional and airborne blades, Seraph transformation and other specialized attack routines remain outstanding. No claim of complete original combat fidelity.

Validation: headless build and all 56 CTest targets passed, including the new area-blade cases (frame window, damage, duplicate prevention, out-of-range and rear targets). SDL game and mission builder linked. No interactive boss fight or Windows build performed in this checkpoint. See validation/moa-m3.
