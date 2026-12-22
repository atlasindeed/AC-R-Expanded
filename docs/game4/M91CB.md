# M91CB · Master of Arena mission coverage

## Map 16 follow-up · 66c9d7d

The section 24 event now holds combat for 280 film ticks. FDAT 084
film 0 stages the player at point 3 and then placement 1 at tick 120.
Record 30 stays in place as the camera target. The camera holds point
10 for the first 40 ticks, follows 10 to 7, then 13 to 9 from tick 150.
Sections 24 and 25 open visually and start closing at 240. Staging
leaves player physics and door collision alone. Radio lines 67 and 68
start at ticks 45 and 180. A held shot whose only remaining action is
a thaw now releases it before the first live step.

Linux x86-64 passed 81/81 headless and 96/96 desktop. Debug ASan and
UBSan passed gen1_mspec and replay. Synthetic tests covered both rates
and mirror settings. The private native opening test interrupted line
67 at tick 60 and retried at both rates. Each complete run played both
cues once. Compared with the original audit baseline, both campaign
routes matched all 44 mission results and AP values, 42 arena rows
and both champion summaries. All ten save-route reloads matched.
Only map 16 gained steps.

| Hz | Before | After | Door / defeat / win combat ticks | Final AP |
|---|---:|---:|---|---:|
| 22 | 5306 | 5586 | 4505 / 4906 / 5205 | 4328 |
| 60 | 13959 | 14723 | 4244 / 4718 / 5017 | 2289 |

Replay rules stay at 59. Versus replay capture excludes missions and
the combat timeline stayed unchanged. An isolated software EGL check
found visible actor pixels against terrain on all 280 ticks in each
orientation at 22 Hz. It omitted the player model. Full scene composition,
audio, fades, idle motion and console timing still need live comparison.
Windows was untested.

Both audit logs now flag ten cues across maps 3, 6, 15 and 19.
Check whether map 15 already delivers line 63 through an event before
adding it to the film.

## Original audit

US Disc 1, Linux x86-64, develop `1c99188`, replay rules 59. All 20
maps have a successful native encounter at both 22 and 60 Hz. This checks
the successful route. Loss paths, retail camera timing, effects and AI
decisions still need separate evidence.

## Reproduce

Run the desktop `--moa-save-check` with a private import, capture both
output streams in a private log, then run from the repository root

```sh
python3 -BI tools/research/audit_moa_missions.py "$IMPORT" --log "$LOG"
```

The checker compares FDAT 5×map+4 chunk 13 placements with runtime
object counts, the distinct handler IDs with each spec's unit types, and
chunk 5 film numbers and durations with the JSON. It checks event ID
uniqueness. The 180 events are spec entries, not independently decoded
hooks. All 272 placements, 62 per-map handler mappings and 29 film headers
matched. A negative check detected an altered duration, handler, duplicate
event ID, missing 60 Hz win and wrong object count. Three malformed
film tables were rejected.

## Review by map

P = placement records. F = disc film headers. The last column identifies
either an observed implementation choice or a comparison still needed.
The sources are the [stock specs](../../data/missions/moa), including
their uncertainty notes, and the [mission interpreter](../../src/gen1/acr_gen1_mspec.c).
A film can apply final positions, section commands and radio immediately.
Some timed sequences use dedicated code outside the film table.

| Map | Mission | P | F | Finding or next check |
|---|---|---:|---:|---|
| 00 | Eliminate Fugitive | 32 | 2 | Door 290 controls victory. Preserve that rule. Check the two ending tracks. |
| 01 | Defend Submarine | 12 | 2 | The three invisible aim markers are intentional. Check the lift handoff and hull-loss sequence. |
| 02 | Destroy Berserk MTs | 31 | 0 | Check boundary height and radio replacement when the factory stops. |
| 03 | Destroy Cannon | 12 | 3 | Tollkeeper has a dedicated 310-pass arrival. Verify pickup, crash and bomb contact effects separately. |
| 04 | Recover Meteorite | 6 | 2 | Timed meteor and Regulon tracks. Compare final fade and splash mix on hardware. |
| 05 | Enemy Fortress | 19 | 1 | Verify carrier departure and the count of waiting units before Stalker arrives. |
| 06 | Assist Marine Lab | 8 | 5 | Native climb substitutes for film 3. Check water effects, barrel outcomes and allied targeting. |
| 07 | Retrieve Secret Files | 10 | 1 | Flyover skipped. Effect 39 uses approximate smoke. Check escape as well as victory. |
| 08 | Cavern Invasion | 18 | 0 | Placement 21 is a flagged prop. Check zone radio and enemy AC decisions. |
| 09 | Enter Abandoned Mine | 26 | 0 | Compare overlapping radio clocks and the gate after Wolf falls. |
| 10 | Board Spaceship | 35 | 1 | Check queued film radio against the ranked COM line on victory. |
| 11 | Attack Terrorists | 2 | 1 | Check opening camera and the two AC movement patterns. |
| 12 | Assist MTs | 9 | 0 | Side-aware fire is a gameplay choice. Compare ally survival and loss triggers before changing it. |
| 13 | Assault Transports | 12 | 0 | A dedicated 380-tick convoy camera exists despite zero film headers. Verify carrier destruction. |
| 14 | Attack Chrome HQ | 1 | 2 | The skip path applies the hook volley immediately. Preserve the recorded timing decision until reviewed. |
| 15 | Destroy Giant Tank | 7 | 1 | The tank is static geometry. Compare the opening shot and weapon effects. |
| 16 | Eliminate Intruders | 18 | 1 | Section 24 spawns, freezes and thaws record 30 in one pass. The 280-tick entrance is skipped. |
| 17 | Defend Laboratory | 10 | 1 | Three gate props use model 999. Check repeated wave radio and the ending. |
| 18 | Enter Factory | 3 | 1 | Check door 68 film, player relocation and AC activation before door 92. |
| 19 | Final Mission | 1 | 5 | Verify descent and ending separately. Boss transformation, weapons and lift blast remain approximate. |

## Film radio findings

The scanner recognizes complete general tracks made of waits, radio and
an end marker. It orders offsets by physical position when measuring track
lengths. It deliberately ignores mixed tracks. Twelve cues across five
maps are absent from their corresponding cut radio lists.

| Map | Film and line at film tick |
|---|---|
| 03 | Film 2, line 153 at 170 |
| 06 | Film 0, line 100 at 20. Film 3, line 36 at 0. Film 4, line 153 at 200 |
| 15 | Film 0, line 63 at 10 |
| 16 | Film 0, lines 67 at 45 and 68 at 180 |
| 19 | Films 0–4 respectively, lines 115 at 10, 116 at 5, 117 at 10, 118 at 10 and 118 at 215 |

These are review candidates. Some lines may be delivered by an event
or native substitute. Do not add all twelve blindly. Map 16's event
list goes from line 66 to line 69 and the cut has no radio entries.
FDAT 084 film 0 has six tracks. Its object track selects placement 0
(the player), while the spec's take list names 30. Record 30 is also
referenced by a point command. Copying the Regulon movement directly
would risk moving the wrong actor.

## Original map 16 validation plan

Prioritize the single entrance film on map 16 before the five-film finale. Decode camera, actor and cue keys from FDAT 084 film 0.
Compare with the existing Regulon track before extending it. Check for
per-tick hooks and whether combat should pause. The current spec explicitly
freezes record 30 and thaws it in the same event. Changing combat timing
requires a replay compatibility decision.

Validate from section 24 through line 70 at both rates and both mirror
settings. Check that record 30 spawns once, its final pose and position
match the authored endpoint, and interruption and retry do not duplicate
voices or settlement. Compare the 44 mission and 42 arena rows, including
AP and step counts, and all ten disk reloads. Investigate every change.
Keep disc data and captures local.

## Opening radio follow-up · maps 6 and 15

Branch `feature/moa-opening-radio` at `983c0fc` starts from develop
`5fba86d`. The map 16 work was reviewed separately.

The first attempt extended the ordinary start sequence. At 22 Hz this
changed Marine Lab's combat timing and Barrel died. The replacement
uses `before_start` value `held_radio` for a cut with radio and optional
placements. It activates placements on the first film pass, runs on
the fractional film clock and leaves the mission clock at zero. The
load event skips the already played cut. Skipping the start still
activates its placements. Map 4 keeps its load-clock effects.

| US Disc 1 opening | Cue | Camera | Added steps at 22 / 60 Hz |
|---|---|---|---|
| Marine Lab, FDAT 034 | 100 at 20 | Placement 0 with a fixed eye offset | 220 / 600 |
| Giant Tank, FDAT 079 | 63 at 10 | Points 6–8, 9–10 and 12–13, looking at 7, 11 and the player | 355 / 969 |

Marine Lab's native climb also starts line 36 at film tick zero without
spawning the submerged unit early. Both openings retain control tick 36
after the film. The tank music waits for COM 151. The chase camera's
line test would shorten floor-level and through-tank views to the first
surface. Opening shots only push the eye clear of nearby geometry.
On both mirrors a local collision probe measured minimum horizontal
eye-to-target separation above 3,980 units. The second tank shot rises
from 50 to 101 units above the floor for clearance. This checks camera
geometry. Live playback, console framing, audio and Windows remain
unverified.

Linux x86-64 passed 81/81 headless, 96/96 desktop and two Debug
ASan and UBSan tests (gen1_mspec and replay). Both campaign routes matched the combat baseline from `1c99188`
across 44 mission rows each after accounting for the added steps.
AP, Marine Lab event ticks, 42 arena rows per route, both champions
and ten save-route reloads matched. Replay rules stay at 59 because
the opening runs outside the combat clock and versus replay capture
excludes missions.

The original twelve audit findings fall to nine on this branch and
seven with #49. Next check line 153 on map 3's win and map 6's survivor
ending. The latter explicitly omits 153 in the current test, while
the ally-loss branch sends it independently. On map 19 the first four
films have triggers and a radio wait gates combat. Confirm the fifth
trigger before scheduling the second occurrence of line 118.

## Ending radio on maps 3 and 6

Linux x86-64, `feature/moa-ending-radio` at `7eaffd0`, based on #50.
On US Disc 1 the Destroy Cannon hook calls film 2 at 800A58B4 and
requests completion at 800A58C4. The Marine Lab survivor hook calls
film 4 at 800A6A9C and requests completion at 800A6AA4. FDAT 019
and 034 each contain a general track with line 153, at ticks 170 and
200 respectively. This revises the earlier RECOVERY-R5 interpretation.
The survivor hook has no separate ranked message. The film supplies it.

The existing film skip queues each cue at the win request. Original
cinematic timing and visuals remain pending. On an immediate boss kill,
ranked line 37 can still occupy the radio after Marine Lab's 60-tick
departure. Hold controls until it clears to prevent dropping the film
cue. The fade still begins at tick 29. Barrel's loss and simultaneous
death continue to use ranked 123 and 153, without the departure film.

The imported opening and save routes each showed one 92-tick line
before each 100-tick ending expired, at 22 and 60 Hz. Against #50,
44 mission results including AP and step counts, 42 arena rows and
72 logged event ticks matched per route. All ten disk reloads matched.
The synthetic tests also cover the instant kill, both loss variants
and the cannon failure. Linux passed 81/81 headless, 96/96 desktop and
two ASan/UBSan tests. Replay rules remain 59. The extra wait is confined
to the mission ending outside versus replay capture. Windows and live
audio were untested.

With #49 included, only the five map 19 findings remain. FDAT 095 has
two direct calls to the film routine at 80093844. The call at 800A6C78
selects 0x200, 0x201 and 0x202 at 120, 180 and 340. The call at
800A6DD4 selects 0x803, followed by the radio gate at 800A6DF0.
There is no confirmed in-mission trigger for film 4. Its second line
118 should stay unscheduled pending evidence of a separate caller.

## Mission 19 · Seraph approach

`feature/moa-finale-films` at `dd4f3f2` builds on the ending radio
branch. The four confirmed US FDAT 095 calls use the FDAT 099 camera
and general tracks. The mission hook finishes its current tick before
the film holds the simulation. Lift travel, boss AI and the 20-tick
control countdown cannot advance during a shot.

| Film | Mission tick | Film duration | Eye points | Aim | Radio |
|---|---:|---:|---|---|---|
| 0 | 120 | 120 | 0 to 16 | 1 to 2 | 115 at 10 |
| 1 | 180 | 80 | 3 to 15 | 4 | 116 at 5 |
| 2 | 340 | 96 | 21 to 22 | 23 to 24 | 117 at 10 |
| 3 | 762 | 130 | 13 to 14 over 110 ticks | 280 above record 4 | 118 at 10 |

The last shot holds its endpoint for 20 ticks. The camera collision
probe found no blocked sightlines at 426 integer samples on each
mirror. Eye clearance raised the first shot on 56 samples per mirror.
This checks the imported terrain and camera geometry. Console framing,
physical playback, sound and Windows remain unverified.

Linux x86-64 passed 81/81 headless, 96/96 desktop and the gen1_mspec
and replay ASan/UBSan tests. The opening and save routes each matched
44 mission results and AP values, 42 arena rows and 72 event ticks
against the ending radio branch. All ten save reloads matched.
Standard and enhanced encounters gained 426 steps at 22 Hz and 1,164
at 60 Hz. The control handoff stayed at mission tick 782. Replay
rules remain 59 because these holds leave combat timing unchanged.

Film 4 stays outside the playback list. Its line 118 at 215 duplicates
the line in film 3. Neither direct call in FDAT 095 selects film 4.
FDAT 207 also has a generic dispatcher at 800909E8 that accepts a
variable index. A runtime trace or another confirmed call path is
needed to establish whether the game ever selects that film.

A local integration branch at `567aabe` also included #49. It passed
96/96 desktop tests. The two campaign checks matched the finale
branch after adding the map 16 film steps. Both structural audits
reported only the unconfirmed fifth film above.

### Seraph film selection follow-up

Run the offline reference scan at `068ed14` with a local US Disc 1 import.
The second command uses synthetic instructions and needs no game data.

```sh
python3 -BI tools/research/audit_moa_seraph.py "$IMPORT"
python3 -BI tests/test_moa_seraph.py
```

The scan checks aligned words for direct jumps, common integer branches
and literal pointers to four entry points. The US executable had no
matches. FDAT 207 contains a pointer at 800521F4 to the kind 2 handler
at 800909E8. That handler calls the film runner. Neither FDAT 095 nor
the other two scanned images contained a direct reference to the
dispatcher at 80090934.

In FDAT 095, three paths converge at 800A6C78 with arguments 0200,
0201 and 0202. The delay slot of the call at 800A6DD4 sets 0803.
The runner masks the argument to eight bits at 800938A4 before the
loader at 800936D0 indexes the halfword offset table. This selects
films 0 through 3. There is no evidence here for playing film 4.

This is a static check of known sites. It can miss computed addresses,
indirect calls and other overlays. A hit in data can be incidental.
For a runtime check, record the low byte of the first argument and
the caller at loader entry on map 19 for both normal and enhanced
encounters. Keep line 118 at tick 215 visible in the audit pending
evidence that index 4 is selected.

### Combined review branch check

Local Linux x86-64 QA commit `b3a7d83` combined develop `5fba86d` with
#49, #50–52 and #53–54. Replay rules remain 59. The 96 desktop tests
passed with the local import. Against the mission-only run at
`567aabe`, both opening and save matched 44 encounter rows, 42 gate
duels, two champion rows and 72 event ticks each. All ten reloads
matched on the save route. Both structural checks reported only
the film 4 cue. Software EGL checks passed for carousel navigation
and loading at 640×480 and 854×480. Windows, controller, original
console playback and live audio remain unverified.

The combined branch and the separate audit branch each passed
81/81 headless tests via check_local.py. Both synthetic scan tests
passed separately on the audit branch.

### Independent reference for the final approach

Reviewed [schultheiscj/Armored-Core-MoA-Decomp at 12840c7](https://github.com/schultheiscj/Armored-Core-MoA-Decomp/tree/12840c7edd85eb606663cb573453cc846cc6db90).
Its project code carries a CC0 1.0 dedication. This review uses it
as behavioral evidence only. No source or game data was copied into
the engine. Rights in the original game remain separate.

All 80 SHA-1 values in configs/USA matched the local US Disc 1 inputs.
For main.yaml compare disc/SLUS_010.30. For each fdatNNN.yaml compare
unpacked/GG/COM/FDAT/NNN.bin. That establishes a common input revision.
We did not rebuild the external project or verify its byte-matching claim.

The FDAT 095 tick handler selects 0200, 0201 and 0202 at ticks 120,
180 and 340, then 0803 in a later state. FDAT 207 masks the low
byte at the runner before table lookup. The generic event handler
can dispatch a variable index, but there is no call to that dispatcher
in the reference's FDAT 095 C file. Keep film 4 unconfirmed.
