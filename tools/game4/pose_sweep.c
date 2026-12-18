/* Optional native imported-asset validation. No imported content is embedded.
 * Build against acr_model/acr_gen1/acr_core, pass the imported models/sets dir. */
#include "acr_model.h"
#include "acr_gen1_pose.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_text(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END)) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET)) { fclose(f); return NULL; }
    char *s = malloc((size_t)n + 1);
    if (!s || fread(s, 1, (size_t)n, f) != (size_t)n) { free(s); fclose(f); return NULL; }
    s[n] = 0; fclose(f); return s;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: pose_sweep IMPORT/models/sets\n"); return 2; }
    unsigned sets = 0, families[2] = {0}, samples = 0, skipped = 0;
    for (int i = 0; i < 72; ++i) {
        char path[1024];
        snprintf(path, sizeof path, "%s/set-%02d.toml", argv[1], i);
        char *s = read_text(path);
        snprintf(path, sizeof path, "%s/set-%02d-anims.txt", argv[1], i);
        char *t = read_text(path);
        acr_skeleton sk;
        acr_anim_set an;
        if (!s || !t || !acr_skeleton_parse(s, &sk) || !acr_anim_set_parse(t, &sk, &an)) {
            fprintf(stderr, "set %d load failed\n", i); free(s); free(t); return 1;
        }
        free(s); free(t); ++sets;
        for (int family = 0; family < 2; ++family) {
            int used = 0;
            for (int h = 0; h < 4096; h += 16) {
                int a, b; float w;
                if (!acr_gen1_pose_direction_blend(family ? 48 : 26, (uint16_t)h, &a, &b, &w)) return 1;
                if (an.anim[a].frames != 1 || an.anim[b].frames != 1) { ++skipped; continue; }
                acr_pose p, q, mix;
                acr_pose_play(&sk, &an, a, 0, &p);
                acr_pose_play(&sk, &an, b, 0, &q);
                acr_pose_mix(&sk, &p, &q, w, &mix);
                if (w == 0.0f && memcmp(&p, &mix, sizeof p)) { fprintf(stderr, "anchor failed\n"); return 1; }
                float m[ACR_SKEL_MAX_NODES][12];
                acr_pose_matrices(&sk, &mix, m);
                for (int n = 0; n < sk.count; ++n)
                    for (int c = 0; c < 12; ++c)
                        if (!isfinite(m[n][c])) { fprintf(stderr, "nonfinite matrix\n"); return 1; }
                ++samples; used = 1;
            }
            families[family] += (unsigned)used;
        }
        acr_anim_set_free(&an);
    }
    printf("sets=%u air_families=%u boost_families=%u samples=%u unavailable_samples=%u\n", sets, families[0], families[1], samples, skipped);
    return sets != 72 || families[0] != 72 || families[1] != 48;
}
