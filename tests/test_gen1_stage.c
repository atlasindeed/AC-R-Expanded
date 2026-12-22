/* Arena stages: floors, steps, walls, ceilings and shots, on a small made-up
 * stage. With ACR_STAGE_DIR set to an import's stages folder it also checks
 * Green Silo (stage 27) from the user's own disc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "acr_gen1_ai.h"
#include "acr_gen1_battle.h"
#include "acr_gen1_stage.h"
#include "acr_gen1_navgraph.h"
#include "acr_gen1_nav.h"
#include "../src/platform/sdl3/chase_camera.h"

static int failures;
#define EXPECT(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

#include "stage_fight.h"

static void quad(acr_gen1_stage *s, int32_t a0, int32_t a1, int32_t a2, int32_t b0, int32_t b1, int32_t b2,
                 int32_t c0, int32_t c1, int32_t c2, int32_t d0, int32_t d1, int32_t d2) {
    const int32_t v[4][3] = { { a0, a1, a2 }, { b0, b1, b2 }, { c0, c1, c2 }, { d0, d1, d2 } };
    EXPECT(acr_gen1_stage_add(s, v, 4));
}

static char *read_text(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *t = malloc((size_t)n + 1);
    if (t && fread(t, 1, (size_t)n, f) != (size_t)n) { free(t); t = NULL; }
    if (t) t[n] = 0;
    fclose(f);
    return t;
}

/* A polygon line for a made-up collision.txt (game axes, model units):
 * corners in strip order (outline 0-1-3-2), the flags worked out as the
 * game's (main axis, which corners are the box's min / max). */
static void gpoly(char *out, size_t n, const int32_t (*v)[3], const int idx[4], int nx, int ny, int nz, long d,
                  int inside, int cls) {
    const int ax = abs(nx) >= abs(ny) && abs(nx) >= abs(nz) ? 0 : abs(ny) >= abs(nz) ? 1 : 2;
    unsigned flags = 1u | (unsigned)ax << 2;
    for (int k = 0; k < 3; ++k) {
        int lo = 0, hi = 0;
        for (int j = 1; j < 4; ++j) {
            if (v[idx[j]][k] < v[idx[lo]][k]) lo = j;
            if (v[idx[j]][k] > v[idx[hi]][k]) hi = j;
        }
        flags |= (unsigned)lo << (4 + 2 * k) | (unsigned)hi << (10 + 2 * k);
    }
    snprintf(out, n, "p %u %d %d %d %ld %d %d %d %d\n", flags, nx, ny, nz, d, idx[0] * 8 + (inside ? 1 : 0),
             idx[1] * 8 + cls, idx[2] * 8, idx[3] * 8);
}

/* The collision table owns nested allocations and optional spatial
 * indices. A rejected reload must preserve them for later queries. */
static void reject_reload(acr_gen1_stage *stage, const char *text) {
    acr_gen1_stage before;
    memcpy(&before, stage, sizeof before);
    EXPECT(!acr_gen1_stage_parse_game(NULL, stage));
    EXPECT(!acr_gen1_stage_parse_game(text, stage));
    EXPECT(!acr_gen1_stage_parse_game("area invalid", stage));
    EXPECT(!memcmp(&before, stage, sizeof before));
}

static void test_chase_clearance(void) {
    acr_gen1_stage st = {0};
    const float pivot[] = {0,186,0}, ideal[] = {-325,226,0};
    float eye[] = {-325,226,0};
    EXPECT(!cam_chase_clearance(&st,pivot,1,0,325,ideal,eye));
    EXPECT(!memcmp(eye,ideal,sizeof eye));
    /* Intentional steep aim already puts the eye closer. */
    float steep[] = {-96,100,0};
    EXPECT(!cam_chase_clearance(&st,pivot,1,0,96,steep,steep));
    EXPECT(steep[0]==-96 && steep[1]==100);
    /* The eased eye crossed the AC. Its proper destination is clear. */
    eye[0] = -12;
    EXPECT(cam_chase_clearance(&st,pivot,1,0,325,ideal,eye));
    EXPECT(!memcmp(eye,ideal,sizeof eye));
    /* A low barrier allows a higher view. */
    quad(&st,-90,0,-500,-90,-250,-500,-90,-250,500,-90,0,500);
    const float crowded[] = {-30,195,0};
    memcpy(eye,crowded,sizeof eye);
    EXPECT(cam_chase_clearance(&st,pivot,1,0,325,crowded,eye));
    EXPECT(eye[0]<=-150 && eye[1]>250 && cam_clear(&st,pivot,eye)==1024);
    /* A ceiling prevents that escape even if the normal points away. */
    quad(&st,-500,-258,-500,500,-258,-500,500,-258,500,-500,-258,500);
    memcpy(eye,crowded,sizeof eye);
    EXPECT(!cam_chase_clearance(&st,pivot,1,0,325,crowded,eye));
    EXPECT(!memcmp(eye,crowded,sizeof eye));
    acr_gen1_stage_free(&st);
}

/* Recheck the same crater pose in both handedness modes, with the
 * impact replacements in view. No script outcomes are involved. */
static void test_crater_camera(const char *obj, const char *collision) {
    const int saved = acr_gen1_world_mirror;
    const int sections[] = {5,20,30,51,60,61,70,75};
    const int32_t hidden[] = {0,30000,0};
    for (int mirror=0; mirror<2; ++mirror) {
        acr_gen1_world_mirror=mirror;
        acr_gen1_stage st={0};
        const int ok=acr_gen1_stage_parse(obj,&st) && acr_gen1_stage_parse_game(collision,&st);
        EXPECT(ok && st.areas>=154);
        if (ok && st.areas>=154) {
            for (unsigned i=0;i<sizeof sections/sizeof *sections;++i)
                acr_gen1_stage_place_area(&st,sections[i],hidden);
            const float p[]={ACR_GX(-2830.28f),-196,-1033.77f};
            const float fx=ACR_GX(0.997495f), fz=0.070737f;
            float e[]={p[0]-fx*324.49f,p[1]+46.78f,p[2]-fz*324.49f};
            float blocked[3];
            memcpy(blocked, e, sizeof blocked);
            cam_clip(&st, p, blocked);
            const float old=(p[0]-blocked[0])*fx+(p[2]-blocked[2])*fz;
            EXPECT(old<60);
            cam_chase_destination(&st, p, fx, fz, 324.49f, e);
            const float rear=(p[0]-e[0])*fx+(p[2]-e[2])*fz;
            EXPECT(rear>=150 && cam_clear(&st,p,e)==1024);
            float resting[3];
            memcpy(resting, e, sizeof resting);
            for (int frame=0; frame<120; ++frame) {
                for (int c=0; c<3; ++c) resting[c]+=(e[c]-resting[c])*0.115f;
                cam_clip_eased(&st, p, resting);
                EXPECT(!cam_chase_clearance(&st, p, fx, fz, 324.49f, e, resting));
            }
            EXPECT(!memcmp(resting, e, sizeof resting));
            printf("crater camera mirror %d: rear clearance %.1f to %.1f, sight line %d\n",
                   mirror,(double)old,(double)rear,cam_clear(&st,p,e));
        }
        acr_gen1_stage_free(&st);
    }
    acr_gen1_world_mirror=saved;
}

int main(void) {
    test_chase_clearance();
    /* These fixtures are in the old engine x (= -(game x)); the world mirror
     * fix (acr_gen1_stage.h) is checked on its own below / in test_gen1_stage. */
    acr_gen1_world_mirror = 0;
    /* The made-up stage (y down): a floor at 0 from -5000 to 5000; a step
     * 60 high from x 1000 to 2000; a wall at x = 3000; a ceiling 1,500 up
     * over x < -2000. */
    acr_gen1_stage st;
    memset(&st, 0, sizeof st);
    quad(&st, -5000, 0, -5000, 5000, 0, -5000, 5000, 0, 5000, -5000, 0, 5000);
    quad(&st, 1000, -60, -5000, 2000, -60, -5000, 2000, -60, 5000, 1000, -60, 5000);
    quad(&st, 1000, 0, -5000, 1000, -60, -5000, 1000, -60, 5000, 1000, 0, 5000);   /* step's face */
    quad(&st, 3000, 0, -5000, 3000, -3000, -5000, 3000, -3000, 5000, 3000, 0, 5000);
    quad(&st, -5000, -1500, -5000, -2000, -1500, -5000, -2000, -1500, 5000, -5000, -1500, 5000);
    EXPECT(st.polys == 5);
    EXPECT(st.poly[0].flat && st.poly[1].flat && !st.poly[2].flat && !st.poly[3].flat && st.poly[4].flat);

    int32_t y = 1;
    EXPECT(acr_gen1_stage_floor(&st, 0, 0, -120, &y) && y == 0);
    EXPECT(acr_gen1_stage_floor(&st, 1500, 0, -120, &y) && y == -60);   /* on the step */
    EXPECT(acr_gen1_stage_floor(&st, 1500, 0, -50, &y) && y == 0);       /* from under it */
    EXPECT(!acr_gen1_stage_floor(&st, 9000, 0, -120, &y));               /* off the stage */
    EXPECT(acr_gen1_stage_ceiling(&st, -3000, 0, -300, &y) && y == -1500);
    EXPECT(!acr_gen1_stage_ceiling(&st, 0, 0, -300, &y));

    /* A body against the wall is pushed back to 75 short of it. */
    int32_t x = 2980, z = 0;
    EXPECT(acr_gen1_stage_push(&st, &x, &z, 0, 212, 75, 120));
    EXPECT(x >= 2920 && x <= 2926 && z == 0);
    x = 2000; z = 0;
    EXPECT(!acr_gen1_stage_push(&st, &x, &z, 0, 212, 75, 120) && x == 2000);

    /* Shots: stopped by the wall at x = 3000, a quarter of the way to 7000
     * from 2000 (out of 1024ths). */
    {
        const int32_t a[3] = { 2000, -500, 0 }, b[3] = { 6000, -500, 0 };
        int32_t t = -1;
        EXPECT(acr_gen1_stage_segment(&st, a, b, &t) && t >= 254 && t <= 258);
        const int32_t c[3] = { -1000, -500, 0 }, d[3] = { 2500, -500, 0 };
        EXPECT(!acr_gen1_stage_segment(&st, c, d, &t));
    }

    /* An AC walking toward +x: up the step, then stopped by the wall. */
    {
        acr_gen1_ac_def def = make_def(&st);
        acr_gen1_ac ac;
        acr_gen1_ac_spawn(&ac, &def, 0, 0, 1024);      /* facing +x */
        const acr_gen1_input fwd = { 1, 0, 0, 0, 0, 0, 0 };
        int on_step = 0;
        for (int t = 0; t < 400; ++t) {
            acr_gen1_ac_step(&ac, &def, fwd);
            if (ac.x / 64 > 1100 && ac.x / 64 < 1900 && ac.y == -60 * 64) on_step = 1;
        }
        EXPECT(on_step);
        EXPECT(ac.x / 64 >= 2900 && ac.x / 64 <= 2926);
        EXPECT(ac.state == ACR_GEN1_GROUND && ac.y == 0);
        /* Turn round and walk back off the step: down again to the floor. */
        acr_gen1_ac_set_yaw(&ac, 3072);
        for (int t = 0; t < 200; ++t) acr_gen1_ac_step(&ac, &def, fwd);
        EXPECT(ac.x / 64 < 1000 && ac.y == 0);
    }

    /* Rising under the ceiling stops with the head at it; the fall lands on the floor. */
    {
        acr_gen1_ac_def def = make_def(&st);
        acr_gen1_ac ac;
        acr_gen1_ac_spawn(&ac, &def, -3000 * 64, 0, 0);
        const acr_gen1_input up = { 0, 0, 0, 1, 0, 0, 0 }, none = { 0, 0, 0, 0, 0, 0, 0 };
        int32_t top = 0;
        for (int t = 0; t < 120; ++t) {
            acr_gen1_ac_step(&ac, &def, up);
            if (ac.y < top) top = ac.y;
        }
        EXPECT(top / 64 >= -1500 + 212 - 1 && top / 64 <= -1500 + 212 + 1);
        for (int t = 0; t < 200; ++t) acr_gen1_ac_step(&ac, &def, none);
        EXPECT(ac.y == 0 && ac.state != ACR_GEN1_AIR);
    }

    /* Off the edge of the stage the AC falls (no floor). */
    {
        acr_gen1_ac_def def = make_def(&st);
        acr_gen1_ac ac;
        acr_gen1_ac_spawn(&ac, &def, -4900 * 64, 0, 3072);      /* facing -x */
        const acr_gen1_input fwd = { 1, 0, 0, 0, 0, 0, 0 };
        for (int t = 0; t < 200; ++t) acr_gen1_ac_step(&ac, &def, fwd);
        EXPECT(ac.state == ACR_GEN1_AIR && ac.y > 0);
    }

    /* A rifle shot at an AC behind the wall stops at the wall. */
    {
        static acr_gen1_battle b;
        memset(&b, 0, sizeof b);
        static acr_gen1_ac_def def;
        def = make_def(&st);
        b.stage = &st;
        b.step_ms = 45;
        for (int i = 0; i < 2; ++i) {
            acr_gen1_fighter *f = &b.f[i];
            f->def = &def;
            f->intercept_shot = -1;
            f->ap = f->ap_max = 8000;
            f->shell_factor = 27; f->energy_factor = 32;
        }
        acr_gen1_ac_spawn(&b.f[0].ac, &def, 2300 * 64, 0, 1024);   /* facing the wall */
        acr_gen1_ac_spawn(&b.f[1].ac, &def, 4500 * 64, 0, 3072);   /* behind it */
        acr_gen1_weapon *w = &b.f[0].weapon[0];
        memset(w, 0, sizeof *w);
        w->kind = ACR_GEN1_GUN; w->attack = 218; w->ammo = 200; w->range = 6100;
        w->interval = 5; w->speed = 700; w->shots = 1;
        b.f[0].weapons = 1; b.f[0].ammo[0] = 200;
        const acr_gen1_input none[2] = { { 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 } };
        const acr_gen1_actions fire[2] = { { 1, 0, 0, 0 }, { 0, 0, 0, 0 } }, idle[2] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };
        const uint16_t ammo = b.f[0].ammo[0];
        acr_gen1_battle_step(&b, none, fire);
        EXPECT(b.f[0].ammo[0] == ammo - 1);
        for (int t = 0; t < 10; ++t) acr_gen1_battle_step(&b, none, idle);
        int alive = 0;
        for (int k = 0; k < ACR_GEN1_MAX_SHOTS; ++k) alive += b.shot[k].active;
        EXPECT(alive == 0 && b.f[1].ap == 8000);
        /* The fight notes what stopped it, for the effects: the wall, at a
         * point between the two ACs (they used to guess, and drew a hit on
         * an AC standing just behind the wall). */
        const acr_gen1_shot_end *e = acr_gen1_battle_shot_end(&b, b.shot_serial);
        EXPECT(e && e->kind == ACR_GEN1_END_WALL && e->x > 2300 * 64 && e->x < 4500 * 64);
        const int32_t wall_x = e ? e->x / 64 : 3000;
        /* An AC right behind the wall, inside the shot's last step: still
         * the wall, and no damage. */
        acr_gen1_ac_spawn(&b.f[1].ac, &def, (wall_x + 150) * 64, 0, 3072);
        b.f[0].cooldown = 0; b.f[0].hold_left = 0;
        acr_gen1_battle_step(&b, none, fire);
        for (int t = 0; t < 10; ++t) acr_gen1_battle_step(&b, none, idle);
        e = acr_gen1_battle_shot_end(&b, b.shot_serial);
        EXPECT(e && e->kind == ACR_GEN1_END_WALL && b.f[1].ap == 8000);
        /* Without the wall in the way it hits, and the note names the AC. */
        acr_gen1_ac_spawn(&b.f[1].ac, &def, 2800 * 64, 0, 3072);
        b.f[0].cooldown = 0; b.f[0].hold_left = 0;
        acr_gen1_battle_step(&b, none, fire);
        for (int t = 0; t < 10; ++t) acr_gen1_battle_step(&b, none, idle);
        EXPECT(b.f[1].ap < 8000);
        e = acr_gen1_battle_shot_end(&b, b.shot_serial);
        EXPECT(e && e->kind == ACR_GEN1_END_HIT && e->on == 1);
        EXPECT(!acr_gen1_battle_shot_end(&b, 0) && !acr_gen1_battle_shot_end(&b, b.shot_serial + 1));
    }

    /* The OBJ reader (y up in the file). */
    {
        acr_gen1_stage p;
        EXPECT(acr_gen1_stage_parse("v -10 5.5 -10\nv 10 5.5 -10\nv 10 5.5 10\nv -10 5.5 10\nf 1 2 3 4\n", &p));
        EXPECT(p.polys == 1 && p.poly[0].v[0][1] == -6 && p.poly[0].flat);
        acr_gen1_stage_free(&p);
    }


    /* The game's own rules on a made-up stage (game axes: x is mirrored in
     * the engine). A floor at y 0 out to 2,000; a wall at game x 1,000
     * (engine x -1,000); a wall of a class ACs pass through at game x
     * -1,000; a lower floor at y 800 from z 2,000 to 7,500. */
    {
        static const int32_t v[16][3] = {
            { -8000, 0, -8000 }, { 8000, 0, -8000 }, { -8000, 0, 8000 }, { 8000, 0, 8000 },
            { 4000, -4000, -8000 }, { 4000, -4000, 8000 }, { 4000, 0, -8000 }, { 4000, 0, 8000 },
            { -4000, -4000, -8000 }, { -4000, -4000, 8000 }, { -4000, 0, -8000 }, { -4000, 0, 8000 },
            { -8000, 3200, 8000 }, { 8000, 3200, 8000 }, { -8000, 3200, 30000 }, { 8000, 3200, 30000 },
        };
        static char text[4096];
        int o = snprintf(text, sizeof text, "area -3000 -2000 -3000 3000 1000 11000 0 0 0 0 7\nmodel 7 16 4\n");
        for (int i = 0; i < 16; ++i) o += snprintf(text + o, sizeof text - (size_t)o, "v %d %d %d\n", v[i][0], v[i][1], v[i][2]);
        const int floor_i[4] = { 0, 1, 2, 3 }, wall_i[4] = { 4, 5, 6, 7 }, ghost_i[4] = { 8, 9, 10, 11 },
                  low_i[4] = { 12, 13, 14, 15 };
        gpoly(text + o, sizeof text - (size_t)o, v, floor_i, 0, 4096, 0, 0, 1, 0); o += (int)strlen(text + o);
        gpoly(text + o, sizeof text - (size_t)o, v, wall_i, 4096, 0, 0, -4000L * 4096, 1, 0); o += (int)strlen(text + o);
        gpoly(text + o, sizeof text - (size_t)o, v, ghost_i, -4096, 0, 0, -4000L * 4096, 1, 1); o += (int)strlen(text + o);
        gpoly(text + o, sizeof text - (size_t)o, v, low_i, 0, 4096, 0, -3200L * 4096, 1, 0);
        acr_gen1_stage g;
        memset(&g, 0, sizeof g);
        EXPECT(acr_gen1_stage_parse_game(text, &g));
        EXPECT(g.areas == 1 && g.gmodels == 1 && g.gmodel[0].polys == 4);
        EXPECT(!acr_gen1_stage_parse_game(text, NULL));
        reject_reload(&g, text);
        EXPECT(g.area[0].model == 0 && g.gmodel[0].polys == 4);
        /* Evolution: same original model translated well beyond the PS1 world
         * boundary. Test both mirror modes, translated floor, wall, navigation,
         * and moving area without changing the original stage's solver. */
        {
            char wide[4608];
            snprintf(wide, sizeof wide, ACR_GEN1_STAGE_WIDE_MARKER "\n"
                     "area 97000 38000 -83000 103000 41000 -69000 100000 40000 -80000 0 7\n%s",
                     strchr(text, '\n') + 1);
            acr_gen1_stage w = {0};
            EXPECT(acr_gen1_stage_parse_game(wide, &w) && w.wide_world);
            reject_reload(&w, text);
            EXPECT(w.areas == 1 && w.area[0].centre[0] == 100000 && w.area[0].centre[1] == 40000);
            for (int mirror = 0; mirror < 2; ++mirror) {
                acr_gen1_world_mirror = mirror;
                const int sign = mirror ? 1 : -1;
                const int32_t pos[3] = { sign * 100880, 40000, -80000 };
                int32_t step[3] = { sign * 30, 0, 0 }, fy = 0;
                EXPECT(acr_gen1_stage_try(&w, pos, step, 100, 212, ACR_GEN1_STAGE_AC_MASK));
                EXPECT(sign * step[0] >= 17 && sign * step[0] <= 20);
                /* M53 contact resolution must retain wide coordinates and
                 * preserve fractional tangential motion and pose history. */
                acr_gen1_ac contact={0};
                contact.x=contact.px=contact.sx=sign*100880*64;
                contact.y=contact.py=contact.sy=39999*64;
                contact.z=contact.pz=contact.sz=-80000*64;
                acr_gen1_ac_displace(&contact,&w,sign*500*64,70*64+7);
                EXPECT(sign*contact.x/64>=100897 && sign*contact.x/64<=100900);
                EXPECT(contact.y==39999*64 && contact.z==-80000*64+70*64+7);
                EXPECT(contact.x==contact.px && contact.x==contact.sx && contact.z==contact.pz && contact.z==contact.sz);
                acr_gen1_ac_displace(&contact,&w,-sign*200*64,0);
                EXPECT(sign*contact.x/64<=100700 && sign*contact.x/64>=100697);
                const int32_t q[3] = { sign * 100000, 39970, -80000 };
                EXPECT(acr_gen1_stage_floor_probe(&w, q, 37, 212, ACR_GEN1_STAGE_AC_MASK, &fy) && fy == 40000);
                static acr_gen1_navgraph graph;
                const int32_t pts[][3] = {{sign * 100000,40000,-80000},{sign * 100400,40000,-80000}};
                EXPECT(acr_gen1_navgraph_build(&graph,&w,pts,2,900));
                EXPECT(graph.node[0].supported && graph.node[1].supported && graph.cost[0][1]>0);
                int32_t discovered[16][3];
                EXPECT(acr_gen1_navgraph_discover(&w,q,3000,100,discovered,16,NULL)>0);
            }
            acr_gen1_world_mirror = 0;
            const int32_t shift[3] = { 60000, 20000, -20000 };
            acr_gen1_stage_move_area(&w, 0, shift);
            EXPECT(w.area[0].centre[0] == 160000 && w.area[0].centre[1] == 60000);
            const int32_t q[3] = { -160000, 59970, -100000 };
            int32_t fy = 0;
            EXPECT(acr_gen1_stage_floor_probe(&w, q, 37, 212, ACR_GEN1_STAGE_AC_MASK, &fy) && fy == 60000);
            acr_gen1_stage_free(&w);
            EXPECT(!acr_gen1_stage_parse_game(ACR_GEN1_STAGE_WIDE_MARKER "\narea 0 0 0 300000 0 0 0 0 0 0 -1\n", &w));
            acr_gen1_stage_free(&w);
            /* A real AC movement rollout through the former 16-bit seam. */
            snprintf(wide, sizeof wide, ACR_GEN1_STAGE_WIDE_MARKER "\n"
                     "area 30000 -2000 -3000 36000 1000 11000 33000 0 0 0 7\n%s",
                     strchr(text, '\n') + 1);
            EXPECT(acr_gen1_stage_parse_game(wide, &w));
            acr_gen1_world_mirror = 1;
            acr_gen1_ac_def def = make_def(&w);
            acr_gen1_ac ac;
            acr_gen1_ac_spawn(&ac, &def, 32000 * 64, 0, 1024);
            const acr_gen1_input walk = { .move = 1 };
            for (int tick = 0; tick < 240; ++tick) acr_gen1_ac_tick(&ac, &def, walk);
            printf("wide movement: x=%d y=%d\n", ac.x/64, ac.y/64);
            EXPECT(ac.x/64 > 32768 && ac.x/64 <= 33900 && ac.y/64 >= -1 && ac.y/64 <= 0);
            acr_gen1_world_mirror = 0;
            acr_gen1_stage_free(&w);
            EXPECT(!g.wide_world);
        }
        /* A dynamic correction wider than the hull cannot tunnel through
         * a wall. The free axis and interpolation history move together. */
        for (int mirror=0;mirror<=1;++mirror) {
            acr_gen1_world_mirror=mirror;
            const int sign=mirror?1:-1;
            acr_gen1_ac a={0};
            a.x=a.px=a.sx=sign*880*64;
            a.y=-64;
            acr_gen1_ac_displace(&a,&g,sign*500*64,70*64+7);
            EXPECT(sign*a.x/64>=897 && sign*a.x/64<=900 && a.y==-64);
            EXPECT(a.z==70*64+7 && a.z==a.pz && a.x==a.sx);
            acr_gen1_ac_displace(&a,&g,-sign*200*64,0);
            EXPECT(sign*a.x/64<=700);
        }
        acr_gen1_world_mirror=0;
        /* One try: a step into the wall comes back short of it. */
        {
            const int32_t pos[3] = { -880, 0, 0 };
            int32_t step[3] = { -30, 0, 0 };
            EXPECT(acr_gen1_stage_try(&g, pos, step, ACR_GEN1_STAGE_BOX_HALF, ACR_GEN1_STAGE_BOX_HEIGHT,
                                      ACR_GEN1_STAGE_AC_MASK));
            printf("game rules: a step of -30 at x -880 becomes %d, %d, %d\n", step[0], step[1], step[2]);
            EXPECT(pos[0] + step[0] >= -900 && pos[0] + step[0] <= -897 && step[1] == 0 && step[2] == 0);
        }
        /* World mirror fix on: the engine's x is the game's, so the same
         * wall now stops the step on the other side of x (2026-11-29). */
        {
            acr_gen1_world_mirror = 1;
            const int32_t pos[3] = { 880, 0, 0 };
            int32_t step[3] = { 30, 0, 0 };
            EXPECT(acr_gen1_stage_try(&g, pos, step, ACR_GEN1_STAGE_BOX_HALF, ACR_GEN1_STAGE_BOX_HEIGHT,
                                      ACR_GEN1_STAGE_AC_MASK));
            printf("mirror fix: a step of 30 at x 880 becomes %d, %d, %d\n", step[0], step[1], step[2]);
            EXPECT(pos[0] + step[0] >= 897 && pos[0] + step[0] <= 900 && step[1] == 0 && step[2] == 0);
            acr_gen1_world_mirror = 0;
        }
        /* The floor probe finds the floor under the feet. */
        {
            const int32_t pos[3] = { 0, -30, 0 };
            int32_t f = 0;
            EXPECT(acr_gen1_stage_floor_probe(&g, pos, ACR_GEN1_STAGE_PROBE_HALF, ACR_GEN1_STAGE_BOX_HEIGHT,
                                              ACR_GEN1_STAGE_AC_MASK, &f) && f == 0);
        }
        /* Ground connectivity: ghost wall is passable, solid wall and
         * unsupported aerial points are not. Short links can be chained. */
        {
            static acr_gen1_navgraph graph;
            const int32_t pts[][3]={{0,0,0},{400,0,0},{800,0,0},{1200,0,0},
                {-600,0,0},{-1400,0,0},{0,-800,0},{0,800,2600}};
            unsigned path[8]={99};
            acr_gen1_world_mirror=1;
            int32_t discovered[128][3], focus[3]={0,0,0};
            acr_gen1_discovery_stats ds;
            unsigned dn=acr_gen1_navgraph_discover(&g,focus,3000,10000,discovered,128,&ds);
            EXPECT(dn>0 && ds.visited>0 && ds.probes>=dn && !ds.truncated);
            EXPECT(acr_gen1_navgraph_build(&graph,&g,discovered,dn,900));
            for(unsigned j=0;j<dn;++j) EXPECT(graph.node[j].supported);
            EXPECT(acr_gen1_navgraph_discover(&g,focus,3000,10000,discovered,1,&ds)==1 && ds.truncated);
            acr_gen1_navgraph_discover(&g,focus,3000,1,discovered,128,&ds);
            EXPECT(ds.visited==1 && ds.truncated);
            EXPECT(!acr_gen1_navgraph_discover(&g,focus,0,100,discovered,128,&ds));
            EXPECT(acr_gen1_navgraph_build(&graph,&g,pts,8,900));
            EXPECT(graph.node[0].supported && graph.node[3].supported && !graph.node[6].supported);
            EXPECT(graph.cost[2][3]==0); /* original polygon is directional */
            EXPECT(graph.cost[4][5]>0);
            EXPECT(acr_gen1_navgraph_path(&graph,0,2,path,8)==2 && path[0]==0 && path[1]==2);
            EXPECT(!acr_gen1_navgraph_path(&graph,0,3,path,8));
            EXPECT(!acr_gen1_navgraph_path(&graph,0,7,path,8));
            EXPECT(!acr_gen1_navgraph_path(&graph,0,2,path,1));
            EXPECT(acr_gen1_navgraph_build(&graph,&g,pts,8,450));
            EXPECT(acr_gen1_navgraph_path(&graph,0,2,path,8)==3 && path[1]==1);
            /* Flight candidates respect clearance, bounds and solid walls. */
            unsigned alt[4];
            EXPECT(acr_gen1_flight_clearances(200,alt)==4 && alt[0]==200 && alt[1]==100 && alt[2]==400 && alt[3]==800);
            EXPECT(acr_gen1_flight_clearances(4096,alt)==2 && alt[1]==2048);
            EXPECT(!acr_gen1_flight_clearances(0,alt));
            acr_gen1_flight_candidate fc;
            const acr_gen1_flight_limits limits={300,900,300,100};
            EXPECT(acr_gen1_navgraph_flight(&graph,&g,0,2,&limits,&fc));
            EXPECT(fc.rise==100 && fc.drop==100 && fc.horizontal==800);
            EXPECT(fc.point[3][1]==-1);
            acr_gen1_ac_def trial_def=make_def(&g);
            acr_gen1_flight_trial trial={0};
            int trial_ok=acr_gen1_navgraph_trial(&g,&trial_def,&fc,trial_def.stats.energy_capacity,256,&trial);
            printf("flight trial success %d phase %u ticks %u min energy %d ascent %d end %d,%d,%d\n",trial_ok,trial.phase,trial.ticks,trial.min_energy,trial.max_ascent,trial.final_pos[0],trial.final_pos[1],trial.final_pos[2]);
            EXPECT(trial_ok && trial.phase==3 && trial.ticks>0 && trial.ticks<=256 && trial.max_ascent>0);
            EXPECT(trial.final_pos[1]>=-51 && trial.final_pos[1]<=49 && !trial.drained);
            acr_gen1_flight_trial repeat={0};
            EXPECT(acr_gen1_navgraph_trial(&g,&trial_def,&fc,trial_def.stats.energy_capacity,256,&repeat)==trial_ok);
            EXPECT(!memcmp(&trial,&repeat,sizeof trial));
            EXPECT(!acr_gen1_navgraph_trial(&g,&trial_def,&fc,trial_def.stats.energy_capacity+1u,256,&repeat));
            EXPECT(!memcmp(&trial,&repeat,sizeof trial));
            EXPECT(!acr_gen1_navgraph_trial(&g,&trial_def,&fc,1,1,&repeat));
            EXPECT(repeat.ticks==1 && repeat.phase!=3);
            /* Live navigator uses the same controller without advancing on
             * a fly-through, and never mutates the observed fighter. */
            static acr_gen1_battle flight_battle;
            memset(&flight_battle,0,sizeof flight_battle);
            flight_battle.count=1;
            flight_battle.f[0].def=&trial_def;
            acr_gen1_ac *live=&flight_battle.f[0].ac;
            acr_gen1_ac_spawn(live,&trial_def,fc.point[0][0]*64,fc.point[0][2]*64,acr_gen1_flight_heading(&fc));
            live->y=live->py=live->sy=fc.point[0][1]*64;
            acr_gen1_ac initial=*live;
            /* Correct cross-track displacement and residual side velocity,
             * including during ascent, without mutating the observed AC. */
            {
                acr_gen1_ac disturbed=initial;
                disturbed.state=ACR_GEN1_AIR;
                disturbed.z+=160*64;
                unsigned phase=0;
                acr_gen1_ac before=disturbed;
                acr_gen1_input correction=acr_gen1_flight_input(&fc,&disturbed,&trial_def,disturbed.yaw,&phase);
                EXPECT(correction.strafe>0 && correction.boost && phase==0);
                EXPECT(!memcmp(&before,&disturbed,sizeof before));
                disturbed.z=initial.z-160*64;
                correction=acr_gen1_flight_input(&fc,&disturbed,&trial_def,disturbed.yaw,&phase);
                EXPECT(correction.strafe<0);
                disturbed.z=initial.z; disturbed.vz=3200;
                correction=acr_gen1_flight_input(&fc,&disturbed,&trial_def,disturbed.yaw,&phase);
                EXPECT(correction.strafe>0);
                disturbed.vz=0; disturbed.vx=-3200;
                correction=acr_gen1_flight_input(&fc,&disturbed,&trial_def,disturbed.yaw,&phase);
                EXPECT(correction.move>0);
            }
            {
                acr_gen1_flight_candidate crossing=fc;
                crossing.lead=fc.rise;
                acr_gen1_ac rising=initial;
                rising.state=ACR_GEN1_AIR;
                unsigned phase=0;
                acr_gen1_input control=acr_gen1_flight_input(&crossing,&rising,&trial_def,rising.yaw,&phase);
                EXPECT(phase==0 && control.boost && control.move>0);
                crossing.lead++;
                EXPECT(!acr_gen1_navgraph_trial_from(&g,&trial_def,&crossing,live,256,&repeat));
            }
            acr_gen1_flight_trial observed={0};
            EXPECT(acr_gen1_navgraph_trial_from(&g,&trial_def,&fc,live,256,&observed));
            EXPECT(!memcmp(&initial,live,sizeof initial) && !memcmp(&trial,&observed,sizeof trial));
            acr_gen1_nav route={0}; route.count=1;
            route.p[0]=(acr_gen1_nav_point){fc.point[3][0],fc.point[3][1],fc.point[3][2],100,50,0,0,0,100,0};
            unsigned live_ticks=0;
            for(;live_ticks<512 && !route.next && route.status!=ACR_GEN1_NAV_FLIGHT_FAILED;++live_ticks) {
                acr_gen1_ac snapshot=*live;
                acr_gen1_input input; acr_gen1_actions actions;
                EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
                EXPECT(!memcmp(&snapshot,live,sizeof snapshot) && !actions.blade && !actions.fire);
                acr_gen1_ac_tick(live,&trial_def,input);
            }
            printf("live flight ticks %u status %s landing %d,%d,%d\n",live_ticks,acr_gen1_nav_status_name(route.status),live->x/64,live->y/64,live->z/64);
            EXPECT(route.next==1 && route.status==ACR_GEN1_NAV_COMPLETE && route.anchor_point==1);
            EXPECT(live->state==ACR_GEN1_GROUND);
            /* An off-center landing on a connected floor can finish the
             * original waypoint on foot; a wall cannot be bypassed. */
            route=(acr_gen1_nav){0}; route.count=1;
            route.p[0]=(acr_gen1_nav_point){800,-1,0,100,50,0,0,0,100,0};
            route.flight_active=1; route.flight_phase=2;
            route.status=ACR_GEN1_NAV_FLYING;
            acr_gen1_ac_spawn(live,&trial_def,400*64,0,1024);
            live->y=live->py=live->sy=-64;
            for(unsigned n=0;n<512 && !route.next && route.status!=ACR_GEN1_NAV_FLIGHT_FAILED;++n) {
                acr_gen1_input input; acr_gen1_actions actions;
                acr_gen1_ac snapshot=*live;
                EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
                EXPECT(!memcmp(&snapshot,live,sizeof snapshot) && !input.boost && !actions.blade && !actions.fire);
                acr_gen1_ac_tick(live,&trial_def,input);
            }
            EXPECT(route.next==1 && route.status==ACR_GEN1_NAV_COMPLETE);
            route=(acr_gen1_nav){0}; route.count=1;
            route.p[0]=(acr_gen1_nav_point){1200,-1,0,100,50,0,0,0,100,0};
            route.flight_active=1; route.flight_phase=2; route.status=ACR_GEN1_NAV_FLYING;
            acr_gen1_ac_spawn(live,&trial_def,800*64,0,1024);
            live->y=live->py=live->sy=-64;
            for(unsigned n=0;n<3;++n) {
                acr_gen1_input input; acr_gen1_actions actions;
                EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
                EXPECT(!input.move && !input.boost);
            }
            EXPECT(!route.next && route.status==ACR_GEN1_NAV_FLIGHT_FAILED);
            /* An invalid/unsupported landing is latched, not silently skipped. */
            route=(acr_gen1_nav){0}; route.count=1;
            route.p[0]=(acr_gen1_nav_point){1200,-800,live->z/64,100,50,0,0,0,100,0};
            acr_gen1_input input; acr_gen1_actions actions;
            for(unsigned n=0;n<2049 && route.status!=ACR_GEN1_NAV_FLIGHT_FAILED;++n) {
                EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
                acr_gen1_ac_tick(live,&trial_def,input);
            }
            EXPECT(route.status==ACR_GEN1_NAV_FLIGHT_FAILED && !route.next && !input.boost && route.flight_failure==ACR_GEN1_FLIGHT_GEOMETRY);
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions) && !input.boost && !input.move && !input.turn);


            EXPECT(!acr_gen1_navgraph_flight(&graph,&g,2,3,&limits,&fc));
            EXPECT(!acr_gen1_navgraph_flight(&graph,&g,0,6,&limits,&fc));
            const acr_gen1_flight_limits short_range={300,799,300,100};
            EXPECT(!acr_gen1_navgraph_flight(&graph,&g,0,2,&short_range,&fc));
            const acr_gen1_flight_limits low_rise={99,900,300,100};
            EXPECT(!acr_gen1_navgraph_flight(&graph,&g,0,2,&low_rise,&fc));
            /* Mixed route: short walk to staging, then a predicted flight.
             * A direct start-to-goal flight exceeds the horizontal bound. */
            const int32_t mixed_pts[][3]={{0,0,0},{200,0,0},{800,0,0},{0,-800,0}};
            EXPECT(acr_gen1_navgraph_build(&graph,&g,mixed_pts,4,450));
            acr_gen1_mixed_policy policy={0};
            policy.limits=(acr_gen1_flight_limits){300,650,300,100};
            policy.clearances[0]=100;policy.clearance_count=1;
            policy.energy=trial_def.stats.energy_capacity;policy.max_ticks=256;
            policy.max_probes=16;policy.ground_units_per_tick=20;policy.flight_overhead=10;
            static acr_gen1_mixed_route mixed;
            unsigned probes=0;
            EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,2,&policy,&mixed,&probes)==ACR_GEN1_MIXED_FOUND);
            EXPECT(mixed.count==2 && mixed.leg[0].from==0 && mixed.leg[0].to==1 && !mixed.leg[0].flight);
            EXPECT(mixed.leg[1].from==1 && mixed.leg[1].to==2 && mixed.leg[1].flight && mixed.leg[1].trial.phase==3);
            EXPECT(mixed.estimated_ticks==mixed.leg[0].ticks+mixed.leg[1].ticks+10 && probes>0);
            { /* Yield inside an altitude ladder, then reproduce synchronous result. */
                acr_gen1_mixed_search search={0};
                unsigned target[4]={0,0,1,0}, chosen=99, used=0, previous=0, yields=0;
                acr_gen1_mixed_route resumed={0}, direct={0};
                policy.clearances[1]=200;policy.clearance_count=2;policy.max_probes=64;
                EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,2,&policy,&direct,&probes)==ACR_GEN1_MIXED_FOUND);
                acr_gen1_mixed_status result;
                do {
                    result=acr_gen1_navgraph_mixed_step(&search,1,&graph,&g,&trial_def,0,target,&chosen,&policy,&resumed,&used);
                    EXPECT(used-previous<=1);previous=used;
                    if(result==ACR_GEN1_MIXED_PENDING) {++yields;EXPECT(chosen==99 && resumed.count==0);}
                } while(result==ACR_GEN1_MIXED_PENDING && yields<64);
                EXPECT(result==ACR_GEN1_MIXED_FOUND && yields>0 && chosen==2 && used==probes);
                EXPECT(resumed.count==direct.count && resumed.estimated_ticks==direct.estimated_ticks);
                for(unsigned i=0;i<resumed.count;++i) EXPECT(resumed.leg[i].from==direct.leg[i].from && resumed.leg[i].to==direct.leg[i].to && resumed.leg[i].clearance==direct.leg[i].clearance);
                policy.clearance_count=1;policy.max_probes=16;
            }
            unsigned goals[4]={0,1,1,1}, selected=99;
            acr_gen1_mixed_route alternative;
            EXPECT(acr_gen1_navgraph_mixed_any(&graph,&g,&trial_def,0,goals,&selected,&policy,&alternative,&probes)==ACR_GEN1_MIXED_FOUND);
            EXPECT(selected==1 && alternative.count==1 && !alternative.leg[0].flight);
            EXPECT(alternative.estimated_ticks<mixed.estimated_ticks && probes<=policy.max_probes);
            /* Execute a planned mixed prefix through ordinary controls. The
             * authored objective is preserved and never replayed by transit. */
            route=(acr_gen1_nav){0};route.count=1;
            route.p[0]=(acr_gen1_nav_point){800,0,0,100,50,1,0,9,0,0};
            acr_gen1_ac_spawn(live,&trial_def,0,0,1024);
            live->y=live->py=live->sy=-64;
            EXPECT(!acr_gen1_nav_insert_mixed(&route,&flight_battle,0,&graph,1,2,&mixed));
            EXPECT(route.count==1 && route.p[0].confirm_point==9);
            EXPECT(acr_gen1_nav_insert_mixed(&route,&flight_battle,0,&graph,0,2,&mixed));
            EXPECT(route.count==3 && route.p[0].ground_link && route.p[1].flight_clearance==100 && route.p[2].confirm_point==9);
            EXPECT(!acr_gen1_nav_insert_mixed(&route,&flight_battle,0,&graph,0,2,&mixed));
            for(unsigned n=0;n<2048 && route.next<2 && route.status!=ACR_GEN1_NAV_FLIGHT_FAILED;++n) {
                acr_gen1_ac snapshot=*live;
                EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
                EXPECT(!memcmp(&snapshot,live,sizeof snapshot) && !actions.blade && !actions.fire);
                acr_gen1_ac_tick(live,&trial_def,input);
            }
            printf("mixed live transit next %u status %s failure %s\n",route.next,acr_gen1_nav_status_name(route.status),acr_gen1_flight_failure_name(route.flight_failure));
            EXPECT(route.next==2 && route.p[2].confirm_point==9 && live->state==ACR_GEN1_GROUND);
            /* Opt-in automatic replanning of a stalled authored objective.
             * Uses collision-derived local contacts and never changes the AC. */
            route=(acr_gen1_nav){0};route.count=1;route.stall_limit=1;
            route.replan_limit=1;route.status=ACR_GEN1_NAV_STALLED_MOVE;
            route.tracked_point=1;
            route.p[0]=(acr_gen1_nav_point){800,0,0,100,50,1,0,0,0,0};
            acr_gen1_ac_spawn(live,&trial_def,0,0,1024);
            live->y=live->py=live->sy=-64;
            acr_gen1_ac saved=*live;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            for(unsigned i=0;route.search_active && i<128;++i) EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.replan_attempts==1 && route.replan_successes==1 && route.count>1);
            EXPECT(!memcmp(&saved,live,sizeof saved) && !actions.blade && !actions.fire);
            EXPECT(route.p[route.count-1].use==1 && route.p[route.count-1].x==800);
            acr_gen1_nav_retry(&route);
            EXPECT(route.replan_attempts==1 && route.replan_successes==1);
            /* Failed generated transit can be discarded, but not while
             * airborne. The original objective and suffix remain intact. */
            route.replan_limit=2;
            route.status=ACR_GEN1_NAV_FLIGHT_FAILED;
            route.flight_failure=ACR_GEN1_FLIGHT_LANDING;
            live->state=ACR_GEN1_AIR;
            unsigned old_count=route.count;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.count==old_count && !route.prefix_rollbacks);
            *live=saved;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.count==1 && route.next==0 && route.prefix_rollbacks==1 && !route.prefix_end);
            EXPECT(route.p[0].x==800 && route.p[0].use==1 && route.replan_attempts==1);
            EXPECT(!memcmp(&saved,live,sizeof saved) && !actions.blade && !actions.fire);
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            for(unsigned i=0;route.search_active && i<128;++i) EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.replan_attempts==2 && route.failed_count==1);
            if(route.replan_successes==2) {
                EXPECT(ACR_GX(route.p[0].x)!=route.failed_edges[0].to[0] || route.p[0].y!=route.failed_edges[0].to[1] || route.p[0].z!=route.failed_edges[0].to[2]);
            }
            route.status=ACR_GEN1_NAV_FLIGHT_FAILED;
            old_count=route.count;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.count==old_count && route.prefix_rollbacks==1 && route.replan_attempts==2);
            /* Unsupported target: only one bounded search, no partial route. */
            route=(acr_gen1_nav){0};route.count=1;route.stall_limit=1;
            route.replan_limit=2;route.status=ACR_GEN1_NAV_STALLED_MOVE;route.tracked_point=1;
            route.p[0]=(acr_gen1_nav_point){0,-800,0,100,50,0,0,0,0,0};
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.replan_attempts==1 && !route.replan_successes && route.count==1);
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.replan_attempts==1 && route.replan_probes<=128);
            /* Center beyond the floor edge, but the tolerance overlaps it. */
            route=(acr_gen1_nav){0};route.count=1;route.replan_limit=1;
            route.status=ACR_GEN1_NAV_STALLED_MOVE;route.tracked_point=1;
            route.p[0]=(acr_gen1_nav_point){0,0,2200,900,100,1,0,0,0,0};
            acr_gen1_ac_spawn(live,&trial_def,0,1200*64,0);
            live->y=live->py=live->sy=-64;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            for(unsigned i=0;route.search_active && i<128;++i) EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions));
            EXPECT(route.replan_successes==1 && route.prefix_end>0 && route.replan_probes<=2048);
            EXPECT(route.p[route.count-1].z==2200 && route.p[route.count-1].use==1);
            EXPECT(route.p[route.prefix_end-1].z<2000);
            /* A planned ground leg cannot be completed in the air, nor
             * continue through a newly obstructed link. */
            route=(acr_gen1_nav){0};route.count=1;
            route.p[0]=(acr_gen1_nav_point){1200,0,0,100,50,0,0,0,0,1};
            acr_gen1_ac_spawn(live,&trial_def,1200*64,0,1024);
            live->state=ACR_GEN1_AIR;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions) && !route.next && !input.boost && !input.move);
            acr_gen1_ac_spawn(live,&trial_def,800*64,0,1024);
            live->y=live->py=live->sy=-64;
            EXPECT(acr_gen1_nav_step(&route,&flight_battle,0,&input,&actions) && !route.next && !input.boost && !input.move);
            EXPECT(route.status==ACR_GEN1_NAV_FLIGHT_FAILED && route.flight_failure==ACR_GEN1_FLIGHT_GEOMETRY);
            /* Graph x is engine-space, including when the authored route
             * uses the non-mirrored coordinate convention. */
            route=(acr_gen1_nav){0};route.count=1;route.p[0].confirm_point=9;
            acr_gen1_ac_spawn(live,&trial_def,0,0,1024);
            live->y=live->py=live->sy=-64;
            acr_gen1_world_mirror=0;
            EXPECT(acr_gen1_nav_insert_mixed(&route,&flight_battle,0,&graph,0,2,&mixed));
            EXPECT(route.p[0].x==-200 && route.p[1].x==-800 && route.p[2].confirm_point==9);
            acr_gen1_world_mirror=1;


            EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,3,&policy,&mixed,&probes)==ACR_GEN1_MIXED_NO_PATH);
            EXPECT(mixed.count==2); /* failure leaves previous plan intact */
            policy.max_ticks=1;
            EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,2,&policy,&mixed,&probes)==ACR_GEN1_MIXED_NO_PATH);
            policy.max_ticks=256;policy.clearances[1]=200;policy.clearance_count=2;policy.max_probes=1;
            EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,2,&policy,&mixed,&probes)==ACR_GEN1_MIXED_BUDGET && probes==1);
            EXPECT(acr_gen1_navgraph_mixed(&graph,&g,&trial_def,0,0,&policy,&mixed,&probes)==ACR_GEN1_MIXED_FOUND && mixed.count==0);
            acr_gen1_world_mirror=0;
        }
        acr_gen1_ac_def def = make_def(&g);
        const acr_gen1_input fwd = { 1, 0, 0, 0, 0, 0, 0 };
        acr_gen1_ac ac;
        /* Walking into the wall stops 100 short of it (the box's half width). */
        acr_gen1_ac_spawn(&ac, &def, 0, 0, 3072);
        for (int t = 0; t < 400; ++t) acr_gen1_ac_step(&ac, &def, fwd);
        printf("game rules: walking into the wall stops at x %d, y %d\n", ac.x / 64, ac.y / 64);
        /* Feet touching the floor's plane are pushed a unit up off it. */
        EXPECT(ac.x / 64 >= -900 && ac.x / 64 <= -896 && ac.y / 64 >= -1 && ac.y / 64 <= 0 &&
               ac.state == ACR_GEN1_GROUND);
        /* The other wall's class is one ACs pass through. */
        acr_gen1_ac_spawn(&ac, &def, 0, 0, 1024);
        int32_t far = 0;
        for (int t = 0; t < 400 && ac.state != ACR_GEN1_AIR; ++t) {
            acr_gen1_ac_step(&ac, &def, fwd);
            if (ac.x > far) far = ac.x;
        }
        printf("game rules: through the pass-through wall to x %d\n", far / 64);
        EXPECT(far / 64 > 1200);
        /* Off the edge (z 2,000): falls, lands on the lower floor at 800. */
        acr_gen1_ac_spawn(&ac, &def, 0, 1500 * 64, 0);
        int fell = 0;
        for (int t = 0; t < 600; ++t) {
            acr_gen1_ac_step(&ac, &def, fell ? (acr_gen1_input){ 0 } : fwd);
            if (ac.state == ACR_GEN1_AIR) fell = 1;
        }
        printf("game rules: walked off the edge (fell %d), now at z %d, y %d, state %d\n", fell, ac.z / 64, ac.y / 64,
               ac.state);
        EXPECT(fell && ac.state != ACR_GEN1_AIR && ac.y / 64 >= 797 && ac.y / 64 <= 800 && ac.z / 64 > 2000);
        /* Out of area, with the boundary shrunk to fit this little stage
         * (as a test; the made-up floor is open on every side): box 0 the
         * whole level, box 1 x / z within 600, box 2 x within 800, z 400. */
        {
            const acr_gen1_stage_bound bd[3] = {
                { { -3000, -5000, -3000 }, { 3000, 5000, 3000 }, 0 },
                { { -600, -5000, -600 }, { 600, 5000, 600 }, 1 },
                { { -800, -5000, -400 }, { 800, 5000, 400 }, 2 },
            };
            memcpy(g.bound, bd, sizeof bd);
            g.bounds = 3;
            EXPECT(acr_gen1_stage_has_area_rule(&g));
            EXPECT(acr_gen1_stage_area_bits(&g, 0, 0, 0) == 7);
            EXPECT(acr_gen1_stage_area_bits(&g, 700, 0, 0) == 5);
            EXPECT(acr_gen1_stage_area_bits(&g, 900, 0, 0) == 1);
            static acr_gen1_battle b;
            memset(&b, 0, sizeof b);
            b.stage = &g;
            b.step_ms = 45;
            for (int i = 0; i < 2; ++i) {
                b.f[i].def = &def;
                b.f[i].ap = b.f[i].ap_max = 8000;
                b.f[i].intercept_shot = -1; b.f[i].swing_target = -1; b.f[i].last_missile = -1;
            }
            acr_gen1_ac_spawn(&b.f[0].ac, &def, 0, 0, 3072);          /* walks toward engine -x */
            acr_gen1_ac_spawn(&b.f[1].ac, &def, 0, 300 * 64, 0);
            EXPECT(acr_gen1_battle_result(&b, 0) == 0 && acr_gen1_battle_out_of_area(&b, 0) == 0);
            int warned = 0, t = 0;
            for (; t < 400 && !acr_gen1_battle_result(&b, 0); ++t) {
                acr_gen1_input in[2] = { { 1, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 } };
                acr_gen1_actions act[2];
                memset(act, 0, sizeof act);
                acr_gen1_battle_step(&b, in, act);
                if (acr_gen1_battle_out_of_area(&b, 0) == 1) warned = 1;
            }
            printf("game rules: out of area at x %d after %d ticks (warned %d), result %d\n", b.f[0].ac.x / 64, t,
                   warned, acr_gen1_battle_result(&b, 0));
            EXPECT(warned && acr_gen1_battle_result(&b, 0) == 2 && b.f[0].ac.x / 64 < -800);
            /* Both out: a draw. */
            b.f[1].ac.x = -2000 * 64;
            EXPECT(acr_gen1_battle_result(&b, 0) == 3);
            /* Outside box 0 as well (bits 0): not out of area, as in the
             * game's check (bits 0-2 exactly 1). */
            b.f[0].ac.x = -4000 * 64;
            EXPECT(acr_gen1_stage_area_bits(&g, -4000, b.f[0].ac.y / 64, 0) == 0);
            EXPECT(acr_gen1_battle_out_of_area(&b, 0) == 0);
            EXPECT(acr_gen1_battle_result(&b, 0) == 1);    /* only fighter 1 is out now: 0 wins */
        }
        acr_gen1_stage_free(&g);
    }

    /* Green Silo from the user's own import, when there is one. */
    /* Real imported geometry is optional in CI, never distributed in source. */
    const char *evolution = getenv("ACR_EVOLUTION_STAGE");
    if (evolution && *evolution) {
        char path[1024];
        snprintf(path, sizeof path, "%s/collision.obj", evolution);
        char *o = read_text(path);
        snprintf(path, sizeof path, "%s/collision.txt", evolution);
        char *g = read_text(path);
        acr_gen1_stage w = {0};
        int ok = o && g && acr_gen1_stage_parse(o, &w) && acr_gen1_stage_parse_game(g, &w);
        EXPECT(ok && w.wide_world && w.areas == 729 && w.area_blocks && w.poly_blocks);
        if (ok) {
            acr_gen1_world_mirror = 1;
            int32_t fy;
            for (int z = -45000; z <= 45000; z += 250) {
                int32_t p[3] = {0, -40, z};
                EXPECT(acr_gen1_stage_floor_probe(&w, p, 37, 212, 5, &fy) && fy >= -40 && fy <= 0);
            }
            acr_gen1_ac_def def = make_def(&w);
            acr_gen1_ac ac;
            acr_gen1_ac_spawn(&ac, &def, 0, -45000 * 64, 0);
            ac.y = ac.py = ac.sy = -13 * 64;
            const acr_gen1_input walk = {.move = 1};
            int ticks = 0;
            while (ac.z / 64 < 45000 && ticks < 30000) { acr_gen1_ac_tick(&ac, &def, walk); ++ticks; }
            printf("real E02 stage: %u areas, %u collision polys; walked %d world units in %d ticks, end %d,%d,%d\n",
                   w.areas, w.polys, ac.z / 64 + 45000, ticks, ac.x / 64, ac.y / 64, ac.z / 64);
            EXPECT(ac.z / 64 >= 45000 && ac.y / 64 >= -40 && ac.y / 64 <= 0);
            acr_gen1_world_mirror = 0;
        }
        acr_gen1_stage_free(&w); free(o); free(g);
    }
    const char *dir = getenv("ACR_STAGE_DIR");
    if (dir) {
        /* The mission maps (stages 0-19) load with the game's collision.
         * Known: 1 and 6's ground is class 1 / 4 polygons, which the arena's
         * body mask (5) passes through, so ACs fall through it there
         * (docs/research/gen1-stages.md, "Mission maps"). */
        for (int s = 0; s < 20; ++s) {
            char p1[1024], p2[1024];
            snprintf(p1, sizeof p1, "%s/%02d/collision.obj", dir, s);
            snprintf(p2, sizeof p2, "%s/%02d/collision.txt", dir, s);
            char *o = read_text(p1), *g = read_text(p2);
            acr_gen1_stage ms;
            memset(&ms, 0, sizeof ms);
            EXPECT(o && g && acr_gen1_stage_parse(o, &ms) && acr_gen1_stage_parse_game(g, &ms) && ms.areas > 0);
            if (g && ms.areas) reject_reload(&ms, g);
            if (s==4 && o && g && ms.areas>=154) test_crater_camera(o,g);
            free(o); free(g);
            acr_gen1_stage_free(&ms);
        }
        /* Mission map 11, the four-pillar hall (P4 Qualifier): the test
         * starts stand on the floor (3,000), and two computer pilots fight
         * two minutes there without falling or leaving the hall. */
        {
            char p1[1024], p2[1024];
            snprintf(p1, sizeof p1, "%s/11/collision.obj", dir);
            snprintf(p2, sizeof p2, "%s/11/collision.txt", dir);
            char *o = read_text(p1), *g = read_text(p2);
            acr_gen1_stage hall;
            memset(&hall, 0, sizeof hall);
            if (o && g && acr_gen1_stage_parse(o, &hall) && acr_gen1_stage_parse_game(g, &hall)) {
                EXPECT(acr_gen1_stage_floor(&hall, 0, -8000, 2000, &y) && y == 3000);
                EXPECT(acr_gen1_stage_floor(&hall, 0, 8000, 2000, &y) && y == 3000);
                const int32_t qs[2][4] = { { 0, 3000, -8000, 0 }, { 0, 3000, 8000, 2048 } };
                acr_gen1_ac_def hdef = make_def(&hall);
                int32_t far, low, ap[2];
                ai_fight(&hall, &hdef, qs, &far, &low, ap);
                printf("mission map 11: fight reached %d from the middle, lowest feet %d, AP %d / %d\n", far, low,
                       ap[0], ap[1]);
                EXPECT(low <= 3000 && far < 12000);
            } else {
                EXPECT(!"mission map 11 missing: re-import");
            }
            free(o); free(g);
            acr_gen1_stage_free(&hall);
        }
        char path[1024];
        snprintf(path, sizeof path, "%s/27/collision.obj", dir);
        char *text = read_text(path);
        EXPECT(text != NULL);
        acr_gen1_stage silo;
        if (text && acr_gen1_stage_parse(text, &silo)) {
            printf("green silo: %u polygons, x %d..%d, y %d..%d\n", (unsigned)silo.polys, silo.lo[0], silo.hi[0],
                   silo.lo[1], silo.hi[1]);
            /* The game's own collision: the rest of these checks then run
             * on the game's wall and floor rules. */
            snprintf(path, sizeof path, "%s/27/collision.txt", dir);
            char *game = read_text(path);
            EXPECT(game != NULL);
            EXPECT(game && acr_gen1_stage_parse_game(game, &silo));
            free(game);
            printf("green silo: game collision %u areas, %u models\n", (unsigned)silo.areas, (unsigned)silo.gmodels);
            EXPECT(silo.polys == 396);
            /* Both starts stand on the floor (-662). */
            EXPECT(acr_gen1_stage_floor(&silo, -5000, 0, -800, &y) && y >= -663 && y <= -661);
            EXPECT(acr_gen1_stage_floor(&silo, 5000, 0, -800, &y) && y >= -663 && y <= -661);
            EXPECT(acr_gen1_stage_floor(&silo, 0, 0, -800, &y) && y >= -663 && y <= -661);
            /* The dome stops a walk outward before about 6,700. */
            acr_gen1_ac_def def = make_def(&silo);
            acr_gen1_ac ac;
            acr_gen1_ac_spawn(&ac, &def, -5000 * 64, 0, 3072);   /* facing -x, outward */
            ac.y = ac.py = ac.sy = -662 * 64;
            const acr_gen1_input fwd = { 1, 0, 0, 0, 0, 0, 0 };
            for (int t = 0; t < 300; ++t) acr_gen1_ac_step(&ac, &def, fwd);
            printf("green silo: walking out stops at x %d, y %d\n", ac.x / 64, ac.y / 64);
            EXPECT(ac.x / 64 > -6800 && ac.x / 64 < -6000 && ac.state != ACR_GEN1_AIR);
            /* The arch feet on the diagonals are solid (user, 2026-11-19): a
             * walk out along one stops at the foot, short of the dome wall. */
            {
                acr_gen1_ac_spawn(&ac, &def, 0, 0, 512);          /* toward +x +z */
                ac.y = ac.py = ac.sy = -662 * 64;
                for (int t = 0; t < 300; ++t) acr_gen1_ac_step(&ac, &def, fwd);
                const int64_t x = ac.x / 64, z = ac.z / 64;
                printf("green silo: walking along a diagonal stops at %d, %d (radius %d)\n", (int)x, (int)z,
                       (int)sqrt_i(x * x + z * z));
                EXPECT(sqrt_i(x * x + z * z) < 6300);   /* the foot's inner face is at about 6,350 */
            }
            /* Rising hits the roof (6,750 up). */
            const acr_gen1_input up = { 0, 0, 0, 1, 0, 0, 0 };
            acr_gen1_ac_spawn(&ac, &def, 0, 0, 0);
            ac.y = ac.py = ac.sy = -662 * 64;
            int32_t top = 0;
            for (int t = 0; t < 400; ++t) { acr_gen1_ac_step(&ac, &def, up); if (ac.y < top) top = ac.y; }
            printf("green silo: highest feet %d\n", top / 64);
            EXPECT(top / 64 > -6750 + 212 - 50);
            /* Two computer pilots fight two minutes in the dome: nobody gets
             * out through the wall or under the floor. */
            {
                const int32_t start[2][4] = { { -5000, -662, 0, 1024 }, { 5000, -662, 0, 3072 } };
                int32_t far, low, ap[2];
                ai_fight(&silo, &def, start, &far, &low, ap);
                printf("green silo AI fight: farthest from the middle %d, lowest feet %d, AP %d / %d\n", far, low, ap[0],
                       ap[1]);
                EXPECT(far < 6718 && low <= -661);
            }
            acr_gen1_stage_free(&silo);
        }
        free(text);

        /* Ocean Platform (stage 39, the user's pick for the next arena):
         * open to the sea, with polygons ACs pass through (class 1). The
         * starts stand on the platform; a fight runs. */
        snprintf(path, sizeof path, "%s/39/collision.obj", dir);
        text = read_text(path);
        snprintf(path, sizeof path, "%s/39/collision.txt", dir);
        char *game = read_text(path);
        acr_gen1_stage ocean;
        if (text && game && acr_gen1_stage_parse(text, &ocean)) {
            EXPECT(acr_gen1_stage_parse_game(game, &ocean));
            printf("ocean platform: %u polygons, %u areas, %u models\n", (unsigned)ocean.polys, (unsigned)ocean.areas,
                   (unsigned)ocean.gmodels);
            const int32_t start[2][4] = { { -38, -176, -9345, 0 }, { -6, -176, 9919, 2048 } };
            for (int i = 0; i < 2; ++i) {
                const int32_t pos[3] = { start[i][0], start[i][1], start[i][2] };
                int32_t f = 0;
                EXPECT(acr_gen1_stage_floor_probe(&ocean, pos, ACR_GEN1_STAGE_PROBE_HALF, ACR_GEN1_STAGE_BOX_HEIGHT,
                                                  ACR_GEN1_STAGE_AC_MASK, &f));
                printf("ocean platform: start %d floor %d\n", i + 1, f);
                EXPECT(f - pos[1] < ACR_GEN1_STAGE_GROUNDED);
            }
            acr_gen1_ac_def def = make_def(&ocean);
            int32_t far, low, ap[2];
            ai_fight(&ocean, &def, start, &far, &low, ap);
            printf("ocean platform AI fight: farthest from the middle %d, lowest feet %d, AP %d / %d\n", far, low,
                   ap[0], ap[1]);
            acr_gen1_stage_free(&ocean);
        }
        free(text);
        free(game);

        /* The stages' own out-of-area boxes (stage.toml out_of_area, from the
         * stage objects and the stage code): the starts are inside; a walk
         * straight out from start 1 ends out of area (or at a wall). Green
         * Silo has none. */
        for (int si = 0; si < 5; ++si) {
            /* 32 (Snow Bunkers) is link-only: its boxes come from its link code. */
            static const int ids[5] = { 25, 27, 36, 39, 32 };
            char p1[1024], p2[1024], p3[1024];
            snprintf(p1, sizeof p1, "%s/%02d/collision.obj", dir, ids[si]);
            snprintf(p2, sizeof p2, "%s/%02d/collision.txt", dir, ids[si]);
            snprintf(p3, sizeof p3, "%s/%02d/stage.toml", dir, ids[si]);
            char *o = read_text(p1), *g = read_text(p2), *t = read_text(p3);
            acr_gen1_stage sg;
            memset(&sg, 0, sizeof sg);
            EXPECT(o && g && t && acr_gen1_stage_parse(o, &sg) && acr_gen1_stage_parse_game(g, &sg));
            int32_t start[2][4] = { { 0 } };
            for (int k = 0; t && k < 2; ++k) {
                char key[16];
                snprintf(key, sizeof key, "start_%d = [", k + 1);
                const char *p = strstr(t, key);
                EXPECT(p && sscanf(p + strlen(key), "%d, %d, %d, %d", &start[k][0], &start[k][1], &start[k][2],
                                   &start[k][3]) == 4);
            }
            const char *p = t ? strstr(t, "\nout_of_area = [") : NULL;
            if (p) {
                p = strchr(p, '\n') + 1;
                p = strchr(p, '\n') + 1;
                int v[7];
                while (sg.bounds < ACR_GEN1_STAGE_BOUNDS &&
                       sscanf(p, " [%d, %d, %d, %d, %d, %d, %d]", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) == 7) {
                    acr_gen1_stage_bound *b = &sg.bound[sg.bounds++];
                    for (int k = 0; k < 3; ++k) { b->lo[k] = v[k]; b->hi[k] = v[3 + k]; }
                    b->bit = (uint8_t)v[6];
                    p = strchr(p, '\n') + 1;
                }
            }
            printf("stage %d: %u out-of-area boxes\n", ids[si], (unsigned)sg.bounds);
            EXPECT(ids[si] == 27 ? sg.bounds == 0 : sg.bounds == 3 && acr_gen1_stage_has_area_rule(&sg));
            if (sg.bounds) {
                acr_gen1_ac_def sdef = make_def(&sg);
                static acr_gen1_battle b;
                memset(&b, 0, sizeof b);
                b.stage = &sg;
                b.step_ms = 45;
                for (int i = 0; i < 2; ++i) {
                    b.f[i].def = &sdef;
                    b.f[i].ap = b.f[i].ap_max = 8000;
                    b.f[i].intercept_shot = -1; b.f[i].swing_target = -1; b.f[i].last_missile = -1;
                    acr_gen1_ac_spawn(&b.f[i].ac, &sdef, start[i][0] * 64, start[i][2] * 64, start[i][3]);
                    b.f[i].ac.y = b.f[i].ac.py = b.f[i].ac.sy = start[i][1] * 64;
                    EXPECT(acr_gen1_battle_out_of_area(&b, i) == 0);
                }
                /* Face away from the middle and walk out. */
                acr_gen1_ac_set_yaw(&b.f[0].ac, (uint16_t)((start[0][3] + 2048) & 4095));
                int warned = 0, tk = 0;
                for (; tk < 2000 && !acr_gen1_battle_result(&b, 0); ++tk) {
                    acr_gen1_input in[2] = { { 1, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0 } };
                    acr_gen1_actions act[2];
                    memset(act, 0, sizeof act);
                    acr_gen1_battle_step(&b, in, act);
                    if (acr_gen1_battle_out_of_area(&b, 0) == 1) warned = 1;
                }
                printf("stage %d: walking out from start 1 -> %d, %d, %d after %d ticks, warned %d, result %d\n",
                       ids[si], b.f[0].ac.x / 64, b.f[0].ac.y / 64, b.f[0].ac.z / 64, tk, warned,
                       acr_gen1_battle_result(&b, 0));
                if (ids[si] == 32) EXPECT(warned && acr_gen1_battle_result(&b, 0));   /* no wall: the boxes end it */
            }
            free(o); free(g); free(t);
            acr_gen1_stage_free(&sg);
        }

        /* The four stages added to the arena and versus lists (owner,
         * 2026-12-02): Pillar Hall (22), Dark Warehouse (26), Seabed (29),
         * Snow Bunkers (32). 26 and 32 have no fight code on the disc, but
         * their maps, collision and starts are all there. Each start stands
         * on a floor, and two computer pilots fight two minutes without
         * leaving the stage's own extent or dropping under its lowest floor. */
        /* 2026-12-03 (owner): Master of Arena's 20, 21, 24, 28 and Project Phantasma's
         * 75-85 (its stage + 50; checked only when that disc was imported too). */
        static const int ids[] = { 22, 26, 29, 32, 20, 21, 24, 28, 75, 76, 77, 78, 79, 81, 82, 84, 85 };
        for (int si = 0; si < (int)(sizeof ids / sizeof ids[0]); ++si) {
            char p1[1024], p2[1024], p3[1024];
            snprintf(p1, sizeof p1, "%s/%02d/collision.obj", dir, ids[si]);
            snprintf(p2, sizeof p2, "%s/%02d/collision.txt", dir, ids[si]);
            snprintf(p3, sizeof p3, "%s/%02d/stage.toml", dir, ids[si]);
            char *o = read_text(p1), *g = read_text(p2), *t = read_text(p3);
            if (ids[si] >= 70 && !o) { printf("stage %d: not imported (Project Phantasma), skipped\n", ids[si]); free(g); free(t); continue; }
            acr_gen1_stage sg;
            memset(&sg, 0, sizeof sg);
            const int ok = o && g && t && acr_gen1_stage_parse(o, &sg) && acr_gen1_stage_parse_game(g, &sg);
            EXPECT(ok);
            int32_t start[2][4] = { { 0 } };
            for (int k = 0; ok && k < 2; ++k) {
                char key[16];
                snprintf(key, sizeof key, "start_%d = [", k + 1);
                const char *p = strstr(t, key);
                EXPECT(p && sscanf(p + strlen(key), "%d, %d, %d, %d", &start[k][0], &start[k][1], &start[k][2],
                                   &start[k][3]) == 4);
                int32_t fy = 0;
                const int on = acr_gen1_stage_floor(&sg, start[k][0], start[k][2], start[k][1] - 200, &fy);
                printf("stage %d: start %d at %d, %d, %d, floor %d\n", ids[si], k + 1, start[k][0], start[k][1],
                       start[k][2], on ? fy : 99999);
                /* Snow Bunkers' starts are 25 under its floor: within a step. Lunar Base (20) and
                 * Scaffold Yard (24) start in the air, over their floor: a drop. */
                const int drop = ids[si] == 20 || ids[si] == 24;
                EXPECT(on && (drop ? fy >= start[k][1] : (fy >= start[k][1] - 120 && fy <= start[k][1] + 5)));
            }
            if (ok) {
                acr_gen1_ac_def sdef = make_def(&sg);
                int32_t far, low, ap[2];
                ai_fight(&sg, &sdef, start, &far, &low, ap);
                int32_t reach = 0;
                for (int k = 0; k < 3; k += 2) {
                    if (-sg.lo[k] > reach) reach = -sg.lo[k];
                    if (sg.hi[k] > reach) reach = sg.hi[k];
                }
                printf("stage %d AI fight: farthest from the middle %d (stage reaches %d), lowest feet %d "
                       "(floor bottom %d), AP %d / %d\n",
                       ids[si], far, reach, low, sg.hi[1], ap[0], ap[1]);
                /* 21 and 77 (versus only) are floors over a drop: falling ends the round out of area
                 * (their boxes), which this fight doesn't play; the computer pilots can fall there. */
                if (ids[si] != 21 && ids[si] != 77) EXPECT(far <= reach * 1415 / 1000 && low <= sg.hi[1]);
            }
            free(o); free(g); free(t);
            acr_gen1_stage_free(&sg);
        }
    }

    acr_gen1_stage_free(&st);
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("gen1 stage: all passed\n");
    return 0;
}
