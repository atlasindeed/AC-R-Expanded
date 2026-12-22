#ifndef ACR_MOA_BANK_H
#define ACR_MOA_BANK_H
#include <stddef.h>
#include <stdint.h>

/* Borrow a compressed VAG sample from a mission FDAT (5*map+4).
 * Slot is the engine bank number. Program and tone are zero-based. */
typedef struct {
    const uint8_t *data;
    size_t bytes;
    int centre, volume;
} acr_moa_tone;

int acr_moa_map_tone(const uint8_t *data, size_t bytes, unsigned slot,
                     unsigned program, unsigned tone, acr_moa_tone *out);
#endif
