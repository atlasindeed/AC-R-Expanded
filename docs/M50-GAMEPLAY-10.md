# Gameplay 10 — PROGTECH settlement

The chapter gift now updates the report total after applying the credit cap. The separate PROGTECH line shows the actual credit increase. Contract balance, repair fees, rank rules and part award are unchanged. A promotion appears only if the ladder changed. This is native presentation. Existing stock zero pay for slots 11 and 14 matches the ACG1PLUS mission table.

Linux SDL offscreen, software rendering, dummy audio. 65/65 tests including duplicate gift, failed contract, new settlement and partial credit cap. Two direct starts with M12 XR and prepared story data, each in its own directory. The report10 and skip10 saves are outputs.

- Attack Terrorists, 16 points, rank 50. 80000 less 4316 plus 50000 left 125684. Report, save and rank 30 checked. Chapter 5.
- Attack Chrome HQ, 28 synthetic points, rank 50. 80000 less 227 plus 50000 left 129773. Report, save and unchanged rank 50 checked. Chapter 8 after the jump.
- Repeated Gameplay 6 seeded runs 03, 06 and 07 with its replay.py on this build. See replays.log for objective and settlement checks. Route inputs remain enabled on 03 and 07. No continuous or manual playthrough. No changes to pilot, combat or physics.

For a clean rebuild on Windows, extract the offline zip and keep both directories together. Use Build-Local.ps1 -RunTests from the source folder with CMake and Visual Studio C++ installed. Provide your local game import. Windows build untested here.

One additional MOA-11 run while the other three replays ran concurrently had no terminal script entry at capture. The save recorded a failed sortie. See 11-incomplete.log. This is inconclusive for pilot versus engine failure. The first replay script expected a ladder file on failure. It now checks for unsuccessful settlement first. Running this directory's replay.py separately produced both chapter transitions again. The capture deadline is wall time and the pilot is not guaranteed to clear a mission on every run.
