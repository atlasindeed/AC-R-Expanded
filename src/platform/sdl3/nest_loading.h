#ifndef NEST_LOADING_H
#define NEST_LOADING_H

/* Elapsed fraction can decrease when more assets arrive. Keep the two
 * endpoints fixed until the new clock catches up. */
static inline float nest_progress(float previous, float elapsed) {
    if (elapsed < previous) return previous;
    return elapsed > 1 ? 1 : elapsed;
}

static inline float nest_margin(float width, float progress) {
    /* Snap both ends together. Independent rasterization at a half-pixel
     * boundary can otherwise light one extra pixel on the left. */
    if (progress <= 0) return width * 0.5f;
    return (float)(int)(width * 0.5f * (1 - progress) + 0.5f);
}

#endif
