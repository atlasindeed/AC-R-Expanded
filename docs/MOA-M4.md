# MoA M4 — directional and airborne enemy blades

M3 ground area blade extended to directional and airborne states. ACG1PLUS enemy-ac.md §§4–5, 12.9 supports eligibility, commands 0x20/0x21, animations 0x38/0x2F, and airborne pursuit at 4×lift. The imported frame pairs select each mode's damage window; 255 disables it. Seraph's original stage 19 record is [7,11,255,255], so it remains ground-only. Other records have [6,12,5,8].

Directional contact uses a provisional forward cone (not decoded joint sweep), ground swing remains stationary, and aerial steering/vertical acceleration and speed caps are provisional interpretations. Air movement reuses stage collision and landing logic, cancels on landing or impact, and suppresses weapon fire during the swing. Per-swing hit masks preserve one hit per target. Cooldown counts even when the current movement mode cannot swing.

Tests cover directional active frames, rear target rejection during a swing, airborne approach, airborne frame window, duplicate prevention, and disabled air window. All 56 headless CTest targets passed; SDL executable and mission builder linked. No disc-backed interactive combat, original contact trace comparison, or Windows validation in M4. Transformation, boss-specific aerial attacks and full campaign gameplay remain open.
