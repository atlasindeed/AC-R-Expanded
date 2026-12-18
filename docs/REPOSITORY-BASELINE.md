# Repository baseline

Initial source baseline: M91L, replay rules 48.
Original archive: ACRGU-M91L-full-source.zip.
SHA-256: 3dee98e4b473a0a83afc43617622905258bc0ae4f8a074a365723af332f27994.

This is a source migration, not a new gameplay milestone. The supplied archive has no .git directory or Git bundle, so earlier commit ancestry is not reconstructed. Historical test logs and saves, Python bytecode, legacy reference screenshots, and the local Android test signing keystore remain in the original offline archive. The M91L comparison script, CSVs and final test record are retained here. Some historical documentation links refer to files available only in the original archive. Android builds require provisioning a local test signing key; the desktop path does not require one.

The existing README contains upstream historical instructions and links; they are not the release channel for ACRGU. The original development repository is private. This public snapshot has separate history. This does not establish a new license for existing third-party files. Preserve upstream licensing, attribution and source notices. Game IV should use original or properly licensed content; no disc images or extracted game assets are to be checked in.

See AGENTS.md for development workflow and docs/game4/M91L.md for the recorded checkpoint evidence. The headless test run must be repeated after migration, followed by an independently verified Windows playtest.

The retired `reference/ac1recomp/` and `reference/gen1-launcher/` trees are separately backed up in `ACRGU-M91L-retired-reference-backup.zip`: SHA-256 `257e26630c1559ba7dda60d82548415790cc25b4ac26513fccfa0d8b364f09d1`. They are not linked into the executable or tests. The separate `reference/ac1_re/` tests and tooling remain in the baseline. The archived `reference/README.md` documents the removed examples.
