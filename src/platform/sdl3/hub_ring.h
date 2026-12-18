#ifndef ACR_HUB_RING_H
#define ACR_HUB_RING_H
/* Shared category order: append standalone Shop and Mail to the functional hub. */
enum { X_SYSTEM, X_DATA, X_VERSUS, X_ARENA, X_GARAGE, X_SHOP, X_MISSION, X_MAIL, X_COLS };
/* Keep the selected index canonical, but move the animation origin by a
 * full revolution at the seam. Render repeated copies of the icon strip. */
static inline int acr_hub_step(int col, int delta, int count, float *pos) {
    int next = col + delta;
    if (next < 0) { next += count; *pos += count; }
    else if (next >= count) { next -= count; *pos -= count; }
    return next;
}
static inline int acr_hub_index(int index, int count) {
    int r = index % count;
    return r < 0 ? r + count : r;
}
#endif
