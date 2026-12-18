# MoA M5 — Seraph's original flight pose transitions

Baseline M4 verified (`c2a7c8c`). ACG1PLUS `enemy-ac.md` §9 identifies the special boss handler but explicitly leaves its implementation unread. This pass examines the user's imported US Disc 1 module FDAT 095 at load address 0x800A0DD0 with an ELF wrapper and LLVM MIPS disassembly. No original executable bytes or imported assets are added to the distributed source.

## Static evidence

- Initializer at 0x800A5D74–5D8C sets object +0x14C to 1, flight-height range +0x104 to 4000, waypoint group +0x106 to 0 and floor-relative flag +0x107 to 1. This is independent of the enhanced-movement flag at 0x8003EACB.
- State routine 0x800A4310 branches on +0x14C. Ground takeoff paths 0x800A4EB4 and 0x800A4F20 select animation 0x2D; the ordinary branches select 0x16. Flight paths 0x800A4F60 through 0x800A5230 select animation 0x2F rather than the ordinary directional flight animations. Landing paths including 0x800A5418 and 0x800A5504 select 0x2E instead of the normal landing animations.
- 0x800A57B0–57D0 rejects the aerial blade state when +0x14C is nonzero; the imported frame window also disables that attack. Thus pose 0x2F does not imply that a flying Seraph is swinging a blade.
- Disc-backed U42 root motion: 0x2D and 0x2E each have length 14 and zero root displacement; 0x2F has length zero (static pose). These are animation indices, not certification of a complete transformation mesh or original flight logic.

## Implementation

Select the special pose profile for primary type 1 on original MoA slot 19, for both standard and enhanced variants. Keep existing velocity and collision code, select the original takeoff, airborne and landing poses and advance the takeoff frame when the mover finishes braking. Prevent the generic dice issuer from restarting the boss's takeoff before it completes. Ordinary bipeds retain their original pose selection and boost-to-air shortcut. The boss uses the transition even when taking off from boost, a provisional adaptation; original special callback/boost movement semantics are not yet decoded. No new weapons, scripted phase timers or invulnerability have been invented.

## Validation

- Synthetic EAC test fixture: exact 14-frame takeoff, mid-transition frame 7, flight pose, disabled airborne blade, forced descent, 14-frame landing and return to idle, ordinary biped unaffected.
- All 56 headless CTest targets passed. SDL game and mission builder linked.
- Original Disc 1 final mission launch, standard and enhanced seeded save, 10-second offscreen captures, both exit 0. Logs confirm deployed boss 16800 AP and actual animation sequence 0 -> 45 -> 47; enhanced movement override appears only in enhanced log. Passive player remains on upper platform. No full descent/encounter or combat victory was demonstrated.
- No original executable runtime trace, full boss fight, Windows, controller, audio, or multiplayer validation. Remaining specialized state/think/hit callbacks and weapon gating are open. The direct evidence supports pose selection, not exact physical transformation, trajectory or combat balance.

Next: investigate boss-specific movement and command dispatch in the overlay (state 0x800A4310, think 0x800A2684, hit 0x800A599C, per-tick 0x800A392C); validate a normal player descent and sustained combat in the actual arena. Keep PP/AC1 on hold until MoA is playable.
