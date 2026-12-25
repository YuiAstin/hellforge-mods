/* The hold: a Frigid enemy stands almost still (hold_share of its movement, animation and abilities taken), as Mostima's Lock
 * of Shattered Time holds enemies: its place is kept for that share of every beat (only by the machine that walks it), and
 * its animation and its abilities run at the rest of their speed. From Mostima 0.3.15's slow. */
#define SLOWN 64
typedef struct Slowed { uint32_t entity, unit; float pos[3]; int seen; } Slowed;
static Slowed g_sl[SLOWN];
/* the hooks' view: instance (animation) and entity (abilities) with their speed, written on the game thread */
typedef uint64_t (*AsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*AsmAfterFn)(void* machine, float dt);
typedef void* (*UnitPtrFn)(uint32_t id);
typedef void (*AbilityUpdateFn)(void* mgr, float dt);
static AsmUpdateFn o_asmUpdate;
static AsmAfterFn o_asmAfter;
static AbilityUpdateFn o_abilityUpdate;
static UnitPtrFn g_unitPtr;
static int g_animReady, g_abilityReady;
static void* _Atomic g_hAsm[SLOWN];
static _Atomic uint32_t g_hEnt[SLOWN];
static _Atomic float g_hSpeed[SLOWN];
static uint32_t g_prevEnt[SLOWN];
static _Atomic unsigned g_animSlowed, g_abilSlowed;

static _Atomic int g_held;   /* how many are held: none, and the hooks cost nothing */
static float AsmSpeed(void* m)
{
    if (!m || !atomic_load_explicit(&g_held, memory_order_relaxed)) return 1;
    for (int k = 0; k < SLOWN; k++)
        if (atomic_load_explicit(&g_hAsm[k], memory_order_relaxed) == m) return atomic_load_explicit(&g_hSpeed[k], memory_order_relaxed);
    return 1;
}
static uint64_t DAsmUpdate(void* m, float dt, void* job)
{
    float s = AsmSpeed(m);
    if (s < 1) { dt *= s; atomic_fetch_add_explicit(&g_animSlowed, 1, memory_order_relaxed); }
    return o_asmUpdate(m, dt, job);
}
static uint64_t DAsmAfter(void* m, float dt)
{
    float s = AsmSpeed(m);
    if (s < 1) dt *= s;
    return o_asmAfter(m, dt);
}
static void AbilitySpeed(uintptr_t mgr, uint32_t e, float speed)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4) || *(float*)(r + 0xC) == speed) return;
    *(volatile float*)(rec + 0xC) = speed;
    if (speed < 1) atomic_fetch_add_explicit(&g_abilSlowed, 1, memory_order_relaxed);
}
static void DAbilityUpdate(void* mgr, float dt)
{
    uint32_t now[SLOWN];
    float sp[SLOWN];
    for (int k = 0; k < SLOWN; k++) { now[k] = atomic_load_explicit(&g_hEnt[k], memory_order_relaxed); sp[k] = atomic_load_explicit(&g_hSpeed[k], memory_order_relaxed); }
    for (int k = 0; k < SLOWN; k++)
    {
        uint32_t was = g_prevEnt[k];
        int still = 0;
        for (int j = 0; j < SLOWN && was && !still; j++) still = now[j] == was;
        if (was && !still) AbilitySpeed((uintptr_t)mgr, was, 1.0f);
    }
    for (int k = 0; k < SLOWN; k++) { if (now[k]) AbilitySpeed((uintptr_t)mgr, now[k], sp[k]); g_prevEnt[k] = now[k]; }
    o_abilityUpdate(mgr, dt);
}
static void SlowInstall(void)
{
    if (hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") &&
        hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") &&
        hf->code_matches(exe + 0x5545A7, "0f 28 ce 48 8b 0c f1 e8 ?? ?? ?? ?? 48 8b 4f 18 0f 28 ce 48 8b 0c f1 e8") &&
        hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15") &&
        !hf->hook(self, exe + 0x5530C0, (void*)DAsmUpdate, (void**)&o_asmUpdate) && !hf->hook(self, exe + 0x54DAC0, (void*)DAsmAfter, (void**)&o_asmAfter))
    {
        g_unitPtr = (UnitPtrFn)(exe + 0x9D8C0);
        g_animReady = 1;
    }
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        hf->code_matches(game + 0x7C894C, "f3 0f 10 74 3b 08 41 0f 28 c3 f3 0f 59 44 3b 0c f3 0f 58 c6 f3 0f 11 44 3b 08") &&
        !hf->hook(self, game + 0x7C8840, (void*)DAbilityUpdate, (void**)&o_abilityUpdate))
        g_abilityReady = 1;
    Log("the hold: place %s, animation %s, abilities %s", g_setPosition ? "ready" : "off", g_animReady ? "ready" : "off (not the reviewed code)",
        g_abilityReady ? "ready" : "off (not the reviewed code)");
}

/* every frame, on the enemies that are Frigid now */
static int FrigidList(uint32_t* out, int max);
static void HoldFrame(void)
{
    uint32_t list[SLOWN];
    static const float zero[3] = {0, 0, 0};
    const float beat = 0.1f;
    int n = FrigidList(list, SLOWN), idle = g_setPosition && g_setVelocity && QueryIdle();
    double at = fmod(g_now, (double)beat);
    for (int i = 0; i < SLOWN; i++) g_sl[i].seen = 0;
    for (int k = 0; k < n; k++)
    {
        Slowed* s = NULL;
        for (int i = 0; i < SLOWN && !s; i++) if (g_sl[i].entity == list[k]) s = &g_sl[i];
        uint8_t d[24];
        float p[3];
        if (!Descriptor(list[k], d) || !UnitNode(Word(d + 12), 0, p)) continue;
        for (int i = 0; i < SLOWN && !s; i++) if (!g_sl[i].entity) { s = &g_sl[i]; memset(s, 0, sizeof *s); s->entity = list[k]; memcpy(s->pos, p, 12); }
        if (!s) break;
        s->unit = Word(d + 12);
        s->seen = 1;
        if (!idle || !(Word(d + 20) & 1) || !Walks(s->entity)) continue;
        if (at < s_holdShare * beat)
        {
            g_setVelocity(NULL, s->entity, zero);
            if (Dist2(p, s->pos) > 0.02f * 0.02f) g_setPosition(NULL, s->entity, s->pos);
        }
        else memcpy(s->pos, p, 12);
    }
    int held = 0;
    for (int i = 0; i < SLOWN; i++)
    {
        Slowed* s = &g_sl[i];
        void* m = NULL;
        if (!s->seen) memset(s, 0, sizeof *s);
        if (s->entity && g_animReady && s->unit)
        {
            uintptr_t u = (uintptr_t)g_unitPtr(s->unit);
            if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178);
        }
        held += s->entity != 0;
        atomic_store_explicit(&g_hSpeed[i], s->entity ? 1 - s_holdShare : 1.0f, memory_order_relaxed);
        atomic_store_explicit(&g_hAsm[i], m, memory_order_relaxed);
        atomic_store_explicit(&g_hEnt[i], g_abilityReady ? s->entity : 0, memory_order_relaxed);
    }
    atomic_store(&g_held, held);
}
