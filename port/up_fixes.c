/* More of the Unofficial Patch 12.0 loader's plugins, at their own sites (builds/sites.py), written
   anew from what they do: history-stat-reset-fix 1.5.2 and protean-improved 1.2.2 (both closed
   source). Their sites and what each does were read from the plugins' disassembly by Alyx-ML's
   Bloodlines-MacOS-Metal (PORTING_LOG.md, 2026-10-26), on the same modules [verified: SHA-256
   against its hashes.txt]. Each site_ function runs before its instruction: 0 runs it, else where
   the code goes on. Holds code from that project's runtime/bl_vampire.c (Alyx-ML, GPL-3.0), changed for
   this port in December 2026. */
#include "runtime.h"
#include "bases.h"
#include "edition.h"

/* the game as sold has none of these */
#define PATCH_ONLY if (!edition_patched()) return 0

#define V(a) AT_VAMPIRE(a)
#define CL(a) AT_CLIENT(a)

static uint32_t this_call(CPU *c, uint32_t fn, uint32_t self, int n, const uint32_t *args)
{
    uint32_t keep = c->ecx;
    c->ecx = self;
    uint32_t r = guest_callv(c, fn, n, args);
    c->ecx = keep;
    return r;
}

/* ---- history-stat-reset-fix: on the character creation screen, changing gender or History (also
   after Auto-Spend Points) resets the stats and the points left each time */
static uint32_t history_busy;           /* the character being reset */

/* the character's base stat list: of its lists (+0x13c0, +0x13bc of them) the first of type 0x23
   (+4) whose +0x10 is 0 */
static uint32_t base_stats(uint32_t ch)
{
    uint32_t n = R32(ch + 0x13bc), a = R32(ch + 0x13c0);
    if (!a || n - 1 >= 0x20) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t l = R32(a + 4 * i);
        if (l && !R32(l + 0x10) && R32(l + 4) == 0x23) return l;
    }
    return 0;
}

/* after SetVHistory(history) (esi the character): stat 0x22 kept, the current History's changes
   run again (ChangeHistory on the History list 0x1074F028), stat 0x22 put back, the character
   sheet refreshed if it is open, and the History set again */
static void history_reset(CPU *c, uint32_t ch, uint32_t history)
{
    uint32_t stats = base_stats(ch);
    if (stats && !history_busy) {
        uint32_t stat = 0x22, kept = this_call(c, V(0x10200CA0), stats, 1, &stat);
        uint32_t cur = this_call(c, V(0x10337860), ch, 0, NULL);
        history_busy = ch;
        this_call(c, V(0x10206AA0), V(0x1074F028), 2, (const uint32_t[]){cur, ch});
        history_busy = 0;
        if ((stats = base_stats(ch))) this_call(c, V(0x102008E0), stats, 2, (const uint32_t[]){0x22, kept});
        uint32_t sheet = R32(CL(0x105FB14C));
        if (sheet && R32(sheet + 0x274) && R32(sheet + 0xedc))
            this_call(c, CL(0x1017D930), R32(sheet + 0xedc), 1, &cur);
    }
    this_call(c, V(0x10337980), ch, 1, &history);
}

uint32_t site_history_set(CPU *c) { PATCH_ONLY; history_reset(c, c->esi, c->edi); return 0; }
uint32_t site_history_clear(CPU *c) { PATCH_ONLY; history_reset(c, c->esi, ~0u); return 0; }

/* ChangeHistory's "it has that History already" (ebx new, ebp current, esi the character) goes
   ahead once for the character being reset */
uint32_t site_history_same(CPU *c)
{
    PATCH_ONLY;
    if (c->ebx != c->ebp) return V(0x10206AD9);
    if (history_busy == c->esi) { history_busy = 0; return V(0x10206AD9); }
    return V(0x10206BCF);
}

/* ---- protean-improved, Warform Frenzy: Protean 5 (Warform, flag +0x1edc) and a frenzy (+0x146c >
   0; the FrenzyShadow's handle at +0x1db0) together, with no second controller or doubled bonuses */
static int frenzying(uint32_t pc) { return (int32_t)R32(pc + 0x146c) > 0; }

static uint32_t entity_at(uint32_t h)  /* g_pEntityList (0x10566458) by handle */
{
    if (h == ~0u) return 0;
    uint32_t e = R32(V(0x10566458)) + (h & 0x1fff) * 12 + 4;
    return R32(e + 4) == h >> 13 ? R32(e) : 0;
}

/* the player's think (ebp the player): al the Warform flag, 0 in a frenzy */
uint32_t site_warform_flag(CPU *c)
{
    PATCH_ONLY;
    c->eax = (c->eax & ~0xffu) | (frenzying(c->ebp) ? 0 : *(uint8_t *)gptr(c->ebp + 0x1edc));
    return V(0x1016C55E);
}

/* the Protean command (eax the player) doesn't end a frenzy */
uint32_t site_frenzy_keep(CPU *c) { PATCH_ONLY; return frenzying(c->eax) ? V(0x1033E9D4) : 0; }

/* Protean 5 switched on (edi = [ebp+0xa8], the player): in a frenzy the FrenzyShadow takes the
   Warform's place: the flag cleared, the stat block +0x23d4 applied to both (vtable +0x1a4), +0x1c68
   the time (gpGlobals->curtime), the player added to the warform list (0x10750CB4) */
uint32_t site_warform_shadow(CPU *c)
{
    PATCH_ONLY;
    uint32_t pc = R32(c->ebp + 0xa8), shadow;
    c->edi = pc;
    if (!pc || !frenzying(pc) || !(shadow = entity_at(R32(pc + 0x1db0))))
        return V(0x101F917D);
    *(uint8_t *)gptr(pc + 0x1edc) = 0;
    uint32_t stats = pc + 0x23d4;
    this_call(c, R32(R32(pc) + 0x1a4), pc, 1, &stats);
    this_call(c, R32(R32(shadow) + 0x1a4), shadow, 1, &stats);
    W32(pc + 0x1c68, R32(R32(V(0x1070B228)) + 0xc));
    this_call(c, V(0x10227A30), V(0x10750CB4), 2, (const uint32_t[]){pc, 2});
    c->esi = shadow;
    return V(0x101F8FA3);
}

/* the Warform state compared (edi the player, cl the state): a frenzy always counts as equal */
uint32_t site_warform_same(CPU *c)
{
    PATCH_ONLY;
    return frenzying(c->edi) || *(uint8_t *)gptr(c->edi + 0x1edc) == (uint8_t)c->ecx ? V(0x103510DF) : V(0x10351131);
}

/* at the start of 0x101E56E0 and 0x101E5B30: an argument that is the FrenzyShadow's owner (+0x9c)
   during a Warform frenzy becomes the local player (UTIL_GetLocalPlayer 0x101193B0) */
uint32_t site_warform_target(CPU *c)
{
    PATCH_ONLY;
    uint32_t arg = R32(c->esp + 4);
    if (!arg) return 0;
    uint32_t p = guest_call(c, V(0x101193B0), 0), pc = p ? R32(p + 0xa8) : 0, shadow;
    if (pc && frenzying(pc) && *(uint8_t *)gptr(pc + 0x1edc) && (shadow = entity_at(R32(pc + 0x1db0))) &&
        R32(shadow) == V(0x104B2184) && R32(shadow + 0x9c) == arg)
        W32(c->esp + 4, p);
    return 0;
}

/* a check the plugin turns from je into jmp */
uint32_t site_warform_skip(CPU *c) { PATCH_ONLY; (void)c; return V(0x1033ED9E); }

/* protean-improved, Filter Load Fix (client): the Protean filter's level (edi) matching the last
   set (eax) skips setting it only when the filter's material (filter global 0x10619928, +4) is
   already in that state, so after loading a save it is set again */
uint32_t site_filter_load(CPU *c)
{
    PATCH_ONLY;
    int skip = 0;
    if (c->edi == c->eax) {
        uint32_t m = R32(R32(CL(0x10619928)) + 4);
        int changed = (uint8_t)this_call(c, R32(R32(m) + 4), m, 0, NULL);
        skip = !changed && R32(m + 0x2c) == 1;
    }
    return skip ? CL(0x1019DACD) : CL(0x1019DA81);
}

/* ---- griffith-frenzy-werewolf-fix 1.2.1 (closed source): frenzy is possible on sp_observatory_2
   (its maps are 12.0's content); during it the player's body stays and a player-owned FrenzyShadow
   moves, so the werewolf stood on and collided with the body. Here its movement traces skip the
   body and hit the shadow, and the body is never its ground entity. The plugin patched the engine
   trace's vtable and the werewolf's; the same calls are caught at their call sites, as the Mac port
   does. Module addresses: g_pEntityList 0x10566458, gpGlobals 0x1070B228, FrenzyShadow vtable
   0x104B2184, the werewolf's 0x104CF4D4, CTraceFilterSimple's 0x1049D8C0 and 0x10482FE4. */
#include <math.h>
#include <string.h>
#include <strings.h>

static uint32_t wolf_player, wolf_shadow, wolf_wolf;
static uint32_t wolf_hplayer = ~0u, wolf_hshadow = ~0u, wolf_hwolf = ~0u;
static uint32_t wolf_cache, wolf_cache_idx = ~0u, wolf_cache_serial;
static uint32_t wolf_filter;

/* g_pEntityList's entries: 0x2000 of {?, entity, serial}; a handle is serial << 13 | index */
static uint32_t ent_entry(uint32_t i) { return R32(V(0x10566458)) + i * 12; }   /* [verified: vampire.dll 0x10027793] */

static uint32_t from_handle(uint32_t h)
{
    if (h == ~0u || !R32(V(0x10566458))) return 0;
    uint32_t e = ent_entry(h & 0x1fff);
    return R32(e + 8) == h >> 13 ? R32(e + 4) : 0;
}

static int on_observatory(void)
{
    uint32_t g = R32(V(0x1070B228)), name = g ? R32(g + 0x24) : 0;   /* gpGlobals->mapname */
    if (!name) return 0;
    const char *m = gptr(name);
    return !strcasecmp(m, "sp_observatory_2") || !strcasecmp(m, "sp_observatory_2.bsp") ||
           !strcasecmp(m, "maps/sp_observatory_2.bsp") || !strcasecmp(m, "maps\\sp_observatory_2.bsp");
}

static uint32_t shadow_of(uint32_t player)
{
    if (!player || !frenzying(player)) return 0;
    uint32_t s = from_handle(R32(player + 0x1db0));
    return s && R32(s) == V(0x104B2184) ? s : 0;
}

static int is_werewolf(uint32_t e)
{
    uint32_t name = R32(e + 0x26c);    /* m_iName */
    return R32(e) == V(0x104CF4D4) && name && !strcmp(gptr(name), "werewolf");
}

static void wolf_reset(void)
{
    wolf_player = wolf_shadow = wolf_wolf = 0;
    wolf_hplayer = wolf_hshadow = wolf_hwolf = ~0u;
}

static int wolf_valid(void)
{
    return wolf_player && wolf_shadow && wolf_wolf && on_observatory() && from_handle(wolf_hplayer) == wolf_player &&
           from_handle(wolf_hshadow) == wolf_shadow && from_handle(wolf_hwolf) == wolf_wolf &&
           shadow_of(wolf_player) == wolf_shadow;
}

/* in the player's think (ebp the player): the frenzying player, their shadow and the werewolf */
uint32_t site_wolf_watch(CPU *c)
{
    PATCH_ONLY;
    uint32_t player = c->ebp, shadow = player ? shadow_of(player) : 0;
    static int told;
    if (!told && player && on_observatory()) {      /* once: the entity list can be read, the player is in it */
        uint32_t i = 0;
        while (i < 0x2000 && R32(ent_entry(i) + 4) != player) i++;
        told = 1;
        LOG(LOG_ALWAYS, "werewolf fix: ready, the player is entity %d", i < 0x2000 ? (int)i : -1);
    }
    if (!on_observatory() || !shadow || port_getenv("NO_WOLF_FIX")) { wolf_reset(); return 0; }
    if (!(wolf_cache && wolf_cache_idx < 0x2000 && R32(ent_entry(wolf_cache_idx) + 4) == wolf_cache &&
          R32(ent_entry(wolf_cache_idx) + 8) == wolf_cache_serial && is_werewolf(wolf_cache))) {
        wolf_cache = 0, wolf_cache_idx = ~0u, wolf_cache_serial = 0;
        for (uint32_t i = 0; i < 0x2000 && !wolf_cache; i++) {
            uint32_t e = R32(ent_entry(i) + 4);
            if (e && is_werewolf(e)) wolf_cache = e, wolf_cache_idx = i, wolf_cache_serial = R32(ent_entry(i) + 8);
        }
        if (!wolf_cache) { wolf_reset(); return 0; }
    }
    if (wolf_player != player || from_handle(wolf_hplayer) != player) {
        wolf_hplayer = ~0u;
        for (uint32_t i = 0; i < 0x2000; i++)
            if (R32(ent_entry(i) + 4) == player) { wolf_hplayer = R32(ent_entry(i) + 8) << 13 | i; break; }
    }
    wolf_hshadow = R32(player + 0x1db0);
    wolf_hwolf = wolf_cache_serial << 13 | wolf_cache_idx;
    if (wolf_hplayer == ~0u || from_handle(wolf_hwolf) != wolf_cache) { wolf_reset(); return 0; }
    if (wolf_wolf != wolf_cache) LOG(LOG_ALWAYS, "werewolf fix: watching %x, its frenzied prey %x and shadow %x", wolf_cache, player, shadow);
    wolf_player = player, wolf_shadow = shadow, wolf_wolf = wolf_cache;
    return 0;
}

/* the wrapping filter's ShouldHitEntity(entity, contents), thiscall (+0xc the filter it wraps) */
METHOD(wolf_should_hit, 2)
{
    uint32_t inner = R32(c->ecx + 12);
    if (ARG(0) == wolf_player) return 0;
    if (ARG(0) == wolf_shadow) return 1;
    return this_call(c, R32(R32(inner)), inner, 2, (const uint32_t[]){ARG(0), ARG(1)});
}

/* before the last push of IEngineTrace::TraceRay(ray, mask, filter, trace) at the werewolf's
   movement traces: eax/edx the ray, [esp] the mask, [esp+4] the filter. When the filter passes the
   werewolf, the mask is solid and the shadow is within 160 units, the filter is wrapped. */
uint32_t site_wolf_trace(CPU *c)
{
    PATCH_ONLY;
    uint32_t f = R32(c->esp + 4), mask = R32(c->esp), vt, pass;
    if (!wolf_wolf || !f) return 0;
    vt = R32(f);
    if (vt == V(0x1049D8C0)) pass = R32(f + 0x10);
    else if (vt == V(0x10482FE4)) pass = R32(f + 4);
    else return 0;
    if (pass != wolf_wolf || (mask & ~0x20000u) != 0x200400bu || !wolf_valid()) return 0;
    uint32_t sp = this_call(c, R32(R32(wolf_shadow) + 0x364), wolf_shadow, 0, NULL);
    uint32_t wp = this_call(c, R32(R32(wolf_wolf) + 0x364), wolf_wolf, 0, NULL);
    float s[2], w[2];
    memcpy(s, gptr(sp), 8), memcpy(w, gptr(wp), 8);
    float dx = s[0] - w[0], dy = s[1] - w[1];
    if (!(sqrtf(dx * dx + dy * dy) < 160.0f) || shadow_of(wolf_player) != wolf_shadow || !R32(vt + 4)) return 0;
    if (!wolf_filter) {
        wolf_filter = galloc(24);
        LOG(LOG_ALWAYS, "werewolf fix: the werewolf's way is checked against the shadow, not the body");
    }
    /* a vtable {ShouldHitEntity, the inner GetTraceType}, then the filter: vtable, pass, 0, inner */
    W32(wolf_filter, thunk_addr(wolf_should_hit, "wolf_should_hit"));
    W32(wolf_filter + 4, R32(vt + 4));
    W32(wolf_filter + 8, wolf_filter), W32(wolf_filter + 12, pass), W32(wolf_filter + 16, 0), W32(wolf_filter + 20, f);
    W32(c->esp + 4, wolf_filter + 8);
    return 0;
}

/* before SetGroundEntity(entity)'s push (esi the werewolf, ecx the entity) */
uint32_t site_wolf_ground(CPU *c)
{
    PATCH_ONLY;
    if (wolf_wolf && c->esi == wolf_wolf && c->ecx == wolf_player && wolf_valid()) c->ecx = 0;
    return 0;
}
