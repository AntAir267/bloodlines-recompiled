/* FileSystem_Stdio's wildcard search in a pack (FindFirst / FindNext on .vpk entries), by an index.
   The original (0x10007C40: (pack, pattern, entry to start from) -> entry or -1) walks the pack's whole
   red-black tree in order from the start entry and compares each name; the client and the server ask
   for every character's files as a level loads, which was all of the time a level took to load after its
   textures [verified: 9 of 9 stack samples, run 20261221-174442-290].
   What it matches [verified: disassembly]: the pattern is cut at its first '.', and the part before it at
   its first '*'; an entry matches when its name starts with that (any case) and either the part after
   the '.' starts with '*' or equals what follows the name's own first '.' (any case). No '.': -1.
   Layout: the tree at pack +0x2c, its elements at +0x30, 28 bytes each: left, right, parent, tag, then the
   name's number in the string table T, which 0x1000CB20 returns: text = [[T+4] + n*20 + 0x10] + [T+0x20].
   VTMB_PACKCHECK=N runs the original beside it for the first N searches and stops at a difference. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "runtime.h"
#include "funcs.h"
#include "bases.h"

typedef struct { char *name; uint32_t idx, pos; } Entry;        /* name: lower case */
typedef struct { uint32_t pack, state[9]; Entry *e; int n; uint32_t *pos_of; uint32_t npos; } Index;
static Index packs[16];

static uint32_t elem(const Index *x, uint32_t i) { return x->state[1] + i * 28; }

static uint32_t next_of(const Index *x, uint32_t i)             /* the next entry in order, ~0 at the end */
{
    uint32_t r = R32(elem(x, i) + 4);
    if (r != ~0u) {
        while (R32(elem(x, r)) != ~0u) r = R32(elem(x, r));
        return r;
    }
    uint32_t p = R32(elem(x, i) + 8);
    while (p != ~0u && R32(elem(x, p) + 4) == i) {
        i = p;
        p = R32(elem(x, i) + 8);
    }
    return p;
}

static int by_name(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    int d = strcmp(x->name, y->name);
    return d ? d : x->pos < y->pos ? -1 : x->pos > y->pos;
}

static void drop(Index *x)
{
    for (int i = 0; i < x->n; i++) free(x->e[i].name);
    free(x->e);
    free(x->pos_of);
    memset(x, 0, sizeof *x);
}

static Index *index_of(uint32_t pack, uint32_t table, uint32_t some)
{
    uint32_t now[9];
    for (int k = 0; k < 9; k++) now[k] = R32(pack + 0x2c + 4 * k);
    Index *x = NULL;
    for (int k = 0; k < 16 && !x; k++)
        if (packs[k].pack == pack) x = &packs[k];
    if (x && !memcmp(x->state, now, sizeof now)) return x;
    if (x) drop(x);
    for (int k = 0; k < 16 && !x; k++)
        if (!packs[k].pack) x = &packs[k];
    if (!x) drop(x = &packs[0]);
    x->pack = pack;
    memcpy(x->state, now, sizeof now);
    /* the first entry in order: up to the root from any entry, then down to the left */
    uint32_t i = some;
    while (R32(elem(x, i) + 8) != ~0u) i = R32(elem(x, i) + 8);
    while (R32(elem(x, i)) != ~0u) i = R32(elem(x, i));
    int cap = 0;
    for (; i != ~0u; i = next_of(x, i)) {
        if (x->n == cap) x->e = realloc(x->e, (size_t)(cap = cap ? cap * 2 : 4096) * sizeof *x->e);
        uint32_t num = R32(elem(x, i) + 0x10);
        const char *s = num == ~0u ? "" : gptr(R32(R32(table + 4) + num * 20 + 0x10) + R32(table + 0x20));
        char *t = strdup(s);
        for (char *q = t; *q; q++) *q = (char)(*q >= 'A' && *q <= 'Z' ? *q + 32 : *q);
        x->e[x->n] = (Entry){t, i, (uint32_t)x->n};
        x->n++;
        if (i >= x->npos) {
            uint32_t want = i * 2 + 4096;
            x->pos_of = realloc(x->pos_of, want * sizeof *x->pos_of);
            memset(x->pos_of + x->npos, 0xff, (want - x->npos) * sizeof *x->pos_of);
            x->npos = want;
        }
        x->pos_of[i] = (uint32_t)x->n - 1;
    }
    qsort(x->e, (size_t)x->n, sizeof *x->e, by_name);
    LOG(LOG_FILE, "pack %08x: %d entries indexed", pack, x->n);
    return x;
}

/* the answer, or ~1 when the original should give it (a start this index doesn't know) */
static uint32_t find(uint32_t pack, const char *pattern, uint32_t start, uint32_t table)
{
    char base[1024];
    if (strlen(pattern) >= sizeof base) return ~1u;
    strcpy(base, pattern);
    char *ext = strchr(base, '.');
    if (!ext) return ~0u;
    *ext++ = 0;
    char *star = strchr(base, '*');
    if (star) *star = 0;
    if (start == ~0u) return ~0u;
    if (!*base && *ext == '*') return start;
    if (R32(R32(pack + 0x30) + start * 28) == start) return start;      /* (an entry not in the tree) */
    size_t len = strlen(base);
    Index *x = index_of(pack, table, start);
    if (start >= x->npos || x->pos_of[start] == ~0u) return ~1u;
    for (char *q = base; *q; q++) *q = (char)(*q >= 'A' && *q <= 'Z' ? *q + 32 : *q);
    int lo = 0, hi = x->n;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (strncmp(x->e[mid].name, base, len) < 0) lo = mid + 1; else hi = mid;
    }
    uint32_t from = x->pos_of[start], best = ~0u, at = ~0u;
    for (; lo < x->n && !strncmp(x->e[lo].name, base, len); lo++) {
        const Entry *e = &x->e[lo];
        if (e->pos < from || e->pos >= best) continue;
        const char *dot = strchr(e->name, '.');
        if (*ext == '*' || (dot && !strcasecmp(dot + 1, ext))) best = e->pos, at = e->idx;
    }
    return at;
}

#define F(a) ((uint32_t)(a) - 0x10000000u + AT_FILESYSTEM(0x10000000))

static int pack_find(CPU *c)                    /* thiscall-like, takes its 3 arguments off */
{
    static long check = -1;
    if (check < 0) { const char *e = port_getenv("PACKCHECK"); check = e ? atol(e) : 0; }
    uint32_t pack = ARG(0), start = ARG(2), table = guest_call(c, F(0x1000CB20), 0);
    uint32_t r = find(pack, gstr(ARG(1)), start, table);
    if (r == ~1u) return 0;
    if (check > 0) {
        static unsigned long n;
        check--;
        char pat[256];
        snprintf(pat, sizeof pat, "%s", gstr(ARG(1)));
        F_PACK_FIND_orig(c);
        if (c->eax != r) fatal("pack search \"%s\" from %u: %u, the original finds %u", pat, start, r, c->eax);
        if (++n % 250 == 0) LOG(LOG_ALWAYS, "pack search: %lu answers the same as the original's", n);
        return 1;
    }
    api_return(c, r, 3);
    return 1;
}

void packfind_install(void) { hook_pack_find = pack_find; }
