/* Host-side isolated snapshot storage. The native UI must resolve its own
 * Game IV profile path using acr_save_path(), not a legacy save filename.
 * One writer per profile. No automatic fallback or overwrite of corrupt data. */
#ifndef ACR_GAME4_STORE_H
#define ACR_GAME4_STORE_H
#include "acr_gen1_career.h"
typedef struct { const g4_pack *pack; const char *path; g4_status last_error; } g4_store;
g4_status g4_store_load(const g4_store *, int backup, g4_state *);
/* Explicit recovery only; refuses to replace a healthy primary. */
g4_status g4_store_restore_backup(const g4_store *, g4_state *);
int g4_store_commit(const g4_state *, void *);
#endif
