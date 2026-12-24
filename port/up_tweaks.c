/* vtmb-tweaks, the Unofficial Patch 12.0 loader's plugin by c6 (github.com/c6-dev/vtmb-tweaks),
   as far as the player's Bin/loader/vtmb-tweaks.ini has each switched on (12.0's Plus edition ships
   corpses, weapon drops, stacks and tracers off, Basic hasn't the plugin): done here at its own sites
   (builds/sites.py), written anew from what it does. The sites were found and checked by
   Alyx-ML's Bloodlines-MacOS-Metal (PORTING_LOG.md, 2026-10-26, modules/vampire and modules/client:
   its instruction replacements), on the same modules [verified: SHA-256 against its hashes.txt].
   Left out, as there: the high frame rate door fix, doors staying open (off in 12.0), Alt+F4.
   Each site_ function runs before its instruction: 0 runs it, else where the code goes on. */
#include <stdlib.h>
#include "runtime.h"
#include "bases.h"
#include "up_options.h"

#define V(a) AT_VAMPIRE(a)
#define CL(a) AT_CLIENT(a)
#define TWEAK(name) UP_OPTION("vtmb-tweaks.ini", name, 0)
#define STACKS TWEAK("bStackableWeapons")

static uint32_t this_call(CPU *c, uint32_t fn, uint32_t self, int n, const uint32_t *args)
{
    uint32_t keep = c->ecx;
    c->ecx = self;
    uint32_t r = guest_callv(c, fn, n, args);
    c->ecx = keep;
    return r;
}

/* CBaseCombatWeapon::IsStackable (vtable +0x5cc): the item's is_stackable in vdata/items */
static int stackable(CPU *c, uint32_t weapon)
{
    return (uint8_t)this_call(c, R32(R32(weapon) + 0x5cc), weapon, 0, NULL);
}

/* corpses stay until the level changes: the test before the fade timer's start always goes past it */
uint32_t site_corpse_no_fade(CPU *c) { (void)c; return TWEAK("bNoCorpseDespawn") ? V(0x1032C429) : 0; }

/* ... but a dead rat (CNPC_VRat, vtable 0x104C558C) still fades: the fade call runs only for one */
uint32_t site_corpse_fade_rats(CPU *c)
{
    return !TWEAK("bNoCorpseDespawn") || R32(c->ecx) == V(0x104C558C) ? 0 : V(0x10265D77);
}

/* an NPC's death drops every weapon it holds, not only the active one (ecx the NPC):
   CBaseCombatCharacter::GetWeapon(i) for each slot, Weapon_Drop(weapon, NULL, NULL) */
uint32_t site_npc_drop_all(CPU *c)
{
    if (!TWEAK("bNPCsDropAllWeapons")) return 0;
    uint32_t npc = c->ecx;
    for (uint32_t i = 0; i < 224; i++) {
        uint32_t w = this_call(c, V(0x100100B4), npc, 1, &i);
        if (w) this_call(c, V(0x1032D0C0), npc, 3, (const uint32_t[]){w, 0, 0});
    }
    return V(0x1032BA89);
}

/* c_ragdoll_prop ragdolls always in the debris collision group (not solid: cutscene bugs) */
uint32_t site_ragdoll_debris(CPU *c)
{
    if (!UP_OPTION("loader.ini", "Non-Solid Ragdolls", 1) && !TWEAK("bNonSolidRagdolls")) return 0;
    c->ecx = 1;
    return V(0x10154E96);
}

/* dropping the active weapon (esi): of a stack of more than one (+0x8d0 the count), one is dropped */
uint32_t site_stack_drop_one(CPU *c)
{
    if (!STACKS) return 0;
    uint32_t w = c->esi;
    return !stackable(c, w) || (int32_t)R32(w + 0x8d0) <= 1 ? 0 : V(0x1032D16F);
}

/* after a drop (ecx the player, one argument): switch to the next best weapon only when none is
   active any more. Stands in for the call, a thiscall that takes its argument off. */
uint32_t site_stack_switch(CPU *c)
{
    if (!STACKS) return 0;
    uint32_t arg = R32(c->esp);
    c->eax = this_call(c, V(0x10007E19), c->ecx, 0, NULL) ? 1 : this_call(c, V(0x100138D6), c->ecx, 1, &arg);
    c->esp += 4;
    return V(0x10177891);
}

/* picking up a weapon (ecx the player; the type and 0): an owned stackable one counts as not owned */
uint32_t site_stack_pickup(CPU *c)
{
    if (!STACKS) return 0;
    uint32_t a[2] = {R32(c->esp), R32(c->esp + 4)};
    uint32_t w = this_call(c, V(0x100151B8), c->ecx, 2, a);
    c->eax = w && stackable(c, w) ? 0 : w;
    c->esp += 8;
    return V(0x10177253);
}

/* the fov command's value (its atoi, cdecl) remembered; zooming out goes back to it, not the default */
static int32_t fov_set;

uint32_t site_fov_set(CPU *c)
{
    fov_set = atoi(gptr(R32(c->esp)));
    c->eax = (uint32_t)fov_set;
    return V(0x100D2DC6);
}

uint32_t site_fov_zoom_out(CPU *c)
{
    W32(c->edi + 0x1e78, fov_set > 0 ? (uint32_t)fov_set : c->ebx);
    return V(0x10239E07);
}

/* no bullet tracers */
uint32_t site_no_tracers(CPU *c)
{
    (void)c;
    return TWEAK("bNoTracers") || UP_OPTION("loader.ini", "No Bullet Tracers", 0) ? CL(0x10040A4F) : 0;
}
