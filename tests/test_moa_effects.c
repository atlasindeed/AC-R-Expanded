/* Optional local-disc regression. Export into the build tree and read back
 * through the same OBJ/MTL and PNG readers as a mission. No import writes. */
#include "acr_stages_moa.h"
#include "acr_units_moa.h"
#include "acr_model.h"
#include "acr_png.h"
#include <stdio.h>
#include <string.h>

static unsigned char buf[1024 * 1024];

static size_t read_file(const char *dir, const char *name) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    const int ok = feof(f) && !ferror(f);
    fclose(f);
    buf[n] = 0;
    return ok ? n : 0;
}

static int check_map(const char *unpacked, const char *out, unsigned stage, const int want[4]) {
    char dir[1200];
    snprintf(dir, sizeof dir, "%s/%02u", out, stage);
    acr_mtl mtl;
    acr_mesh mesh;
    if (!acr_export_moa_effects(unpacked, stage, dir) ||
        !read_file(dir, "extra.mtl") || !acr_mtl_parse((char *)buf, &mtl) ||
        !read_file(dir, "extra.obj") || !acr_obj_parse((char *)buf, &mtl, &mesh)) return 0;
    int counts[4] = {0}, ok = 1;
    for (int i = 0; i < mesh.tri_count; ++i) {
        const int slot = mesh.area[i], m = mesh.material[i];
        if (slot < 0 || slot >= 4 || m >= mtl.count || !mtl.m[m].textured ||
            ((stage == 3 || slot != 0) && !mtl.m[m].semi)) { ok = 0; break; }
        ++counts[slot];
    }
    acr_mesh_free(&mesh);
    for (int i = 0; i < mtl.count && ok; ++i) {
        acr_image img;
        size_t n = read_file(dir, mtl.m[i].texture);
        if (!n || !acr_png_decode(buf, n, &img)) return 0;
        ok = img.w == 256 && img.h == 256 && img.indexed;
        acr_image_free(&img);
    }
    printf("Map %02u, models 72-75, triangles %d %d %d %d, pages %d\n",
           stage, counts[0], counts[1], counts[2], counts[3], mtl.count);
    return ok && !memcmp(counts, want, sizeof counts);
}

static int check_spray(const char *unpacked) {
    const size_t n = read_file(unpacked,"GG/COM/FDAT/024.bin");
    int16_t left[3], right[3];
    if (!n || !acr_moa_unit_marker(buf,n,2,9,left) || !acr_moa_unit_marker(buf,n,2,6,right) ||
        left[0] <= 0 || right[0] >= 0 || left[1] != right[1] || left[2] != right[2]) return 0;
    acr_moa_vram *v = acr_moa_vram_load(unpacked,4);
    if (!v) return 0;
    unsigned lit = 0;
    for (unsigned y=128; y<256; ++y)
        for (unsigned x=0; x<64; ++x)
            if (acr_moa_vram_texel(v,0x38,0x7b50,x,y) & 0x7fff) ++lit;
    acr_moa_vram_free(v);
    printf("Map 04, paired markers and %u lit spray texels\n",lit);
    return lit && lit < 64*128;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    char unpacked[1200];
    snprintf(unpacked, sizeof unpacked, "%s/unpacked", argv[1]);
    const int cannon[4] = {12, 120, 12, 0}, meteor[4] = {180, 112, 0, 24};
    return !(check_spray(unpacked) && check_map(unpacked, argv[2], 3, cannon) && check_map(unpacked, argv[2], 4, meteor));
}
