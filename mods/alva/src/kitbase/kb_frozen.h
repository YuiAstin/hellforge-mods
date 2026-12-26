/* kitbase frozen: what the kits' "frozen solid" enemies share, whatever freezes them (Alva's Freezing Touch, Macchiato's
 * Frigid): the hold that keeps a frozen enemy almost still, and the shatter numbers shown where a shatter lands. Each
 * kit keeps its own rules for what freezes, what shatters and for how long.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after kb_core.h; it needs no other kitbase file (the kits older than kb_world.h use it too, so it finds the
 * warp setters and reads the navigation records itself, as kb_world.h does). Everything is static and marked unused.
 *
 * The hold (from Macchiato 0.1.x's hold.h, itself from Mostima 0.3.15's slow): `share` of a held enemy's movement,
 * animation and abilities is taken. Its place is kept for that share of every beat (only by the machine that walks it),
 * and its animation and its abilities run at the rest of their speed. KbHoldInstall once the game's modules are known
 * (it places three hooks, each on reviewed code only); KbHoldFrame every frame on the game thread.
 *
 * The shatter numbers (from Alva 0.1.5): KbShatterNote where a shatter's hit landed, with its damage; the kit's HUD asks
 * for the new ones through an export of the kit's that returns KbShatters. */
#ifndef KB_HOLD_MAX
#define KB_HOLD_MAX 64
#endif
typedef struct KbHeld { uint32_t entity, unit; float pos[3]; int seen; } KbHeld;
KB_VAR KbHeld kb_hold[KB_HOLD_MAX];
/* the hooks' view: instance (animation) and entity (abilities) with their speed, written on the game thread */
typedef uint64_t (*KbHoldAsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*KbHoldAsmAfterFn)(void* machine, float dt);
typedef void* (*KbHoldUnitPtrFn)(uint32_t id);
typedef void (*KbHoldAbilityFn)(void* mgr, float dt);
KB_VAR KbHoldAsmUpdateFn kb_holdAsmUpdate;
KB_VAR KbHoldAsmAfterFn kb_holdAsmAfter;
KB_VAR KbHoldAbilityFn kb_holdAbilityUpdate;
KB_VAR KbHoldUnitPtrFn kb_holdUnitPtr;
KB_VAR int kb_holdAnim, kb_holdAbility;
KB_VAR void* _Atomic kb_holdAsm[KB_HOLD_MAX];
KB_VAR _Atomic uint32_t kb_holdEnt[KB_HOLD_MAX];
KB_VAR _Atomic float kb_holdSpeed[KB_HOLD_MAX];
KB_VAR uint32_t kb_holdPrev[KB_HOLD_MAX];
KB_VAR _Atomic unsigned kb_holdAnimCount, kb_holdAbilityCount;

typedef void (*KbHoldSetFn)(void*, uint32_t, const float*);
KB_VAR KbHoldSetFn kb_holdSetPosition, kb_holdSetVelocity;   /* the game's warp setters (kb_world.h's, found again here) */
/* Whether it walks: 0 no navigation record (a structure, a rider, something dead: the warp setter crashed on those),
 * 1 a record but stopped, 2 walking. kb_world.h's Walks. */
KB_FN int KbHoldWalks(uint32_t e)
{
    uintptr_t m = Pointer(game + 0x3326418), recs;
    uint32_t index, active = 0;
    if (!m || !Lookup(m + 0x30, e, 1048576, &index) || index > 65535 || !(recs = Pointer(m + 0x50))) return 0;
    if (!ReadAt(recs + 0xA8u * index + 0x10, &active, 4)) return 0;
    return (active & 0xFF) != 0 ? 2 : 1;
}
KB_VAR _Atomic int kb_holdCount;   /* how many are held: none, and the hooks cost nothing */
KB_FN float KbHoldAsmSpeed(void* m)
{
    if (!m || !atomic_load_explicit(&kb_holdCount, memory_order_relaxed)) return 1;
    for (int k = 0; k < KB_HOLD_MAX; k++)
        if (atomic_load_explicit(&kb_holdAsm[k], memory_order_relaxed) == m) return atomic_load_explicit(&kb_holdSpeed[k], memory_order_relaxed);
    return 1;
}
KB_FN uint64_t KbHoldDAsmUpdate(void* m, float dt, void* job)
{
    float s = KbHoldAsmSpeed(m);
    if (s < 1) { dt *= s; atomic_fetch_add_explicit(&kb_holdAnimCount, 1, memory_order_relaxed); }
    return kb_holdAsmUpdate(m, dt, job);
}
KB_FN uint64_t KbHoldDAsmAfter(void* m, float dt)
{
    float s = KbHoldAsmSpeed(m);
    if (s < 1) dt *= s;
    return kb_holdAsmAfter(m, dt);
}
KB_FN void KbHoldAbilitySpeed(uintptr_t mgr, uint32_t e, float speed)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4) || *(float*)(r + 0xC) == speed) return;
    *(volatile float*)(rec + 0xC) = speed;
    if (speed < 1) atomic_fetch_add_explicit(&kb_holdAbilityCount, 1, memory_order_relaxed);
}
KB_FN void KbHoldDAbility(void* mgr, float dt)
{
    uint32_t now[KB_HOLD_MAX];
    float sp[KB_HOLD_MAX];
    for (int k = 0; k < KB_HOLD_MAX; k++) { now[k] = atomic_load_explicit(&kb_holdEnt[k], memory_order_relaxed); sp[k] = atomic_load_explicit(&kb_holdSpeed[k], memory_order_relaxed); }
    for (int k = 0; k < KB_HOLD_MAX; k++)
    {
        uint32_t was = kb_holdPrev[k];
        int still = 0;
        for (int j = 0; j < KB_HOLD_MAX && was && !still; j++) still = now[j] == was;
        if (was && !still) KbHoldAbilitySpeed((uintptr_t)mgr, was, 1.0f);
    }
    for (int k = 0; k < KB_HOLD_MAX; k++) { if (now[k]) KbHoldAbilitySpeed((uintptr_t)mgr, now[k], sp[k]); kb_holdPrev[k] = now[k]; }
    kb_holdAbilityUpdate(mgr, dt);
}
KB_FN void KbHoldInstall(void)
{
    if (hf->code_matches(game + 0x5A2BB0, "48 89 5c 24 08 48 89 6c 24 10 56 57 41 54 41 56 41 57 48 83 ec 40") &&
        hf->code_matches(game + 0x4A7550, "48 89 5c 24 18 57 48 83 ec 20 3b 15 ?? ?? ?? ?? 48 8b 1d"))
    {
        kb_holdSetPosition = (KbHoldSetFn)(game + 0x5A2BB0);
        kb_holdSetVelocity = (KbHoldSetFn)(game + 0x4A7550);
    }
    if (hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") &&
        hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") &&
        hf->code_matches(exe + 0x5545A7, "0f 28 ce 48 8b 0c f1 e8 ?? ?? ?? ?? 48 8b 4f 18 0f 28 ce 48 8b 0c f1 e8") &&
        hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15") &&
        !hf->hook(self, exe + 0x5530C0, (void*)KbHoldDAsmUpdate, (void**)&kb_holdAsmUpdate) && !hf->hook(self, exe + 0x54DAC0, (void*)KbHoldDAsmAfter, (void**)&kb_holdAsmAfter))
    {
        kb_holdUnitPtr = (KbHoldUnitPtrFn)(exe + 0x9D8C0);
        kb_holdAnim = 1;
    }
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        hf->code_matches(game + 0x7C894C, "f3 0f 10 74 3b 08 41 0f 28 c3 f3 0f 59 44 3b 0c f3 0f 58 c6 f3 0f 11 44 3b 08") &&
        !hf->hook(self, game + 0x7C8840, (void*)KbHoldDAbility, (void**)&kb_holdAbilityUpdate))
        kb_holdAbility = 1;
    Log("the hold: place %s, animation %s, abilities %s", kb_holdSetPosition ? "ready" : "off", kb_holdAnim ? "ready" : "off (not the reviewed code)",
        kb_holdAbility ? "ready" : "off (not the reviewed code)");
}

/* Every frame, on the game thread, with the enemies held now (none: everything is let go): `share` of each one's
 * movement, animation and abilities is taken (0 to 0.99). */
KB_FN void KbHoldFrame(const uint32_t* list, int n, float share)
{
    static const float zero[3] = {0, 0, 0};
    const float beat = 0.1f;
    int idle = kb_holdSetPosition && kb_holdSetVelocity && QueryIdle();
    if (n > KB_HOLD_MAX) n = KB_HOLD_MAX;
    if (share < 0) share = 0;
    if (share > 0.99f) share = 0.99f;
    double at = fmod(g_now, (double)beat);
    for (int i = 0; i < KB_HOLD_MAX; i++) kb_hold[i].seen = 0;
    for (int k = 0; k < n; k++)
    {
        KbHeld* s = NULL;
        for (int i = 0; i < KB_HOLD_MAX && !s; i++) if (kb_hold[i].entity == list[k]) s = &kb_hold[i];
        uint8_t d[24];
        float p[3];
        if (!Descriptor(list[k], d) || !UnitNode(Word(d + 12), 0, p)) continue;
        for (int i = 0; i < KB_HOLD_MAX && !s; i++) if (!kb_hold[i].entity) { s = &kb_hold[i]; memset(s, 0, sizeof *s); s->entity = list[k]; memcpy(s->pos, p, 12); }
        if (!s) break;
        s->unit = Word(d + 12);
        s->seen = 1;
        if (!idle || !(Word(d + 20) & 1) || !KbHoldWalks(s->entity)) continue;
        if (at < share * beat)
        {
            kb_holdSetVelocity(NULL, s->entity, zero);
            if (Dist2(p, s->pos) > 0.02f * 0.02f) kb_holdSetPosition(NULL, s->entity, s->pos);
        }
        else memcpy(s->pos, p, 12);
    }
    int held = 0;
    for (int i = 0; i < KB_HOLD_MAX; i++)
    {
        KbHeld* s = &kb_hold[i];
        void* m = NULL;
        if (!s->seen) memset(s, 0, sizeof *s);
        if (s->entity && kb_holdAnim && s->unit)
        {
            uintptr_t u = (uintptr_t)kb_holdUnitPtr(s->unit);
            if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178);
        }
        held += s->entity != 0;
        atomic_store_explicit(&kb_holdSpeed[i], s->entity ? 1 - share : 1.0f, memory_order_relaxed);
        atomic_store_explicit(&kb_holdAsm[i], m, memory_order_relaxed);
        atomic_store_explicit(&kb_holdEnt[i], kb_holdAbility ? s->entity : 0, memory_order_relaxed);
    }
    atomic_store(&kb_holdCount, held);
}

/* ---- shatter numbers ---------------------------------------------------------------------------------------------- */
#define KB_SHATTER_RING 32
KB_VAR float kb_shRing[KB_SHATTER_RING][5];
KB_VAR volatile unsigned kb_shSeq;
/* a shatter's hit: where it landed and what it dealt (any thread that deals with one hit at a time: the damage event's) */
KB_FN void KbShatterNote(const float pos[3], float amount)
{
    unsigned q = kb_shSeq + 1;
    float* r = kb_shRing[q % KB_SHATTER_RING];
    r[0] = pos[0]; r[1] = pos[1]; r[2] = pos[2]; r[3] = amount; r[4] = (float)q;
    kb_shSeq = q;
}
/* the shatter hits since `after` (a sequence number), 5 floats each (x, y, z, damage, sequence): how many */
KB_FN int KbShatters(unsigned after, float* out, int max)
{
    unsigned last = kb_shSeq, first = after + 1;
    if (!out || max <= 0) return 0;
    if (last - after > KB_SHATTER_RING) first = last - KB_SHATTER_RING + 1;
    int n = 0;
    for (unsigned q = first; q != last + 1 && n < max; q++)
    {
        const float* r = kb_shRing[q % KB_SHATTER_RING];
        if ((unsigned)r[4] != q) continue;
        memcpy(out + 5 * n, r, 20);
        n++;
    }
    return n;
}
