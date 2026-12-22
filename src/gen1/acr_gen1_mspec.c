/* Mission specs: reading and playing (acr_gen1_mspec.h). */
#include "acr_gen1_mspec.h"

#include <stdlib.h>
#include <string.h>

#include "acr_gen1_battle.h"
#include "acr_gen1_marine.h"
#include "acr_gen1_carrier.h"
#include "acr_gen1_film.h"
#include "acr_gen1_gimmick.h"
#include "acr_gen1_stage.h"

#define JSMN_STATIC
#include "../third_party/jsmn/jsmn.h"

/* ---------------------------------------------------------------- sections */

static const char *next_line(const char *p) {
    while (*p && *p != '\n') ++p;
    return *p ? p + 1 : p;
}

/* sections.txt (acr-import, acr_stages_moa.c):
 *   section <n> <flags> <lo x y z> <hi x y z> <centre x y z> <links> <link...>
 *   point <n> <type> <class> <flags> <radius> <height> <x y z> <14 bytes> */
int acr_gen1_sections_parse(const char *text, acr_gen1_sections *out) {
    memset(out, 0, sizeof *out);
    for (const char *p = text; p && *p; p = next_line(p)) {
        if (strncmp(p, "point ", 6) == 0) {      /* point <n> <type> <class> <flags> <radius> <height> <x y z> <14 bytes> */
            char *q = (char *)p + 6;
            const long n = strtol(q, &q, 10);
            long v[9 + 14];
            const long type = strtol(q, &q, 10), cls = strtol(q, &q, 10);
            for (int k = 0; k < 3 + 3; ++k) v[k] = strtol(q, &q, 10);
            for (int k = 6; k < 9 + 14; ++k) v[k] = strtol(q, &q, 10);
            if (n < 0 || n >= ACR_GEN1_POINTS) continue;
            acr_gen1_point *pt = &out->point[n];
            pt->used = 1; pt->type = (int16_t)type; pt->cls = (int16_t)cls;
            pt->flags = (uint16_t)v[0]; pt->radius = (uint16_t)v[1]; pt->height = (uint16_t)v[2];
            for (int k = 0; k < 3; ++k) pt->pos[k] = (int16_t)v[3 + k];
            for (int k = 0; k < 14; ++k) pt->b[k] = (uint8_t)v[6 + k];
            continue;
        }
        if (strncmp(p, "section ", 8) != 0) continue;
        char *q = (char *)p + 8;
        const long n = strtol(q, &q, 10);
        const unsigned long flags = strtoul(q, &q, 10);
        long v[9];
        for (int k = 0; k < 9; ++k) v[k] = strtol(q, &q, 10);
        const long links = strtol(q, &q, 10);
        if (n < 0 || n >= ACR_GEN1_SECTIONS || links < 0) continue;
        acr_gen1_section *s = &out->s[n];
        for (int k = 0; k < 3; ++k) {
            s->lo[k] = (int16_t)v[k];
            s->hi[k] = (int16_t)v[3 + k];
            s->centre[k] = (int16_t)v[6 + k];
        }
        s->flags = (uint32_t)flags;
        s->link = out->links;
        for (long k = 0; k < links && out->links < ACR_GEN1_SECTION_LINKS; ++k) {
            out->link[out->links++] = (uint16_t)strtoul(q, &q, 10);
            ++s->links;
        }
        if (!s->used) ++out->count;
        s->used = 1;
    }
    return out->count;
}

static int section_holds(const acr_gen1_section *s, const int32_t p[3]) {
    for (int k = 0; k < 3; ++k)
        if (p[k] < s->lo[k] || p[k] > s->hi[k]) return 0;
    return 1;
}

int acr_gen1_section_find(const acr_gen1_sections *ss, int previous, const int32_t p[3]) {
    const acr_gen1_section *prev = previous >= 0 && previous < ACR_GEN1_SECTIONS && ss->s[previous].used
                                       ? &ss->s[previous] : NULL;
    int best = -1, best_score = 0x10000;
    for (int i = 0; i < ACR_GEN1_SECTIONS; ++i) {
        const acr_gen1_section *s = &ss->s[i];
        if (!s->used || (s->flags & 0x200) || !section_holds(s, p)) continue;
        if (!prev) return i;
        int score = 0;
        if (s->flags & 0x4000) score = 0x400;
        else if (i == previous) return i;
        int at = 0;
        for (int k = 0; k < prev->links; ++k)
            if ((ss->link[prev->link + k] & 0x1FF) == i) { at = k + 1; break; }
        score = at ? score + at : 0x4000;
        if (score < best_score) { best_score = score; best = i; }
    }
    if (best >= 0 || !prev) return best;
    /* none holds the point: the nearest centre of the previous one and its links */
    int32_t near = 0x7FFFFFFF;
    for (int k = -1; k < prev->links; ++k) {
        const int i = k < 0 ? previous : (ss->link[prev->link + k] & 0x1FF);
        const acr_gen1_section *s = &ss->s[i];
        if (!s->used || (s->flags & 0x200)) continue;
        int32_t d = 0;
        for (int c = 0; c < 3; ++c) d += s->centre[c] > p[c] ? s->centre[c] - p[c] : p[c] - s->centre[c];
        if (d < near) { near = d; best = i; }
    }
    return best;
}

int acr_gen1_section_of_area(const acr_gen1_sections *ss, const acr_gen1_stage *st, int area) {
    if (!ss || !st || area < 0 || (uint32_t)area >= st->areas) return -1;
    const acr_gen1_stage_area *a = &st->area[area];
    int32_t off[3] = { 0, 0, 0 };
    for (int k = 0; k < st->moveds; ++k)
        if (st->moved[k].area == area) memcpy(off, st->moved[k].off, sizeof off);
    int32_t lo[3], hi[3];
    for (int k = 0; k < 3; ++k) { lo[k] = a->lo[k] - off[k]; hi[k] = a->hi[k] - off[k]; }
    for (int n = 0; n < ACR_GEN1_SECTIONS; ++n) {
        const acr_gen1_section *s = &ss->s[n];
        if (s->used && s->lo[0] == lo[0] && s->lo[1] == lo[1] && s->lo[2] == lo[2] &&
            s->hi[0] == hi[0] && s->hi[1] == hi[1] && s->hi[2] == hi[2]) return n;
    }
    return -1;
}

static void set_bit(uint32_t set[], int i) {
    if (i >= 0 && i < ACR_GEN1_SECTIONS) set[i >> 5] |= 1u << (i & 31);
}
static int get_bit(const uint32_t set[], int i) {
    return i >= 0 && i < ACR_GEN1_SECTIONS && ((set[i >> 5] >> (i & 31)) & 1);
}

void acr_gen1_sections_active(const acr_gen1_sections *ss, int at, uint32_t set[ACR_GEN1_SECTIONS / 32]) {
    memset(set, 0, ACR_GEN1_SECTIONS / 8);
    if (at < 0 || at >= ACR_GEN1_SECTIONS || !ss->s[at].used) return;
    const acr_gen1_section *s = &ss->s[at];
    set_bit(set, at);
    for (int k = 0; k < s->links; ++k) {
        const uint16_t l = ss->link[s->link + k];
        const int i = l & 0x1FF;
        set_bit(set, i);
        if ((l & 0x8000) && ss->s[i].used)          /* 0x800743EC: that one's links too */
            for (int j = 0; j < ss->s[i].links; ++j) set_bit(set, ss->link[ss->s[i].link + j] & 0x1FF);
    }
}

/* ---------------------------------------------------------------- reading */

typedef struct reader {
    const char *js;
    jsmntok_t *t;
    int n;
    acr_gen1_mspec *s;
    char *err;
    size_t err_size;
    int bad;
} reader;

static int skip(const reader *r, int i) {
    int left = 1;
    while (left > 0 && i < r->n) { left += r->t[i].size; --left; ++i; }
    return i;
}

static int tok_is(const reader *r, int i, const char *str) {
    if (i < 0 || i >= r->n) return 0; /* absent key: get() returns -1 */
    const jsmntok_t *t = &r->t[i];
    const int len = t->end - t->start;
    return t->type == JSMN_STRING && (int)strlen(str) == len && !memcmp(r->js + t->start, str, (size_t)len);
}

static void tok_str(const reader *r, int i, char *out, size_t size) {
    if (!size) return;
    if (i < 0 || i >= r->n) { out[0] = 0; return; }
    const jsmntok_t *t = &r->t[i];
    size_t len = (size_t)(t->end - t->start);
    if (len >= size) len = size - 1;
    memcpy(out, r->js + t->start, len);
    out[len] = 0;
}

/* Value of key `key` in object i, or -1. */
static int get(const reader *r, int i, const char *key) {
    if (i < 0 || i >= r->n || r->t[i].type != JSMN_OBJECT) return -1;
    int k = i + 1;
    for (int e = 0; e < r->t[i].size; ++e) {
        if (k < 0 || k >= r->n - 1) return -1;
        if (tok_is(r, k, key)) return k + 1;
        k = skip(r, k + 1);
    }
    return -1;
}

static long tok_int(const reader *r, int i, long def) {
    if (i < 0 || i >= r->n) return def;
    const jsmntok_t *t = &r->t[i];
    if (t->type != JSMN_PRIMITIVE && t->type != JSMN_STRING) return def;
    char buf[32];
    tok_str(r, i, buf, sizeof buf);
    if (t->type == JSMN_PRIMITIVE && (buf[0] == 't' || buf[0] == 'f' || buf[0] == 'n'))
        return buf[0] == 't' ? 1 : def;
    char *e = NULL;
    const long v = strtol(buf, &e, 0);
    return e == buf ? def : v;
}

static void note(reader *r, const char *what, const char *name) {
    acr_gen1_mspec *s = r->s;
    char buf[32];
    size_t a = strlen(what), b = strlen(name);
    if (a > 8) a = 8;
    if (a + b >= sizeof buf) b = sizeof buf - 1 - a;
    memcpy(buf, what, a);
    memcpy(buf + a, name, b);
    buf[a + b] = 0;
    for (int k = 0; k < s->notes; ++k)
        if (!strcmp(s->note[k], buf)) return;
    if (s->notes < ACR_GEN1_MSPEC_NOTES) memcpy(s->note[s->notes++], buf, a + b + 1);
}

static void fail(reader *r, const char *msg) {
    if (!r->bad && r->err && r->err_size) {
        strncpy(r->err, msg, r->err_size - 1);
        r->err[r->err_size - 1] = 0;
    }
    r->bad = 1;
}

/* One number onto num[]. */
static void push_num(reader *r, long v) {
    acr_gen1_mspec *s = r->s;
    if (s->nums >= ACR_GEN1_MSPEC_NUMS) { fail(r, "too many numbers"); return; }
    s->num[s->nums++] = (int16_t)v;
}

/* A number or a list of numbers into num[]: returns its first, *count. */
static uint16_t numbers(reader *r, int i, uint8_t *count) {
    acr_gen1_mspec *s = r->s;
    const uint16_t first = s->nums;
    *count = 0;
    if (i < 0) return first;
    if (r->t[i].type == JSMN_ARRAY) {
        int k = i + 1;
        for (int e = 0; e < r->t[i].size; ++e) {
            if (s->nums >= ACR_GEN1_MSPEC_NUMS || *count == UINT8_MAX) { fail(r, "too many numbers"); break; }
            s->num[s->nums++] = (int16_t)tok_int(r, k, 0);
            ++*count;
            k = skip(r, k);
        }
    } else if (s->nums < ACR_GEN1_MSPEC_NUMS) {
        s->num[s->nums++] = (int16_t)tok_int(r, i, 0);
        *count = 1;
    } else { fail(r, "too many numbers"); }
    return first;
}

static int flag_index(reader *r, int i) {
    acr_gen1_mspec *s = r->s;
    char name[24];
    tok_str(r, i, name, sizeof name);
    for (int k = 0; k < s->flags; ++k)
        if (!strcmp(s->flag[k], name)) return k;
    if (s->flags >= ACR_GEN1_MSPEC_FLAGS) { fail(r, "too many flags"); return 0; }
    memcpy(s->flag[s->flags], name, sizeof name);
    return s->flags++;
}

static int event_index(reader *r, int i) {
    char id[24];
    tok_str(r, i, id, sizeof id);
    for (int k = 0; k < r->s->events; ++k)
        if (!strcmp(r->s->ev[k].id, id)) return k;
    note(r, "event?", id);
    return -1;
}

static uint16_t new_cond(reader *r, uint8_t op) {
    acr_gen1_mspec *s = r->s;
    if (s->conds >= ACR_GEN1_MSPEC_CONDS) { fail(r, "too many conditions"); return 0; }
    acr_gen1_mspec_cond *c = &s->cond[s->conds];
    memset(c, 0, sizeof *c);
    c->op = op;
    return s->conds++;
}

static uint16_t cond_of(reader *r, int i);

/* Children into kid[], kept together for the node that holds them. */
static uint16_t group(reader *r, uint8_t op, const uint16_t *kids, int n) {
    if (n == 1 && op == ACR_MSC_ALL) return kids[0];
    const uint16_t c = new_cond(r, op);
    acr_gen1_mspec *s = r->s;
    s->cond[c].first = s->kids;
    for (int k = 0; k < n; ++k) {
        if (s->kids >= ACR_GEN1_MSPEC_CONDS) { fail(r, "too many conditions"); break; }
        s->kid[s->kids++] = kids[k];
        ++s->cond[c].count;
    }
    return c;
}

/* One key of a condition object (key token k, value k + 1); -1 = no node. */
static int cond_key(reader *r, int k) {
    const int v = k + 1;
    acr_gen1_mspec_cond *c;
    uint16_t id;
#define SIMPLE(name_, op_) \
    if (tok_is(r, k, name_)) { id = new_cond(r, op_); r->s->cond[id].a = (int32_t)tok_int(r, v, 0); return id; }
    SIMPLE("ticks_after_load", ACR_MSC_TICKS_AFTER_LOAD)
    SIMPLE("ticks_after_control", ACR_MSC_TICKS_AFTER_CONTROL)
    SIMPLE("left_below", ACR_MSC_LEFT_BELOW)
    SIMPLE("ap_zero", ACR_MSC_AP_ZERO)
    SIMPLE("door_fully_open", ACR_MSC_DOOR_FULLY_OPEN)
    SIMPLE("lift_arrived", ACR_MSC_LIFT_ARRIVED)
    SIMPLE("section_gone", ACR_MSC_SECTION_GONE)
    SIMPLE("player_below_y", ACR_MSC_PLAYER_BELOW_Y)
    SIMPLE("timer_left_le", ACR_MSC_TIMER_LEFT_LE)
    SIMPLE("radio_showing", ACR_MSC_RADIO_SHOWING)
    SIMPLE("player_in_section_box", ACR_MSC_PLAYER_IN_SECTION_BOX)
    SIMPLE("hook_event", ACR_MSC_HOOK_EVENT)
    SIMPLE("player_on_floor", ACR_MSC_PLAYER_ON_FLOOR)
    SIMPLE("damaged", ACR_MSC_DAMAGED)
    SIMPLE("field_left_le", ACR_MSC_FIELD_LEFT_LE)
#undef SIMPLE
    if (tok_is(r, k, "placement_below_y")) {
        const long record = tok_int(r, get(r, v, "placement"), -1);
        const long y = tok_int(r, get(r, v, "y"), 32768);
        if (record < 4 || record >= ACR_GEN1_PLACEMENT_IDS || y < -32768 || y > 32767) {
            fail(r, "invalid placement_below_y");
            return new_cond(r, ACR_MSC_UNSUPPORTED);
        }
        id = new_cond(r, ACR_MSC_PLACEMENT_BELOW_Y);
        r->s->cond[id].a = (int32_t)record;
        r->s->cond[id].b = (int32_t)y;
        return id;
    }
    if (tok_is(r, k, "all_destroyed")) return new_cond(r, ACR_MSC_ALL_DESTROYED);
    if (tok_is(r, k, "radio_idle")) return new_cond(r, ACR_MSC_RADIO_IDLE);
    if (tok_is(r, k, "after_event") || tok_is(r, k, "ticks_after")) {
        const int after = tok_is(r, k, "after_event");
        const int e = event_index(r, after ? v : get(r, v, "event"));
        if (e < 0) return new_cond(r, ACR_MSC_UNSUPPORTED);
        id = new_cond(r, after ? ACR_MSC_AFTER_EVENT : ACR_MSC_TICKS_AFTER);
        c = &r->s->cond[id];
        c->a = e;
        c->b = after ? 0 : (int32_t)tok_int(r, get(r, v, "ticks"), 0);
        return id;
    }
    if (tok_is(r, k, "idle_ticks")) {
        const int e = event_index(r, get(r, v, "after_event"));
        if (e < 0) return new_cond(r, ACR_MSC_UNSUPPORTED);
        id = new_cond(r, ACR_MSC_IDLE_TICKS);
        c = &r->s->cond[id];
        c->a = e;
        c->b = (int32_t)tok_int(r, get(r, v, "ticks"), 0);
        return id;
    }
    if (tok_is(r, k, "every")) {
        const int e = event_index(r, get(r, v, "after_event"));
        if (e < 0) return new_cond(r, ACR_MSC_UNSUPPORTED);
        id = new_cond(r, ACR_MSC_EVERY);
        c = &r->s->cond[id];
        c->a = e;
        c->b = (int32_t)tok_int(r, get(r, v, "first"), 0);
        c->c = (int32_t)tok_int(r, get(r, v, "ticks"), 1);
        if (c->c < 1) c->c = 1;
        return id;
    }
    if (tok_is(r, k, "destroyed") || tok_is(r, k, "deployed_destroyed") || tok_is(r, k, "player_in_section")) {
        id = new_cond(r, tok_is(r, k, "destroyed") ? ACR_MSC_DESTROYED : tok_is(r, k, "deployed_destroyed") ? ACR_MSC_DEPLOYED_DESTROYED : ACR_MSC_PLAYER_IN_SECTION);
        uint8_t n;
        const uint16_t first = numbers(r, v, &n);
        r->s->cond[id].first = first;
        r->s->cond[id].count = n;
        if (tok_is(r, k, "deployed_destroyed")) {
            if (!n) fail(r, "deployed_destroyed needs a record");
            int k = r->t[v].type == JSMN_ARRAY ? v + 1 : v;
            for (int j = 0; j < n; ++j, k = skip(r, k)) {
                const long record = tok_int(r, k, -1);
                if (record < 4 || record >= ACR_GEN1_PLACEMENT_IDS) fail(r, "invalid required record");
            }
        }
        return id;
    }
    if (tok_is(r, k, "point_used")) {
        id = new_cond(r, ACR_MSC_POINT_USED);
        const long p = tok_int(r, v, -1);
        r->s->cond[id].a = (int32_t)p;
        if (p >= 0 && p < ACR_GEN1_POINTS) r->s->usable[p >> 5] |= 1u << (p & 31);
        return id;
    }
    if (tok_is(r, k, "player_near")) {
        id = new_cond(r, ACR_MSC_PLAYER_NEAR);
        r->s->cond[id].a = (int32_t)tok_int(r, get(r, v, "x"), 0);
        r->s->cond[id].b = (int32_t)tok_int(r, get(r, v, "z"), 0);
        r->s->cond[id].c = (int32_t)tok_int(r, get(r, v, "r"), 0);
        return id;
    }
    if (tok_is(r, k, "player_in_area")) {
        id = new_cond(r, ACR_MSC_PLAYER_IN_AREA);
        r->s->cond[id].a = (int32_t)tok_int(r, get(r, v, "x0"), 0);
        r->s->cond[id].b = (int32_t)tok_int(r, get(r, v, "z0"), 0);
        r->s->cond[id].c = (int32_t)tok_int(r, get(r, v, "x1"), 0);
        r->s->cond[id].d = (int32_t)tok_int(r, get(r, v, "z1"), 0);
        return id;
    }
    if (tok_is(r, k, "player_in_box") || tok_is(r, k, "point_gone")) {
        const int box = tok_is(r, k, "player_in_box");
        id = new_cond(r, box ? ACR_MSC_PLAYER_IN_BOX : ACR_MSC_POINT_GONE);
        r->s->cond[id].a = (int32_t)tok_int(r, box ? get(r, v, "point") : v, -1);
        return id;
    }
    if (tok_is(r, k, "section_state")) {
        id = new_cond(r, ACR_MSC_SECTION_STATE);
        r->s->cond[id].a = (int32_t)tok_int(r, get(r, v, "section"), -1);
        const int state = get(r, v, "state");
        const long value = tok_is(r, state, "not 0") ? -1 : tok_int(r, state, -2);
        if (value < -1 || value > 255) fail(r, "invalid section state");
        r->s->cond[id].b = (int32_t)value;
        return id;
    }
    if (tok_is(r, k, "flag")) {
        id = new_cond(r, ACR_MSC_FLAG);
        r->s->cond[id].a = flag_index(r, v);
        return id;
    }
    if (tok_is(r, k, "not")) {
        const uint16_t inner = cond_of(r, v);
        return group(r, ACR_MSC_NOT, &inner, 1);
    }
    if (tok_is(r, k, "all") || tok_is(r, k, "any")) {
        uint16_t kids[16];
        int n = 0, e = v + 1;
        if (r->t[v].type != JSMN_ARRAY || r->t[v].size < 1 || r->t[v].size > 16) {
            fail(r, "condition group must contain 1 to 16 conditions");
            return new_cond(r, ACR_MSC_UNSUPPORTED);
        }
        for (int j = 0; j < r->t[v].size; ++j) {
            if (r->t[e].type != JSMN_OBJECT || !r->t[e].size) {
                fail(r, "condition group child must be a nonempty object");
                return new_cond(r, ACR_MSC_UNSUPPORTED);
            }
            kids[n++] = cond_of(r, e); e = skip(r, e);
        }
        return group(r, tok_is(r, k, "all") ? ACR_MSC_ALL : ACR_MSC_ANY, kids, n);
    }
    if (tok_is(r, k, "note") || tok_is(r, k, "src")) return -1;   /* words for people */
    char name[24];
    tok_str(r, k, name, sizeof name);
    note(r, "cond:", name);
    return new_cond(r, ACR_MSC_UNSUPPORTED);
}

static uint16_t cond_of(reader *r, int i) {
    if (i < 0 || r->t[i].type != JSMN_OBJECT) return new_cond(r, ACR_MSC_TRUE);
    uint16_t kids[16];
    int n = 0, k = i + 1;
    for (int e = 0; e < r->t[i].size; ++e) {
        const int c = cond_key(r, k);
        if (c >= 0) {
            if (n >= 16) { fail(r, "too many condition keys"); break; }
            kids[n++] = (uint16_t)c;
        }
        k = skip(r, k + 1);
    }
    if (!n) return new_cond(r, ACR_MSC_TRUE);
    return group(r, ACR_MSC_ALL, kids, n);
}

static void action(reader *r, int i) {
    acr_gen1_mspec *s = r->s;
    if (s->acts >= ACR_GEN1_MSPEC_ACTS) { fail(r, "too many actions"); return; }
    acr_gen1_mspec_act *a = &s->act[s->acts];
    memset(a, 0, sizeof *a);
    int v;
#define HAS(key_) ((v = get(r, i, key_)) >= 0)
    if (HAS("message")) { a->op = ACR_MSA_MESSAGE; a->a = (int32_t)tok_int(r, v, 0); a->b = (int32_t)tok_int(r, get(r, i, "box"), 0); }
    else if (HAS("spawn")) { a->op = ACR_MSA_SPAWN; a->first = numbers(r, v, &a->count); }
    else if (HAS("start_route") || HAS("remove_unit")) {
        a->op = get(r, i, "start_route") >= 0 ? ACR_MSA_START_ROUTE : ACR_MSA_REMOVE_UNIT;
        a->first = numbers(r, v, &a->count);
        if (!a->count) fail(r, "empty route action");
        for (int k=0;k<a->count;++k) if (s->num[a->first+k]<4 || s->num[a->first+k]>=ACR_GEN1_PLACEMENT_IDS) fail(r,"invalid route action record");
    }
    else if (HAS("respawn_off")) { a->op = ACR_MSA_RESPAWN_OFF; a->first = numbers(r, v, &a->count); }
    else if (HAS("marine_emerge")) {
        a->op = ACR_MSA_MARINE_EMERGE; a->a = (int32_t)tok_int(r, v, -1);
        if (s->slot != 6 || a->a != 6 || strcmp(s->game,"moa")) fail(r,"marine_emerge only valid for MOA-06 record 6");
    }
    else if (HAS("cutscene")) {
        a->op = ACR_MSA_CUTSCENE;
        a->a = (int32_t)tok_int(r, v, 0);
        /* Its hook: played when the spec says what it does ("hook_does"). */
        int known = 0;
        for (int c = 0; c < s->cuts; ++c) known |= s->cut[c].n == a->a && s->cut[c].hook_acts;
        if (get(r, i, "hook") >= 0 && !known) note(r, "skip:", "cutscene hook");
    }
    else if (HAS("end")) { a->op = ACR_MSA_END; a->a = tok_is(r, v, "failed"); }
    else if (HAS("set_flag")) { a->op = ACR_MSA_SET_FLAG; a->a = flag_index(r, v); }
    else if (HAS("clear_flag")) { a->op = ACR_MSA_CLEAR_FLAG; a->a = flag_index(r, v); }
    else if (HAS("start_timer")) {
        a->op = ACR_MSA_START_TIMER;
        a->a = (int32_t)tok_int(r, get(r, v, "ticks"), 0);
        a->b = (int32_t)tok_int(r, get(r, v, "message"), -1);
        a->c = (int32_t)tok_int(r, get(r, v, "code"), 0x100);
    }
    else if (HAS("stop_timer")) a->op = ACR_MSA_STOP_TIMER;
    else if (HAS("music")) { a->op = ACR_MSA_MUSIC; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("sound")) { a->op = ACR_MSA_SOUND; a->a = (int32_t)tok_int(r, v, 0); }
    /* (Until chat 4b the second of each pair below lost its value: `v` was
     * overwritten by a repeated look-up of the first key, so respawn_off and
     * section_command read an empty list and did nothing.) */
    else if (HAS("unlock")) {
        a->op = ACR_MSA_UNLOCK;
        const int mode = get(r, v, "stays_open");
        if (mode >= 0) {
            const long value = tok_int(r, mode, -1);
            if (value < 0 || value > 255) fail(r, "invalid stays_open byte");
            else a->c = (int32_t)value + 1; /* zero means preserve the existing parameter */
        }
        a->first = numbers(r, get(r, v, "sections"), &a->count);
        a->a = (int32_t)tok_int(r, get(r, v, "message"), 0);
        a->b = get(r, v, "pieces") >= 0;   /* our mission files: the pieces moving with it too */
    }
    else if (HAS("lock")) {
        a->op = ACR_MSA_LOCK;
        a->first = numbers(r, get(r, v, "sections"), &a->count);
        a->a = (int32_t)tok_int(r, get(r, v, "message"), 1);
    }
    else if (HAS("section_command")) {
        a->op = ACR_MSA_SECTION_COMMAND;
        a->first = numbers(r, get(r, v, "sections"), &a->count);
        a->a = (int32_t)tok_int(r, get(r, v, "cmd"), 0);
    }
    else if (HAS("remove_lift")) { a->op = ACR_MSA_REMOVE_LIFT; a->a = (int32_t)tok_int(r, v, -1); }
    else if (HAS("remove_point")) { a->op = ACR_MSA_REMOVE_POINT; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("give_part")) { a->op = ACR_MSA_GIVE_PART; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("raven_beaten")) { a->op = ACR_MSA_RAVEN_BEATEN; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("ignore_pad")) {
        a->op = ACR_MSA_IGNORE_PAD;
        const long duration = tok_int(r, v, 0);
        if (duration < 1 || duration > 65535) note(r, "bad:", "ignore_pad duration");
        else a->a = (int32_t)duration;
    }
    else if (HAS("hold_controls")) { a->op = ACR_MSA_HOLD_CONTROLS; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("fade")) {
        a->op = ACR_MSA_FADE;
        a->a = (int32_t)tok_int(r, get(r, v, "ticks"), 0);
        const int to = get(r, v, "to"), from = get(r, v, "from");
        a->b = to >= 0 && tok_is(r, to, "white") ? 1 : from >= 0 && tok_is(r, from, "black") ? 2
             : from >= 0 && tok_is(r, from, "white") ? 3 : 0;
    }
    else if (HAS("fall")) {
        a->op = ACR_MSA_FALL;
        a->a = (int32_t)tok_int(r, get(r, v, "model"), 72);
        a->b = (int32_t)tok_int(r, get(r, v, "from_point"), -1);
        a->c = (int32_t)tok_int(r, get(r, v, "to_point"), -1);
        a->d = (int32_t)tok_int(r, get(r, v, "speed"), 128);
        const long ticks = tok_int(r, get(r, v, "ticks"), 0);
        a->first = (uint16_t)(ticks < 0 ? 0 : ticks > 2000 ? 2000 : ticks);
    }
    else if (HAS("keep_alive")) { a->op = ACR_MSA_KEEP_ALIVE; a->a = (int32_t)tok_int(r, v, 0); }
    else if (HAS("freeze")) { a->op = ACR_MSA_FREEZE; a->first = numbers(r, v, &a->count); }
    else if (HAS("thaw")) { a->op = ACR_MSA_THAW; a->first = numbers(r, v, &a->count); }
    else if (HAS("break_sections")) { a->op = ACR_MSA_BREAK_SECTIONS; a->first = numbers(r, v, &a->count); }
    else if (HAS("harden")) { a->op = ACR_MSA_HARDEN; a->first = numbers(r, v, &a->count); }
    else if (HAS("streaks")) {
        /* m14 0x800A2564: from each point, shot D row `row` at the player.
         * The D table (0x80097DCC) is the engine's: only row 2 is read
         * (speed 900, m14 spec "effects"). */
        a->op = ACR_MSA_STREAKS;
        a->first = numbers(r, get(r, v, "from_points"), &a->count);
        const int hit = get(r, v, "hit"), at = get(r, v, "at"), shot = get(r, v, "shot");
        a->a = (int32_t)tok_int(r, get(r, hit, "attack"), 0);
        a->b = (int32_t)tok_int(r, get(r, v, "reach"), 10000);
        a->d = (int32_t)tok_int(r, get(r, hit, "impact"), 0);
        const long row = tok_int(r, get(r, v, "row"), -1);
        a->c = shot >= 0 && tok_is(r, shot, "D") && row == 2 ? 900 : 0;
        if (!a->c) { note(r, "act:", "streaks (shot row)"); a->c = 900; }
        if (at >= 0 && !tok_is(r, at, "player")) note(r, "act:", "streaks (not at player)");
        if (tok_int(r, get(r, hit, "flags"), 0x17) & 0x20) note(r, "act:", "streaks (energy)");
    }
    else if (HAS("note")) a->op = ACR_MSA_NOTE;
    else {
        char name[24] = "?";
        if (r->t[i].type == JSMN_OBJECT && r->t[i].size) tok_str(r, i + 1, name, sizeof name);
        note(r, "act:", name);
        a->op = ACR_MSA_NOTE;
    }
#undef HAS
    ++s->acts;
}

typedef struct kind_name { const char *name; uint8_t kind; } kind_name;
static const kind_name k_kinds[] = {
    { "prop", ACR_GEN1_KIND_PROP }, { "vehicle", ACR_GEN1_KIND_PROP }, { "mt-short", ACR_GEN1_KIND_MT_SHORT },
    { "cannon-20000", ACR_GEN1_KIND_CANNON }, { "launcher", ACR_GEN1_KIND_LAUNCHER },
    { "mt-short-b", ACR_GEN1_KIND_MT_SHORT_B }, { "turret-burst", ACR_GEN1_KIND_TURRET_BURST },
    { "turret-single", ACR_GEN1_KIND_TURRET_SINGLE },
    { "turret-b", ACR_GEN1_KIND_TURRET_B },        /* enemy-units.md 8a; the range is the placement's word 15 (chat 4r) */
    { "flyer-indoor", ACR_GEN1_KIND_FLYER_INDOOR }, /* enemy-units.md 8e, read line by line in chat 4s */
    { "emitter-3", ACR_GEN1_KIND_EMITTER },
    { "big-mt", ACR_GEN1_KIND_BIG_MT },
    { "drone-missile", ACR_GEN1_KIND_DRONE },
    { "flyer-gun-missile", ACR_GEN1_KIND_MISSILE_FLYER },
    { "hover-gun-shell", ACR_GEN1_KIND_HOVER },   /* enemy-units.md 8f, read line by line in chat 4u */
    { "mt-7000", ACR_GEN1_KIND_MT_7000 },    /* enemy-units.md 8c: the light MT, same fire rule as the platform MT brain */
    { "aim-marker", ACR_GEN1_KIND_AIM_MARKER },   /* enemy-units.md 8a, "Mission 1's own target picker" */
    { "heli-gun-bomb", ACR_GEN1_KIND_HELI },      /* enemy-units.md 8d, read again in chat 4h */
    { "enemy-ac", ACR_GEN1_KIND_ENEMY_AC },       /* enemy-ac.md 4, 5, 12 (chat 4l: moves and thinks; chat 4m: gun, launcher, cannon) */
};
static const char *const k_roles[] = { "enemy", "target", "ally", "prop", "vehicle", "cutscene" };

/* Timed single-actor shots use the existing placement, move and
 * radio tracks. Do not silently advance unsupported stage commands. */
/* The legacy reader accepts strings and booleans and casts to short.
 * Timed keys must be exact JSON integers before any narrowing. */
static int shot_integer(const reader *r, int token) {
    if (token < 0 || token >= r->n || r->t[token].type != JSMN_PRIMITIVE) return INT32_MIN;
    const jsmntok_t *t = &r->t[token];
    const char *p = r->js + t->start, *end = r->js + t->end;
    const int negative = p < end && *p == '-';
    if (negative) ++p;
    if (p == end || end-p > 5 || (*p == '0' && p+1 < end)) return INT32_MIN;
    int value = 0;
    for (; p < end; ++p) {
        if (*p < '0' || *p > '9') return INT32_MIN;
        value = value*10 + (*p-'0');
    }
    return negative ? -value : value;
}

static int shot_vector(const reader *r, int a, int16_t *dest, int count) {
    if (a < 0 || a >= r->n || r->t[a].type != JSMN_ARRAY || r->t[a].size != count) return 0;
    for (int k = 0; k < count; ++k) {
        const int v = shot_integer(r,a+1+k);
        if (v < INT16_MIN || v > INT16_MAX) return 0;
        dest[k] = (int16_t)v;
    }
    return 1;
}

static void read_actor_shot(reader *r, int cut, int obj, int c) {
    acr_gen1_mspec *s = r->s;
    acr_gen1_actor_shot *a = &s->shot[c];
    const int anim = shot_integer(r,get(r,obj,"animation"));
    const int ticks = shot_integer(r,get(r,cut,"ticks"));
    int16_t record;
    if (r->bad || ticks < 1 || ticks > UINT16_MAX || shot_integer(r,get(r,cut,"n")) != s->cut[c].n ||
        !shot_vector(r,get(r,cut,"takes"),&record,1) || get(r,cut,"sections") >= 0 ||
        get(r,cut,"hook_does") >= 0 || s->cut[c].moves > 1) {
        fail(r,"actor_shot requires one placement, valid timing and no stage or hook actions");
        return;
    }
    if (record < 4 || record > 255 || anim < 0 || anim >= 64 ||
        !shot_vector(r,get(r,obj,"eye"),a->eye,3) || !shot_vector(r,get(r,obj,"aim"),a->aim,3) ||
        (a->eye[0] == a->aim[0] && a->eye[2] == a->aim[2])) {
        fail(r,"invalid actor_shot placement, animation or camera");
        return;
    }
    const int moves = get(r,cut,"moves");
    if (moves >= 0) {
        int16_t xyz[3], rot[3];
        const int move = moves+1, rotation = get(r,move,"rotation");
        if (r->t[moves].type != JSMN_ARRAY || r->t[moves].size != 1 ||
            shot_integer(r,get(r,move,"placement")) != record ||
            !shot_vector(r,get(r,move,"put_at"),xyz,3) ||
            (rotation >= 0 && (!shot_vector(r,rotation,rot,3) || rot[0] || rot[2]))) {
            fail(r,"actor_shot requires one literal destination and yaw-only rotation");
            return;
        }
    }
    const int radio = get(r,cut,"radio");
    if (radio >= 0 && (r->t[radio].type != JSMN_ARRAY || r->t[radio].size != s->cut[c].radios)) {
        fail(r,"invalid actor_shot radio track");
        return;
    }
    int key = radio+1;
    for (int j = 0; j < s->cut[c].radios; ++j, key = skip(r,key)) {
        const int frame = shot_integer(r,get(r,key,"tick")), line = shot_integer(r,get(r,key,"line"));
        if (frame < 0 || frame >= ticks || frame > INT16_MAX || line < 0 || line >= ACR_GEN1_MSPEC_LINES) {
            fail(r,"invalid actor_shot radio key");
            return;
        }
    }
    if (get(r,obj,"travel") >= 0) {
        if (!tok_is(r,get(r,obj,"travel"),"linear") || s->cut[c].moves != 1 ||
            s->num[s->cut[c].move_first+1] != ACR_GEN1_MSPEC_PUT_AT) {
            fail(r,"linear actor_shot requires one literal destination");
            return;
        }
        a->travel = 1;
    }
    const int sound = get(r,obj,"sound");
    if (sound >= 0) {
        int16_t cue[4];
        if (!shot_vector(r,sound,cue,4) || cue[0] != 11 || cue[1] < 1 || cue[1] > 127 ||
            cue[2] <= 0 || cue[3] < cue[2]) {
            fail(r,"invalid actor_shot boost sound");
            return;
        }
        a->sound = (uint8_t)cue[0];
        a->volume = (uint8_t)cue[1];
        a->cut = (uint16_t)cue[2];
        a->fade = (uint16_t)cue[3];
    }
    a->record = (uint8_t)record;
    a->animation = (uint8_t)anim;
}

int acr_gen1_mspec_parse(const char *json, size_t len, acr_gen1_mspec *out, char *err, size_t err_size) {
    memset(out, 0, sizeof *out);
    if (err && err_size) err[0] = 0;
    jsmn_parser p;
    jsmn_init(&p);
    const int need = jsmn_parse(&p, json, len, NULL, 0);
    if (need <= 0) {
        if (err && err_size) strncpy(err, "not JSON", err_size - 1);
        return 0;
    }
    jsmntok_t *t = malloc(sizeof *t * (size_t)need);
    if (!t) return 0;
    jsmn_init(&p);
    reader r = { json, t, jsmn_parse(&p, json, len, t, (unsigned)need), out, err, err_size, 0 };
    if (r.n <= 0 || t[0].type != JSMN_OBJECT || !tok_is(&r, get(&r, 0, "format"), "acg1-mission-spec/1")) {
        fail(&r, "not an acg1-mission-spec/1 file");
        free(t);
        return 0;
    }
    tok_str(&r, get(&r, 0, "game"), out->game, sizeof out->game);
    out->slot = (uint8_t)tok_int(&r, get(&r, 0, "slot"), 0);
    tok_str(&r, get(&r, 0, "name"), out->name, sizeof out->name);
    out->full = tok_is(&r, get(&r, 0, "detail"), "full");
    {
        const int ss = get(&r, 0, "start_sequence");
        out->no_start = (uint8_t)(ss >= 0 && t[ss].type == JSMN_PRIMITIVE && json[t[ss].start] == 'f');
    }
    const int start = get(&r, get(&r, 0, "player"), "start");
    out->player_start = (uint8_t)tok_int(&r, get(&r, start, "placement"), 0);
    out->rides_lift = (int16_t)tok_int(&r, get(&r, start, "rides_lift"), -1);

    /* Explicit deployment overrides, independently of the disc's late flag. */
    const int scripted = get(&r, 0, "scripted_records");
    if (scripted >= 0) {
        if (t[scripted].type != JSMN_ARRAY || t[scripted].size > ACR_GEN1_PLACEMENT_IDS - 4)
            fail(&r, "invalid scripted_records list");
        else {
            int k = scripted + 1;
            for (int j = 0; j < t[scripted].size; ++j, k = skip(&r, k)) {
                const long record = tok_int(&r, k, -1);
                if (record < 4 || record >= ACR_GEN1_PLACEMENT_IDS || acr_gen1_placement_has(out->later, (int)record))
                    fail(&r, "invalid or duplicate scripted record");
                else acr_gen1_placement_set(&out->later, (int)record);
            }
        }
    }
    const int routes = get(&r, 0, "routes");
    if (routes >= 0) {
        if (t[routes].type != JSMN_ARRAY || t[routes].size > ACR_GEN1_MSPEC_ROUTES) fail(&r,"invalid routes array");
        else for (int j=0,k=routes+1;j<t[routes].size;++j,k=skip(&r,k)) {
            long record=tok_int(&r,get(&r,k,"record"),-1), first=tok_int(&r,get(&r,k,"first"),-1);
            long type=tok_int(&r,get(&r,k,"type"),-1), speed=tok_int(&r,get(&r,k,"speed"),-1);
            if (record<4 || record>=ACR_GEN1_PLACEMENT_IDS || first<=0 || first>=ACR_GEN1_POINTS || type<0 || type>255 || speed<=0 || speed>256) { fail(&r,"invalid route fields"); break; }
            for(int n=0;n<out->routes;++n) if(out->route[n].record==record) fail(&r,"duplicate route record");
            acr_gen1_mspec_route *rr=&out->route[out->routes++];
            rr->record=(uint8_t)record; rr->first=(uint8_t)first; rr->type=(int16_t)type; rr->speed=(uint16_t)speed;
            const int aut=get(&r,k,"automatic"), rem=get(&r,k,"remove_on_escape");
            rr->automatic=aut>=0 && t[aut].type==JSMN_PRIMITIVE && json[t[aut].start]=='t';
            rr->remove_on_escape=rem>=0 && t[rem].type==JSMN_PRIMITIVE && json[t[rem].start]=='t';
        }
    }
    int v = get(&r, 0, "units");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size; ++e, k = skip(&r, k)) {
            if (out->units >= ACR_GEN1_MSPEC_UNITS) break;
            acr_gen1_mspec_unit *u = &out->unit[out->units++];
            u->type = (uint8_t)tok_int(&r, get(&r, k, "type"), 0);
            tok_str(&r, get(&r, k, "kind"), u->kind_name, sizeof u->kind_name);
            u->kind = ACR_GEN1_KIND_OTHER;
            for (size_t j = 0; j < sizeof k_kinds / sizeof k_kinds[0]; ++j)
                if (!strcmp(k_kinds[j].name, u->kind_name)) u->kind = k_kinds[j].kind;
            if (u->kind == ACR_GEN1_KIND_OTHER) note(&r, "kind:", u->kind_name);
            const int role = get(&r, k, "role");
            for (size_t j = 0; role >= 0 && j < sizeof k_roles / sizeof k_roles[0]; ++j)
                if (tok_is(&r, role, k_roles[j])) u->role = (uint8_t)j;
            const int wr = get(&r, k, "wreck");
            u->wreck = (uint8_t)(wr >= 0 && tok_is(&r, wr, "placement"));
            const int ac = get(&r, k, "ac");
            if (ac >= 0) {
                const int wg = get(&r, ac, "waypoint_group");
                u->wp_group = (uint8_t)tok_int(&r, wg, 0);
                u->wp_first = out->nums;
                if (wg >= 0 && t[wg].type == JSMN_OBJECT) {   /* by placement (m17) */
                    int e2 = wg + 1;
                    for (int j = 0; j < t[wg].size && u->wp_recs < 64; ++j, e2 = skip(&r, e2 + 1)) {
                        push_num(&r, tok_int(&r, e2, -1));
                        push_num(&r, tok_int(&r, e2 + 1, 0));
                        ++u->wp_recs;
                    }
                }
                u->fly = (uint16_t)tok_int(&r, get(&r, ac, "fly_height_range"), 0);
                const int from = get(&r, ac, "fly_height_from");
                u->from_floor = (uint8_t)(from >= 0 && tok_is(&r, from, "own floor"));
            }
        }
    }
    v = get(&r, 0, "cutscenes");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size && out->cuts < ACR_GEN1_MSPEC_CUTS; ++e, k = skip(&r, k)) {
            uint8_t n;
            out->cut[out->cuts].n = (uint8_t)tok_int(&r, get(&r, k, "n"), 0);
            out->cut[out->cuts].ticks = (uint16_t)tok_int(&r, get(&r, k, "ticks"), 0);
            out->cut[out->cuts].first = numbers(&r, get(&r, k, "takes"), &n);
            out->cut[out->cuts].count = n;
            /* What a skipped cutscene leaves behind: its radio lines and its
             * map section commands (track words 1009, mission-spec.md 3.8). */
            int l = get(&r, k, "radio");
            out->cut[out->cuts].radio_first = out->nums;
            if (l >= 0 && t[l].type == JSMN_ARRAY) {
                int e2 = l + 1;
                for (int j = 0; j < t[l].size && out->cut[out->cuts].radios < 255; ++j, e2 = skip(&r, e2)) {
                    push_num(&r, tok_int(&r, get(&r, e2, "tick"), 0));
                    push_num(&r, tok_int(&r, get(&r, e2, "line"), 0));
                    ++out->cut[out->cuts].radios;
                }
            }
            l = get(&r, k, "sections");
            out->cut[out->cuts].sec_first = out->nums;
            if (l >= 0 && t[l].type == JSMN_ARRAY) {
                int e2 = l + 1;
                for (int j = 0; j < t[l].size && out->cut[out->cuts].secs < 255; ++j, e2 = skip(&r, e2)) {
                    push_num(&r, tok_int(&r, get(&r, e2, "tick"), 0));
                    push_num(&r, tok_int(&r, get(&r, e2, "section"), -1));
                    push_num(&r, tok_int(&r, get(&r, e2, "cmd"), 0));
                    ++out->cut[out->cuts].secs;
                }
            }
            /* "moves": {"placement", "put_at_point" | "key_to_point" | "put_at", "rotation"}:
             * put_at is a place of its own ([x, y, z], game axes: m4's film 1 keys Regulon to
             * (-8000, 0, 4000) with command 0, not a point). */
            l = get(&r, k, "moves");
            out->cut[out->cuts].move_first = out->nums;
            if (l >= 0 && t[l].type == JSMN_ARRAY) {
                int e2 = l + 1;
                for (int j = 0; j < t[l].size && out->cut[out->cuts].moves < 255; ++j, e2 = skip(&r, e2)) {
                    int pt = get(&r, e2, "put_at_point");
                    if (pt < 0) pt = get(&r, e2, "key_to_point");
                    const int rot = get(&r, e2, "rotation"), at = get(&r, e2, "put_at");
                    const int lit = at >= 0 && t[at].type == JSMN_ARRAY && t[at].size >= 3;
                    push_num(&r, tok_int(&r, get(&r, e2, "placement"), -1));
                    push_num(&r, lit ? ACR_GEN1_MSPEC_PUT_AT : tok_int(&r, pt, -1));
                    push_num(&r, rot >= 0 && t[rot].type == JSMN_ARRAY && t[rot].size >= 2 ? tok_int(&r, skip(&r, rot + 1), 0) & 4095 : -1);
                    for (int c = 0, a2 = lit ? at + 1 : -1; c < 3; ++c, a2 = lit ? skip(&r, a2) : -1)
                        push_num(&r, lit ? tok_int(&r, a2, 0) : 0);
                    ++out->cut[out->cuts].moves;
                }
            }
            /* "hook_does": [{"tick", "do": [...]}]: the actions, in order. */
            l = get(&r, k, "hook_does");
            out->cut[out->cuts].hook_first = out->acts;
            if (l >= 0 && t[l].type == JSMN_ARRAY) {
                int e2 = l + 1;
                for (int j = 0; j < t[l].size; ++j, e2 = skip(&r, e2)) {
                    const int d = get(&r, e2, "do");
                    if (d < 0 || t[d].type != JSMN_ARRAY) continue;
                    int a = d + 1;
                    for (int q = 0; q < t[d].size; ++q, a = skip(&r, a)) action(&r, a);
                }
            }
            out->cut[out->cuts].hook_acts = (uint8_t)(out->acts - out->cut[out->cuts].hook_first);
            const int shot = get(&r,k,"actor_shot");
            if (shot >= 0) read_actor_shot(&r,k,shot,out->cuts);
            const int before=get(&r,k,"before_start");
            const int held=before>=0 && tok_is(&r,before,"held_radio");
            if (held || (before>=0 && tok_is(&r,before,"radio"))) {
                const int c=out->cuts;
                if (out->no_start || out->intro_radio || out->held_intro || !out->cut[c].ticks ||
                    out->shot[c].record || (!held && out->cut[c].count) ||
                    out->cut[c].moves || out->cut[c].secs || out->cut[c].hook_acts)
                    fail(&r,"before_start allows only radio and takes with a normal start");
                for (int j=0;j<out->cut[c].radios;++j) {
                    const int at=out->num[out->cut[c].radio_first+2*j];
                    if (at<0 || at>=out->cut[c].ticks) fail(&r,"intro line outside film");
                }
                if (held) out->held_intro=(uint8_t)(c+1);
                else out->intro_radio=(uint8_t)(c+1);
            }
            ++out->cuts;
        }
    }
    v = get(&r, 0, "effects");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size; ++e, k = skip(&r, k)) {
            const int kind = get(&r, k, "kind");
            if (kind >= 0 && tok_is(&r, kind, "smoke_emitter")) out->smoke_wrecks = 1;
            else if (kind >= 0 && tok_is(&r, kind, "wreck_smoke")) {
                const int ty = get(&r, k, "types");
                if (ty >= 0 && t[ty].type == JSMN_ARRAY) {
                    int e2 = ty + 1;
                    for (int j = 0; j < t[ty].size; ++j, e2 = skip(&r, e2)) {
                        const long type = tok_int(&r, e2, -1);
                        if (type >= 0 && type < 32) out->wreck_smoke |= 1u << type;
                    }
                }
            }
            else if (kind >= 0 && tok_is(&r, kind, "hull_smoke") && get(&r, k, "pieces") >= 0 &&
                     t[get(&r, k, "pieces")].type == JSMN_ARRAY) {
                const int ps = get(&r, k, "pieces");
                out->hull.small_ticks = (uint8_t)tok_int(&r, get(&r, k, "small_ticks"), 41);
                out->hull.small_every = (uint8_t)tok_int(&r, get(&r, k, "small_every"), 4);
                out->hull.small_reach = (int16_t)tok_int(&r, get(&r, k, "small_reach"), 500);
                out->hull.smoke_every = (uint8_t)tok_int(&r, get(&r, k, "smoke_every"), 5);
                out->hull.big_sound = (int16_t)tok_int(&r, get(&r, k, "big_sound"), -1);
                if (!out->hull.small_every) out->hull.small_every = 1;
                if (!out->hull.smoke_every) out->hull.smoke_every = 1;
                int pc = ps + 1;
                for (int j = 0; j < t[ps].size; ++j, pc = skip(&r, pc)) {
                    if (out->hull.pieces >= ACR_GEN1_MSPEC_HULL) break;
                    const int pts = get(&r, pc, "points");
                    const long sec = tok_int(&r, get(&r, pc, "section"), -1);
                    if (sec < 0) continue;
                    out->hull.piece[out->hull.pieces].section = (int16_t)sec;
                    uint8_t n = 0;
                    if (pts >= 0 && t[pts].type == JSMN_ARRAY) {
                        int e2 = pts + 1;
                        for (int q = 0; q < t[pts].size && n < ACR_GEN1_MSPEC_HULL_POINTS; ++q, e2 = skip(&r, e2)) {
                            const long pn = tok_int(&r, e2, -1);
                            if (pn >= 0 && pn < ACR_GEN1_POINTS) out->hull.piece[out->hull.pieces].point[n++] = (uint8_t)pn;
                        }
                    }
                    out->hull.piece[out->hull.pieces].points = n;
                    ++out->hull.pieces;
                }
            }
            /* "streaks": the rule of the "streaks" action, played there. */
            else if (kind >= 0 && tok_is(&r, kind, "streaks")) continue;
            else if (kind >= 0) { char name[24]; tok_str(&r, kind, name, sizeof name); note(&r, "fx:", name); }
        }
    }
    /* Gimmicks the runner plays: a ship's "steer". The rest (the hull, the
     * hatch, the lift) are the map's own and run from its import. */
    v = get(&r, 0, "gimmicks");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size; ++e, k = skip(&r, k)) {
            /* "broken": "stays": its sections ("section" or "sections"). */
            const int br = get(&r, k, "broken");
            if (br >= 0 && tok_is(&r, br, "stays")) {
                const int one = get(&r, k, "section"), many = get(&r, k, "sections");
                if (one >= 0 && out->stay_count < ACR_GEN1_MSPEC_STAYS)
                    out->stays[out->stay_count++] = (int16_t)tok_int(&r, one, -1);
                if (many >= 0 && t[many].type == JSMN_ARRAY) {
                    int e2 = many + 1;
                    for (int j = 0; j < t[many].size && out->stay_count < ACR_GEN1_MSPEC_STAYS; ++j, e2 = skip(&r, e2))
                        out->stays[out->stay_count++] = (int16_t)tok_int(&r, e2, -1);
                }
            } else if (br >= 0) note(&r, "gimmick:", "broken (not \"stays\")");
            const int st = get(&r, k, "steer");
            if (st < 0) continue;
            const int secs = get(&r, k, "sections"), then = get(&r, st, "then");
            if (secs < 0 || t[secs].type != JSMN_ARRAY || t[secs].size < 1) { note(&r, "gimmick:", "steer (no ships)"); continue; }
            int e2 = secs + 1;
            for (int j = 0; j < t[secs].size && out->steer.ships < 2; ++j, e2 = skip(&r, e2))
                out->steer.ship[out->steer.ships++] = (int16_t)tok_int(&r, e2, -1);
            out->steer.toward = (int16_t)tok_int(&r, get(&r, st, "toward_section"), -1);
            out->steer.top = (int16_t)tok_int(&r, get(&r, then, "top_speed"), 0);
            out->steer.after = (int16_t)tok_int(&r, get(&r, then, "after_ticks"), 0);
            out->steer.push = (int16_t)tok_int(&r, get(&r, then, "push"), 0);
            out->steer.jitter = (int16_t)tok_int(&r, get(&r, then, "jitter"), 0);
            out->steer.on = out->steer.toward >= 0;
        }
    }
    /* Events: ids first (after_event may name a later one), then the rest. */
    v = get(&r, 0, "events");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size; ++e, k = skip(&r, k)) {
            if (out->events >= ACR_GEN1_MSPEC_EVENTS) { fail(&r, "too many events"); break; }
            tok_str(&r, get(&r, k, "id"), out->ev[out->events++].id, sizeof out->ev[0].id);
        }
        k = v + 1;
        for (int e = 0; e < out->events; ++e, k = skip(&r, k)) {
            acr_gen1_mspec_event *ev = &out->ev[e];
            ev->once = (uint8_t)tok_int(&r, get(&r, k, "once"), 0);
            ev->when = cond_of(&r, get(&r, k, "when"));
            ev->first_act = (uint8_t)out->acts;
            const int d = get(&r, k, "do");
            if (d >= 0 && t[d].type == JSMN_ARRAY) {
                int a = d + 1;
                for (int j = 0; j < t[d].size; ++j, a = skip(&r, a)) action(&r, a);
            }
            ev->acts = (uint8_t)(out->acts - ev->first_act);
        }
    }
    /* Points the spec plays: a pickup becomes one more event ("when the
     * point is used": its actions, then the point removed if one-shot). */
    v = get(&r, 0, "points");
    if (v >= 0 && t[v].type == JSMN_ARRAY) {
        int k = v + 1;
        for (int e = 0; e < t[v].size; ++e, k = skip(&r, k)) {
            const int role = get(&r, k, "role");
            if (role < 0 || !tok_is(&r, role, "pickup")) continue;
            const long p = tok_int(&r, get(&r, k, "point"), -1);
            if (p < 0 || p >= ACR_GEN1_POINTS) continue;
            if (get(&r, k, "do") < 0) { note(&r, "point:", "pickup (no \"do\")"); continue; }
            if (out->events >= ACR_GEN1_MSPEC_EVENTS || out->pickups >= ACR_GEN1_MSPEC_PICKUPS) { fail(&r, "too many events"); break; }
            acr_gen1_mspec_event *ev = &out->ev[out->events];
            memset(ev, 0, sizeof *ev);
            memcpy(ev->id, "point_", 6);
            ev->id[6] = (char)('0' + p / 100); ev->id[7] = (char)('0' + p / 10 % 10); ev->id[8] = (char)('0' + p % 10);
            const uint16_t c = new_cond(&r, ACR_MSC_POINT_USED);
            out->cond[c].a = (int32_t)p;
            ev->when = c;
            ev->first_act = (uint8_t)out->acts;
            const int d = get(&r, k, "do");
            if (d >= 0 && t[d].type == JSMN_ARRAY) {
                int a = d + 1;
                for (int j = 0; j < t[d].size; ++j, a = skip(&r, a)) action(&r, a);
            }
            int part = 0;
            for (int a = ev->first_act; a < out->acts; ++a)
                if (out->act[a].op == ACR_MSA_GIVE_PART) part = out->act[a].a;
            int once = 1;                                   /* "once": false = it stays and can be used again */
            const int ot = get(&r, k, "once");
            if (ot >= 0) { char w[8]; tok_str(&r, ot, w, sizeof w); once = w[0] != 'f' && w[0] != '0'; }
            if (once && out->acts < ACR_GEN1_MSPEC_ACTS) {
                acr_gen1_mspec_act *a = &out->act[out->acts++];
                memset(a, 0, sizeof *a);
                a->op = ACR_MSA_REMOVE_POINT;
                a->a = (int32_t)p;
            }
            ev->acts = (uint8_t)(out->acts - ev->first_act);
            out->usable[p >> 5] |= 1u << (p & 31);
            out->pickup[out->pickups].point = (uint8_t)p;
            out->pickup[out->pickups].part = (uint8_t)part;
            out->pickup[out->pickups].event = out->events;
            ++out->pickups;
            ++out->events;
        }
    }
    free(t);
    return !r.bad;
}

static int unit_wrecks(const acr_gen1_mspec *s, int type) {
    for (int k = 0; k < s->units; ++k)
        if (s->unit[k].type == type) return s->unit[k].wreck;
    return 0;
}

int acr_gen1_mspec_kind(const acr_gen1_mspec *s, int type, int *role) {
    for (int k = 0; k < s->units; ++k)
        if (s->unit[k].type == type) {
            if (role) *role = s->unit[k].role;
            return s->unit[k].kind;
        }
    if (role) *role = ACR_GEN1_ROLE_ENEMY;
    return ACR_GEN1_KIND_UNKNOWN;
}

/* A placement some {"keep_alive": n} names stands at AP 0 from the
 * start (m17: the hook sets +0x49 = 255 the pass his AP reaches 0, before
 * the engine can take him away; acr_gen1_unit.keep). */
static void keep_alive_field(const acr_gen1_mspec *s, acr_gen1_unit *u) {
    for (int k = 0; k < s->acts; ++k)
        if (s->act[k].op == ACR_MSA_KEEP_ALIVE && s->act[k].a == u->record) u->keep = 1;
}

/* An enemy AC's handler sets these after the library's set-up (m14
 * 0x800A15B4-0x800A15C4), so its first think runs without them. */
static void eac_handler_fields(const acr_gen1_mspec *s, acr_gen1_unit *u) {
    if (!u->eac) return;
    for (int k = 0; k < s->units; ++k)
        if (s->unit[k].type == u->type) {
            u->eac_fly = s->unit[k].fly;
            u->eac_wp_group = s->unit[k].wp_group;
            for (int j = 0; j < s->unit[k].wp_recs; ++j)
                if (s->num[s->unit[k].wp_first + 2 * j] == u->record)
                    u->eac_wp_group = (uint8_t)s->num[s->unit[k].wp_first + 2 * j + 1];
            u->eac_from_floor = s->unit[k].from_floor;
            return;
        }
}

/* ---------------------------------------------------------------- running */

static acr_gen1_unit *unit_of(acr_gen1_battle *b, int record) {
    for (int u = 0; u < b->units; ++u)
        if (b->unit[u].record == record) return &b->unit[u];
    return NULL;
}

/* A placement destroyed (record byte 3). One the engine has no unit for
 * (no model, or not on a floor) counts as destroyed, as one without a
 * handler does in the game. A respawning one (flag 0x10) never is. */
static int gone(acr_gen1_battle *b, int record) {
    const acr_gen1_unit *u = unit_of(b, record);
    if (u && (u->pflags & ACR_GEN1_RECORD_RESPAWN)) return 0;
    return !u || u->down || u->ap <= 0;
}

/* A destroyed respawner whose explosion is over: back to "not made", at
 * its placement, with its AP (0x8007ED68); the spawn rule makes it again. */
static void respawn(acr_gen1_battle *b, int ui) {
    acr_gen1_unit *u = &b->unit[ui];
    u->x = u->px = u->home_x; u->y = u->py = u->home_y; u->z = u->pz = u->home_z;
    u->yaw = u->home_yaw;
    u->ap = u->ap_max;
    u->down = 0;
    u->quiet = 0;
    u->hit_flash = 0;
    u->gun_yaw = u->gun_pitch = 0;
    u->target = -1;
    u->state = ACR_GEN1_UNIT_IDLE;
    u->los = u->los_timer = 0;
    u->smoke = 0;
    u->wait = ACR_GEN1_WAIT_SECTION;
    acr_gen1_unit_set_kind(b, ui, b->mission.spec->slot, u->kind);
    eac_handler_fields(b->mission.spec, u);
    keep_alive_field(b->mission.spec, u);
}

/* Watcher points (class 0xF4): gone once everything they watch is. */
#define POINT_CLASS_WATCHER 0xF4
static int player_at(const acr_gen1_battle *b, int32_t p[3]);
/* The four zero-count Cannon records have an authored proximity handler.
 * Keep its visibility and collision eligibility consistent. */
int acr_gen1_mspec_bomb_visible(const acr_gen1_battle *b, int p) {
    const acr_gen1_mission *m = &b->mission;
    if (!m->run.on || m->end_ticks || !m->spec || m->spec->ours || !m->sections ||
        strcmp(m->spec->game, "moa") || m->spec->slot != 3 || p < 8 || p > 11) return 0;
    const acr_gen1_point *pt = &m->sections->point[p];
    return pt->used && pt->type >= 0 && pt->cls == POINT_CLASS_WATCHER &&
           pt->b[0] == 0 && pt->b[1] == 0 && !((m->run.points_gone[p >> 5] >> (p & 31)) & 1);
}
static void say(acr_gen1_mission *m, int line, int box);
static void post(acr_gen1_mspec_run *run, int kind, int v);
/* FDAT 015: message 0x8100 to one of four section controllers invokes
 * event 0..3. The F4 records are markers, not activation volumes. */
static int cannon_contact(acr_gen1_battle *b, int32_t x, int32_t y, int32_t z, int half, int height) {
    static const int section[] = {143, 146, 147, 150};
    acr_gen1_mission *m = &b->mission;
    if (!m->spec || m->spec->slot != 3 || !m->clock || m->clock <= 10 || acr_gen1_mspec_pad_locked(b)) return 0;
    for (int n = 0; n < 4; ++n) {
        if (!acr_gen1_mspec_bomb_visible(b, 8 + n)) continue;
        const acr_gen1_section *s = &m->sections->s[section[n]];
        if (!s->used || x + half < s->lo[0] || x - half > s->hi[0] ||
            z + half < s->lo[2] || z - half > s->hi[2] || y < s->lo[1] || y - height > s->hi[1]) continue;
        acr_gen1_mspec_remove_point(b, 8 + n);
        post(&m->run, ACR_MSO_SOUND, 77);
        say(m, (m->run.points_gone[0] & 0xf00) == 0xf00 ? 163 : 162, 0);
        return 1;
    }
    return 0;
}

static void watchers_tick(acr_gen1_battle *b) {
    const acr_gen1_sections *ss = b->mission.sections;
    acr_gen1_mspec_run *run = &b->mission.run;
    if (!ss) return;
    for (int p = 0; p < ACR_GEN1_POINTS; ++p) {
        const acr_gen1_point *pt = &ss->point[p];
        if (!pt->used || pt->cls != POINT_CLASS_WATCHER || ((run->points_gone[p >> 5] >> (p & 31)) & 1)) continue;
        const int n = pt->b[1], first = pt->b[2] | pt->b[3] << 8;
        int left = n ? 0 : 1;                               /* none to watch: it stays (0x800A32E4) */
        for (int k = 0; k < n && !left; ++k) {
            if (pt->b[0] == 0) {                            /* map sections */
                const int br = acr_gen1_breakable_find(&b->gim, first + k);
                left = br < 0 || b->gim.breakable[br].hp > 0;
            } else if (pt->b[0] == 1) {                     /* points */
                const int q = first + k;
                left = q < 0 || q >= ACR_GEN1_POINTS || !ss->point[q].used || !((run->points_gone[q >> 5] >> (q & 31)) & 1);
            } else left = 1;
        }
        if (!left) run->points_gone[p >> 5] |= 1u << (p & 31);
    }
}

static void spawn(acr_gen1_unit *u) {
    if (!u || !u->wait || u->down) return;
    u->active = 1;
    u->wait = ACR_GEN1_WAIT_NONE;
    u->age = 0;
}

/* How long line `line` stays on screen (missions/radio-ticks-moa.txt). */
static uint16_t line_life(const acr_gen1_mission *m, int line) {
    const uint16_t *t = m->spec ? m->spec->line_ticks : NULL;
    if (t && line >= 0 && line < ACR_GEN1_MSPEC_LINES && t[line]) return t[line];
    return ACR_GEN1_MSPEC_RADIO_TICKS;
}

static void show_line(acr_gen1_mission *m, int line, int box) {
    acr_gen1_mspec_run *run = &m->run;
    run->radio = (int16_t)line;
    run->radio_box = (uint8_t)box;
    run->radio_left = line_life(m, line);
    ++run->radio_serial;
}

/* The next waiting line takes the box (or none is left). */
static void radio_next(acr_gen1_mission *m) {
    acr_gen1_mspec_run *run = &m->run;
    if (!run->radio_waits) { run->radio = -1; run->radio_left = 0; return; }
    const int line = run->radio_wait[0], box = run->radio_wait_box[0];
    --run->radio_waits;
    for (int k = 0; k < run->radio_waits; ++k) {
        run->radio_wait[k] = run->radio_wait[k + 1];
        run->radio_wait_box[k] = run->radio_wait_box[k + 1];
    }
    show_line(m, line, box);
}

/* Say line `line` with rank `box` (0x80058B1C -> 0x80058770, missions
 * engine FDAT 207). The game keeps 8 message boxes in a ring (0x800AE5D8,
 * 0x14 bytes each: +0x0D rank, +0x10 text; +0xA0 the next free one, +0xA4
 * the one on screen). A new line is dropped when the free one is taken (8
 * lines already), or while any box holds the same line or a higher rank
 * (0x800587A4..0x800587D4); otherwise it waits behind the others. A line
 * with a rank above 0 then clears every box of a lower rank, the one on
 * screen too, and the rest move up (0x80058578): the end's COM lines (rank
 * 200) cut the radio short. How long each line stays: line_life(). */
static void say(acr_gen1_mission *m, int line, int box) {
    acr_gen1_mspec_run *run = &m->run;
    const int showing = run->radio >= 0;
    if (showing + run->radio_waits >= ACR_GEN1_MSPEC_RADIO_QUEUE) return;
    if (showing && (run->radio == line || run->radio_box > box)) return;
    for (int k = 0; k < run->radio_waits; ++k)
        if (run->radio_wait[k] == line || run->radio_wait_box[k] > box) return;
    if (!showing) { show_line(m, line, box); return; }
    run->radio_wait[run->radio_waits] = (int16_t)line;
    run->radio_wait_box[run->radio_waits++] = (uint8_t)box;
    if (!box) return;
    int kept = 0;
    for (int k = 0; k < run->radio_waits; ++k)
        if (run->radio_wait_box[k] >= box) {
            run->radio_wait[kept] = run->radio_wait[k];
            run->radio_wait_box[kept++] = run->radio_wait_box[k];
        }
    run->radio_waits = (uint8_t)kept;
    if (run->radio_box < box) radio_next(m);
}

static void post(acr_gen1_mspec_run *run, int kind, int v) {
    run->out[run->out_serial % ACR_GEN1_MSPEC_OUTBOX].kind = (uint8_t)kind;
    run->out[run->out_serial % ACR_GEN1_MSPEC_OUTBOX].v = (int16_t)v;
    ++run->out_serial;
}

void acr_gen1_mspec_sound(acr_gen1_battle *b, int sound) {
    if (b->mission.run.on) post(&b->mission.run, ACR_MSO_SOUND, sound);
}

/* The player's feet (fighter 0, or the first team-0 fighter standing), game axes. */
static int player_at(const acr_gen1_battle *b, int32_t p[3]) {
    const int n = acr_gen1_battle_fighters(b);
    for (int i = 0; i < n; ++i) {
        const acr_gen1_fighter *f = &b->f[i];
        if (acr_gen1_battle_team(b, i) != 0 || f->ap <= 0) continue;
        p[0] = ACR_GX(f->ac.x / 64); p[1] = f->ac.y / 64; p[2] = f->ac.z / 64;
        return 1;
    }
    return 0;
}

/* The fighter player_at() reads, or -1. */
static int player_fighter(const acr_gen1_battle *b) {
    const int n = acr_gen1_battle_fighters(b);
    for (int i = 0; i < n; ++i)
        if (acr_gen1_battle_team(b, i) == 0 && b->f[i].ap > 0) return i;
    return -1;
}

int acr_gen1_mspec_floor(const acr_gen1_battle *b, int i, int32_t *floor_y, int *section) {
    const acr_gen1_mission *m = &b->mission;
    if (section) *section = -1;
    if (i < 0 || i >= acr_gen1_battle_fighters(b)) return 0;
    const acr_gen1_ac *ac = &b->f[i].ac;
    if (b->stage) {
        const int32_t pos[3] = { ac->x / 64, ac->y / 64, ac->z / 64 };
        int32_t fy = 0;
        int area = -1;
        if (!acr_gen1_stage_floor_probe_area(b->stage, pos, ACR_GEN1_STAGE_PROBE_HALF, ACR_GEN1_STAGE_BOX_HEIGHT,
                                             ACR_GEN1_STAGE_AC_MASK, &fy, &area)) return 0;
        if (floor_y) *floor_y = fy;
        if (section) *section = acr_gen1_section_of_area(m->sections, b->stage, area);
        return 1;
    }
    /* No stage (tests): the open floor, and the section by position. */
    if (floor_y) *floor_y = 0;
    if (section) {
        *section = m->run.player_section;
        if (m->sections) {
            const int32_t gp[3] = { ACR_GX(ac->x / 64), ac->y / 64, ac->z / 64 };
            *section = acr_gen1_section_find(m->sections, m->run.player_section, gp);
        }
    }
    return 1;
}

/* The player's feet within `reach` of the floor under them (either way, not
 * reaching it): m1's win, 0x800A6720-0x800A6754, compares object +0x0A with
 * +0x2C, the floor's height (acr_gen1_mspec_floor). No floor found: not
 * standing. */
static int player_on_floor(const acr_gen1_battle *b, int32_t reach) {
    const int i = player_fighter(b);
    int32_t fy = 0;
    if (i < 0 || !acr_gen1_mspec_floor(b, i, &fy, NULL)) return 0;
    const int32_t d = b->f[i].ac.y / 64 - fy;
    return d < reach && -d < reach;
}

static int cond(acr_gen1_battle *b, int ci) {
    const acr_gen1_mission *m = &b->mission;
    const acr_gen1_mspec *s = m->spec;
    const acr_gen1_mspec_run *run = &m->run;
    const acr_gen1_mspec_cond *c = &s->cond[ci];
    switch (c->op) {
    case ACR_MSC_TRUE: return 1;
    case ACR_MSC_ALL:
        for (int k = 0; k < c->count; ++k) if (!cond(b, s->kid[c->first + k])) return 0;
        return 1;
    case ACR_MSC_ANY:
        for (int k = 0; k < c->count; ++k) if (cond(b, s->kid[c->first + k])) return 1;
        return 0;
    case ACR_MSC_NOT: return !cond(b, s->kid[c->first]);
    case ACR_MSC_TICKS_AFTER_LOAD: return run->tick >= (uint32_t)c->a;
    case ACR_MSC_AFTER_EVENT: return (run->fired >> c->a) & 1;
    case ACR_MSC_TICKS_AFTER_CONTROL: return run->control_at >= 0 && run->tick - (uint32_t)run->control_at >= (uint32_t)c->a;
    case ACR_MSC_TICKS_AFTER:
        return ((run->fired >> c->a) & 1) && run->tick - run->fired_at[c->a] >= (uint32_t)c->b;
    case ACR_MSC_IDLE_TICKS: return ((run->fired >> c->a) & 1) && run->idle[c->a] >= (uint32_t)c->b;
    case ACR_MSC_EVERY: {
        if (!((run->fired >> c->a) & 1)) return 0;
        const uint32_t d = run->tick - run->fired_at[c->a];
        return d >= (uint32_t)c->b && (d - (uint32_t)c->b) % (uint32_t)c->c == 0;
    }
    case ACR_MSC_DEPLOYED_DESTROYED:
    case ACR_MSC_DESTROYED:
        for (int k = 0; k < c->count; ++k) {
            const int record = s->num[c->first + k];
            if (c->op == ACR_MSC_DEPLOYED_DESTROYED) {
                const acr_gen1_unit *u = unit_of(b, record);
                if (!u || u->wait != ACR_GEN1_WAIT_NONE) return 0;
            }
            if (!gone(b, record)) return 0;
        }
        return 1;
    case ACR_MSC_ALL_DESTROYED:
    case ACR_MSC_LEFT_BELOW: {
        int left = 0;
        for (int u = 0; u < b->units; ++u)
            left += b->unit[u].record >= 4 && !b->unit[u].ghost && !gone(b, b->unit[u].record) &&
                    !(b->unit[u].record == run->carrier_record && b->unit[u].quiet && !b->unit[u].active) &&
                    !(s->ours && b->unit[u].team == 0);   /* our files' allies don't hold the win back */
        /* Enemy ACs flown as fighters (our mission files' squad) count too. A
         * disc mission is flown alone (one fighter) or with player 2 (team 0). */
        for (int i = 1; i < acr_gen1_battle_fighters(b); ++i)
            left += acr_gen1_battle_team(b, i) == 1 && b->f[i].ap > 0;
        return c->op == ACR_MSC_ALL_DESTROYED ? left == 0 : left < c->a;
    }
    case ACR_MSC_FIELD_LEFT_LE: {
        int left = 0;
        for (int u = 0; u < b->units; ++u) {
            const acr_gen1_unit *un = &b->unit[u];
            left += un->record >= 4 && !un->ghost && (un->team & 1) && un->wait != ACR_GEN1_WAIT_HIDDEN &&
                    !gone(b, un->record);
        }
        for (int i = 1; i < acr_gen1_battle_fighters(b); ++i)
            left += acr_gen1_battle_team(b, i) == 1 && b->f[i].ap > 0;
        return left <= c->a;
    }
    case ACR_MSC_AP_ZERO: {
        const acr_gen1_unit *u = unit_of(b, c->a);
        return u && u->active && u->ap <= 0;
    }
    case ACR_MSC_DAMAGED: {
        const acr_gen1_unit *u = unit_of(b, c->a);
        return u && u->active && u->wait == ACR_GEN1_WAIT_NONE && u->ap < u->ap_max;
    }
    case ACR_MSC_DOOR_FULLY_OPEN: {
        int d = acr_gen1_door_find(&b->gim,c->a);
        return d >= 0 && b->gim.door[d].ticks && b->gim.door[d].count >= b->gim.door[d].ticks;
    }
    case ACR_MSC_SECTION_STATE: {
        const int d = acr_gen1_door_find(&b->gim, c->a);
        if (d >= 0) {   /* doors: 1 opening (3 open, 4 / 6 for good: past opening) */
            const int st = b->gim.door[d].state;
            if (c->b == -1) return st != 0;
            return c->b == 1 ? st == 1 || st == 3 || st == 4 || st == 6 : st == c->b;
        }
        const int l = acr_gen1_lift_find(&b->gim, c->a);
        return l >= 0 && (c->b == -1 ? b->gim.lift[l].way != 0 : b->gim.lift[l].way == c->b);
    }
    case ACR_MSC_LIFT_ARRIVED: {
        const int i = acr_gen1_lift_find(&b->gim, c->a);
        if (i < 0) return 0;
        const acr_gen1_lift *l = &b->gim.lift[i];
        return !l->removed && l->centre[1] + l->offset[1] == (l->way ? l->yb : l->ya);
    }
    case ACR_MSC_SECTION_GONE: {
        const int k = acr_gen1_breakable_find(&b->gim, c->a);
        return k >= 0 && b->gim.breakable[k].hp <= 0;
    }
    case ACR_MSC_PLAYER_IN_SECTION: {
        /* Player object +0x30: the section of the floor under the player
         * (acr_gen1_mspec_floor), which can be a moving or breakable part;
         * not the section the player is in by position. */
        int sec = -1;
        if (!acr_gen1_mspec_floor(b, player_fighter(b), NULL, &sec) || sec < 0) return 0;
        for (int k = 0; k < c->count; ++k) if (sec == s->num[c->first + k]) return 1;
        return 0;
    }
    case ACR_MSC_PLAYER_IN_SECTION_BOX: {
        int32_t p[3];
        if (!m->sections || c->a<0 || c->a>=ACR_GEN1_SECTIONS || !player_at(b,p)) return 0;
        const acr_gen1_section *box=&m->sections->s[c->a];
        if (!box->used) return 0;
        for(int i=0;i<3;++i) if(p[i]<box->lo[i] || p[i]>box->hi[i]) return 0;
        return 1;
    }
    case ACR_MSC_PLACEMENT_BELOW_Y: {
        const acr_gen1_unit *u = unit_of(b, c->a);
        /* Disc object +0x0A is a whole world coordinate, positive down. */
        return u && u->active && !u->down && u->wait == ACR_GEN1_WAIT_NONE &&
               u->y >= (c->b + 1) * 64;
    }
    case ACR_MSC_PLAYER_BELOW_Y: {
        int32_t p[3];
        return player_at(b, p) && p[1] > c->a;
    }
    case ACR_MSC_PLAYER_NEAR: {
        int32_t p[3];
        if (!player_at(b, p)) return 0;
        const int64_t dx = p[0] - c->a, dz = p[2] - c->b;
        return dx * dx + dz * dz <= (int64_t)c->c * c->c;
    }
    case ACR_MSC_PLAYER_IN_AREA: {
        int32_t p[3];
        if (!player_at(b, p)) return 0;
        return p[0] >= c->a && p[0] <= c->c && p[2] >= c->b && p[2] <= c->d;
    }
    case ACR_MSC_PLAYER_IN_BOX: {
        /* The box the init hook builds from a point: pos + signed bytes x 256 (16-bit, as the game).
         * Strictly inside: low < p < high on each axis (slt both ways: m8 0x800A235C-0x800A23C8,
         * m10 0x800A3CBC-0x800A3D14; chat 4r). */
        const acr_gen1_sections *ss = m->sections;
        int32_t p[3];
        if (!ss || c->a < 0 || c->a >= ACR_GEN1_POINTS || !ss->point[c->a].used || !player_at(b, p)) return 0;
        if ((run->points_gone[c->a >> 5] >> (c->a & 31)) & 1) return 0;
        const acr_gen1_point *pt = &ss->point[c->a];
        for (int k = 0; k < 3; ++k) {
            const int16_t lo = (int16_t)(uint16_t)(pt->pos[k] + (int8_t)pt->b[k] * 256);
            const int16_t hi = (int16_t)(uint16_t)(pt->pos[k] + (int8_t)pt->b[3 + k] * 256);
            if (p[k] <= lo || p[k] >= hi) return 0;
        }
        return 1;
    }
    case ACR_MSC_POINT_GONE:
        return c->a >= 0 && c->a < ACR_GEN1_POINTS && ((run->points_gone[c->a >> 5] >> (c->a & 31)) & 1);
    case ACR_MSC_POINT_USED: return run->used_point >= 0 && run->used_point == c->a;
    case ACR_MSC_HOOK_EVENT: return c->a >= 0 && c->a < 32 && ((run->hooks >> c->a) & 1);
    case ACR_MSC_PLAYER_ON_FLOOR: return player_on_floor(b, c->a);
    case ACR_MSC_TIMER_LEFT_LE: return m->clock && m->clock <= (uint32_t)c->a;
    case ACR_MSC_RADIO_IDLE: return run->radio < 0;
    case ACR_MSC_RADIO_SHOWING: return run->radio == c->a;
    case ACR_MSC_FLAG: return (run->flags >> c->a) & 1;
    default: return 0;
    }
}

static void end_mission(acr_gen1_mission *m, int failed) {
    if (m->end_ticks) return;                        /* the first request stands (M+0x0C) */
    if (failed) m->flags |= ACR_GEN1_MISSION_FAIL;
    m->end_ticks = 100;
}

/* Command 0x8200 + cmd to map section `section` (the map's script, or a
 * cutscene's track word 1009). Doors (map 0 0x800A1FD4): 0 open, 1 unlock
 * and open for good, 2 close. Lifts (m1 0x800A4570, m18 0x800A1E54): only
 * 0x8200 itself, a flip (0x800A44D0); other commands do nothing. Then, for
 * a skipped cutscene, the part moves on by `ahead` ticks (the ticks left in
 * the cutscene after the command), carrying who stands on the spec's
 * rides_lift lift. */
static void section_cmd(acr_gen1_battle *b, int section, int cmd, int ahead) {
    acr_gen1_gimmicks *g = &b->gim;
    const int d = acr_gen1_door_find(g, section);
    if (d >= 0) {
        if (cmd == 1) { if (g->door[d].state < 4) acr_gen1_door_unlock(g, d); }   /* already for good: left as it is */
        else acr_gen1_door_set_state(g, d, cmd == 2 ? 2 : 1);
        if (ahead > 0) acr_gen1_door_run(g, d, ahead);
        return;
    }
    const int l = acr_gen1_lift_find(g, section);
    if (l < 0) return;
    if (cmd == 0) acr_gen1_lift_flip(&g->lift[l]);
    if (ahead <= 0) return;
    /* Who rides it: the player's side standing over it (x / z; the game's
     * rider is whoever is on its area, 0x800785E8). Only the spec's
     * rides_lift: elsewhere a skipped cutscene doesn't move ACs. */
    uint8_t ride[ACR_GEN1_MAX_FIGHTERS] = { 0 };
    const int n = acr_gen1_battle_fighters(b);
    if (b->mission.spec && b->mission.spec->rides_lift == section)
        for (int k = 0; k < n && k < ACR_GEN1_MAX_FIGHTERS; ++k) {
            const acr_gen1_ac *ac = &b->f[k].ac;
            const acr_gen1_lift *lf = &g->lift[l];
            const int32_t dx = ACR_GX(ac->x / 64) - (lf->centre[0] + lf->offset[0]), dz = ac->z / 64 - (lf->centre[2] + lf->offset[2]);
            const int32_t r = lf->size_xz / 2 + ACR_GEN1_STAGE_BOX_HALF;
            ride[k] = (uint8_t)(acr_gen1_battle_team(b, k) == 0 && b->f[k].ap > 0 && dx >= -r && dx <= r && dz >= -r && dz <= r);
        }
    int32_t moved[3];
    acr_gen1_lift_run(g, l, ahead, moved);
    for (int k = 0; k < n && k < ACR_GEN1_MAX_FIGHTERS; ++k) {
        if (!ride[k]) continue;
        acr_gen1_ac *ac = &b->f[k].ac;
        acr_gen1_ac_shift(ac, ACR_GX(moved[0] * 64), moved[2] * 64);
        ac->y += moved[1] * 64; ac->py += moved[1] * 64; ac->sy += moved[1] * 64;
        ac->vy = 0;
    }
}

/* The unit a mission's streaks are counted as (acr_gen1_battle_streak):
 * the game's have no owner. Stand-in: the first enemy placement (m14:
 * Hercules, frozen inside the HQ by then), so they pass the enemy's
 * own units; -1 when there is none. */
static int streak_owner(const acr_gen1_battle *b) {
    int any = -1;
    for (int u = 0; u < b->units; ++u) {
        if (b->unit[u].record < 4 || b->unit[u].ghost) continue;
        if (b->unit[u].team & 1) return u;
        if (any < 0) any = u;
    }
    return any;
}

/* Destroy Cannon, US FDAT 015. Both carriers interpolate velocity (not
 * position) from the previous key with signed division toward zero.
 * 800A1744..1804, tables 800AAFF0 and 800AB0F8. Their first 280 passes
 * match. The second has a 15-pass lowering and 19-pass pause instead. */
typedef struct { int ticks, forward, vertical, anim; } carrier_key;

static void carrier_step(acr_gen1_unit *ship, unsigned tick, int enemy) {
    static const carrier_key flight[] = {
        {20,100,0,0}, {40,100,0,0}, {80,50,0,0}, {40,0,26,1},
        {40,0,0,1}, {40,0,0,3}, {20,0,0,3}, {1,0,0,3}, {20,0,0,4},
        {40,8,-26,2}, {40,50,-14,2}, {120,100,-5,0}, {900,200,-3,0}
    };
    if (!ship || !ship->active || ship->down) return;
    int prev_f = 100, prev_v = 0;
    for (unsigned k = 0; k < sizeof flight / sizeof flight[0]; ++k) {
        const carrier_key key = flight[k];
        const unsigned duration = enemy && k == 7 ? 15 : (unsigned)key.ticks;
        if (tick >= duration) {
            tick -= duration;
            prev_f = key.forward;
            prev_v = key.vertical;
            continue;
        }
        const int left = (int)(duration - tick);
        const int speed = key.forward + (prev_f - key.forward) * left / (int)duration;
        const int dy = key.vertical + (prev_v - key.vertical) * left / (int)duration;
        ship->px = ship->x; ship->py = ship->y; ship->pz = ship->z;
        ship->x += (acr_gen1_sin(ship->yaw) * speed >> 12) * 64;
        ship->z += (acr_gen1_cos(ship->yaw) * speed >> 12) * 64;
        ship->y += dy * 64;
        ship->anim = (uint8_t)key.anim;
        ship->anim_frame = (uint16_t)tick;
        if (abs(ship->x / 64) > 32000 || abs(ship->z / 64) > 32000) {
            /* Retired, not killed. It no longer counts toward the
             * original remaining-record thresholds in maps 5 and 13. */
            ship->quiet = 1;
            ship->active = 0;
        }
        return;
    }
}


/* US 065 800A409C, tracks 800AA9C4 and 800AAA44. Reconstruct at most
 * 370 passes from immutable placements. Rendering twice, dropping frames
 * or restoring a replay therefore needs no camera history. The convoy
 * stays parked until control. Filter in game axes before mirroring. */
int acr_gen1_convoy_camera(const acr_gen1_battle *b, int eye[3], int look[3]) {
    const acr_gen1_mission *m=&b->mission;
    const acr_gen1_mspec_run *r=&m->run;
    if (!r->on || !r->frozen || !r->tick || r->tick>380 || r->skip_start ||
        r->carrier_record!=15 || !m->spec || m->spec->ours || m->spec->slot!=13 ||
        strcmp(m->spec->game,"moa") || !m->sections || !m->sections->point[26].used) return 0;
    const acr_gen1_unit *truck=NULL, *ship=NULL;
    for (int i=0; i<b->units; ++i) {
        if (b->unit[i].record==5) truck=&b->unit[i];
        if (b->unit[i].record==15) ship=&b->unit[i];
    }
    if (!truck || truck->down || !ship || ship->down || !ship->active) return 0;
    acr_gen1_unit flight=*ship;
    flight.x=ship->home_x;
    flight.y=ship->home_y;
    flight.z=ship->home_z;
    flight.yaw=ship->home_yaw;
    look[0]=ACR_GX(truck->home_x/64);
    look[1]=truck->home_y/64;
    look[2]=truck->home_z/64;
    for (unsigned t=0; t<r->tick && t<370; ++t) {
        carrier_step(&flight,t<100 ? 0 : t-100,0);
        const int p[]={ACR_GX(flight.x/64),flight.y/64,flight.z/64};
        static const int follow[]={-750,-300,0}, pan[]={2000,-1500,-1500};
        for (int k=0;k<3;++k) {
            if (t<200) eye[k]=p[k]+follow[k];
            else if (t<300) eye[k]+=(int16_t)(p[k]+pan[k]-eye[k])>>5;
            if (t>=100) {
                const int target=t<220 ? m->sections->point[26].pos[k] : p[k];
                look[k]+=(int16_t)(target-look[k])>>5;
            }
        }
    }
    return 1;
}
static void mission_insertion(acr_gen1_battle *b, acr_gen1_unit *ship) {
    acr_gen1_mission *m = &b->mission;
    const unsigned tick = m->run.tick;
    if (!tick) { spawn(ship); ship->team = 0; }
    /* FDAT 065 has a 140 + 20 approach rather than 20 + 40.
     * Both keys are constant 100 forward, so extend that interval. */
    const unsigned extra = m->spec->slot == 13 ? 100 : 0;
    carrier_step(ship, tick < extra ? 0 : tick - extra, 0);
    if (tick == (extra ? 140 : 20)) say(m, extra ? 92 : 148, 0);
    if (tick == 220 + extra) say(m, 151, 0);
    if (tick == 260 + extra) post(&m->run, ACR_MSO_SOUND, 183);
    if (tick > 280 + extra) return;
    /* 800A1A60..1A80 adds the changing delta to the retained Y. */
    const int pass = (int)tick - (int)extra;
    const int lower_ticks = pass < 260 ? 0 : pass < 280 ? pass - 259 : 20;
    const int lowered = 2 * lower_ticks * (lower_ticks + 1);
    for (int i = 0; i < acr_gen1_battle_fighters(b); ++i) {
        if (acr_gen1_battle_team(b, i) || b->f[i].ap <= 0) continue;
        acr_gen1_ac *ac = &b->f[i].ac;
        ac->px = ac->sx = ac->x;
        ac->py = ac->sy = ac->y;
        ac->pz = ac->sz = ac->z;
        m->run.carrier_record = ship->record;
        m->run.carrier_riders |= 1u << i;
        ac->x = ship->x;
        ac->y = ship->y + lowered * 64;
        ac->z = ship->z + i * 300 * 64;
        ac->vx = ac->vy = ac->vz = 0;
        ac->state = ACR_GEN1_AIR;
        ac->timer = 0;
    }
    if (pass == 280) {
        m->run.frozen = 0;
        m->run.control_at = (int32_t)tick;
    }
}

/* US 015 film 1. Record 4 flies its own velocity table while the
 * mission clock and combat wait. Record 5 detaches after 15 passes. */
static void tollkeeper_pass(acr_gen1_battle *b) {
    acr_gen1_mission *m=&b->mission;
    acr_gen1_unit *ship=unit_of(b,4), *boss=unit_of(b,5);
    const unsigned t=m->timer;
    if (!ship || !ship->active || ship->down || !boss || boss->down) {
        m->phase=0;
        return;
    }
    carrier_step(ship,t,1);
    ship->age=++m->timer;
    if (t>=280 && t<295) {
        spawn(boss);
        boss->x=boss->px=ship->x;
        boss->z=boss->pz=ship->z;
        boss->y=boss->py=ship->y+2*((int)t-279)*((int)t-278)*64;
    }
    if (m->timer==ACR_TOLLKEEPER_PASSES) {
        m->phase=0;
        say(m,98,0);
    }
}

static void run_action(acr_gen1_battle *b, const acr_gen1_mspec_act *a);

/* A skipped cutscene's moves (its objects track): each placement is put at
 * its last move's point (game axes), facing its last rotation; it stops
 * there, its speed gone. */
static void cut_moves(acr_gen1_battle *b, int c) {
    const acr_gen1_mspec *s = b->mission.spec;
    const acr_gen1_sections *ss = b->mission.sections;
    for (int k = 0; k < s->cut[c].moves; ++k) {
        const int16_t *w = &s->num[s->cut[c].move_first + ACR_GEN1_MSPEC_MOVE_NUMS * k];
        const int lit = w[1] == ACR_GEN1_MSPEC_PUT_AT;          /* a place of its own (w[3..5]) */
        const int has_pt = lit || (ss && w[1] >= 0 && w[1] < ACR_GEN1_POINTS && ss->point[w[1]].used);
        if (w[0] == 0 && has_pt) {
            /* Placement 0 is the player (m18: cutscene 0 puts the player
             * past door 68 at point 10, then closes the door). Co-op
             * partners on the player's side stand 600 to the side each. */
            const int16_t *p = lit ? &w[3] : ss->point[w[1]].pos;
            const int n = acr_gen1_battle_fighters(b);
            int put = 0;
            for (int i = 0; i < n; ++i) {
                acr_gen1_ac *ac = &b->f[i].ac;
                if (acr_gen1_battle_team(b, i) != 0 || b->f[i].ap <= 0) continue;
                ac->x = ac->px = ac->sx = (ACR_GX(p[0]) + 600 * put++) * 64;
                ac->y = ac->py = ac->sy = p[1] * 64;
                ac->z = ac->pz = ac->sz = p[2] * 64;
                ac->vx = ac->vy = ac->vz = 0;
                if (w[2] >= 0) ac->yaw = ac->pyaw = ac->syaw = (uint16_t)ACR_FYAW(w[2]);
            }
            continue;
        }
        acr_gen1_unit *u = unit_of(b, w[0]);
        if (!u || !has_pt) continue;
        const int16_t *p = lit ? &w[3] : ss->point[w[1]].pos;
        u->x = u->px = ACR_GX(p[0]) * 64;
        u->y = u->py = p[1] * 64;
        u->z = u->pz = p[2] * 64;
        u->fvx = u->fvy = u->fvz = 0;
        if (w[2] >= 0) u->yaw = (uint16_t)ACR_FYAW(w[2]);
    }
}

static void cut_takes(acr_gen1_battle *b, const acr_gen1_mspec *s, int c) {
    for (int k = 0; k < s->cut[c].count; ++k) {
        const int record = s->num[s->cut[c].first + k];
        if (record >= 4) spawn(unit_of(b,record));
    }
}

static void cut_radio(acr_gen1_mission *m, int c, unsigned frame) {
    const acr_gen1_mspec *s = m->spec;
    for (int j = 0; j < s->cut[c].radios; ++j) {
        const int16_t *line = &s->num[s->cut[c].radio_first + 2*j];
        if (frame == (unsigned)line[0]) say(m,line[1],0);
    }
}

static void actor_pass(acr_gen1_battle *b) {
    acr_gen1_mission *m = &b->mission;
    acr_gen1_mspec_run *r = &m->run;
    const int c = r->actor_cut - 1;
    if (r->radio >= 0 && r->radio_left && !--r->radio_left) radio_next(m);
    ++r->actor_tick;
    if (!acr_gen1_film_actor(b,NULL)) {
        r->actor_cut = 0;
        r->film_phase = 0;
        /* A trailing thaw belongs to the release, before the first
         * live combat step. Other continuations keep their radio wait. */
        if (r->film_ev >= 0) {
            const acr_gen1_mspec_event *ev = &m->spec->ev[r->film_ev];
            const acr_gen1_mspec_act *a = &m->spec->act[ev->first_act + r->film_k];
            if (r->film_k + 1 == ev->acts && a->op == ACR_MSA_THAW) {
                r->film_ev = -1;
                run_action(b, a);
            }
        }
        return;
    }
    cut_radio(m,c,r->actor_tick);
}

static void run_action(acr_gen1_battle *b, const acr_gen1_mspec_act *a) {
    acr_gen1_mission *m = &b->mission;
    const acr_gen1_mspec *s = m->spec;
    acr_gen1_mspec_run *run = &m->run;
    switch (a->op) {
    case ACR_MSA_MESSAGE:
        /* The arrival line follows film 1 in the event. */
        if (a->a!=98 || !acr_gen1_tollkeeper_film(b)) say(m,a->a,a->b);
        break;
    case ACR_MSA_SPAWN:
        for (int k = 0; k < a->count; ++k) spawn(unit_of(b, s->num[a->first + k]));
        break;
    case ACR_MSA_CUTSCENE:
        /* Unless a timed track takes over, use the skip path (3.8).
         * What it takes is made at once, its
         * radio lines are said in order (the message boxes queue them: they
         * show one after another once control starts, where the game shows
         * them over the film), and its map section commands are sent, each
         * part moved on by the ticks the cutscene had left after it (m1:
         * the hatch opens and the lift comes up with the player on it). */
        for (int c = 0; c < s->cuts; ++c) {
            if (s->cut[c].n != a->a) continue;
            /* FDAT 095 calls only films 0–3. Let this hook finish,
             * then hold the lift and its control countdown between ticks. */
            if (!s->ours && s->slot==19 && !strcmp(s->game,"moa") && a->a<4 &&
                s->cut[c].ticks && s->cut[c].radios && !s->cut[c].count &&
                !s->cut[c].secs && !s->cut[c].moves && !s->cut[c].hook_acts) {
                run->finale_cut=(uint8_t)(c+1);
                run->finale_tick=run->film_phase=0;
                cut_radio(m,c,0);
                break;
            }
            /* The pre-start clock already handled both takes and radio. */
            if (s->held_intro == c+1 && !run->skip_start) break;
            cut_takes(b,s,c);
            if (s->held_intro == c+1) break;
            if (s->shot[c].record) {
                const acr_gen1_unit *actor = unit_of(b,s->shot[c].record);
                if (actor && actor->active && !actor->down) {
                    /* Capture the live placement before committing its
                     * final move. Only the film samples the path between. */
                    run->actor_from[0] = (int16_t)ACR_GX(actor->x/64);
                    run->actor_from[1] = (int16_t)(actor->y/64);
                    run->actor_from[2] = (int16_t)(actor->z/64);
                    cut_moves(b,c);
                    run->actor_cut = (uint8_t)(c+1);
                    run->actor_tick = run->film_phase = 0;
                    cut_radio(m,c,0);
                    break;
                }
            }
            for (int k = 0; k < s->cut[c].radios; ++k) say(m, s->num[s->cut[c].radio_first + 2 * k + 1], 0);
            for (int k = 0; k < s->cut[c].secs; ++k) {
                const int16_t *w = &s->num[s->cut[c].sec_first + 3 * k];
                section_cmd(b, w[1], w[2], (int)s->cut[c].ticks - w[0]);
            }
            /* Where its objects track left them (m14: Hercules inside the
             * HQ), then what its hook did on the way (m14: one volley at
             * film tick 178), at once (owner decision 2026-12-03). */
            cut_moves(b, c);
            if (s->slot==3 && !s->ours && !strcmp(s->game,"moa") && a->a==1 &&
                s->cut[c].ticks==ACR_TOLLKEEPER_PASSES) {
                const acr_gen1_unit *ship=unit_of(b,4), *boss=unit_of(b,5);
                if (ship && ship->active && !ship->down && boss && !boss->down) {
                    m->phase=1;
                    m->timer=0;
                }
            }
            for (int k = 0; k < s->cut[c].hook_acts; ++k) run_action(b, &s->act[s->cut[c].hook_first + k]);
        }
        break;
    case ACR_MSA_START_ROUTE:
        if(run->route_valid) for(int k=0;k<a->count;++k) for(int j=0;j<s->routes;++j)
            if(s->route[j].record==s->num[a->first+k] && !(run->route_done&(1u<<j))) {
                acr_gen1_unit *u=unit_of(b,s->route[j].record);
                if(u && !u->down && u->ap>0) { spawn(u); run->route_on|=(uint8_t)(1u<<j); }
            }
        break;
    case ACR_MSA_MARINE_EMERGE: {
        acr_gen1_unit *u=unit_of(b,a->a);
        if(u && u->wait==ACR_GEN1_WAIT_HIDDEN && !u->down && u->ap>0) {
            u->wait=ACR_GEN1_WAIT_SHOWN; u->active=0; m->phase=1; m->timer=0;
            /* The native climb replaces film 3. Keep its opening line
             * without taking record 6 out of the scripted climb. */
            for (int c=0; c<s->cuts; ++c)
                if (s->cut[c].n==3) cut_radio(m,c,0);
        }
        break;
    }
    case ACR_MSA_REMOVE_UNIT:
        for(int k=0;k<a->count;++k) {
            acr_gen1_unit *u=unit_of(b,s->num[a->first+k]);
            if(u) { u->active=0; u->wait=ACR_GEN1_WAIT_NONE; u->ap=0; u->down=1; u->pflags&=(uint16_t)~ACR_GEN1_RECORD_RESPAWN; }
        }
        break;
    case ACR_MSA_END: end_mission(m, a->a); break;
    case ACR_MSA_SET_FLAG: run->flags |= (uint16_t)(1u << a->a); break;
    case ACR_MSA_CLEAR_FLAG: run->flags &= (uint16_t)~(1u << a->a); break;
    case ACR_MSA_START_TIMER:
        m->clock = (uint16_t)a->a;
        run->clock_message = (int16_t)a->b;
        run->clock_failed = (uint8_t)((a->c & 0x100) != 0);
        break;
    case ACR_MSA_STOP_TIMER: m->clock = 0; break;
    case ACR_MSA_MUSIC: post(run, ACR_MSO_MUSIC, a->a); break;
    case ACR_MSA_SOUND: post(run, ACR_MSO_SOUND, a->a); break;
    case ACR_MSA_UNLOCK:
        for (int k = 0; k < a->count; ++k) {
            const int d = acr_gen1_door_find(&b->gim, s->num[a->first + k]);
            if (d >= 0) {
                b->gim.door[d].radio = 0;
                if (a->c) b->gim.door[d].stays_open = (uint8_t)(a->c - 1);
            }
            if (a->b) acr_gen1_door_lock(&b->gim, s->num[a->first + k], 0);   /* "pieces": the parts moving with it too */
        }
        if (a->a) say(m, a->a, 0);
        break;
    case ACR_MSA_LOCK:
        for (int k = 0; k < a->count; ++k) acr_gen1_door_lock(&b->gim, s->num[a->first + k], a->a);
        break;
    case ACR_MSA_SECTION_COMMAND:
        for (int k = 0; k < a->count; ++k) section_cmd(b, s->num[a->first + k], a->a, 0);
        break;
    case ACR_MSA_REMOVE_LIFT: {
        const int i = acr_gen1_lift_find(&b->gim, a->a);
        if (i >= 0) {
            acr_gen1_lift *l = &b->gim.lift[i];
            l->removed = 1; l->locked = 1; l->vel = l->step = 0;
            /* Same off-map removal convention as destroyed breakables. */
            l->offset[1] = 30000;
            if (b->moving) acr_gen1_stage_place_area(b->moving, l->area, l->offset);
        }
        break;
    }
    case ACR_MSA_REMOVE_POINT:
        if (a->a >= 0 && a->a < ACR_GEN1_POINTS) run->points_gone[a->a >> 5] |= 1u << (a->a & 31);
        break;
    case ACR_MSA_GIVE_PART: post(run, ACR_MSO_GIVE_PART, a->a); break;
    case ACR_MSA_RAVEN_BEATEN: post(run, ACR_MSO_RAVEN, a->a); break;
    case ACR_MSA_IGNORE_PAD: run->ignore_pad = (uint16_t)a->a; break;
    case ACR_MSA_HOLD_CONTROLS: run->hold = (uint16_t)a->a; break;
    case ACR_MSA_FADE:
        post(run, a->b == 1 ? ACR_MSO_FADE_WHITE : a->b == 2 ? ACR_MSO_FADE_IN : a->b == 3 ? ACR_MSO_FADE_FROM_WHITE
                : ACR_MSO_FADE_BLACK, a->a);
        break;
    case ACR_MSA_KEEP_ALIVE: {   /* m17 0x800A2018: +0x49 = 255 (set from the start: keep_alive_field) */
        acr_gen1_unit *u = unit_of(b, a->a);
        if (u) { u->keep = 1; if (u->ap <= 0) u->down = 0; }
        break;
    }
    case ACR_MSA_FALL: {
        const acr_gen1_sections *ss = m->sections;
        if (!ss || a->b < 0 || a->b >= ACR_GEN1_POINTS || a->c < 0 || a->c >= ACR_GEN1_POINTS ||
            !ss->point[a->b].used || !ss->point[a->c].used || !a->first)
            break;
        memset(&run->fall, 0, sizeof run->fall);
        run->fall.on = 1;
        run->fall.launch = run->tick;
        run->fall.model = (uint8_t)a->a;
        for (int k = 0; k < 3; ++k) { run->fall.from[k] = ss->point[a->b].pos[k]; run->fall.to[k] = ss->point[a->c].pos[k]; }
        run->fall.ticks = run->fall.left = a->first;
        run->fall.speed = a->d > 0 ? a->d : 128;
        if (s->slot == 4 && !s->ours && !strcmp(s->game, "moa") && s->intro_radio &&
            !run->skip_start && a->a == 72 && a->b == 6 && a->c == 5)
            run->fall.meteor = (uint8_t)acr_gen1_film_velocity(run->fall.from, run->fall.to,
                                                             (unsigned)run->fall.speed, run->fall.step);
        break;
    }
    case ACR_MSA_FREEZE:
    case ACR_MSA_THAW:
        for (int k = 0; k < a->count; ++k) {
            acr_gen1_unit *u = unit_of(b, s->num[a->first + k]);
            if (u) u->frozen = a->op == ACR_MSA_FREEZE;
        }
        break;
    case ACR_MSA_STREAKS: {
        const int owner = streak_owner(b), at = player_fighter(b);
        if (owner < 0 || at < 0 || !m->sections) break;
        for (int k = 0; k < a->count; ++k) {
            const int p = s->num[a->first + k];
            if (p < 0 || p >= ACR_GEN1_POINTS || !m->sections->point[p].used) continue;
            const int16_t *pos = m->sections->point[p].pos;
            const int32_t from[3] = { pos[0], pos[1], pos[2] };
            acr_gen1_battle_streak(b, owner, from, at, a->c, a->b, (uint16_t)a->a, (uint8_t)a->d);
        }
        break;
    }
    case ACR_MSA_BREAK_SECTIONS:  /* m4 0x800A3C9C: message 0x8000 with 10,000 damage to each */
        for (int k = 0; k < a->count; ++k) {
            const int br = acr_gen1_breakable_find(&b->gim, s->num[a->first + k]);
            if (br < 0) continue;
            for (int j = 0; j < s->stay_count; ++j)   /* "stays" may not be set up yet on the first tick */
                if (s->stays[j] == s->num[a->first + k]) b->gim.breakable[br].stays = 1;
            acr_gen1_breakable_damage(&b->gim, br, ACR_GEN1_MSPEC_BREAK_DAMAGE);
        }
        break;
    case ACR_MSA_HARDEN:          /* not the disc's: a breakable at 0 HP takes no more hits and isn't broken */
        for (int k = 0; k < a->count; ++k) {
            const int br = acr_gen1_breakable_find(&b->gim, s->num[a->first + k]);
            if (br >= 0) b->gim.breakable[br].hp = 0;
        }
        break;
    case ACR_MSA_RESPAWN_OFF:     /* the placement's flag 0x10 cleared (m2's hook 0x800A3974) */
        for (int k = 0; k < a->count; ++k) {
            acr_gen1_unit *u = unit_of(b, s->num[a->first + k]);
            if (u) u->pflags &= (uint16_t)~ACR_GEN1_RECORD_RESPAWN;
        }
        break;
    default: break;
    }
}

/* Cutscene n has radio lines. */
static int film_has_radio(const acr_gen1_mspec *s, int n) {
    for (int c = 0; c < s->cuts; ++c)
        if (s->cut[c].n == n && s->cut[c].radios) return 1;
    return 0;
}

/* Event e's actions from k. A skipped cutscene with radio lines followed,
 * later in the same step, by a ranked COM line (m10's win: film 0x200's
 * lines 52-54, then COM 153 in box 200): the rest waits for the lines
 * (run->film_ev; owner decision 2026-12-04). The game plays the film
 * first; with it skipped the lines would be cleared at once. */
static void run_actions(acr_gen1_battle *b, int e, int k) {
    acr_gen1_mission *m = &b->mission;
    const acr_gen1_mspec *s = m->spec;
    const acr_gen1_mspec_event *ev = &s->ev[e];
    for (; k < ev->acts; ++k) {
        const acr_gen1_mspec_act *a = &s->act[ev->first_act + k];
        run_action(b, a);
        if (m->run.actor_cut) {
            if (k + 1 < ev->acts) {
                m->run.film_ev = (int8_t)e;
                m->run.film_k = (uint8_t)(k+1);
            }
            return;
        }
        if (a->op != ACR_MSA_CUTSCENE || !film_has_radio(s, a->a)) continue;
        for (int l = k + 1; l < ev->acts; ++l) {
            const acr_gen1_mspec_act *n = &s->act[ev->first_act + l];
            if (n->op != ACR_MSA_MESSAGE || n->b <= 0) continue;
            m->run.film_ev = (int8_t)e;
            m->run.film_k = (uint8_t)(k + 1);
            m->run.hold = 2;
            return;
        }
    }
}

int acr_gen1_mspec_routes_valid(const acr_gen1_mspec *s, const acr_gen1_sections *ss) {
    if (!s || !s->routes) return 1;
    if (!ss || !ss->count) return 0;
    for(int j=0;j<s->routes;++j) {
        const acr_gen1_mspec_route *r=&s->route[j];
        uint8_t seen[ACR_GEN1_POINTS]={0};
        unsigned at=r->first;
        while(at) {
            if(at>=ACR_GEN1_POINTS || seen[at] || !ss->point[at].used || ss->point[at].type!=r->type) return 0;
            seen[at]=1; at=ss->point[at].b[6]; /* file byte 22: next point, not pickup flag */
        }
    }
    return 1;
}

static void update_routes(acr_gen1_battle *b) {
    acr_gen1_mission *m=&b->mission; acr_gen1_mspec_run *run=&m->run;
    if(!run->route_valid || run->frozen || run->hold) return;
    for(int j=0;j<m->spec->routes;++j) {
        const acr_gen1_mspec_route *r=&m->spec->route[j];
        const unsigned bit=1u<<j;
        acr_gen1_unit *u=unit_of(b,r->record);
        if(!(run->route_on&bit) || (run->route_done&bit) || !u || !u->active || u->down || u->ap<=0) continue;
        const acr_gen1_point *p=&m->sections->point[run->route_point[j]];
        if(!acr_gen1_unit_route_step(u,b->stage,p->pos,r->speed)) continue;
        if(p->b[6]) run->route_point[j]=p->b[6];
        else {
            run->route_done|=(uint8_t)bit; run->hooks|=1;
            if(r->remove_on_escape) { u->active=0; u->ap=0; u->down=1; u->pflags&=(uint16_t)~ACR_GEN1_RECORD_RESPAWN; }
        }
    }
}

void acr_gen1_mspec_start(acr_gen1_battle *b, const acr_gen1_mspec *spec, const acr_gen1_sections *sections) {
    acr_gen1_mission *m = &b->mission;
    memset(&m->run, 0, sizeof m->run);
    m->spec = spec;
    m->sections = sections && sections->count ? sections : NULL;
    if (!spec) return;
    acr_gen1_mspec_run *run = &m->run;
    run->on = 1;
    if (spec->held_intro) run->intro_left=spec->cut[spec->held_intro-1].ticks;
    run->control_at = -1;
    run->radio = -1;
    run->film_ev = -1;
    run->player_section = -1;
    run->clock_message = -1;
    run->used_point = -1;
    run->frozen = !spec->no_start;           /* the start sequence holds the first tick too */
    if (spec->no_start) run->control_at = 0; /* no start routine: control from the first pass */
    m->clock = 0;
    run->route_valid=(uint8_t)acr_gen1_mspec_routes_valid(spec,m->sections);
    for(int j=0;j<spec->routes;++j) {
        run->route_point[j]=spec->route[j].first;
        if(!unit_of(b,spec->route[j].record)) run->route_valid=0;
    }
    for (int u = 0; u < b->units; ++u) {
        acr_gen1_unit *un = &b->unit[u];
        if (un->record < 4) continue;
        int role;
        un->kind = (uint8_t)acr_gen1_mspec_kind(spec, un->type, &role);
        acr_gen1_unit_set_kind(b, u, spec->slot, un->kind);
        eac_handler_fields(spec, un);
        keep_alive_field(spec, un);
        if (role == ACR_GEN1_ROLE_ALLY || acr_gen1_placement_has(spec->allies, un->record)) un->team = 0;
        if (spec->slot==6 && !strcmp(spec->game,"moa") && un->record==4 && !un->eac) { un->attack=0; un->brain=ACR_GEN1_BRAIN_NONE; }
        if (un->kind == ACR_GEN1_KIND_AIM_MARKER) {
            un->ghost = 1;
            un->brain = ACR_GEN1_BRAIN_NONE;
            un->half = un->height = 0;
            if (un->ap <= 0) un->ap = un->ap_max = 1;   /* its AP 0 on the disc; it is never hit */
        }
        un->active = 0;
        /* (our mission files drop the layout's script, which is what makes the
         * late ones: there they wait for their section like the rest) */
        un->wait = ((un->pflags & ACR_GEN1_RECORD_LATE) && !spec->no_late) ||
                           acr_gen1_placement_has(spec->later, un->record)
                       ? ACR_GEN1_WAIT_HIDDEN : ACR_GEN1_WAIT_SECTION;
        /* Our files' units borrowed from another map (placements 50-63) carry
         * that map's section number, which means nothing here: they are made
         * at the start (as on the maps with no sections). */
        if (spec->ours && un->record >= 50 && un->wait == ACR_GEN1_WAIT_SECTION) spawn(un);
        for(int j=0;j<spec->routes;++j) if(spec->route[j].record==un->record) {
            un->brain=ACR_GEN1_BRAIN_NONE;
            un->pflags&=(uint16_t)~ACR_GEN1_RECORD_RESPAWN;
            if(spec->route[j].automatic) un->wait=ACR_GEN1_WAIT_HIDDEN;
        }
        un->home_x = un->x; un->home_y = un->y; un->home_z = un->z;
        un->home_yaw = un->yaw;
    }
}

/* FDAT 080 800A38B8. The normal button callback also runs on
 * subsequent presses. The wall's presence gates only the ambush. */
void acr_gen1_mspec_buttons(acr_gen1_battle *b) {
    acr_gen1_mission *m = &b->mission;
    if (!m->run.on || !m->spec || m->spec->slot != 16 || m->spec->ours ||
        strcmp(m->spec->game, "moa") || !m->sections || !b->moving || m->end_ticks) return;
    for (int n=0; n<b->gim.buttons; ++n) {
        acr_gen1_button *button=&b->gim.button[n];
        const int first=button->game_area==31 ? 4 : button->game_area==37 ? 6 : 0;
        if (!first || !button->activated || button->wall1) continue;
        const int section=first==4 ? 30 : 35;
        if (!m->sections->s[section].used) continue;
        for (unsigned area=0; area<b->moving->areas; ++area) {
            if (acr_gen1_section_of_area(m->sections,b->moving,(int)area)!=section) continue;
            /* Use the normal breakable displacement in both collision
             * and rendering. A failed move must not spawn a trapped group. */
            const int32_t off[3]={0,30000,0};
            const int32_t before=b->moving->area[area].centre[1];
            acr_gen1_stage_place_area(b->moving,(int)area,off);
            if (b->moving->area[area].centre[1] == before) break;
            button->wall1=(int16_t)(area+1);
            memcpy(button->wall_offset,off,sizeof off);
            for (int r=first; r<=(first==4 ? 5 : 8); ++r) {
                acr_gen1_unit *u=unit_of(b,r);
                if (!u || u->down || u->ap<=0) continue;
                u->pflags &= (uint16_t)~ACR_GEN1_RECORD_LATE;
                spawn(u);
            }
            post(&m->run,ACR_MSO_BREACH,section);
            break;
        }
    }
}

void acr_gen1_mspec_gimmicks(acr_gen1_battle *b) {
    acr_gen1_mission *m = &b->mission;
    acr_gen1_mspec_run *run = &m->run;
    const acr_gen1_mspec *s = m->spec;
    acr_gen1_gimmicks *g = &b->gim;
    if (!run->on || !s) return;
    if (!run->gim_ready) {
        run->gim_ready = 1;
        /* The player's lift answers only the map's script (owner, 2026-12-02):
         * riding it down in the fight would take the player under mission
         * 1's sea line, and whether the game still lets the player use it
         * isn't read. */
        const int l = s->rides_lift >= 0 ? acr_gen1_lift_find(g, s->rides_lift) : -1;
        if (l >= 0) g->lift[l].locked = 1;
        /* "broken": "stays" (m1's hull pieces, 0x800A50BC): see the header. */
        for (int k = 0; k < s->stay_count; ++k) {
            const int br = acr_gen1_breakable_find(g, s->stays[k]);
            if (br >= 0) g->breakable[br].stays = 1;
        }
    }
    /* The factory exit takes the pad away the moment lift 96 starts.
     * A normal proximity/use flip can otherwise strand the pilot on the
     * fixed floor beside it. Require the actual deck under the pilot.
     * 0x800A2960 still owns the transition via the section state event. */
    if (s->slot == 18 && !strcmp(s->game, "moa") && !s->ours && b->stage) {
        const int idx = acr_gen1_lift_find(g, 96);
        if (idx >= 0) {
            acr_gen1_lift *exit_lift = &g->lift[idx];
            exit_lift->locked = 1;  /* no remote use or proximity reversal */
            const int who = player_fighter(b);
            if (!exit_lift->way && !exit_lift->removed && who >= 0 && !m->end_ticks) {
                const acr_gen1_ac *ac = &b->f[who].ac;
                const int32_t pos[3] = { ac->x / 64, ac->y / 64, ac->z / 64 };
                /* A single wide probe chooses the highest overlap, even
                 * when three corners are off the platform. Check each foot
                 * corner separately so the shaft lip cannot catch the AC. */
                int aboard = ac->state == ACR_GEN1_GROUND || ac->state == ACR_GEN1_LANDING;
                const int half = ACR_GEN1_STAGE_BOX_HALF;
                for (int i = 0; aboard && i < 4; ++i) {
                    const int32_t foot[3] = { pos[0] + ((i & 1) ? half : -half), pos[1],
                                              pos[2] + ((i & 2) ? half : -half) };
                    int area = -1;
                    int32_t fy;
                    aboard = acr_gen1_stage_floor_probe_area(b->stage, foot, 1, ACR_GEN1_STAGE_BOX_HEIGHT,
                                  ACR_GEN1_STAGE_AC_MASK, &fy, &area) && area == exit_lift->area &&
                             abs(pos[1] - fy) <= 10;
                }
                if (aboard) acr_gen1_lift_flip(exit_lift);
            }
        }
    }
    if (!s->steer.on || m->end_ticks) return;
    /* The steering (m1 0x800A6058-0x800A615C). Section x = the runtime
     * section's +0x10: a ship's centre plus how far it sailed; the target is
     * a hull piece (a breakable, which stays put) or any section. */
    int ship[2], ships = 0;
    for (int k = 0; k < s->steer.ships; ++k) {
        int i = -1;
        for (int j = 0; j < g->ships; ++j) if (g->ship[j].game_area == s->steer.ship[k]) i = j;
        if (i >= 0) ship[ships++] = i;
    }
    if (!ships || g->ship[ship[0]].game_area != s->steer.ship[0]) return;
    int32_t tx;
    const int br = acr_gen1_breakable_find(g, s->steer.toward);
    if (br >= 0) tx = g->breakable[br].centre[0];
    else if (m->sections && s->steer.toward < ACR_GEN1_SECTIONS && m->sections->s[s->steer.toward].used)
        tx = m->sections->s[s->steer.toward].centre[0];
    else return;
    const acr_gen1_ship *cruiser = &g->ship[ship[0]];
    const int32_t cx = cruiser->centre[0] + cruiser->offset[0];
    if (!run->steer) {
        if (cx < tx) return;                       /* 0x800A6134: not there yet */
        run->steer = 1;
        for (int k = 0; k < ships; ++k) g->ship[ship[k]].top[0] = s->steer.top;   /* data +0 */
        return;
    }
    if (run->steer < s->steer.after) { ++run->steer; return; }
    /* 0x80015168(n): (rand() + rand() - 0x8000) x n >> 15, -n..n. */
    const int32_t r = (int32_t)(((int64_t)(acr_gen1_battle_rand(b) + acr_gen1_battle_rand(b) - 0x8000) * s->steer.jitter) >> 15);
    const int16_t push = (int16_t)(tx < cx + r ? -s->steer.push : s->steer.push);
    for (int k = 0; k < ships; ++k) g->ship[ship[k]].acc[0] = push;   /* data +6 */
}

int acr_gen1_mspec_flag(const acr_gen1_battle *b, const char *name) {
    const acr_gen1_mission *m = &b->mission;
    if (!m->run.on || !m->spec) return 0;
    for (int k = 0; k < m->spec->flags; ++k)
        if (!strcmp(m->spec->flag[k], name)) return (m->run.flags >> k) & 1;
    return 0;
}

void acr_gen1_mspec_radio(acr_gen1_battle *b, int line, int box) {
    if (b->mission.run.on) say(&b->mission, line, box);
}

int acr_gen1_mspec_frozen(const acr_gen1_battle *b) {
    const acr_gen1_mspec_run *run = &b->mission.run;
    return run->on && (run->frozen || run->hold || acr_gen1_marine_film(b) || acr_gen1_film_holds_combat(b));
}

int acr_gen1_mspec_pad_locked(const acr_gen1_battle *b) {
    return acr_gen1_mspec_frozen(b) || (b->mission.run.on && b->mission.run.ignore_pad);
}

static int point_live(const acr_gen1_mission *m, int p) {
    return m->sections && m->spec && m->sections->point[p].used && !((m->run.points_gone[p >> 5] >> (p & 31)) & 1) &&
           ((m->spec->usable[p >> 5] >> (p & 31)) & 1) && !(m->sections->point[p].flags & 0x4000);
}

#define USE_AHEAD  250     /* the spot tested: this far ahead of the AC (0x80090E54) */
#define USE_RADIUS 200     /* its radius and height (0x80090E60, 0x80090EB0) */
#define USE_HEIGHT 575

int acr_gen1_mspec_use(acr_gen1_battle *b, int i) {
    acr_gen1_mission *m = &b->mission;
    acr_gen1_mspec_run *run = &m->run;
    if (!run->on || !m->spec || !m->sections || acr_gen1_mspec_pad_locked(b) || run->used_point >= 0) return 0;
    if (i < 0 || i >= acr_gen1_battle_fighters(b) || acr_gen1_battle_team(b, i) != 0 || b->f[i].ap <= 0) return 0;
    const acr_gen1_ac *ac = &b->f[i].ac;
    const int32_t x = ACR_GX(ac->x / 64 + acr_gen1_sin(ac->yaw) * USE_AHEAD / 4096);
    const int32_t y = ac->y / 64, z = ac->z / 64 + acr_gen1_cos(ac->yaw) * USE_AHEAD / 4096;
    if (cannon_contact(b, x, y, z, USE_RADIUS, USE_HEIGHT)) return 1;
    for (int p = 0; p < ACR_GEN1_POINTS; ++p) {
        if (!point_live(m, p)) continue;
        const acr_gen1_point *pt = &m->sections->point[p];
        const int64_t dx = x - pt->pos[0], dz = z - pt->pos[2], reach = USE_RADIUS + pt->radius;
        if (dx * dx + dz * dz > reach * reach) continue;
        /* y is down: the spot spans y - 575 .. y, the point its y - height .. y */
        if (y < pt->pos[1] ? y < pt->pos[1] - pt->height : pt->pos[1] < y - USE_HEIGHT) continue;
        run->used_point = (int16_t)p;
        return 1;
    }
    return 0;
}

void acr_gen1_mspec_hook(acr_gen1_battle *b, int n) {
    if (b->mission.run.on && n >= 0 && n < 32) b->mission.run.hooks |= 1u << n;
}

void acr_gen1_mspec_remove_point(acr_gen1_battle *b, int p) {
    if (b->mission.run.on && p >= 0 && p < ACR_GEN1_POINTS) b->mission.run.points_gone[p >> 5] |= 1u << (p & 31);
}

int acr_gen1_mspec_usable_points(const acr_gen1_battle *b, int16_t pos[][3], int max) {
    const acr_gen1_mission *m = &b->mission;
    int n = 0;
    if (!m->run.on) return 0;
    for (int p = 0; p < ACR_GEN1_POINTS && n < max; ++p)
        if (point_live(m, p)) { memcpy(pos[n], m->sections->point[p].pos, sizeof pos[0]); ++n; }
    return n;
}

int acr_gen1_mspec_pickup_at(const acr_gen1_battle *b, int k, int16_t pos[3]) {
    const acr_gen1_mission *m = &b->mission;
    if (!m->run.on || !m->spec || !m->sections || k < 0 || k >= m->spec->pickups) return 0;
    const int p = m->spec->pickup[k].point, part = m->spec->pickup[k].part;
    if (!part || p >= ACR_GEN1_POINTS || !point_live(m, p)) return 0;
    memcpy(pos, m->sections->point[p].pos, 3 * sizeof pos[0]);
    return part;
}

/* Placements waiting for their section: every sixteenth record per tick, as the game's
 * 0x8007F20C (records (tick mod 16) + 4, then every 16th). */
static void spawn_by_section(acr_gen1_battle *b) {
    acr_gen1_mission *m = &b->mission;
    acr_gen1_mspec_run *run = &m->run;
    uint32_t set[ACR_GEN1_SECTIONS / 32] = {0};
    int32_t p[3];
    if (m->sections && player_at(b, p)) {
        run->player_section = (int16_t)acr_gen1_section_find(m->sections, run->player_section, p);
        acr_gen1_sections_active(m->sections, run->player_section, set);
    }
    for (int r = (int)(run->tick & 15) + 4; r < ACR_GEN1_RECORD_COUNT; r += 16) {
        acr_gen1_unit *u = unit_of(b, r);
        if (!u || u->wait != ACR_GEN1_WAIT_SECTION) continue;
        if (!m->sections || get_bit(set, u->section)) spawn(u);
    }
}

/* Area boxes (event points of class 249; missions 1-8, 13 and 15: chat 4g
 * found the same 0x344-byte routine in all ten modules). Each engine pass
 * clears player block +0x08 bits 0-2 (FDAT 207 0x80052604), then every box
 * point sets bit (its byte +6, runtime +0x28) while the player is inside,
 * ends included (m2's handler 0x800A3408: box = position + signed bytes
 * 0-5 x 256, x y z low then high). The sums are 16-bit: the routine stores
 * each corner with `sh` and compares it sign-extended (m1 0x800A570C ..
 * 0x800A5808), so a corner past 32,767 wraps round (m1's box 0, m8's boxes
 * 0 and 2). Bits exactly 1 (inside box 0, outside boxes 1 and 2) is out of
 * area (0x8005273C). */
int acr_gen1_mspec_area_bits(const acr_gen1_battle *b, const int32_t p[3]) {
    const acr_gen1_mission *m = &b->mission;
    int bits = 0;
    if (!m->sections) return 0;
    for (int i = 0; i < ACR_GEN1_POINTS; ++i) {
        const acr_gen1_point *pt = &m->sections->point[i];
        if (!pt->used || pt->cls != ACR_GEN1_POINT_AREA || pt->b[6] > 7) continue;
        int in = 1;
        for (int a = 0; a < 3 && in; ++a) {
            const int16_t lo = (int16_t)(uint16_t)(pt->pos[a] + (int8_t)pt->b[a] * 256);
            const int16_t hi = (int16_t)(uint16_t)(pt->pos[a] + (int8_t)pt->b[a + 3] * 256);
            in = p[a] >= lo && p[a] <= hi;
        }
        if (in) bits |= 1 << pt->b[6];
    }
    return bits;
}

int acr_gen1_mspec_area_box(const acr_gen1_battle *b, int bit, int32_t lo[3], int32_t hi[3]) {
    const acr_gen1_mission *m = &b->mission;
    if (!m->sections) return 0;
    for (int i = 0; i < ACR_GEN1_POINTS; ++i) {
        const acr_gen1_point *pt = &m->sections->point[i];
        if (!pt->used || pt->cls != ACR_GEN1_POINT_AREA || pt->b[6] != bit) continue;
        for (int a = 0; a < 3; ++a) {
            lo[a] = (int16_t)(uint16_t)(pt->pos[a] + (int8_t)pt->b[a] * 256);
            hi[a] = (int16_t)(uint16_t)(pt->pos[a] + (int8_t)pt->b[a + 3] * 256);
        }
        return 1;
    }
    return 0;
}

void acr_gen1_mspec_tick(acr_gen1_battle *b) {
    acr_gen1_mission *m = &b->mission;
    acr_gen1_mspec_run *run = &m->run;
    const acr_gen1_mspec *s = m->spec;
    if (!run->on || !s) return;
    if (run->finale_cut) {
        const int c=run->finale_cut-1;
        if (run->radio >= 0 && run->radio_left && !--run->radio_left) radio_next(m);
        if (++run->finale_tick < s->cut[c].ticks) cut_radio(m,c,run->finale_tick);
        else run->finale_cut=0;
        return;
    }
    if (run->intro_left && !run->skip_start) {
        const int c=s->held_intro-1;
        const unsigned frame=s->cut[c].ticks-run->intro_left;
        if (!frame) cut_takes(b,s,c);
        cut_radio(m,c,frame);
        if (run->radio >= 0 && run->radio_left && !--run->radio_left) radio_next(m);
        --run->intro_left;
        return;
    }
    if (run->actor_cut) { actor_pass(b); return; }
    if (acr_gen1_tollkeeper_film(b)) { tollkeeper_pass(b); return; }
    /* Start sequence (0x8009105C). The start's COM line has rank 0
     * (0x800910EC..0x80091104: 0x80058B1C(0, 0, 151)). */
    const int cannon = s->slot == 3 && !s->ours && !strcmp(s->game, "moa");
    const int record = cannon ? 6 : s->slot == 5 ? 4 : s->slot == 13 ? 15 : -1;
    acr_gen1_unit *carrier = record >= 0 && !s->ours && !strcmp(s->game, "moa") ? unit_of(b, record) : NULL;
    if (carrier && carrier->type == (cannon ? 1 : 4) && !run->skip_start) mission_insertion(b, carrier);
    else if (!s->no_start && !run->skip_start) {
        /* A radio-only film can run before the standard start. Mission
         * events keep the original load clock for its effects. */
        const int c=(int)s->intro_radio-1;
        const unsigned start=c>=0 ? s->cut[c].ticks : 0;
        if (run->tick<start) cut_radio(m,c,run->tick);
        if (run->tick == start) { run->frozen = 1; say(m, ACR_GEN1_MSPEC_START_LINE, 0); }
        if (run->tick == start+ACR_GEN1_MSPEC_START_SOUND) post(run, ACR_MSO_SOUND, ACR_GEN1_MSPEC_SOUND_START);
        if (run->tick == start+ACR_GEN1_MSPEC_START_TICKS) { run->frozen = 0; run->control_at = (int32_t)run->tick; }
    }
    if (run->radio >= 0 && run->radio_left && !--run->radio_left) radio_next(m);
    if (cannon) {
        acr_gen1_unit *enemy = unit_of(b, 4);
        if (enemy && enemy->active && enemy->age > 0) carrier_step(enemy, enemy->age - 1, 1);
    }
    if (run->hold) --run->hold;
    if (run->ignore_pad) --run->ignore_pad;
    if (run->fall.on && run->fall.left) {
        --run->fall.left;
        int32_t at[3];
        if (acr_gen1_meteor_contact(b, at)) {
            run->fall.on = 0;
            run->fall.contact = run->tick;
            memcpy(run->fall.center, at, sizeof at);
            post(run, ACR_MSO_SOUND, 7);
        } else if (!run->fall.left) run->fall.on = 0;
    }
    /* Respawning placements (flag 0x10) whose explosion is over come back. */
    for (int u = 0; u < b->units; ++u)
        if ((b->unit[u].pflags & ACR_GEN1_RECORD_RESPAWN) && b->unit[u].record >= 4 && b->unit[u].down && !b->unit[u].active)
            respawn(b, u);
    /* Wrecks (m1 0x800A3220 / 0x800A376C -> engine 0x8007ECEC): a destroyed
     * gun of a "wreck" kind makes placement arg2 (object +0x106) where it
     * stands, its angles too, unless arg2 is 255; it rides what the gun
     * rode (the cruiser). Made once: arg2 is then set to 255. */
    for (int u = 0; u < b->units; ++u) {
        acr_gen1_unit *gun = &b->unit[u];
        if (!gun->down || gun->arg2 == 255 || gun->arg2 == 0xFFFF || !unit_wrecks(s, gun->type)) continue;
        const int w = gun->arg2;
        gun->arg2 = 255;
        acr_gen1_unit *wr = unit_of(b, w);
        if (!wr || !wr->wait || wr->down) continue;
        const int wi = (int)(wr - b->unit);
        wr->x = wr->px = wr->home_x = gun->x; wr->y = wr->py = wr->home_y = gun->y; wr->z = wr->pz = wr->home_z = gun->z;
        wr->yaw = wr->home_yaw = gun->yaw;
        if (wi < (int)sizeof b->gim.rider) b->gim.rider[wi] = u < (int)sizeof b->gim.rider ? b->gim.rider[u] : 0;
        spawn(wr);
    }
    spawn_by_section(b);
    if (s->slot == 3 && !s->ours && !strcmp(s->game, "moa")) {
        int32_t pos[3];
        if (player_at(b, pos)) cannon_contact(b, pos[0], pos[1], pos[2], ACR_GEN1_STAGE_BOX_HALF, ACR_GEN1_STAGE_BOX_HEIGHT);
    }
    watchers_tick(b);
    if (!m->end_ticks && !run->frozen && !run->hold && s->slot==6 && !strcmp(s->game,"moa") && m->phase==1) acr_gen1_mission_marine_emerge_tick(b);
    if(s->routes && !run->route_valid && !m->end_ticks) { end_mission(m,1); }
    if (!m->end_ticks && run->control_at>=0 && !run->frozen) {
        for(int j=0;j<s->routes;++j) if(s->route[j].automatic && !(run->route_on&(1u<<j))) {
            spawn(unit_of(b,s->route[j].record)); run->route_on|=(uint8_t)(1u<<j);
        }
        update_routes(b);
    }
    /* Hull pieces ("hull_smoke"): the tick each broke, for the platform's
     * explosions and smoke (fx.c); the large one's sound when the small
     * ones are over. */
    for (int k = 0; k < s->hull.pieces && k < ACR_GEN1_MSPEC_HULL; ++k) {
        if (!run->hull_broke[k]) {
            const int br = acr_gen1_breakable_find(&b->gim, s->hull.piece[k].section);
            if (br >= 0 && b->gim.breakable[br].hp <= 0) run->hull_broke[k] = run->tick + 1;
        } else if (run->tick + 1 - run->hull_broke[k] == s->hull.small_ticks && s->hull.big_sound >= 0)
            post(run, ACR_MSO_SOUND, s->hull.big_sound);
    }
    /* Destroyed guns keep smoking (an effects entry "smoke_emitter"). */
    if (s->smoke_wrecks)
        for (int u = 0; u < b->units; ++u)
            if (b->unit[u].down && (b->unit[u].kind == ACR_GEN1_KIND_CANNON)) b->unit[u].smoke = 1;
    /* Wrecks of the types in "wreck_smoke" smoke while they stand (the
     * platform draws it every 8th tick within 12,000, as mission 15's). */
    if (s->wreck_smoke)
        for (int u = 0; u < b->units; ++u) {
            acr_gen1_unit *un = &b->unit[u];
            if (un->type < 32 && ((s->wreck_smoke >> un->type) & 1)) un->smoke = (uint8_t)(un->active && !un->down);
        }
    /* The mission clock (0x80090FD8): at 1 tick left its line and its ending. */
    if (m->clock && !run->frozen) {
        if (m->clock == 1) {
            if (run->clock_message >= 0) say(m, run->clock_message, 0);
            end_mission(m, run->clock_failed);
        }
        --m->clock;
    }
    /* A step waiting on a skipped film's radio lines (run_actions): held
     * while a line is shown or waiting, then the rest of it. */
    if (run->film_ev >= 0) {
        if (run->radio >= 0 || run->radio_waits) { run->hold = 2; return; }
        const int e = run->film_ev;
        run->film_ev = -1;
        run->hold = 0;
        run_actions(b, e, run->film_k);
    }
    /* idle_ticks: passes with no line up since each event fired, counted
     * from the pass after it (m4's ending counter, 0x800A3F80: raised
     * only when 0x80058480 says idle, before it is tested). */
    if (!m->end_ticks)
        for (int e = 0; e < s->events; ++e)
            if (((run->fired >> e) & 1) && run->fired_at[e] < run->tick && run->radio < 0 && !run->radio_waits &&
                run->idle[e] < 0xFFFF)
                ++run->idle[e];
    /* Every-tick hooks stop once an ending is requested (M+0x0C & 0x381). */
    if (!m->end_ticks && run->film_ev < 0 && !run->actor_cut)
        for (int e = 0; e < s->events; ++e) {
            const acr_gen1_mspec_event *ev = &s->ev[e];
            if (ev->once && ((run->fired >> e) & 1)) continue;
            if (!cond(b, ev->when)) continue;
            if (!((run->fired >> e) & 1)) run->fired_at[e] = run->tick;
            run->fired |= 1u << e;
            run_actions(b, e, 0);
            if (m->end_ticks || run->film_ev >= 0 || run->actor_cut) break;
        }
    else if (run->used_point >= 0)
        /* A pickup used while the mission is ending: the part is still
         * given and the point removed, but no line is shown and nothing
         * else happens (0x800908E4 and the dispatcher's kinds 5 / 6 test
         * the ending word 0x800A0DC0). */
        for (int k = 0; k < s->pickups; ++k) {
            if (s->pickup[k].point != run->used_point) continue;
            const acr_gen1_mspec_event *ev = &s->ev[s->pickup[k].event];
            for (int a = 0; a < ev->acts; ++a) {
                const acr_gen1_mspec_act *act = &s->act[ev->first_act + a];
                if (act->op == ACR_MSA_GIVE_PART || act->op == ACR_MSA_REMOVE_POINT) run_action(b, act);
            }
        }
    /* Out of area (0x8005273C): COM 157 and the ending 0x101 (failed).
     * After the events: the engine's pass calls the mission's hook first
     * (0x80052608 -> 0x80091390), then the point routines that set the
     * area bits (0x80052610), and tests them last, and not at all once an
     * ending is asked for (M+0x10, 0x80052630). So a mission's own rule
     * wins: mission 1's sea (height past 256 is also under boxes 1 and 2)
     * ends with its COM 158, not with "Out of area". */
    if (!m->end_ticks && !run->frozen && !m->own_area) {
        int32_t p[3];
        if (player_at(b, p) && (acr_gen1_mspec_area_bits(b, p) & 7) == 1) {
            say(m, ACR_GEN1_MSPEC_OUT_LINE, 0);
            end_mission(m, 1);
        }
    }
    run->used_point = -1;
    ++run->tick;
}

/* ---------------------------------------------------------------- built in */

typedef struct mspec_file { const char *name; const char *text; size_t len; } mspec_file;
extern const mspec_file acr_gen1_mspec_files[];
extern const int acr_gen1_mspec_file_count;

int acr_gen1_mspec_builtin_count(void) { return acr_gen1_mspec_file_count; }

const char *acr_gen1_mspec_builtin_name(int i) {
    return i >= 0 && i < acr_gen1_mspec_file_count ? acr_gen1_mspec_files[i].name : NULL;
}

const char *acr_gen1_mspec_builtin_at(int i, size_t *len) {
    if (i < 0 || i >= acr_gen1_mspec_file_count) return NULL;
    if (len) *len = acr_gen1_mspec_files[i].len;
    return acr_gen1_mspec_files[i].text;
}

const char *acr_gen1_mspec_builtin(const char *game, int slot, size_t *len) {
    char want[24];
    const size_t g = strlen(game);
    if (g > 8 || slot < 0 || slot > 99) return NULL;
    memcpy(want, game, g);
    want[g] = '-';
    want[g + 1] = 'm';
    want[g + 2] = (char)('0' + slot / 10);
    want[g + 3] = (char)('0' + slot % 10);
    want[g + 4] = 0;
    for (int i = 0; i < acr_gen1_mspec_file_count; ++i)
        if (!strcmp(acr_gen1_mspec_files[i].name, want)) {
            if (len) *len = acr_gen1_mspec_files[i].len;
            return acr_gen1_mspec_files[i].text;
        }
    return NULL;
}

/* Where a "fall" is: on the line from its start point to its end point, speed
 * x the ticks left short of the end (never past the start: a fall given more
 * ticks than its line takes waits there). Heading along the line. */
int acr_gen1_mspec_fall(const acr_gen1_battle *b, float a, float pos[3], int *slot, float dir[3]) {
    const acr_gen1_mspec_run *run = &b->mission.run;
    if (!run->on || !run->fall.on || !run->fall.left) return 0;
    const float d[3] = { (float)(run->fall.from[0] - run->fall.to[0]), (float)(run->fall.from[1] - run->fall.to[1]),
                         (float)(run->fall.from[2] - run->fall.to[2]) };
    /* Integer square root (the gen1 library links no maths library). */
    uint64_t v = 0, len_i = 0;
    for (int k = 0; k < 3; ++k) v += (uint64_t)((int64_t)d[k] * (int64_t)d[k]);
    for (uint64_t bit = (uint64_t)1 << 62; bit; bit >>= 2) {
        if (v >= len_i + bit) { v -= len_i + bit; len_i = (len_i >> 1) + bit; }
        else len_i >>= 1;
    }
    const float len = (float)len_i;
    if (len < 1.0f) return 0;
    float back = ((float)run->fall.left - a) * (float)run->fall.speed;
    if (run->fall.meteor) {
        const float age = (float)(run->fall.ticks - run->fall.left) + a;
        for (int k = 0; k < 3; ++k) pos[k] = run->fall.from[k] + age * run->fall.step[k];
    } else {
        if (back < 0) back = 0;
        if (back > len) back = len;
        for (int k = 0; k < 3; ++k) pos[k] = (float)run->fall.to[k] + d[k] * back / len;
    }
    *slot = run->fall.model;
    for (int k = 0; k < 3; ++k) dir[k] = -d[k] / len;
    return 1;
}
