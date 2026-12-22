#ifndef ACR_MISSION_READER_H
#define ACR_MISSION_READER_H

#include "../../gen1/acr_gen1_mspec.h"
#include <string.h>

/* A retry can reach the same tick as the previous attempt before the next
 * frame. Reset on setup as well as when rewinding a running mission. */
typedef struct {
    uint16_t radio, out;
    uint32_t tick;
    int line_up;
} mission_reader;

static inline void mission_reader_start(mission_reader *reader) {
    memset(reader, 0, sizeof *reader);
}

/* A voice is announced once even if the combat clock is stopped. */
static inline int mission_reader_radio(mission_reader *reader, const acr_gen1_mspec_run *run) {
    if (reader->radio == run->radio_serial) return 0;
    reader->radio = run->radio_serial;
    return 1;
}

/* The producer serial wraps at 16 bits. Only the most recent ring is
 * recoverable if the desktop misses more than one full buffer. */
static inline uint16_t mission_reader_first(uint16_t seen, uint16_t produced) {
    return (uint16_t)(produced - seen) > ACR_GEN1_MSPEC_OUTBOX
        ? (uint16_t)(produced - ACR_GEN1_MSPEC_OUTBOX) : seen;
}
#endif
