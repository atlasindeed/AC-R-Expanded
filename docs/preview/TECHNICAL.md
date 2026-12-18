# What happens between aim and impact?

## Check the shot at execution

M91F addressed a timing problem. AI decisions run on a 60 Hz step while the weapon clock advances at 22 Hz. A target may move behind cover between decision and execution. For expert modern pilots starting an eligible gun trigger, check acquisition, jamming, inner lock box, range and shot clearance after movement and before consuming ammunition. Keep committed bursts and manual fire separate. Reproduction idea for another engine: acquire a target, place cover across the muzzle path before the next weapon tick, and compare projectile count and ammunition with an unobstructed run.

## Measure selection before changing aim

In the M91I two-map sample against modern EX300, stock and mid builds spent 86.6% and 86.2% of steps with missiles selected. Conditional gun lock rates were 73.1% and 79.4%. An aggregate lock rate obscures the choice of weapon. M91J tested staying with an affordable mobile gun through reload. M91K examined effective range. These samples cannot establish a universally optimal weapon.

## Match the two runs

M91L used replay rules 48. Each of 82 archived tables contains three builds, two opponent modes, seeds 1–3 and both starting positions, giving 36 rows. The 2,952 rows include controls and repeat conditions. On maps 11, 22, 27, 33 and 39, automatic defense matched explicit policy 3 on both sides across 180 paired rows and 79 fields. This is a regression comparison. It does not show that the policy is stronger. The separately reported M91K controls need additional records.

Pair rows within a single configuration by tier, stage, opponent mode, seed and swapped start. Record build revision, import revision, opponent arena and rank, time cap, objective, model geometry and both pilots’ acquisition and defense policies separately. Compare the entire row and repeat with the same inputs. Untimed AI can still have a match adjudicated by remaining AP at the safety cap. Standing muzzle geometry omits animation-dependent offsets.

## Track the source of delayed damage

The M91N experiment keeps the firing slot on delayed blasts. Count actual armor points (AP) removed after armor and lethal clipping. Separate projectile contact, blast, melee and self-damage. For each fighter, reconcile AP lost with the opponent’s damage plus self-damage. Flag unexplained losses. A timed shell can produce zero direct contacts and still do significant damage. In 12 stage-27 trials against Napoleon the WC-IR24 accounted for 70,415 blast AP and zero direct contacts. Across three configurations, 48 paired matches retained identical match CSVs against M91M. Neither measurement verifies original console fidelity.

## Separate progression from combat

The imported progression harness books scripted outcomes to exercise unlocks, ladder changes, retries and save round trips. In the M91N check four route variants reached chapter 22. None selected slot 11. The harness checked the link from 18 to 19 without playing the finale. A full campaign claim would require actual mission results, including failure and retry, from a fresh career.
