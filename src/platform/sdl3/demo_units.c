/* Mission units on a mission map. Formats: tools/acr_import/acr_units_moa.h;
 * notes: docs/research/gen1-stages.md, "Mission units". */
#include "demo_units.h"
#include "acr_units_moa.h"
#include "acr_stages_moa.h"
#include "actor_feet.h"
#include "acr_gen1_stage.h"
#include "acr_gen1_film.h"
#include "acr_gen1_eac.h"
#include "acr_gen1_custom.h"
#include "acr_gen1_roster.h"
#include "demo_data.h"
#include "demo_model.h"
#include "carrier_scene.h"
#include "acr_gen1_pose.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>

#include "acr_png.h"
#include "acr_render.h"

static char *load_text(const char *path) { return SDL_LoadFile(path, NULL); }

static uint32_t load_texture(const char *path) {
    size_t size = 0;
    uint8_t *data = SDL_LoadFile(path, &size);
    if (!data) return 0;
    acr_image img;
    const int ok = acr_png_decode(data, size, &img);
    SDL_free(data);
    if (!ok) return 0;
    uint32_t tex = 0;
    uint8_t *rgba = SDL_malloc((size_t)img.w * img.h * 4);
    if (rgba) {
        if (img.indexed) for (int i = 0; i < img.w * img.h; ++i) SDL_memcpy(rgba + 4 * i, img.palette[img.pixels[i]], 4);
        else SDL_memcpy(rgba, img.pixels, (size_t)img.w * img.h * 4);
        tex = acr_render_texture(rgba, img.w, img.h, 1);
        SDL_free(rgba);
    }
    acr_image_free(&img);
    return tex;
}

/* ---- objects.toml: a few keys of each [[object]] ---- */

static const char *line_end(const char *p) { while (*p && *p != '\n') ++p; return p; }

/* `key = ...` at the line's start -> the value, or NULL. */
static const char *value(const char *s, const char *e, const char *key) {
    const size_t n = SDL_strlen(key);
    if ((size_t)(e - s) <= n || SDL_memcmp(s, key, n) != 0 || (s[n] != ' ' && s[n] != '=')) return NULL;
    s += n;
    while (s < e && (*s == ' ' || *s == '=')) ++s;
    return s;
}

static void quoted(const char *v, const char *e, char *out, size_t size) {
    out[0] = 0;
    if (!v || v >= e || *v != '"') return;
    const char *a = v + 1, *b = a;
    while (b < e && *b != '"') ++b;
    size_t n = (size_t)(b - a);
    if (n >= size) n = size - 1;
    SDL_memcpy(out, a, n);
    out[n] = 0;
}

/* ---- one unit ---- */

static void free_model(demo_unit_model *m) {
    for (int k = 0; k < m->pieces; ++k) acr_mesh_free(&m->piece[k]);
    acr_anim_set_free(&m->anims);
    SDL_memset(m, 0, sizeof *m);
}

static int load_model(const char *import_dir, const char *id, const char *skin, demo_unit_model *m) {
    SDL_memset(m, 0, sizeof *m);
    SDL_snprintf(m->id, sizeof m->id, "%s", id);
    SDL_snprintf(m->skin, sizeof m->skin, "%s", skin[0] ? skin : "unit.mtl");
    char dir[1100], path[1300];
    SDL_snprintf(dir, sizeof dir, "%s/units/%s", import_dir, id);
    SDL_snprintf(path, sizeof path, "%s/skeleton.toml", dir);
    char *t = load_text(path);
    const int ok = t && acr_skeleton_parse(t, &m->skel);
    SDL_free(t);
    if (!ok) return 0;
    SDL_snprintf(path, sizeof path, "%s/anims.txt", dir);
    t = load_text(path);
    if (t) acr_anim_set_parse(t, &m->skel, &m->anims);   /* without it: the bind pose */
    SDL_free(t);
    SDL_snprintf(path, sizeof path, "%s/%s", dir, m->skin);
    t = load_text(path);
    const int mok = t && acr_mtl_parse(t, &m->mtl);
    SDL_free(t);
    if (!mok) { acr_anim_set_free(&m->anims); return 0; }
    for (int i = 0; i < m->mtl.count; ++i) {
        /* Pure red flat triangles (rgb-FF0000 / rgb-FF0001) are the guns'
         * aim markers: one flat triangle in the barrel's own upright plane
         * (zero width across it), 200-750 long, on every armed unit with one
         * (U15, U19, U20, U23, U27, U31, U48, U67, U72). The disc doesn't
         * draw them (owner's play-test, 2026-12-09: "a red triangle attached
         * to their barrels which probably arent supposed to be visible"), so
         * neither do we. A guess from their shape and colour: the disc's own
         * test that skips them was not found. The small yellow / green flat
         * triangles (lamps, 8-86 across) stay. */
        const char *nm = m->mtl.m[i].name;
        if (!m->mtl.m[i].textured && (!SDL_strncmp(nm, "rgb-FF0000", 10) || !SDL_strncmp(nm, "rgb-FF0001", 10)))
            m->hidden[i] = 1;
        if (!m->mtl.m[i].textured) continue;
        SDL_snprintf(path, sizeof path, "%s/%s", dir, m->mtl.m[i].texture);
        m->texture[i] = load_texture(path);
    }
    for (int k = 0; k < DEMO_UNIT_PIECES; ++k) {
        SDL_snprintf(path, sizeof path, "%s/piece%d.obj", dir, k);
        t = load_text(path);
        if (!t) break;
        if (!acr_obj_parse(t, &m->mtl, &m->piece[k])) SDL_memset(&m->piece[k], 0, sizeof m->piece[k]);
        SDL_free(t);
        m->pieces = k + 1;
    }
    return m->pieces > 0;
}

void demo_units_free(demo_units *u) {
    for (int i = 0; i < u->models; ++i) free_model(&u->model[i]);
    acr_mesh_free(&u->extra);
    u->motions = 0;
    SDL_memset(u, 0, sizeof *u);
    u->map = -1;
}

/* stages/MM/extra.obj and its materials (demo_units.h). */
static void load_extra(const char *import_dir, int map, demo_units *u) {
    char dir[1100], path[1300];
    SDL_snprintf(dir, sizeof dir, "%s/stages/%02d", import_dir, map);
    SDL_snprintf(path, sizeof path, "%s/extra.mtl", dir);
    char *t = load_text(path);
    const int mok = t && acr_mtl_parse(t, &u->extra_mtl);
    SDL_free(t);
    if (!mok) return;
    SDL_snprintf(path, sizeof path, "%s/extra.obj", dir);
    t = load_text(path);
    if (!t || !acr_obj_parse(t, &u->extra_mtl, &u->extra)) SDL_memset(&u->extra, 0, sizeof u->extra);
    SDL_free(t);
    if (!u->extra.tri_count) return;
    for (int i = 0; i < u->extra_mtl.count; ++i) {
        if (!u->extra_mtl.m[i].textured) continue;
        SDL_snprintf(path, sizeof path, "%s/%s", dir, u->extra_mtl.m[i].texture);
        u->extra_tex[i] = load_texture(path);
    }
}

/* Group all instances of an effect by material. Long trails can cross
 * a batch boundary. Transparent parts go after the opaque body. */
typedef struct film_basis { float at[3], x[3], y[3], z[3]; } film_basis;

static int film_axes(const acr_gen1_film_model *p, film_basis *m) {
    float f[3] = { ACR_GX(p->forward[0]), -p->forward[1], p->forward[2] };
    float len = sqrtf(f[0]*f[0] + f[1]*f[1] + f[2]*f[2]);
    if (len < 0.0001f) return 0;
    for (int k = 0; k < 3; ++k) f[k] /= len;
    float r[3] = { f[2], 0, -f[0] };
    if (fabsf(f[1]) > 0.9f) { r[0] = 0; r[1] = -f[2]; r[2] = f[1]; }
    len = sqrtf(r[0]*r[0] + r[1]*r[1] + r[2]*r[2]);
    for (int k = 0; k < 3; ++k) r[k] /= len;
    const float up[3] = { f[1]*r[2] - f[2]*r[1], f[2]*r[0] - f[0]*r[2], f[0]*r[1] - f[1]*r[0] };
    const float c = cosf(p->roll), s = sinf(p->roll);
    m->at[0] = ACR_GX(p->pos[0]);
    m->at[1] = -p->pos[1];
    m->at[2] = p->pos[2];
    for (int k = 0; k < 3; ++k) {
        m->x[k] = (r[k]*c + up[k]*s) * p->scale[0];
        m->y[k] = (up[k]*c - r[k]*s) * p->scale[1];
        m->z[k] = f[k] * p->scale[2];
    }
    return 1;
}

void demo_units_draw_film(const demo_units *u, const acr_gen1_battle *b, float fraction) {
    const acr_mesh *m = &u->extra;
    if (!m->tri_count || !m->area || !b->mission.run.on) return;
    acr_gen1_film_model models[ACR_GEN1_FILM_MODELS];
    film_basis axes[ACR_GEN1_FILM_MODELS];
    const int count = acr_gen1_film_models(b, fraction, models, ACR_GEN1_FILM_MODELS);
    if (!count) return;
    for (int i = 0; i < count; ++i)
        if (!film_axes(&models[i], &axes[i])) models[i].slot = 0;
    static acr_vtx batch[3 * 1024];
    for (int pass = 0; pass < 3; ++pass) {
        const int mode = pass == 0 ? 0 : pass == 1 ? ACR_MESH_SEMI : ACR_MESH_ADD;
        for (int mi = 0; mi < u->extra_mtl.count; ++mi) {
            const acr_material *mt = &u->extra_mtl.m[mi];
            if (!!mt->semi != (pass != 0)) continue;
            const uint32_t texture = mt->textured ? u->extra_tex[mi] : 0;
            if (mt->textured && !texture) continue;
            int n = 0;
            for (int i = 0; i < count; ++i) {
                const acr_gen1_film_model *p = &models[i];
                /* Tpage 85 is the half-blended outer shell. Pages 25
                 * and E5 add light, with a quarter gain on E5. */
                const int add = u->map == 3 || (u->map == 4 && (p->slot == 73 || p->slot == 75));
                if (p->slot < 72 || (pass && (pass == 2) != add)) continue;
                const film_basis *a = &axes[i];
                for (int t = 0; t < m->tri_count; ++t) {
                    if (m->area[t] != p->slot - 72 || m->material[t] != mi) continue;
                    for (int j = 0; j < 3; ++j) {
                        const acr_mesh_vertex *v = &m->v[3*t + j];
                        acr_vtx *o = &batch[n++];
                        const float x = v->p[0], y = v->p[1], z = v->p[2];
                        o->x = a->at[0] + a->x[0]*x + a->y[0]*y + a->z[0]*z;
                        o->y = a->at[1] + a->x[1]*x + a->y[1]*y + a->z[1]*z;
                        o->z = a->at[2] + a->x[2]*x + a->y[2]*y + a->z[2]*z;
                        o->r = texture ? p->rgb[0] : mt->r;
                        o->g = texture ? p->rgb[1] : mt->g;
                        o->b = texture ? p->rgb[2] : mt->b;
                        o->a = pass == 1 ? 128 : p->opacity;
                        o->u = v->uv[0];
                        o->v = 1 - v->uv[1];
                    }
                    if (n == 3 * 1024) {
                        acr_render_mesh(batch, n, texture, ACR_MESH_PS1_TEXEL | mode);
                        n = 0;
                    }
                }
            }
            if (n) acr_render_mesh(batch, n, texture, ACR_MESH_PS1_TEXEL | mode);
        }
    }
}

/* Map 04 film 1 holds pose 48 for the entire shot. Resolve its two
 * authored markers once using the same matrices as draw_object. */
static int spray_offsets(demo_units *u, const demo_unit_model *m, const uint8_t *data, size_t size) {
    if (m->anims.anim[48].frames != 1) return 0;
    acr_pose pose;
    float mat[ACR_SKEL_MAX_NODES][12];
    acr_pose_play(&m->skel, &m->anims, 48, 0, &pose);
    acr_pose_matrices(&m->skel, &pose, mat);
    for (int k = 0; k < 2; ++k) {
        const int id = k ? 16 : 13, piece = k ? 6 : 9;
        int i = 0;
        while (i < m->skel.count && m->skel.node[i].id != id) ++i;
        if (i == m->skel.count || piece >= m->pieces || !m->piece[piece].tri_count) return 0;
        const acr_skel_node *node = &m->skel.node[i];
        int16_t p[3];
        if (node->draw_kind != ACR_PART_UNIT || node->draw_piece != piece ||
            !acr_moa_unit_marker(data, size, 2, piece, p)) return 0;
        /* OBJ vertices include the bind translation and flip Y and Z. */
        const float x = p[0]+node->pos[0], y = -p[1]-node->pos[1], z = -p[2]-node->pos[2];
        const float *a = mat[i];
        u->spray_offset[k][0] = -(a[0]*x+a[1]*y+a[2]*z+a[3])*0.25f;
        u->spray_offset[k][1] = (a[8]*x+a[9]*y+a[10]*z+a[11])*0.25f;
    }
    return 1;
}

/* Sprite 40 belongs to stage RTIM 004, outside the shared effects sheet. */
static void load_spray(const char *root, demo_units *u) {
    int model = -1;
    for (int i = 0; i < u->objects; ++i)
        if (u->object[i].record == 4 && u->object[i].handler == 2) model = u->object[i].model;
    if (model < 0 || strcmp(u->model[model].id, "U13")) return;
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s/unpacked/GG/COM/FDAT/024.bin",root);
    size_t size = 0;
    uint8_t *data = SDL_LoadFile(path, &size);
    if (!data) return;
    const int ready = spray_offsets(u, &u->model[model], data, size);
    SDL_free(data);
    if (!ready) return;
    SDL_snprintf(path, sizeof path, "%s/unpacked",root);
    acr_moa_vram *v = acr_moa_vram_load(path,4);
    if (!v) return;
    uint8_t rgba[128][64][4];
    int lit = 0;
    for (unsigned y = 0; y < 128; ++y)
        for (unsigned x = 0; x < 64; ++x) {
            const unsigned pixel = acr_moa_vram_texel(v,0x38,0x7b50,x,y+128);
            for (int j = 0; j < 3; ++j) rgba[y][x][j] = ((pixel >> (5*j)) & 31) * 255 / 31;
            rgba[y][x][3] = pixel ? 255 : 0;
            lit |= pixel & 0x7fff;
        }
    acr_moa_vram_free(v);
    if (lit) u->spray_tex = acr_render_texture(&rgba[0][0][0],64,128,1);
}

/* Film 1, command 0F. The wet branch pins both markers to the
 * surface. Age in legacy passes, regardless of display or combat Hz. */
void demo_units_draw_spray(const demo_units *u, const acr_gen1_battle *b, const float fwd[3]) {
    const acr_gen1_unit *actor;
    const acr_gen1_actor_shot *shot = acr_gen1_film_actor(b, &actor);
    if (!u->spray_tex || u->map != 4 || !actor_spray_enabled(b,shot)) return;
    const float len = sqrtf(fwd[0]*fwd[0] + fwd[2]*fwd[2]);
    if (len < 0.001f) return;
    const float yaw = (float)(actor->yaw & 4095) * (6.2831853f/4096.0f);
    const float sn = sinf(yaw), cs = cosf(yaw);
    const unsigned tick = b->mission.run.actor_tick;
    acr_vtx vertices[ACTOR_SPRAY_TICKS * 12];
    int count = 0;
    for (unsigned age = 0; age < ACTOR_SPRAY_TICKS && age <= tick; ++age) {
        float origin[3];
        if (!actor_spray_origin(b, actor, tick-age, origin)) continue;
        for (unsigned k = 0; k < 2; ++k) {
            int w, h;
            if (!actor_spray_size(tick-age, k, age, &w, &h)) continue;
            const float *off = u->spray_offset[k];
            const float x = origin[0] + off[0]*cs + off[1]*sn;
            const float z = origin[2] - off[0]*sn + off[1]*cs;
            /* Upright card, bottom edge at the surface. The stage page
             * has a transparent upper half. */
            static const unsigned corners[6] = {0,1,2,0,2,3};
            for (int i = 0; i < 6; ++i) {
                const unsigned corner = corners[i];
                const int right = corner == 1 || corner == 2, bottom = corner >= 2;
                const float across = (right ? -0.5f : 0.5f) * w * 0.25f / len;
                vertices[count++] = (acr_vtx){x + across*fwd[2], origin[1] + (bottom ? 0 : h * 0.25f),
                    z - across*fwd[0], 64,64,64,(uint8_t)(150 - 16 * age), (float)right,(float)bottom};
            }
        }
    }
    if (count) acr_render_mesh(vertices,count,u->spray_tex,ACR_MESH_ADD | ACR_MESH_PS1_TEXEL);
}

int demo_units_load(const char *import_dir, int map, demo_units *u) {
    SDL_memset(u, 0, sizeof *u);
    u->map = map;
    load_extra(import_dir, map, u);
    u->mirror = acr_gen1_world_mirror;   /* positions and facings below are read for this side */
    char path[1100];
    SDL_snprintf(path, sizeof path, "%s/stages/%02d/objects.toml", import_dir, map);
    char *text = load_text(path);
    if (!text) return 0;
    demo_unit_object *o = NULL;
    char id[16] = "", skin[32] = "";
    for (const char *p = text;; ) {
        const char *e = line_end(p), *v;
        const int header = *p == '[';
        if ((header || !*p) && o) {               /* the object just read: find or load its unit */
            o->model = -1;
            for (int i = 0; id[0] && i < u->models && o->model < 0; ++i)
                if (!SDL_strcmp(u->model[i].id, id) && !SDL_strcmp(u->model[i].skin, skin[0] ? skin : "unit.mtl"))
                    o->model = i;
            if (id[0] && o->model < 0 && u->models < DEMO_UNIT_MODELS) {
                if (load_model(import_dir, id, skin, &u->model[u->models])) o->model = u->models++;
                else SDL_Log("mission map %02d: unit %s did not load", map, id);
            }
            if (o->model >= 0) ++u->drawn;
            o = NULL;
        }
        if (!*p) break;
        if (header && !SDL_strncmp(p, "[[object]]", 10) && u->objects < DEMO_UNIT_OBJECTS) {
            o = &u->object[u->objects++];
            SDL_memset(o, 0, sizeof *o);
            o->unit = -1;
            id[0] = skin[0] = 0;
        } else if (o) {
            if ((v = value(p, e, "record"))) o->record = SDL_atoi(v);
            else if ((v = value(p, e, "handler"))) o->handler = SDL_atoi(v);
            else if ((v = value(p, e, "type"))) o->type = SDL_atoi(v);
            else if ((v = value(p, e, "ap"))) o->ap = SDL_atoi(v);
            else if ((v = value(p, e, "attack"))) o->attack = SDL_atoi(v);
            else if ((v = value(p, e, "energy_n"))) o->energy_n = SDL_atoi(v);
            else if ((v = value(p, e, "raw")) && *v == '[') {
                char *q = (char *)v + 1;            /* word 7 its section, 8 its flags, 14 its impact, 15 / 16 object +0x104 / +0x106 */
                for (int k = 0; k <= 16; ++k) {
                    const long w = SDL_strtol(q, &q, 10);
                    while (*q == ',' || *q == ' ') ++q;
                    if (k == 7) o->section = (int)(w & 0xFFFF);
                    if (k == 8) o->flags = (int)(w & 0xFFFF);
                    if (k == 13) o->attack2 = (int)(w & 0xFFFF);
                    /* +0x1C / +0x1D: the impacts of the two attack pairs, a byte each (m1's
                     * helicopter 0x800A2710 / 0x800A27A8 read them as bytes). Until 2026-12-02
                     * the whole word was taken: 255 for the flyers of maps 1, 3, 6, 9, 10, 13. */
                    if (k == 14) { o->impact = (int)(w & 0xFF); o->impact2 = (int)((w >> 8) & 0xFF); }
                    if (k == 15) o->arg = (int)(w & 0xFFFF);
                    if (k == 16) o->arg2 = (int)(w & 0xFFFF);
                }
            }
            else if ((v = value(p, e, "box")) && *v == '[') {
                char *q = (char *)v + 1;
                o->half = (int)SDL_strtol(q, &q, 10);
                while (*q == ',' || *q == ' ') ++q;
                o->height = (int)SDL_strtol(q, &q, 10);
            }
            else if ((v = value(p, e, "facing"))) o->yaw = (float)ACR_FYAW(SDL_atoi(v)) * (6.2831853f / 4096.0f);
            else if ((v = value(p, e, "unit"))) quoted(v, e, id, sizeof id);
            else if ((v = value(p, e, "skin"))) quoted(v, e, skin, sizeof skin);
            else if ((v = value(p, e, "position")) && *v == '[') {
                char *q = (char *)v + 1;
                long c[3];
                for (int k = 0; k < 3; ++k) {
                    c[k] = SDL_strtol(q, &q, 10);
                    while (*q == ',' || *q == ' ') ++q;
                }
                /* import x (old engine x; ACR_FX), y down, z -> drawn world (y up) */
                o->pos[0] = (float)ACR_FX(c[0]);
                o->pos[1] = -(float)c[1];
                o->pos[2] = (float)c[2];
            }
        }
        p = *e ? e + 1 : e;
    }
    SDL_free(text);
    if (map == 4) load_spray(import_dir, u);
    SDL_Log("mission map %02d: %d objects, %d drawn with %d units", map, u->objects, u->drawn, u->models);
    return u->drawn;
}

/* ---- drawing ---- */

#define UNIT_SCALE 0.25f     /* 4 model units a world unit, as ACs (ACR_GEN1_MODEL_SCALE) and stages */
#define MAX_UNIT_TRIS 4096
static acr_vtx g_out[MAX_UNIT_TRIS * 3], g_batch[MAX_UNIT_TRIS * 3];
static uint8_t g_mat[MAX_UNIT_TRIS];

/* Animation `n` looping: the frames' holds, then the last one eases back into the first. */
static float loop_tick(const acr_anim_set *set, int n, float tick) {
    const acr_anim *a = &set->anim[n];
    if (a->frames < 2) return 0.0f;
    unsigned last = set->frame[a->first_frame + a->frames - 1].hold;
    const float period = (float)a->ticks + (float)(last ? last : 1);
    return period > 0 ? fmodf(tick, period) : 0.0f;
}

/* The animation an MT plays: the battle's (start, then walk) when it walks
 * by its motion set; otherwise its state's walk in map 6's MT behaviour
 * (0x800A3430 -> 0x800A32AC: states 1-8 walk 2, 4, 6, 9, 11, 13, 15, 17)
 * and turning as there (19). Units with too few animations play 0. */
static int state_anim(const demo_unit_model *m, const acr_gen1_unit *un) {
    static const uint8_t k_anim[11] = { 0, 2, 4, 6, 9, 11, 13, 15, 17, 19, 19 };
    /* Enemy-AC units on a unit body (map 7's guards, map 16's intruders):
     * the animation their AC routines play (walks, boosts, jumps, the kneel;
     * ACG1PLUS enemy-ac.md 5). Until 2026-12-09 only MTs were animated here
     * and these slid around stiff (owner: "MT's in compound sweep lack
     * animations"). */
    /* Our enemy AI: the walk it picked from the unit's own animations
     * (acr_gen1_battle.c ours_pick_anims), at the frame it is on. */
    if (un && un->brain == ACR_GEN1_BRAIN_OURS)
        return un->anim < ACR_ANIM_MAX && m->anims.anim[un->anim].frames ? un->anim : 0;
    if (un && un->brain == ACR_GEN1_BRAIN_EAC)
        return un->anim < ACR_ANIM_MAX && m->anims.anim[un->anim].frames ? un->anim : 0;
    if (!un || un->brain != ACR_GEN1_BRAIN_MT || un->state > 10) return 0;
    const int a = un->motion && un->anim ? un->anim : k_anim[un->state];
    return a < ACR_ANIM_MAX && m->anims.anim[a].frames ? a : 0;
}

static void draw_object(const acr_gen1_battle *b, const demo_unit_model *m, const demo_unit_object *o, const acr_gen1_unit *un, float tick,
                        const acr_lighting *light) {
    acr_pose pose;
    int an = state_anim(m, un);
    /* walking by its motion set: the frame the battle is on, so the feet
     * match the ground it covers */
    float at_tick = un && (un->motion || un->brain == ACR_GEN1_BRAIN_EAC || un->brain == ACR_GEN1_BRAIN_OURS) &&
                                  un->anim == an && an
                              ? loop_tick(&m->anims, an, (float)un->anim_frame + (tick - floorf(tick)))
                              : loop_tick(&m->anims, an, tick);
    const int carrier = carrier_pose(b, un, &m->anims, &an, &at_tick);
    const acr_gen1_unit *actor;
    const acr_gen1_actor_shot *shot = acr_gen1_film_actor(b,&actor);
    const int held = shot && actor==un && shot->animation < ACR_ANIM_MAX &&
                     m->anims.anim[shot->animation].frames;
    if (held) {
        an = shot->animation;
        at_tick = loop_tick(&m->anims,an,tick);
    }
    acr_pose_play_smooth(&m->skel, &m->anims, an, at_tick, !carrier && !held, &pose);
    /* Our enemy AI (and enemy-AC bodies) switch walks as they think: the
     * new one started from its first frame in one step, so a walking AC
     * body snapped from one stride to another (owner, 2026-12-10: "AC body
     * MT's have a weird twitch move they do from time to time"). The
     * last pose drawn eases into the new walk over UNIT_BLEND_MS. Ours. */
    if (!held && un && (un->brain == ACR_GEN1_BRAIN_OURS || un->brain == ACR_GEN1_BRAIN_EAC)) {
        enum { UNIT_BLEND_MS = 240, BLEND_SLOTS = ACR_GEN1_MAX_UNITS };
        static struct { const acr_gen1_unit *u; int an; Uint64 since; acr_pose last, from; } bl[BLEND_SLOTS];
        const size_t slot = ((uintptr_t)un / sizeof *un) % BLEND_SLOTS;
        const Uint64 now = SDL_GetTicks();
        if (bl[slot].u != un) { bl[slot].u = un; bl[slot].an = an; bl[slot].since = 0; }
        else if (bl[slot].an != an) { bl[slot].from = bl[slot].last; bl[slot].an = an; bl[slot].since = now ? now : 1; }
        if (bl[slot].since) {
            const Uint64 el = now - bl[slot].since;
            if (el >= UNIT_BLEND_MS) bl[slot].since = 0;
            else acr_pose_mix(&m->skel, &bl[slot].from, &pose, (float)el / (float)UNIT_BLEND_MS, &pose);
        }
        bl[slot].last = pose;
    }
    demo_unit_object at = *o;
    if (un) {                                       /* where the battle has it */
        at.pos[0] = (float)un->x / 64.0f;
        at.pos[1] = -(float)un->y / 64.0f;
        at.pos[2] = (float)un->z / 64.0f;
        if (shot && actor==un) {
            float xyz[3];
            if (acr_gen1_film_actor_position(b,tick-b->mission.run.actor_tick,xyz)) {
                at.pos[0] = ACR_GX(xyz[0]);
                at.pos[1] = -xyz[1];
                at.pos[2] = xyz[2];
            }
        }
        /* Fixed guns turn as a whole (ACG1PLUS enemy-units.md 8a: "the
         * whole unit turns", turret-burst / turret-single / cannon-20000):
         * the battle keeps their aim in gun_yaw, so draw them facing it.
         * Until 2026-12-09 they were drawn on their placement's facing and
         * looked frozen while they fired around (owner's play-test). */
        const int32_t gy = un->brain == ACR_GEN1_BRAIN_CANNON ? un->gun_yaw : 0;
        at.yaw = (float)((un->yaw + gy) & 4095) * (6.2831853f / 4096.0f);
    }
    o = &at;
    const int flash = un && (un->hit_flash & 2);   /* hit: a bright blink */
    float mat[ACR_SKEL_MAX_NODES][12];
    acr_pose_matrices(&m->skel, &pose, mat);
    const float s = sinf(o->yaw), c = cosf(o->yaw);
    actor_feet feet = {0};
    const int inspect = held && actor_feet_begin(&feet, b, un, SDL_getenv("ACR_ACTOR_FEET"), m->pieces);
    int n = 0;
    for (int i = 0; i < m->skel.count; ++i) {
        const acr_skel_node *node = &m->skel.node[i];
        if (node->draw_kind != ACR_PART_UNIT || node->draw_piece >= m->pieces) continue;
        const int first = n;
        const acr_mesh *mesh = &m->piece[node->draw_piece];
        const float *M = mat[i];
        for (int t = 0; t < mesh->tri_count && n < MAX_UNIT_TRIS; ++t) {
            const int mi = mesh->material[t];
            if (m->hidden[mi]) continue;
            const acr_material *mt = &m->mtl.m[mi];
            const int textured = mt->textured && m->texture[mi];
            const uint8_t base[3] = { textured ? 128 : mt->r, textured ? 128 : mt->g, textured ? 128 : mt->b };
            g_mat[n] = (uint8_t)mi;
            for (int j = 0; j < 3; ++j) {
                const acr_mesh_vertex *v = &mesh->v[t * 3 + j];
                /* as demo_model_draw_pose: model space has the right hand at -x */
                const float lx = -(M[0] * v->p[0] + M[1] * v->p[1] + M[2] * v->p[2] + M[3]) * UNIT_SCALE;
                const float ly = (M[4] * v->p[0] + M[5] * v->p[1] + M[6] * v->p[2] + M[7]) * UNIT_SCALE;
                const float lz = (M[8] * v->p[0] + M[9] * v->p[1] + M[10] * v->p[2] + M[11]) * UNIT_SCALE;
                const float nx = -(M[0] * v->n[0] + M[1] * v->n[1] + M[2] * v->n[2]);
                const float ny = M[4] * v->n[0] + M[5] * v->n[1] + M[6] * v->n[2];
                const float nz = M[8] * v->n[0] + M[9] * v->n[1] + M[10] * v->n[2];
                uint8_t col[3];
                acr_light_color(light, (int32_t)((nx * c + nz * s) * 4096.0f), (int32_t)(ny * 4096.0f),
                                (int32_t)((-nx * s + nz * c) * 4096.0f), base[0], base[1], base[2], col);
                if (flash) for (int k = 0; k < 3; ++k) col[k] = (uint8_t)(col[k] + (255 - col[k]) / 2);
                if (o->wrecked) for (int k = 0; k < 3; ++k) col[k] = (uint8_t)(col[k] * 2 / 5);   /* burnt out */
                acr_vtx *out = &g_out[n * 3 + j];
                out->x = o->pos[0] + lx * c + lz * s;
                out->y = o->pos[1] + ly;
                out->z = o->pos[2] - lx * s + lz * c;
                out->r = col[0]; out->g = col[1]; out->b = col[2];
                out->a = mt->semi ? 128 : 255;
                out->u = v->uv[0];
                out->v = 1.0f - v->uv[1];
            }
            ++n;
        }
        if (inspect && n > first) {
            const acr_vtx *v = &g_out[3 * first];
            const int count = 3 * (n - first);
            if (feet.trace) {
                actor_bounds box = {0};
                actor_measure(&box, v, count);
                SDL_Log("actor tick %u piece %d bottom relative %.2f %.2f %.2f",
                        (unsigned)b->mission.run.actor_tick, (int)node->draw_piece,
                        (double)((box.lo[0]+box.hi[0])*0.5f-o->pos[0]), (double)(box.lo[1]-o->pos[1]),
                        (double)((box.lo[2]+box.hi[2])*0.5f-o->pos[2]));
            } else {
                for (int k = 0; k < 2; ++k)
                    if (node->draw_piece == feet.piece[k]) actor_measure(&feet.foot[k], v, count);
            }
        }
    }
    /* A batch per material: solid ones first, then the see-through ones. */
    for (int semi = 0; semi < 2; ++semi)
        for (int mi = 0; mi < m->mtl.count; ++mi) {
            if (m->mtl.m[mi].semi != semi) continue;
            int count = 0;
            for (int t = 0; t < n; ++t)
                if (g_mat[t] == mi) SDL_memcpy(&g_batch[3 * count++], &g_out[t * 3], 3 * sizeof(acr_vtx));
            if (count)
                acr_render_mesh(g_batch, count * 3, m->mtl.m[mi].textured ? m->texture[mi] : 0,
                                ACR_MESH_PS1_TEXEL | (semi ? ACR_MESH_SEMI : 0));
        }
    if (inspect && !feet.trace) {
        acr_vtx pair[ACTOR_FEET_VERTICES];
        const int count = actor_feet_mesh(&feet, pair);
        if (count) acr_render_mesh(pair, count, 0, ACR_MESH_ADD);
    }
}

void demo_units_draw(const demo_units *u, const acr_gen1_battle *b, float tick, const acr_lighting *light) {
    for (int i = 0; i < u->objects; ++i) {
        const demo_unit_object *o = &u->object[i];
        if (o->model < 0 || (o->left_out && !o->wrecked)) continue;
        const acr_gen1_unit *un = b && o->unit >= 0 && o->unit < b->units ? &b->unit[o->unit] : NULL;
        /* destroyed: the explosion takes its place; waiting for the script:
         * drawn only if already made (map 6's big MT under the sea, climbing) */
        if (un && (un->down || (!un->active && un->wait != ACR_GEN1_WAIT_SHOWN))) continue;
        draw_object(b, &u->model[o->model], o, un, tick, light);
    }
}

/* Handler h's motion set: loaded once per map; NULL if the import has none. */
static const acr_gen1_root_track *const *unit_motion(demo_units *u, const char *import_dir, int map, int h) {
    for (int i = 0; i < u->motions; ++i)
        if (u->motion[i].handler == h) return u->motion[i].handler > 0 ? u->motion[i].anim : NULL;
    if (u->motions >= DEMO_UNIT_MODELS) return NULL;
    demo_unit_motion *mo = &u->motion[u->motions++];
    SDL_memset(mo, 0, sizeof *mo);
    mo->handler = -h;                                     /* negative: tried, nothing there */
    char path[1100];
    SDL_snprintf(path, sizeof path, "%s/stages/%02d/motion-%02d.toml", import_dir, map, h);
    char *t = load_text(path);
    if (!t) return NULL;
    int used = 0, index = -1, any = 0;
    for (const char *p = t; *p; ) {
        const char *e = line_end(p), *v;
        if (!SDL_strncmp(p, "[[anim]]", 8)) index = -1;
        else if ((v = value(p, e, "index"))) index = SDL_atoi(v);
        else if (index >= 0 && index < ACR_GEN1_UNIT_ANIMS && (v = value(p, e, "length")))
            mo->track[index].length = (uint16_t)SDL_atoi(v);
        else if (index >= 0 && index < ACR_GEN1_UNIT_ANIMS && (v = value(p, e, "keys")) && *v == '[') {
            acr_gen1_root_track *tr = &mo->track[index];
            tr->keys = &mo->keys[used];
            tr->count = 0;
            for (const char *q = v + 1; q < e; ++q) {
                if (*q != '[') continue;
                long k[4] = { 0, 0, 0, 0 };
                char *r = (char *)q + 1;
                for (int j = 0; j < 4; ++j) {
                    k[j] = SDL_strtol(r, &r, 10);
                    while (*r == ',' || *r == ' ') ++r;
                }
                if (used < DEMO_UNIT_MOTION_KEYS) {
                    mo->keys[used++] = (acr_gen1_root_key){ (uint16_t)k[0], (int16_t)k[1], (int16_t)k[2], (int16_t)k[3] };
                    ++tr->count;
                }
                q = r;
            }
            mo->anim[index] = tr;
            any = 1;
        }
        p = *e ? e + 1 : e;
    }
    SDL_free(t);
    if (!any) return NULL;
    mo->handler = h;
    return mo->anim;
}

/* Object o into battle b, with map `map`'s script rules (-1 none) and
 * motion sets from `motion_map`. Returns its unit, -1 when left out (no
 * model or AP, or not on a floor: *dormant counts those). */
/* A value at `pct` percent (0 = 100: unchanged), never past 65,535. */
static int foe_scale(int v, int pct) {
    if (!pct || pct == 100) return v;
    const long r = (long)v * pct / 100;
    return r > 65535 ? 65535 : (int)r;
}

/* The mission file being flown (acr_gen1_custom.h), if any. */
static acr_gen1_custom g_custom;
static int g_custom_on;
/* One of our mission files is flown with our enemy AI (not ai = "disc"). */
static int spec_ours_ai(void) { return g_custom_on && !g_custom.disc_ai; }

static int join_object(demo_units *u, demo_unit_object *o, int map, int motion_map, const char *import_dir,
                       acr_gen1_battle *b, const acr_gen1_stage *stage, int *dormant, const acr_gen1_mspec *spec) {
    o->unit = -1;
    /* A spec's aim marker (m1 type 6) has no model and AP 0 on the disc but
     * still joins: units aim at it (acr_gen1_mspec.h, aim-marker). */
    const int skind = spec ? acr_gen1_mspec_kind(spec, o->handler > 0 ? o->handler : 0, NULL) : ACR_GEN1_KIND_UNKNOWN;
    const int marker = skind == ACR_GEN1_KIND_AIM_MARKER;
    /* Left out by one of our own missions (acr_gen1_custom.h): not made and
     * not drawn (an object with no unit is otherwise drawn as scenery). */
    o->left_out = spec && acr_gen1_placement_has(spec->leave_out, o->record);
    o->wrecked = o->left_out && acr_gen1_placement_has(spec->wrecked, o->record);
    if (o->left_out) return -1;
    if (!marker && (o->model < 0 || o->ap <= 0)) return -1;
    const demo_unit_model *m = o->model >= 0 ? &u->model[o->model] : NULL;
    acr_gen1_unit n;
    SDL_memset(&n, 0, sizeof n);
    /* drawn world (y up) -> the battle's (y down, 1/64) */
    const int32_t x = (int32_t)o->pos[0], z = (int32_t)o->pos[2];
    int32_t y = (int32_t)-o->pos[1];
    n.half = (uint16_t)(o->half > 0 ? o->half : 100);
    n.height = (uint16_t)(o->height > 0 ? o->height : 200);
    n.record = (uint8_t)o->record;
    n.wait = (uint8_t)(map >= 0 ? acr_gen1_mission_wait_flags(map, o->record, (unsigned)o->flags) : ACR_GEN1_WAIT_NONE);
    int anims = 0;
    for (int k = 0; m && k < ACR_ANIM_MAX; ++k) anims += m->anims.anim[k].frames > 0;
    /* Our enemy AI's roster (acr_gen1_roster.h): flyers it plays don't need a floor */
    const acr_gen1_roster_row *ro = o->handler > 0 ? acr_gen1_roster_find(motion_map, o->handler) : NULL;
    const int ro_air = ro && (ro->cls == ACR_GEN1_OURS_FLYER || ro->cls == ACR_GEN1_OURS_HOVER || ro->cls == ACR_GEN1_OURS_TURRET);
    const int walker = anims >= 10 && skind != ACR_GEN1_KIND_HELI && skind != ACR_GEN1_KIND_FLYER_INDOOR &&
                       skind != ACR_GEN1_KIND_MISSILE_FLYER && !(ro_air && spec_ours_ai());   /* an MT walks; turrets, aircraft and drones stay where placed */
    if (stage && !n.wait && walker) {   /* standing on something? (map 6's big MT waits under the sea for its script) */
        const int32_t pos[3] = { x, y, z };
        int32_t fy = 0;
        const int hit = acr_gen1_stage_floor_probe(stage, pos, ACR_GEN1_STAGE_PROBE_HALF, n.height, ACR_GEN1_STAGE_AC_MASK, &fy);
        if (!hit || fy - y > ACR_GEN1_STAGE_GROUNDED || fy < y - 1) {
            if (!spec || !spec->routes) { ++*dormant; return -1; }
            /* Route missions need their imported defenders too: small floor
             * discrepancies are projected, larger ones are reported. */
            if (hit && fy-y>=-250 && fy-y<=250) y=fy;
            else SDL_Log("route mission %02d: retaining record %d at imported height (floor probe %d, delta %d)",map,o->record,hit,fy-y);
        }
    }
    n.active = !n.wait;      /* waiting ones join when the script says */
    n.team = (uint8_t)(map >= 0 ? acr_gen1_mission_team(map, o->record) : 1);
    n.x = x * 64; n.y = y * 64; n.z = z * 64;
    n.yaw = (uint16_t)((int)(o->yaw * (4096.0f / 6.2831853f) + 0.5f) & 4095);
    n.ap = n.ap_max = o->ap > 0 ? o->ap : 1;
    n.attack = (uint16_t)(o->attack > 0 ? o->attack : 0);
    n.energy_n = (int8_t)o->energy_n;
    n.brain = (uint8_t)(walker ? ACR_GEN1_BRAIN_MT : n.attack ? ACR_GEN1_BRAIN_TURRET : ACR_GEN1_BRAIN_NONE);
    n.type = (uint8_t)(o->handler > 0 ? o->handler : 0);
    n.section = (int16_t)o->section;
    n.pflags = (uint16_t)o->flags;
    n.impact = (uint8_t)(o->impact > 255 ? 255 : o->impact > 0 ? o->impact : 0);
    n.arg = (uint16_t)o->arg;
    n.arg2 = (uint16_t)o->arg2;
    n.attack2 = (uint16_t)o->attack2;
    n.impact2 = (uint8_t)o->impact2;
    if (spec && (spec->foe_damage || spec->foe_impact) && n.team) {   /* our own missions' tone-down */
        n.attack = (uint16_t)foe_scale(n.attack, spec->foe_damage);
        n.attack2 = (uint16_t)foe_scale(n.attack2, spec->foe_damage);
        n.impact = (uint8_t)foe_scale(n.impact, spec->foe_impact);
        n.impact2 = (uint8_t)foe_scale(n.impact2, spec->foe_impact);
    }
    /* MTs walk by their motion set; an enemy AC times its crouch by it (acr_gen1_battle.c, enemy-ac);
     * our enemy AI picks every unit's walks from it (acr_gen1_battle.c ours_pick_anims). */
    if ((n.brain == ACR_GEN1_BRAIN_MT || skind == ACR_GEN1_KIND_ENEMY_AC || spec_ours_ai()) && o->handler > 0)
        n.motion = unit_motion(u, import_dir, motion_map, o->handler);
    /* its roster row (our enemy AI): the map and type its disc placed it with */
    n.src_map = (uint8_t)(motion_map >= 0 && motion_map < 256 ? motion_map : 0);
    n.src_type = (uint8_t)(o->handler > 0 && o->handler < 256 ? o->handler : 0);
    n.anims = (uint8_t)(anims > 255 ? 255 : anims);
    o->unit = acr_gen1_battle_add_unit(b, &n);
    return o->unit;
}

/* ---- mission specs ---- */

static acr_gen1_mspec g_spec;
/* The map's enemy-AC records (stages/MM/enemy-acs.toml, imports from
 * 2026-12-03 on), which the battle's enemy-ac units play. */
static acr_gen1_eac g_eac[ACR_GEN1_EAC_MAX];

/* Each record weapon as the player weapon it fires (acr_gen1_eac_shot_weapon)
 * and that part's shot look, record r's slot k at [r x 3 + k]. */
static acr_gen1_weapon g_eac_w[ACR_GEN1_EAC_MAX * ACR_GEN1_EAC_WEAPONS];
static fx_look g_eac_look[ACR_GEN1_EAC_MAX * ACR_GEN1_EAC_WEAPONS];

/* One map's enemy-AC records into g_eac from `at` on; their types + type_add. */
static int read_enemy_acs(const char *import_dir, int map, int at, int type_add) {
    char path[1100];
    SDL_snprintf(path, sizeof path, "%s/stages/%02d/enemy-acs.toml", import_dir, map);
    size_t len = 0;
    char *t = SDL_LoadFile(path, &len);
    if (!t || at >= ACR_GEN1_EAC_MAX) { SDL_free(t); return 0; }
    const int n = acr_gen1_eac_parse(t, len, g_eac + at, ACR_GEN1_EAC_MAX - at);
    SDL_free(t);
    for (int r = 0; r < n; ++r) g_eac[at + r].type = (uint8_t)(g_eac[at + r].type + type_add);
    return n > 0 ? n : 0;
}

/* The mission map's enemy-AC records, then (our own missions) those of the
 * map its added units come from, as types 100 + theirs (acr_gen1_custom.h). */
static void load_enemy_acs(const char *import_dir, int map, acr_gen1_battle *b, const acr_gen1_mspec *spec, int add_from,
                           int add_from2) {
    b->eac = NULL;
    b->eacs = 0;
    b->eac_w = NULL;
    fx_set_eac_looks(NULL, 0);
    int n = read_enemy_acs(import_dir, map, 0, 0);
    if (add_from >= 0) n += read_enemy_acs(import_dir, add_from, n, ACR_GEN1_CUSTOM_ADD_TYPE);
    if (add_from2 >= 0) n += read_enemy_acs(import_dir, add_from2, n, ACR_GEN1_CUSTOM_ADD_TYPE2);
    if (n <= 0) return;
    for (int r = 0; spec && r < n; ++r) g_eac[r].blade_attack = (uint16_t)foe_scale(g_eac[r].blade_attack, spec->foe_damage);
    b->eac = g_eac;
    b->eacs = (uint8_t)n;
    /* The weapons: each from the player part the import names. One whose
     * part isn't there (an import from before chat 4k, or a shot no player
     * part fires) holds its fire. */
    int armed = 0, missing = 0;
    SDL_memset(g_eac_w, 0, sizeof g_eac_w);
    SDL_memset(g_eac_look, 0, sizeof g_eac_look);
    for (int r = 0; r < n; ++r)
        for (int k = 0; k < g_eac[r].weapons && k < ACR_GEN1_EAC_WEAPONS; ++k) {
            const acr_gen1_eac_weapon *rw = &g_eac[r].weapon[k];
            acr_gen1_weapon part;
            fx_look *lk = &g_eac_look[r * ACR_GEN1_EAC_WEAPONS + k];
            lk->family = FX_FAM_NONE;
            if (!rw->part[0] || !demo_part_weapon(import_dir, rw->part, rw->part_index, &part, lk)) {
                lk->family = FX_FAM_NONE;
                ++missing;
                continue;
            }
            acr_gen1_eac_shot_weapon(rw, &part, &g_eac_w[r * ACR_GEN1_EAC_WEAPONS + k]);
            if (spec) {   /* our own missions can tone the enemies down (acr_gen1_custom.h) */
                acr_gen1_weapon *sw = &g_eac_w[r * ACR_GEN1_EAC_WEAPONS + k];
                sw->attack = (uint16_t)foe_scale(sw->attack, spec->foe_damage);
                sw->impact = (uint8_t)foe_scale(sw->impact, spec->foe_impact);
            }
            ++armed;
        }
    if (armed) {
        b->eac_w = g_eac_w;
        fx_set_eac_looks(g_eac_look, n * ACR_GEN1_EAC_WEAPONS);
    }
    SDL_Log("mission %02d: %d enemy-AC record(s), %d weapon(s) armed%s", map, n, armed,
            missing ? ", some without their player part (they hold their fire: re-import your disc)" : "");
}
static acr_gen1_sections g_sections;
static int g_spec_on;

const acr_gen1_mspec *demo_units_spec(void) { return g_spec_on ? &g_spec : NULL; }

/* Map `map`'s spec, if it is to be played (see the header). */
static char g_custom_id[ACR_GEN1_MISSION_ID];
void demo_units_use_custom(const char *id) { SDL_strlcpy(g_custom_id, id ? id : "", sizeof g_custom_id); }

static const acr_gen1_mspec *spec_for(const char *import_dir, int map) {
    g_spec_on = 0;
    g_custom_on = 0;
    const char *how = SDL_getenv("ACR_MISSION_SPECS");
    /* Master of Arena's maps; Project Phantasma's only for our mission files */
    if (map < 0 || (map >= 20 && !(g_custom_id[0] && acr_gen1_custom_find(g_custom_id, &g_custom) && g_custom.map == map)))
        return NULL;
    char err[128];
    /* One of our own mission files (acr_gen1_custom.h): its spec, whatever
     * ACR_MISSION_SPECS says (it has no other rules to fall back on). */
    if (g_custom_id[0] && acr_gen1_custom_find(g_custom_id, &g_custom) && g_custom.map == map) {
        if (!acr_gen1_custom_builtin_spec(&g_custom, &g_spec, err, sizeof err)) {
            SDL_Log("mission %s: its mission file didn't make a spec (%s)", g_custom.id, err);
            return NULL;
        }
        g_custom_on = 1;
        SDL_Log("mission %s \"%s\": our own mission on map %02d, layout %s", g_custom.id, g_custom.name, map, g_custom.layout);
    } else {
        if (how && !SDL_strcmp(how, "off")) return NULL;
        size_t len = 0;
        const char *text = acr_gen1_mspec_builtin("moa", map, &len);
        if (!text) return NULL;
        if (!acr_gen1_mspec_parse(text, len, &g_spec, err, sizeof err)) {
            SDL_Log("mission %02d: its spec didn't read (%s); the map's own rules play", map, err);
            return NULL;
        }
        /* Keep the pre-M91BA comparison set selectable after hook review. */
        if (how && !SDL_strcmp(how, "original13") &&
            (map == 3 || map == 5 || map == 6 || map == 7 || map == 13 || map == 16 || map == 19)) return NULL;
        if (!g_spec.full && how && !SDL_strcmp(how, "full")) return NULL;
    }
    char path[1100];
    SDL_snprintf(path, sizeof path, "%s/stages/%02d/sections.txt", import_dir, map);
    char *t = load_text(path);
    const int n = t ? acr_gen1_sections_parse(t, &g_sections) : 0;
    SDL_free(t);
    if (!n) {
        SDL_memset(&g_sections, 0, sizeof g_sections);
        SDL_Log("mission %02d: no map sections in the import (re-import your disc): every unit appears at the start", map);
    }
    SDL_Log("mission %02d \"%s\": played from its spec (%s), %d events, %d sections", map, g_spec.name,
            g_spec.full ? "full" : "outline", g_spec.events, n);
    for (int k = 0; k < g_spec.notes; ++k) SDL_Log("mission %02d spec: not played yet: %s", map, g_spec.note[k]);
    /* How long each radio line stays (radio-ticks-moa.txt, chat 4f); without
     * it every line gets the stand-in. */
    static uint16_t line_ticks[ACR_GEN1_MSPEC_LINES];
    SDL_memset(line_ticks, 0, sizeof line_ticks);
    SDL_snprintf(path, sizeof path, "%s/missions/radio-ticks-moa.txt", import_dir);
    char *lt = load_text(path);
    int lines = 0;
    for (const char *p = lt; p && *p; p = *line_end(p) ? line_end(p) + 1 : line_end(p)) {
        if (*p < '0' || *p > '9') continue;
        const int k = SDL_atoi(p);
        const char *v = p;
        while (*v >= '0' && *v <= '9') ++v;
        const int ticks = SDL_atoi(v);
        if (k >= 0 && k < ACR_GEN1_MSPEC_LINES && ticks > 0 && ticks < 65536) { line_ticks[k] = (uint16_t)ticks; ++lines; }
    }
    SDL_free(lt);
    g_spec.line_ticks = lines ? line_ticks : NULL;
    if (!lines) SDL_Log("mission %02d: no radio-ticks-moa.txt (re-import your disc): radio lines stay about 3 seconds", map);
    g_spec_on = 1;
    return &g_spec;
}

/* The radio lines, read once per import. */
static char *g_radio_text;
static char g_radio_dir[1100];
static char g_radio_line[200];

const char *demo_units_radio(const char *import_dir, int n) {
    if (!g_radio_text || SDL_strcmp(g_radio_dir, import_dir)) {
        SDL_free(g_radio_text);
        char path[1200];
        SDL_snprintf(path, sizeof path, "%s/missions/radio-moa.txt", import_dir);
        g_radio_text = load_text(path);
        SDL_strlcpy(g_radio_dir, import_dir, sizeof g_radio_dir);
    }
    if (!g_radio_text || n < 0) return NULL;
    for (const char *p = g_radio_text; *p; ) {
        const char *e = line_end(p);
        if (*p != '#' && SDL_atoi(p) == n && *p >= '0' && *p <= '9') {
            while (p < e && *p != ' ') ++p;
            while (p < e && *p == ' ') ++p;
            /* The game's markup: a first word of control codes (M4N0X6 ...),
             * C01 / C02 colour codes, '|' line breaks. */
            if (p < e && *p == 'M') { while (p < e && *p != ' ') ++p; while (p < e && *p == ' ') ++p; }
            size_t o = 0;
            for (; p < e && o + 1 < sizeof g_radio_line; ++p) {
                if (*p == 'C' && p + 2 < e && p[1] == '0' && p[2] >= '0' && p[2] <= '9') { p += 2; continue; }
                if (*p == '|') { if (o && g_radio_line[o - 1] != ' ') g_radio_line[o++] = ' '; continue; }
                if (*p == ' ' && o && g_radio_line[o - 1] == ' ') continue;
                g_radio_line[o++] = *p;
            }
            g_radio_line[o] = 0;
            return g_radio_line;
        }
        p = *e ? e + 1 : e;
    }
    return NULL;
}

/* Our own missions' borrowed units (acr_gen1_custom.h "add"): each a
 * placement of map add_from, put at its spot, joined as placement 50 + i of
 * type 100 + its own type (its kind and enemy-AC record are under that). */
static demo_units g_added = { .map = -1 }, g_added2 = { .map = -1 };

/* The adds of one source (0: add_from, 1: add_from2, `add2` lines). */
static void join_added_from(const char *import_dir, acr_gen1_battle *b, const acr_gen1_stage *stage, int which) {
    demo_units *u = which ? &g_added2 : &g_added;
    const int from = which ? g_custom.add_from2 : g_custom.add_from;
    const int type_add = which ? ACR_GEN1_CUSTOM_ADD_TYPE2 : ACR_GEN1_CUSTOM_ADD_TYPE;
    int any = 0;
    for (int k = 0; k < g_custom.adds; ++k) any |= g_custom.add[k].src == which;
    if (!any || from < 0) return;
    /* The map's own placements, kept aside: u->object[] is overwritten below. */
    static demo_unit_object src_[2][DEMO_UNIT_OBJECTS];
    static int srcs_[2];
    demo_unit_object *src = src_[which];
    if (u->map != DEMO_UNITS_BORROWED + from || u->mirror != acr_gen1_world_mirror) {
        demo_units_free(u);
        demo_units_load(import_dir, from, u);
        u->map = DEMO_UNITS_BORROWED + from;
        srcs_[which] = u->objects;
        SDL_memcpy(src, u->object, sizeof(demo_unit_object) * (size_t)srcs_[which]);
    }
    const int srcs = srcs_[which];
    int joined = 0, dormant = 0;
    u->objects = 0;
    for (int k = 0; k < g_custom.adds && u->objects < DEMO_UNIT_OBJECTS; ++k) {
        if (g_custom.add[k].src != which) continue;
        const demo_unit_object *from_o = NULL;
        for (int i = 0; i < srcs && !from_o; ++i) if (src[i].record == g_custom.add[k].record) from_o = &src[i];
        if (!from_o || from_o->model < 0) {
            SDL_Log("mission %s: map %02d has no placement %d to add (re-import your disc)", g_custom.id, from,
                    g_custom.add[k].record);
            continue;
        }
        demo_unit_object *o = &u->object[u->objects++];
        *o = *from_o;
        /* objects.toml's x and facing, so mirrored with MAP SIDE on (the standard) as
         * the map's own placements are (2026-12-08: they weren't, so every add stood
         * at the mirror image of its spot, off the floor on the AC1 maps' edges) */
        o->pos[0] = (float)ACR_FX(g_custom.add[k].x);
        o->pos[1] = -(float)g_custom.add[k].y;
        o->pos[2] = (float)g_custom.add[k].z;
        o->yaw = (float)ACR_FYAW(g_custom.add[k].facing) * (6.2831853f / 4096.0f);
        o->flags = 0;   /* no "made later by the script" */
        const int ui = join_object(u, o, -1, from, import_dir, b, stage, &dormant, NULL);
        if (ui < 0) continue;
        b->unit[ui].record = (uint8_t)(ACR_GEN1_CUSTOM_ADD_FIRST + k);
        b->unit[ui].type = (uint8_t)(type_add + b->unit[ui].type);
        if (g_custom.add[k].ap > 0) b->unit[ui].ap = b->unit[ui].ap_max = g_custom.add[k].ap;   /* add's 6th number */
        ++joined;
    }
    u->drawn = u->objects;
    SDL_Log("mission %s: %d unit(s) added from map %02d, %d left out (not on a floor)", g_custom.id, joined, from, dormant);
}

/* Our mission files' `unit = ["50:3", x, y, z, facing, ap]` lines (src 2):
 * a roster unit by the map and type its disc places it with, any disc's.
 * Its model, box, AP and attack are that map's first placement of that type;
 * a walker is put on the floor under the given spot (from 3,000 above). Up to
 * UNIT_SOURCES different maps a mission. */
#define UNIT_SOURCES 4
static demo_units g_usrc[UNIT_SOURCES] = { { .map = -1 }, { .map = -1 }, { .map = -1 }, { .map = -1 } };
static demo_unit_object g_usrc_obj[UNIT_SOURCES][DEMO_UNIT_OBJECTS];
static int g_usrc_n[UNIT_SOURCES];

static void join_unit_lines(const char *import_dir, acr_gen1_battle *b, const acr_gen1_stage *stage) {
    int maps[UNIT_SOURCES], nmaps = 0;
    for (int k = 0; k < g_custom.adds; ++k) {
        if (g_custom.add[k].src != 2) continue;
        int have = 0;
        for (int i = 0; i < nmaps; ++i) have |= maps[i] == g_custom.add[k].umap;
        if (!have && nmaps < UNIT_SOURCES) maps[nmaps++] = g_custom.add[k].umap;
        else if (!have) SDL_Log("mission %s: units from more than %d maps; map %d's left out", g_custom.id, UNIT_SOURCES,
                                g_custom.add[k].umap);
    }
    for (int i = 0; i < nmaps; ++i) {
        demo_units *u = &g_usrc[i];
        const int from = maps[i];
        if (u->map != DEMO_UNITS_BORROWED + from || u->mirror != acr_gen1_world_mirror) {
            demo_units_free(u);
            demo_units_load(import_dir, from, u);
            u->map = DEMO_UNITS_BORROWED + from;
            g_usrc_n[i] = u->objects;
            SDL_memcpy(g_usrc_obj[i], u->object, sizeof(demo_unit_object) * (size_t)u->objects);
        }
        int joined = 0, dormant = 0;
        u->objects = 0;
        for (int k = 0; k < g_custom.adds && u->objects < DEMO_UNIT_OBJECTS; ++k) {
            if (g_custom.add[k].src != 2 || g_custom.add[k].umap != from) continue;
            const demo_unit_object *from_o = NULL;
            for (int j = 0; j < g_usrc_n[i] && !from_o; ++j)
                if (g_usrc_obj[i][j].handler == g_custom.add[k].utype && g_usrc_obj[i][j].model >= 0 && g_usrc_obj[i][j].ap > 0)
                    from_o = &g_usrc_obj[i][j];
            if (!from_o) {
                SDL_Log("mission %s: unit %d:%d not in the import (re-import that disc)", g_custom.id, from,
                        g_custom.add[k].utype);
                continue;
            }
            demo_unit_object *o = &u->object[u->objects++];
            *o = *from_o;
            int32_t gy = g_custom.add[k].y;
            const acr_gen1_roster_row *ro = acr_gen1_roster_find(from, g_custom.add[k].utype);
            const int air = ro && (ro->cls == ACR_GEN1_OURS_FLYER || ro->cls == ACR_GEN1_OURS_HOVER);
            if (stage && !air) {   /* on the floor under the spot */
                const int32_t pos[3] = { ACR_FX(g_custom.add[k].x), gy - 3000, g_custom.add[k].z };
                int32_t fy = 0;
                if (acr_gen1_stage_floor_probe(stage, pos, ACR_GEN1_STAGE_PROBE_HALF, 0, ACR_GEN1_STAGE_AC_MASK, &fy)) gy = fy;
            }
            o->pos[0] = (float)ACR_FX(g_custom.add[k].x);
            o->pos[1] = -(float)gy;
            o->pos[2] = (float)g_custom.add[k].z;
            o->yaw = (float)ACR_FYAW(g_custom.add[k].facing) * (6.2831853f / 4096.0f);
            o->flags = 0;
            o->record = ACR_GEN1_CUSTOM_ADD_FIRST + k;
            const int ui = join_object(u, o, -1, from, import_dir, b, stage, &dormant, NULL);
            if (ui < 0) continue;
            b->unit[ui].record = (uint8_t)(ACR_GEN1_CUSTOM_ADD_FIRST + k);
            b->unit[ui].type = ACR_GEN1_CUSTOM_UNIT_TYPE;   /* no disc kind: our enemy AI plays it */
            if (g_custom.add[k].ap > 0) b->unit[ui].ap = b->unit[ui].ap_max = g_custom.add[k].ap;
            ++joined;
        }
        u->drawn = u->objects;
        SDL_Log("mission %s: %d unit(s) of map %d, %d left out (not on a floor)", g_custom.id, joined, from, dormant);
    }
}


/* ---- AC units (`ac_unit` lines; acr_gen1_battle.c "AC units") ----
 * Each is the squad card's build with its own hand and right back weapon:
 * its model (the build's parts in the card's paint) is loaded here and
 * drawn where the battle has the unit, in the AC animation of what it is
 * doing; its AP, weapons and speeds come from the build (demo_load):
 * - AP: the build's, made a unit's (a unit takes a shot's whole attack,
 *   an AC about attack x shell factor x 2 / 3 / 64 of it), x squad_ap %;
 * - hand weapon: an energy gun, a machine gun (refire 3 ticks or less, or
 *   MG in its name) or
 *   a gun; right back weapon: missiles, or anything else as a cannon; the
 *   attack and impact are the parts', x squad_damage % (the impact
 *   too: three ACs' fire at full impact pushed a player standing still
 *   out of the area in ten seconds);
 * - walking pace and ground boost top speed: the build's. */
static demo_model g_acu_model[ACR_GEN1_CUSTOM_ACUS];
static int g_acu_parts[ACR_GEN1_CUSTOM_ACUS][SLOT_COUNT];
static uint8_t g_acu_paint[ACR_GEN1_CUSTOM_ACUS][4][3];
static int g_acu_set[ACR_GEN1_CUSTOM_ACUS] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };

static uint8_t acu_hand_kind(const acr_gen1_weapon *w) {
    if (w->kind == ACR_GEN1_BLADE) return ACR_GEN1_OWPN_NONE;
    if (w->kind == ACR_GEN1_MISSILE) return ACR_GEN1_OWPN_MISSILE;
    if (w->energy) return ACR_GEN1_OWPN_ENERGY;
    return w->interval <= 3 || SDL_strstr(w->name, "MG") ? ACR_GEN1_OWPN_MG : ACR_GEN1_OWPN_GUN;
}

static uint16_t acu_pct(int v, int pct) {
    const long r = (long)v * (pct ? pct : 100) / 100;
    return (uint16_t)(r < 1 ? 1 : r > 65535 ? 65535 : r);
}

static void join_acu_lines(const char *import_dir, acr_gen1_battle *b, const acr_gen1_stage *stage) {
    int joined = 0;
    for (int k = 0; k < g_custom.adds; ++k) {
        if (g_custom.add[k].src != ACR_GEN1_CUSTOM_ADD_ACU) continue;
        const int a = g_custom.add[k].umap;
        uint8_t p8[ACR_GEN1_SLOT_COUNT];
        acr_gen1_custom_acu_parts(&g_custom, a, p8);
        int parts[SLOT_COUNT];
        for (int s = 0; s < SLOT_COUNT; ++s) parts[s] = p8[s];
        static demo_ac d;
        char err[160];
        if (!demo_load(import_dir, parts, &d, err, sizeof err)) {
            SDL_Log("mission %s: ac_unit %s left out (%s)", g_custom.id, g_custom.acu[a].ac, err);
            continue;
        }
        /* the model, kept while the build and paint stay the same */
        uint8_t paint[4][3];
        for (int c = 0; c < 4; ++c)
            for (int j = 0; j < 3; ++j) {
                const int v = g_custom.have_paint ? g_custom.squad_paint[c * 3 + j] : 32;
                paint[c][j] = (uint8_t)(v > 63 ? 63 : v);
            }
        const int set = demo_pick_model(import_dir, parts);
        if (g_acu_set[a] != set || SDL_memcmp(g_acu_parts[a], parts, sizeof parts) ||
            SDL_memcmp(g_acu_paint[a], paint, sizeof paint)) {
            demo_model_free(&g_acu_model[a]);
            if (set >= 0) demo_model_load(import_dir, set, parts, (const uint8_t (*)[3])paint, &g_acu_model[a]);
            g_acu_set[a] = set;
            SDL_memcpy(g_acu_parts[a], parts, sizeof parts);
            SDL_memcpy(g_acu_paint[a], paint, sizeof paint);
        }
        acr_gen1_unit n;
        SDL_memset(&n, 0, sizeof n);
        int32_t x = ACR_FX(g_custom.add[k].x), y = g_custom.add[k].y, z = g_custom.add[k].z;
        if (stage) {   /* on the floor under the spot */
            const int32_t pos[3] = { x, y - 3000, z };
            int32_t fy = 0;
            if (acr_gen1_stage_floor_probe(stage, pos, ACR_GEN1_STAGE_PROBE_HALF, 0, ACR_GEN1_STAGE_AC_MASK, &fy)) y = fy;
        }
        n.x = x * 64; n.y = y * 64; n.z = z * 64;
        n.px = n.x; n.py = n.y; n.pz = n.z;
        n.yaw = (uint16_t)(ACR_FYAW(g_custom.add[k].facing) & 4095);
        n.half = 90;
        n.height = ACR_GEN1_STAGE_BOX_HEIGHT;
        n.record = (uint8_t)(ACR_GEN1_CUSTOM_ADD_FIRST + k);
        n.type = ACR_GEN1_CUSTOM_UNIT_TYPE;
        n.team = 1;
        n.active = 1;
        n.wait = ACR_GEN1_WAIT_NONE;
        const int shell = d.shell_factor ? d.shell_factor : 30;
        const int64_t ap = (int64_t)d.ap * 96 / shell * (g_custom.squad_ap ? g_custom.squad_ap : 100) / 100;
        n.ap = n.ap_max = (int32_t)(ap < 1 ? 1 : ap > 2000000 ? 2000000 : ap);
        n.energy_n = 0;
        n.brain = ACR_GEN1_BRAIN_OURS;
        n.acu = (uint8_t)(1 + a);
        n.a_tactic = g_custom.acu[a].tactic;
        n.a_group = g_custom.acu[a].group;
        const int dmg = g_custom.squad_damage;
        acr_gen1_weapon w;
        fx_look look;
        n.a_hand = n.a_back = ACR_GEN1_OWPN_NONE;
        if (p8[ACR_GEN1_SLOT_HAND] != 255 && demo_part_weapon(import_dir, "hand", p8[ACR_GEN1_SLOT_HAND], &w, &look)) {
            n.a_hand = acu_hand_kind(&w);
            n.a_hand_attack = acu_pct(w.attack, dmg);
            n.a_hand_impact = (uint8_t)(acu_pct(w.impact, dmg) > 255 ? 255 : acu_pct(w.impact, dmg));
        }
        if (p8[ACR_GEN1_SLOT_BACK_R] != 255 && demo_part_weapon(import_dir, "back", p8[ACR_GEN1_SLOT_BACK_R], &w, &look) &&
            w.kind != ACR_GEN1_BLADE) {
            n.a_back = w.kind == ACR_GEN1_MISSILE ? ACR_GEN1_OWPN_MISSILE : ACR_GEN1_OWPN_CANNON;
            n.a_back_attack = acu_pct(w.attack, dmg);
            n.a_back_impact = (uint8_t)(acu_pct(w.impact, dmg) > 255 ? 255 : acu_pct(w.impact, dmg));
        }
        const int32_t walk = acr_gen1_walk_pace(&d.def) / 64, boost = d.def.motion.boost_max / 64;
        n.a_walk = (uint8_t)(walk < 12 ? 12 : walk > 60 ? 60 : walk);
        n.a_boost = (uint8_t)(boost < n.a_walk ? n.a_walk : boost > ACR_GEN1_AXIS_STEP_MAX ? ACR_GEN1_AXIS_STEP_MAX : boost);
        const int ui = acr_gen1_battle_add_unit(b, &n);
        if (ui < 0) continue;
        acr_gen1_unit_set_acu(b, ui);
        SDL_Log("mission %s: ac_unit %s / %s (placement %d): %s, group %d, AP %d (build %d), hand %d (%d, impact %d), "
                "back %d (%d, impact %d), walk %d boost %d", g_custom.id, g_custom.acu[a].ac, g_custom.acu[a].pilot, n.record,
                acr_gen1_acu_tactic_name(n.a_tactic), n.a_group, n.ap, d.ap, n.a_hand, n.a_hand_attack, n.a_hand_impact,
                n.a_back, n.a_back_attack, n.a_back_impact, n.a_walk, n.a_boost);
        ++joined;
    }
    if (joined) SDL_Log("mission %s: %d AC unit(s)", g_custom.id, joined);
}

/* The AC animation for what an AC unit is doing (a boost pose the set
 * lacks: its walk that way). */
static int acu_anim(const demo_model *m, uint8_t pose) {
    static const uint8_t k_anim[] = {
        [ACR_GEN1_ACU_POSE_STAND] = ACR_GEN1_ANIM_IDLE,          [ACR_GEN1_ACU_POSE_WALK_FWD] = ACR_GEN1_ANIM_WALK,
        [ACR_GEN1_ACU_POSE_WALK_BACK] = ACR_GEN1_ANIM_BACK,      [ACR_GEN1_ACU_POSE_WALK_LEFT] = ACR_GEN1_ANIM_STRAFE_L,
        [ACR_GEN1_ACU_POSE_WALK_RIGHT] = ACR_GEN1_ANIM_STRAFE_R, [ACR_GEN1_ACU_POSE_BOOST_FWD] = ACR_GEN1_SHOW_BOOST_FWD,
        [ACR_GEN1_ACU_POSE_BOOST_BACK] = ACR_GEN1_SHOW_BOOST_BACK, [ACR_GEN1_ACU_POSE_BOOST_LEFT] = ACR_GEN1_SHOW_BOOST_LEFT,
        [ACR_GEN1_ACU_POSE_BOOST_RIGHT] = ACR_GEN1_SHOW_BOOST_RIGHT, [ACR_GEN1_ACU_POSE_AIR] = ACR_GEN1_SHOW_AIR,
    };
    int an = pose < sizeof k_anim ? k_anim[pose] : 0;
    if (!m->anims.anim[an].frames && pose >= ACR_GEN1_ACU_POSE_BOOST_FWD && pose <= ACR_GEN1_ACU_POSE_BOOST_RIGHT)
        an = k_anim[pose - 4];
    if (!m->anims.anim[an].frames && pose == ACR_GEN1_ACU_POSE_AIR) an = ACR_GEN1_ANIM_JUMP;
    return m->anims.anim[an].frames ? an : 0;
}

static void draw_acus(const acr_gen1_battle *b, float tick, const acr_lighting *light) {
    const float frac = tick - floorf(tick);
    for (int ui = 0; b && ui < b->units; ++ui) {
        const acr_gen1_unit *un = &b->unit[ui];
        if (!un->acu || un->acu > ACR_GEN1_CUSTOM_ACUS || un->down || !un->active) continue;
        const demo_model *m = &g_acu_model[un->acu - 1];
        if (!m->ok) continue;
        const int an = acu_anim(m, un->a_pose);
        const int loop = un->a_pose != ACR_GEN1_ACU_POSE_AIR;
        acr_pose pose;
        acr_pose_play_smooth(&m->skel, &m->anims, an, loop ? loop_tick(&m->anims, an, (float)un->anim_frame + frac)
                                                           : (float)un->anim_frame + frac, loop, &pose);
        const float x = ((float)un->px + (float)(un->x - un->px) * frac) / 64.0f;
        const float y = -((float)un->py + (float)(un->y - un->py) * frac) / 64.0f;
        const float z = ((float)un->pz + (float)(un->z - un->pz) * frac) / 64.0f;
        demo_model_draw_pose(m, &pose, x, y, z, (float)un->yaw * (6.2831853f / 4096.0f), ACR_GEN1_MODEL_SCALE, light);
    }
}

static void join_added(const char *import_dir, acr_gen1_battle *b, const acr_gen1_stage *stage) {
    join_added_from(import_dir, b, stage, 0);
    join_added_from(import_dir, b, stage, 1);
    join_unit_lines(import_dir, b, stage);
    join_acu_lines(import_dir, b, stage);
}

void demo_units_draw_added(const acr_gen1_battle *b, float tick, const acr_lighting *light) {
    if (g_added.objects) demo_units_draw(&g_added, b, tick, light);
    if (g_added2.objects) demo_units_draw(&g_added2, b, tick, light);
    for (int i = 0; i < UNIT_SOURCES; ++i)
        if (g_usrc[i].map >= 0 && g_usrc[i].objects) demo_units_draw(&g_usrc[i], b, tick, light);
    draw_acus(b, tick, light);
}

int demo_units_join(demo_units *u, const char *import_dir, int map, acr_gen1_battle *b, const acr_gen1_stage *stage, int enhanced_seraph) {
    b->units = 0;
    SDL_memset(b->unit, 0, sizeof b->unit);
    for (int i = 0; i < u->objects; ++i) u->object[i].unit = -1, u->object[i].left_out = u->object[i].wrecked = 0;
    g_added.objects = g_added2.objects = 0;   /* our own missions' extras: none until they join below */
    for (int i = 0; i < UNIT_SOURCES; ++i) g_usrc[i].objects = 0;
    fx_set_wreck_points(NULL, 0);
    acr_gen1_mission_start(b, -1);
    if (!acr_gen1_mission_map_ok(map)) return 0;
    if (u->map != map || u->mirror != acr_gen1_world_mirror) {
        demo_units_free(u);
        demo_units_load(import_dir, map, u);
    }
    int dormant = 0;
    const acr_gen1_mspec *spec = spec_for(import_dir, map);   /* first: its aim markers join too */
    if (spec) load_enemy_acs(import_dir, map, b, spec, g_custom_on && g_custom.adds ? g_custom.add_from : -1,
                             g_custom_on && g_custom.adds ? g_custom.add_from2 : -1);
    else { b->eac = NULL; b->eacs = 0; }
    if (spec && map == 19 && !g_custom_on) {
        for (int i = 0; i < b->eacs; ++i) if (g_eac[i].type == 1 && !g_eac[i].second) {
            g_eac[i].seraph_motion = 1;
            if (enhanced_seraph) {
                acr_gen1_eac_seraph_enhance(&g_eac[i]);
                SDL_Log("mission 19: enhanced Seraph movement record selected");
            }
        }
    }
    for (int i = 0; i < u->objects; ++i) join_object(u, &u->object[i], map, map, import_dir, b, stage, &dormant, spec);
    if (spec && g_custom_on && g_custom.adds) join_added(import_dir, b, stage);
    {   /* the wrecks' smoke and sparks (our own missions' "wrecked") */
        float pts[DEMO_UNIT_WRECKS][4];
        int np = 0;
        for (int i = 0; i < u->objects && np < DEMO_UNIT_WRECKS; ++i)
            if (u->object[i].wrecked) {
                const demo_unit_object *o = &u->object[i];
                const float h = o->height > 0 ? (float)o->height : 200.0f;   /* puffs from the top, sized to it */
                pts[np][0] = o->pos[0]; pts[np][1] = o->pos[1] + h * 0.8f; pts[np][2] = o->pos[2]; pts[np][3] = h;
                ++np;
            }
        fx_set_wreck_points((const float (*)[4])pts, np);
        if (np) SDL_Log("mission: %d wreck(s) smoking", np);
    }
    if (spec) acr_gen1_mission_start_spec(b, map, spec, g_sections.count ? &g_sections : NULL);
    else acr_gen1_mission_start(b, map);
    int scripted = 0;
    for (int k = 0; k < b->units; ++k) scripted += b->unit[k].wait != 0;
    SDL_Log("mission map %02d: %d units, %d waiting for the script%s, %d left out (not on a floor)", map,
            b->units, scripted, b->mission.map ? "" : " (no script)", dormant);
    return b->units;
}

int demo_units_borrow(demo_units *u, const char *import_dir, int from_map, int record, const acr_gen1_mission_spot *spots,
                      int n, acr_gen1_battle *b, const acr_gen1_stage *stage) {
    if (u->map != DEMO_UNITS_BORROWED + from_map || u->mirror != acr_gen1_world_mirror) {
        demo_units_free(u);
        demo_units_load(import_dir, from_map, u);
        u->map = DEMO_UNITS_BORROWED + from_map;
    }
    demo_unit_object src;
    int found = 0;
    for (int i = 0; i < u->objects && !found; ++i)
        if (u->object[i].record == record) { src = u->object[i]; found = 1; }
    if (!found || src.model < 0) {
        SDL_Log("mission units: map %02d has no record %d to borrow (re-import your disc)", from_map, record);
        u->objects = 0;
        return 0;
    }
    if (n > DEMO_UNIT_OBJECTS) n = DEMO_UNIT_OBJECTS;
    u->objects = n;
    u->drawn = n;
    int dormant = 0, joined = 0;
    for (int k = 0; k < n; ++k) {
        demo_unit_object *o = &u->object[k];
        *o = src;
        o->pos[0] = (float)spots[k].x;
        o->pos[1] = -(float)spots[k].y;
        o->pos[2] = (float)spots[k].z;
        o->yaw = (float)(spots[k].facing & 4095) * (6.2831853f / 4096.0f);
        joined += join_object(u, o, -1, from_map, import_dir, b, stage, &dormant, NULL) >= 0;
    }
    SDL_Log("mission units: %d of map %02d's record %d (unit %s) joined, %d left out (not on a floor)", joined, from_map,
            record, u->model[src.model].id, dormant);
    return joined;
}
