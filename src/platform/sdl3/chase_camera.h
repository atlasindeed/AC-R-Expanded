#ifndef ACR_CHASE_CAMERA_H
#define ACR_CHASE_CAMERA_H

#include "../../gen1/acr_gen1_stage.h"

/* The eye's box pushed out of the stage (0x800758F0, up to 6 tries, mask 5):
 * `half` either side across, `up` above and below. Render coords (y up). */
static inline void cam_push_out(const acr_gen1_stage *st, float eye[3], int32_t half, int32_t up) {
    for (int i = 0; i < 6; ++i) {
        /* the box's bottom (the stage's y is down) `up` below the eye */
        const int32_t bottom[3] = { (int32_t)eye[0], (int32_t)-eye[1] + up, (int32_t)eye[2] };
        int32_t step[3] = { 0, 0, 0 };
        if (!acr_gen1_stage_try(st, bottom, step, half, 2 * up, ACR_GEN1_STAGE_AC_MASK)) break;
        if (!step[0] && !step[1] && !step[2]) break;
        eye[0] += (float)step[0]; eye[1] -= (float)step[1]; eye[2] += (float)step[2];
    }
}

/* How far from a toward b (render coords) the stage leaves clear: 0..1024 (1024 all the way). */
/* Tested both ways: a point inside a closed part of the stage (Ocean
 * Platform's deck block) only meets its faces from behind on the way out. */
static inline int32_t cam_clear(const acr_gen1_stage *st, const float a[3], const float b[3]) {
    const int32_t p[3] = { (int32_t)a[0], (int32_t)-a[1], (int32_t)a[2] }, q[3] = { (int32_t)b[0], (int32_t)-b[1], (int32_t)b[2] };
    int32_t t, u;
    const int32_t there = acr_gen1_stage_segment(st, p, q, &t) ? t : 1024;
    const int32_t back = acr_gen1_stage_segment(st, q, p, &u) ? 1024 - u : 1024;
    return there < back ? there : back;
}
/* The eye's spot kept on the AC's side of walls and ceilings (0x80087B90):
 * the line from the follow point to the spot stops at the first polygon
 * (0x80074FA4), then the eye's box (60 across, 100 up and down) is pushed
 * out. Render coords. */
static inline void cam_clip(const acr_gen1_stage *st, const float follow[3], float eye[3]) {
    const int32_t a[3] = { (int32_t)follow[0], (int32_t)-follow[1], (int32_t)follow[2] },
                  b[3] = { (int32_t)eye[0], (int32_t)-eye[1], (int32_t)eye[2] };
    int32_t t;
    if (acr_gen1_stage_segment(st, a, b, &t)) {
        const float f = (float)t / 1024.0f;
        for (int c = 0; c < 3; ++c) eye[c] = follow[c] + (eye[c] - follow[c]) * f;
    }
    cam_push_out(st, eye, 60, 100);
}

/* Recheck after easing, which can move the eye through world geometry. */
static inline void cam_clip_eased(const acr_gen1_stage *cs, const float follow[3], float eye[3]) {
    /* The eased eye can cut a corner through a roof or wall
     * (it trails the clipped spot): pulled in toward the AC
     * again, then its box (60 every way) pushed out
     * (0x80088070). */
    {
        const int32_t a[3] = { (int32_t)follow[0], (int32_t)-follow[1], (int32_t)follow[2] },
                      b[3] = { (int32_t)eye[0], (int32_t)-eye[1],
                               (int32_t)eye[2] };
        int32_t t;
        if (acr_gen1_stage_segment(cs, a, b, &t)) {
            const float f = (float)(t > 40 ? t - 40 : 0) / 1024.0f;
            for (int c = 0; c < 3; ++c)
                eye[c] = follow[c] + (eye[c] - follow[c]) * f;
        }
    }
    cam_push_out(cs, eye, 60, 60);
    /* Between the floor and the ceiling over the eye (the
     * fight's y is down). Both are looked for from the AC's
     * height, not the eye's: from the eye, a roof less than
     * 400 over it was taken for the floor and the camera was
     * lifted through it. */
    const int32_t ex = (int32_t)eye[0], ez = (int32_t)eye[2],
                  fol = (int32_t)-follow[1];
    int32_t fy, cy;
    const int has_floor = acr_gen1_stage_floor(cs, ex, ez, fol, &fy);
    const int has_ceil = acr_gen1_stage_ceiling(cs, ex, ez, fol, &cy);
    if (has_floor && eye[1] < (float)-fy + 100.0f)
        eye[1] = (float)-fy + 100.0f;
    if (has_ceil && eye[1] > (float)-cy - 60.0f &&
        (!has_floor || cy + 60 < fy - 100))
        eye[1] = (float)-cy - 60.0f;
}

/* A sloped wall can push a clear camera *into* the AC. At the crater
 * rim an ordinary 324-unit request ended up 36 units from the body.
 * Keep normal views, including intentional steep tilt, unchanged. When
 * crowded, search behind the AC at increasing elevations. Reject any
 * candidate across a wall or roof, including a single-sided face. */
static inline int cam_chase_clearance(const acr_gen1_stage *st, const float follow[3],
                                      float fx, float fz, float back, const float clipped[3],
                                      float eye[3]) {
    const float dx = eye[0]-follow[0], dz = eye[2]-follow[2];
    const float height = eye[1]-follow[1];
    const float minimum = back < 187.5f ? back*0.8f : 150.0f;
    if (height >= 145 || height <= -200 || dx*dx + dz*dz >= minimum*minimum) return 0;

    /* The clipped destination may be fine if easing cut a corner. */
    for (int step = clipped == eye ? 1 : 0; step <= 6; ++step) {
        float p[3] = { clipped[0], clipped[1], clipped[2] };
        if (step) {
            const float d = 300.0f - step * 15.0f;
            p[0] = follow[0] - fx*d;
            p[1] = follow[1] + 40.0f + step*60.0f;
            p[2] = follow[2] - fz*d;
            cam_clip(st, follow, p);
        }
        /* The final floor and ceiling probes must accept this spot too.
         * Otherwise a stationary camera can bounce between two heights. */
        if (fx*(follow[0]-p[0]) + fz*(follow[2]-p[2]) < minimum ||
            cam_clear(st, follow, p) < 1024) continue;
        cam_clip_eased(st, follow, p);
        const float rear = fx*(follow[0]-p[0]) + fz*(follow[2]-p[2]);
        if (rear < minimum || p[1] < follow[1]-86 || p[1] > follow[1]+450 ||
            cam_clear(st,follow,p) < 1024) continue;
        for (int c = 0; c < 3; ++c) eye[c] = p[c];
        return 1;
    }
    /* A tight tunnel can have no better line of sight. Respect its walls. */
    return 0;
}

/* Ease toward the safe destination itself. Correcting only the eased eye
 * pulls it back into the obstruction on every subsequent frame. */
static inline void cam_chase_destination(const acr_gen1_stage *st, const float follow[3],
                                          float fx, float fz, float back, float eye[3]) {
    cam_clip(st, follow, eye);
    cam_chase_clearance(st, follow, fx, fz, back, eye, eye);
}
#endif
