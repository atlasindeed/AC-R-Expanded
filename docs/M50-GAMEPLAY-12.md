# Gameplay 12 — mission launch integrity

Baseline 72e63ed (Gameplay 11). Local mission launch now validates the actual stage load before mutating fighter state; world mirror is selected before the check. Missing or corrupt stage returns to the mission list with an import error instead of flying without collision. If the Factory chain has already started, preserve existing failed-chain accounting, mail delivery and retryability. Normal cancelled launch does not book a defeat. Existing co-op chain policy unchanged.

Added a complete synthetic campaign state-machine route through stock windows, points and rank gates, including failed final attempt and retry, ending and postgame. This is not a combat playthrough. Full Linux SDL build succeeded, 65/65 CTest passed. Original game import/disc not present in this runtime; live map and mission validation remain pending. Windows build not tested. No pilot changes.
