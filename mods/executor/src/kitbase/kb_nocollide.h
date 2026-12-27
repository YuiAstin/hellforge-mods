/* kitbase: two units that do not collide with each other (Blaze's grab: the held enemy's body no longer shoves her).
 * HellForge's mapped CollisionFilterPairs (helldivers2.exe+0xCE5A10, its own shield block hooks it too) runs on the
 * physics threads for new pairs of nearby bodies and keeps the ones the collision matrix lets through; after it, the
 * pairs whose two bodies belong to the two units are dropped too. The world's bodies: +0x38, 0xA0 bytes each, the unit
 * at +0x94 (kb_world's ActorFilter reads the same records). A pair already touching when the ignore starts stays. */
#ifndef KB_NOCOLLIDE_H
#define KB_NOCOLLIDE_H
#include "kb_core.h"

KB_VAR atomic_uint g_ncA, g_ncB;          /* the two units (0: off) */
KB_VAR atomic_uint g_ncDropped;
KB_VAR HfFn_CollisionFilterPairs o_ncPairs;
KB_FN int32_t NcPairs(void* filter, void* world, uint32_t* pairs, int32_t count)
{
    int32_t kept = o_ncPairs(filter, world, pairs, count);
    uint32_t a = atomic_load_explicit(&g_ncA, memory_order_relaxed), b = atomic_load_explicit(&g_ncB, memory_order_relaxed);
    if (!a || !b || !world || kept <= 0 || !pairs) return kept;
    uintptr_t bodies = *(volatile uintptr_t*)((uintptr_t)world + 0x38);
    if (!bodies) return kept;
    int32_t out = 0;
    for (int32_t i = 0; i < kept; i++)
    {
        uint32_t p = pairs[2 * i] & 0xFFFFFF, q = pairs[2 * i + 1] & 0xFFFFFF, up = 0, uq = 0;
        if (p < 262144 && q < 262144)
        {
            up = *(volatile uint32_t*)(bodies + 0xA0ull * p + 0x94);
            uq = *(volatile uint32_t*)(bodies + 0xA0ull * q + 0x94);
        }
        if ((up == a && uq == b) || (up == b && uq == a)) { atomic_fetch_add_explicit(&g_ncDropped, 1, memory_order_relaxed); continue; }
        if (out != i) { pairs[2 * out] = pairs[2 * i]; pairs[2 * out + 1] = pairs[2 * i + 1]; }
        out++;
    }
    return out;
}
/* Hooks the pair check once (1: ready) */
KB_FN int NoCollideInstall(void)
{
    if (hf_hook_CollisionFilterPairs(self, NcPairs, &o_ncPairs, 0)) { Log("no-collision between two units: off (the pair check could not be hooked)"); return 0; }
    return 1;
}
/* a and b no longer collide (0, 0: everything collides again) */
KB_FN void NoCollide(uint32_t unitA, uint32_t unitB) { atomic_store(&g_ncA, unitA); atomic_store(&g_ncB, unitB); }
#endif
