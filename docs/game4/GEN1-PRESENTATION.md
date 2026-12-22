# First-generation presentation reference

Preserve these details for Project AC:R Expanded. The owner supplied
Master of Arena gameplay frames, terminal and loading thumbnails, an
icon strip, and a description of the motion. Keep the captures private.
Use the game viewport when measuring positions. Exclude phone controls,
video controls, black side bars and green guide captions. The guide's
commentary on unlocks is a lead to check against mission and save data.
Keep AC1, Project Phantasma and Master of Arena variants distinct.
Game IV has its own visual direction.

## Raven’s Nest hub

The owner identifies the rotating hub, icon handoff and loading motion
as critical. The hub is a perspective ring around a central point.
Left and right rotate the entire ring along an ellipse. Rear tiles are
smaller and dimmer. The focused tile faces forward at the bottom center,
between orange arrows. Above it, a large white serif section title has
a narrow orange underline. Use the dark repeating industrial background.
Show the new mail notice over the current selection.

On confirmation the selected tile travels to the upper left while the
others withdraw. Reveal the submenu only after the tile arrives. Keep
the tile visible beneath the heading. Back should preserve the selection.
Reversing the path is a working assumption. Duration, easing, sound
synchronization, icon order and exact return motion need moving footage.
The supplied icon strip helps identify assets. It does not establish
the complete order of the Master of Arena ring.

## Loading

Center the yellow Raven’s Nest emblem and red wordmark on a separate
dark diagonal patterned field. A violet bar beneath grows symmetrically
from the center toward both edges. For fraction p and full span W, draw
from center minus pW/2 to center plus pW/2. Check empty, half and full
states, a slow load, a cached load and a failed load. The owner describes
the motion. The thumbnails do not establish exact timing or dimensions.

## Terminal screens

- Keep the upper-left icon, white heading, orange rule, near-black panels,
  fine blue-violet outlines, compact bitmap text and orange selection.
- Pilot registration shows a character grid and a separate PILOT NAME
  field with a visible caret. Check upper and lowercase, numbers, Roman
  numerals, Greek letters, symbols, space and end against each title.
- Arena and EX Arena have distinct entries. Check story gates separately
  from Disc 2 availability. The Reference Only state permits inspection
  while challenge is unavailable. Verify ranks, pilot list, challenge
  column, selection, scrolling and the unranked double dash.
- The profile places rank, pilot and AC names on the left and an AC
  preview at upper right. The emblem and biography share the lower panel.
  Noble and Starmine are the supplied layout example.
- The garage pairs a vertical action list with a dedicated AC preview.
  Preserve layered part and build statistics in Assembly. The Mission
  screen places requests in a compact list beneath the heading.

## Combat and mission HUD

Keep green AP at upper left, a vertical energy gauge on the left,
compass above center, radar at upper right, weapon name and ammunition
below it, lock reticle in the center and red damage warning at lower
right. Radio uses a translucent lower-center panel, yellow bracketed
speaker and green wrapped text. Check radio and damage simultaneously.
The wide green commentary strip on the reference video is external.

## Implementation checkpoints

The fallback garage uses a repeating horizontal strip on a hangar CRT.
The carousel uses the same commands, availability checks and
profile routes. The existing Arena profile renderer in arena.c and the
instruments in battle_hud.c are starting points for visual comparison.
Do not infer visual fidelity from successful mission tests.

Review 4:3 and wide layouts, rapid reversal at the wrap, interrupted
entry, repeated confirms, long labels, unread mail and disabled entries.
Verify controller and keyboard behavior separately. Compare captures
with each title before release. Keep the original title
artwork, fonts and private disc imports out of version control.

## Carousel and fallback

On the presentation branch the standard garage hub opens on the
carousel by default. The Rogue Arena garage keeps its own menu.
To restore the horizontal hangar CRT for this PowerShell session,
run the following from the build folder.

```powershell
$env:ACR_NEST_HUB = '0'
.\armored-corer.exe
```

Remove the variable with `Remove-Item Env:ACR_NEST_HUB` before the next
launch to return to the carousel. This switch does not touch saves.

Left and right rotate the ring. The card and its artwork turn together.
Back cards lie nearly flat. The foreground card rises over the last
part of its approach and faces the viewer when centered. A one-slot
turn takes 240 ms. A new direction starts from the current position,
including across the wrap. Confirm during rotation finishes that turn
before moving the selected tile to the upper left over 300 ms. The
menu appears once the tile arrives. Cancel reverses docking.

Up and down choose an action and Confirm runs it. EX Arena uses the same
availability check and command as its entry in the Arena tree.
The tile drawings, bitmap heading, industrial pattern and timings are
provisional. Registration, Arena
Reference Only behavior and the combat HUD require separate checks.

## Verification

Linux x86-64, `feature/nest-carousel`, implementation `cd5d403` on develop
`5fba86d`. Replay rules remain 59. This changes menu input and drawing.
The full suites passed 81/81 headless and 96/96 desktop. The hub_ring
test checks projected corners, face orientation, depth order, mirrored
tilt, timing across frame subdivisions, interrupted turns and docking.

A local software EGL harness exercised garage_input and garage_draw
at 640×480 and 854×480 with no override. It tested all nine slots,
cancel during docking, repeated confirm, EX Arena selection and skipping
the Arena heading. A separate input check selected the CRT fallback.
The 60 fps preview uses synthetic input. Windows, hardware controllers,
sound synchronization and end-to-end navigation remain unverified.


## Loading checkpoint

On `feature/nest-loading` at `aa907b3`, the standard carousel uses the
Nest card for sortie and debrief. The gold crest is a procedural
approximation. The CRT override and Rogue garage retain the old card.
Quick arena retries, the menu fade and the post-mission hub opening
keep their separate paths.

The violet bar tracks elapsed hold time. A reported load or a slow
frame can extend the sortie hold to one second past that event.
The bar pauses until the new fraction catches up. Debrief retains
700 ms. Both cards retain the eight-frame minimum and 300 ms fade.
The bar gives no indication of bytes read or whether a launch succeeded.

Linux x86-64 software EGL checks sampled the bar at 640×480 and
854×480. A synthetic busy event at 500 ms extended the hold to
1,500 ms. Pixel checks covered mirrored ends, no retreat and full
width before fade. Additional cases exercised the unextended hold,
a 200 ms frame gap, debrief, minimum frames, input release and the
old card. Replay rules remain 59. Verify real cached, slow and failed
launches on Windows, including audio and controller input.


## Garage submenu checkpoint

On `feature/nest-garage` at `7f4379e`, the icon darkens as the title
and orange rule settle over it. The commands appear on the left and
the equipped AC appears on the right on the frame docking completes.
The preview camera fits the fixed front-facing garage pose, including
the changed angle of raised back units. Panel lighting stays local.
The carousel skips rendering the hidden 3D hangar. The CRT fallback
retains its hangar and the Rogue garage keeps its separate route.

Retain the existing menu commands and availability checks. Optional
parts still live in Assembly. Other categories use the full width
for long labels. Arena here is the category chooser. The opponent
roster, Reference Only state and profile are covered in the Arena inspection checkpoint below.

Linux x86-64 software EGL checks used 640×480 and 854×480 with a
local US import. Checked the starter and a second build with leg
index 21, all nine hub slots, cancel during entry, repeated confirm,
and Arena heading navigation. At 640×480 a confirm at 299 ms stayed
in the hub. At 300 ms the preview appeared, Assembly opened on the
next confirm and backing out restored the preview. A separate run
checked the CRT viewport. The preview video uses synthetic input.
Other builds, hardware controls, Windows and audio timing remain open.

## Arena inspection checkpoint

On `feature/nest-arena` at `daf864a`, the MoA ranked roster opens
before qualification. The Reference Only label and the challenge
check use the existing sub-arena completion rule. The selected pilot
can be inspected. Confirm inside a locked profile leaves it open.
The CRT fallback shares the browsing rule. Other ladders retain
their access checks.

The Nest layout keeps seven visible rows, the docked badge and
the orange focus bar. Unranked sub-arena rows show double dashes.
The supplied guide also shows Reference Only on an unranked list.
The original story condition for that screen remains unverified.
The current sub-arena stays playable under the existing rules.

Software EGL checks used a fresh preferences directory, a local US
Disc 1 import and the starter build at 640×480 and 854×480. Repeated
Confirm on the locked ranked profiles never reached stage selection.
Noble's Starmine profile in the sub-arena did reach stage selection.
The debug unlock also reached stage selection on the ranked roster.
Windows, controller input and live console comparison remain open.
