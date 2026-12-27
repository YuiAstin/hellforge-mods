/* kitbase damage pipeline: hooks on the game's hit code, and what happens to the hits she deals and takes.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after the C headers and the HellForge SDK headers. Everything is static and marked unused, so a kit only
 * pays for what it calls.
 *
 * Three hooks (hit calculation, explosion dispatch, emission) run every hit in the game through one pipeline:
 *
 *   hits she deals (calculation and explosion only):
 *     Observe             records her hits for the kit (kb_player.h)
 *     kb_hit_before       kit: change the hit before the game reads it (armour penetration: set restore)
 *     the game's own code
 *     restore             her armour penetration put back (Unshred)
 *     kb_hit_after        kit: change the result (extra damage, demolition)
 *   hits she takes (all three):
 *     her own blasts      a blast from within 14 m of one she set off in the last 1.2 s does nothing to her, nor to
 *                         what she carries that takes hits of its own (g_hers: a shield in her hand)
 *     kb_hit_taken        kit: its own handling; nonzero stops here (Voymastina: Predation armour, her Hellbomb)
 *     kb_carried_taken    kit: a hit on what she carries (KbHers) that is not her own blast (Hoshino's barrier)
 *     knockdown guard     while s_steady, or inside the knockdown window (g_shieldUntilMs): no knockdown;
 *                         with s_unshaken no stagger, push or flinch either
 *
 * Kit defaults, defined before including: KB_OWN_SLOTS (her blasts remembered, 8), KB_STEADY (s_steady's default, 0),
 * KB_UNSHAKEN (s_unshaken's default, 0). */
#ifndef KB_HITS_H
#define KB_HITS_H

#include "kb_player.h"

#ifndef KB_OWN_SLOTS
#define KB_OWN_SLOTS 8
#endif
#ifndef KB_STEADY
#define KB_STEADY 0
#endif
#ifndef KB_UNSHAKEN
#define KB_UNSHAKEN 0
#endif

/* Settings: never knocked down (s_steady), and no stagger, push or flinch either while steady (s_unshaken) */
KB_VAR int s_steady = KB_STEADY, s_unshaken = KB_UNSHAKEN;

/* The knockdown window (GetTickCount64 ms; a kit opens it for a skill) */
KB_VAR atomic_ullong g_shieldUntilMs;

/* Her blasts lately, for the hit hooks (another thread): when, where, empowered. The kit records each one it sets off. */
KB_VAR _Atomic unsigned long long g_ownMs[KB_OWN_SLOTS];
KB_VAR float g_ownPos[KB_OWN_SLOTS][3];
KB_VAR atomic_int g_ownEmp[KB_OWN_SLOTS];
KB_VAR unsigned g_ownNext;

/* What she carries that takes hits of its own (a ballistic shield): entities the kit names; her own blasts spare them
 * too (a blast on the shield in her hand threw her) */
#define KB_HERS 4
KB_VAR _Atomic uint32_t g_hers[KB_HERS];
KB_VAR unsigned g_hersNext;
KB_FN void KbHers(uint32_t entity)
{
    for (int i = 0; i < KB_HERS; i++) if (atomic_load(&g_hers[i]) == entity) return;
    atomic_store(&g_hers[g_hersNext++ % KB_HERS], entity);
}

#define RESULT_SIZE 0x24u
KB_VAR _Atomic unsigned g_kdStopped;
KB_VAR _Atomic unsigned g_ownStopped;

/* One hit through the hooks. kind: KB_HIT_CALC (a hit calculation) or KB_HIT_BLAST (an explosion's). */
enum { KB_HIT_CALC = 1, KB_HIT_BLAST = 2 };
typedef struct KbHitCall
{
    int kind;
    const void* hit;
    void* out;
    float saved[3];   /* the hit's armour penetration (+0x9C), kept by kb_hit_before when it changes it */
    int restore;      /* nonzero: put saved back after the game's code */
    int flags;        /* the kit's own, from kb_hit_before to kb_hit_after */
} KbHitCall;

/* Kit callbacks, set in hellforge_mod_init (all optional) */
KB_VAR void (*kb_hit_before)(KbHitCall* c);
KB_VAR void (*kb_hit_after)(KbHitCall* c);
KB_VAR int (*kb_hit_taken)(const uint8_t* h, void* result, unsigned long long now);
KB_VAR void (*kb_carried_taken)(const uint8_t* h, void* result, unsigned long long now);

/* Her armour penetration put back after the game's calculation */
KB_FN void Unshred(const void* hit, const float saved[3]) { memcpy((uint8_t*)hit + 0x9C, saved, 12); }

/* A hit from one of her own blasts: an explosion (kind 4) from within 14 m of one she set off in the last 1.2 s.
 * emp: set when one of those blasts was empowered. */
KB_FN int OwnBlast(const uint8_t* h, int* emp)
{
    if (Word(h) != 4) return 0;
    float origin[3];
    memcpy(origin, h + 0x40, sizeof origin);
    unsigned long long now = GetTickCount64();
    int any = 0;
    for (int i = 0; i < KB_OWN_SLOTS; i++)
    {
        unsigned long long at = atomic_load(&g_ownMs[i]);
        if (!at || now - at > 1200) continue;
        float dx = origin[0] - g_ownPos[i][0], dy = origin[1] - g_ownPos[i][1], dz = origin[2] - g_ownPos[i][2];
        if (dx * dx + dy * dy + dz * dz <= 14.0f * 14.0f)
        {
            if (!emp) return 1;
            any = 1;
            if (atomic_load(&g_ownEmp[i])) *emp = 1;
        }
    }
    return any;
}

/* A hit on her: see the pipeline above */
KB_FN void Steady(const void* hit, void* result)
{
    if (!atomic_load(&g_hooked) || !hit || !result || !kb_kit_on) return;
    uint8_t h[HIT_SIZE], r[RESULT_SIZE];
    uint32_t me = atomic_load(&g_avatar);
    if (!me || !ReadAt((uintptr_t)hit, h, sizeof h)) return;
    uint32_t target = Word(h + 0x20);
    int carried = 0;
    if (target != me)
    {
        for (int i = 0; i < KB_HERS && !carried; i++) carried = target && atomic_load(&g_hers[i]) == target;
        if (!carried) return;
    }
    unsigned long long now = GetTickCount64();
    if (OwnBlast(h, NULL))
    {
        memset(result, 0, RESULT_SIZE);
        atomic_fetch_add(&g_ownStopped, 1);
        return;
    }
    if (carried) { if (kb_carried_taken) kb_carried_taken(h, result, now); return; }
    if (kb_hit_taken && kb_hit_taken(h, result, now)) return;
    if (!s_steady && now > atomic_load(&g_shieldUntilMs)) return;
    if (!ReadAt((uintptr_t)result, r, sizeof r)) return;
    if (r[0x1E]) { ((uint8_t*)result)[0x1E] = 0; atomic_fetch_add(&g_kdStopped, 1); }
    if (s_unshaken)
    {
        static const uint8_t zero[8] = {0};
        memcpy((uint8_t*)result + 0x0C, zero, 4);   /* stagger */
        memcpy((uint8_t*)result + 0x10, zero, 4);   /* push */
        ((uint8_t*)result)[0x1F] = 0;               /* hit reaction (the flinch) */
    }
}

typedef uintptr_t (*CalculateFn)(uintptr_t, void*, const void*);
typedef void (*BlastFn)(uintptr_t, void*, const void*);
typedef uintptr_t (*EmitFn)(uintptr_t, void*, const void*, uint32_t);
KB_VAR CalculateFn original_calculate;
KB_VAR BlastFn original_blast;
KB_VAR EmitFn original_emit;

/* This kit's own steps around the game's code: before (her hits noted, the kit's edits), after (her armour penetration put
 * back, the kit's edits on the result, her steadiness), and at the emission (her steadiness). */
KB_FN void KbHitPre(KbHitCall* c)
{
    Observe(c->hit);
    if (kb_hit_before && kb_kit_on) kb_hit_before(c);
}
KB_FN void KbHitPost(KbHitCall* c)
{
    if (c->restore) Unshred(c->hit, c->saved);
    if (kb_hit_after && kb_kit_on) kb_hit_after(c);
    Steady(c->hit, c->out);
}
KB_FN void KbHitEmit(const void* hit, void* result) { Steady(hit, result); }

KB_FN uintptr_t Calculate(uintptr_t a, void* out, const void* hit)
{
    KbHitCall c = {KB_HIT_CALC, hit, out, {0, 0, 0}, 0, 0};
    KbHitPre(&c);
    uintptr_t r = original_calculate(a, out, hit);
    KbHitPost(&c);
    return r;
}
KB_FN void Blast(uintptr_t a, void* out, const void* hit)
{
    KbHitCall c = {KB_HIT_BLAST, hit, out, {0, 0, 0}, 0, 0};
    KbHitPre(&c);
    original_blast(a, out, hit);
    KbHitPost(&c);
}
KB_FN uintptr_t Emit(uintptr_t a, void* result, const void* hit, uint32_t mode) { KbHitEmit(hit, result); return original_emit(a, result, hit, mode); }

/* ---- the shared hit hook (2026-12-13) --------------------------------------------------------------------------------
 * HellForge chains at most 16 hooks on one function (HOOK_LINKS), and every kit hooked these three. Now the first kit to
 * install hosts them: its hub (VirtualAlloc'd memory) holds every kit's three steps, and its detours run them in the
 * chain's own order (each kit's before, the game's code once, each kit's after in reverse). Later kits find the hub through
 * a named mapping of this process and add their steps. Each kit's steps run in its own DLL with its own state; the host's
 * DLL is pinned (never unloaded), since its detours run everyone's. A hub of another layout (another kitbase) is left
 * alone: the kit hooks by itself, as before. */
#define KB_HUB_VERSION 1u
#define KB_HUB_MAX 48
typedef struct KbHubClient
{
    void (*pre)(KbHitCall* c);
    void (*post)(KbHitCall* c);
    void (*emit)(const void* hit, void* result);
    char name[48];
} KbHubClient;
typedef struct KbHub
{
    uint32_t version, size, call_size, magic;
    _Atomic int32_t count;
    CalculateFn calc;
    BlastFn blast;
    EmitFn emit;
    char host[48];
    KbHubClient clients[KB_HUB_MAX];
} KbHub;
KB_VAR KbHub* g_hub;   /* set in the host only */
KB_FN uintptr_t HubCalculate(uintptr_t a, void* out, const void* hit)
{
    KbHub* h = g_hub;
    KbHitCall c[KB_HUB_MAX];
    int n = atomic_load_explicit(&h->count, memory_order_acquire);
    for (int i = 0; i < n; i++) { KbHitCall z = {KB_HIT_CALC, hit, out, {0, 0, 0}, 0, 0}; c[i] = z; h->clients[i].pre(&c[i]); }
    uintptr_t r = h->calc(a, out, hit);
    for (int i = n - 1; i >= 0; i--) h->clients[i].post(&c[i]);
    return r;
}
KB_FN void HubBlast(uintptr_t a, void* out, const void* hit)
{
    KbHub* h = g_hub;
    KbHitCall c[KB_HUB_MAX];
    int n = atomic_load_explicit(&h->count, memory_order_acquire);
    for (int i = 0; i < n; i++) { KbHitCall z = {KB_HIT_BLAST, hit, out, {0, 0, 0}, 0, 0}; c[i] = z; h->clients[i].pre(&c[i]); }
    h->blast(a, out, hit);
    for (int i = n - 1; i >= 0; i--) h->clients[i].post(&c[i]);
}
KB_FN uintptr_t HubEmit(uintptr_t a, void* result, const void* hit, uint32_t mode)
{
    KbHub* h = g_hub;
    int n = atomic_load_explicit(&h->count, memory_order_acquire);
    for (int i = 0; i < n; i++) h->clients[i].emit(hit, result);
    return h->emit(a, result, hit, mode);
}
/* The hub of this process (made when none is there and make is set: then *made is 1). Under the lock. */
KB_FN KbHub* HubFind(int make, int* made)
{
    char name[64];
    snprintf(name, sizeof name, "Local\\yui.kitbase.hits.%lu", (unsigned long)GetCurrentProcessId());
    HANDLE m = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 16, name);
    if (!m) return NULL;
    int existed = GetLastError() == ERROR_ALREADY_EXISTS;
    KbHub* volatile* slot = (KbHub* volatile*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 16);
    if (!slot) { CloseHandle(m); return NULL; }   /* (the mapping's handle is kept: it lives as long as the process) */
    KbHub* hub = existed ? *slot : NULL;
    if (!hub && make)
    {
        hub = (KbHub*)VirtualAlloc(NULL, sizeof(KbHub), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (hub)
        {
            memset(hub, 0, sizeof *hub);
            hub->version = KB_HUB_VERSION;
            hub->size = (uint32_t)sizeof(KbHub);
            hub->call_size = (uint32_t)sizeof(KbHitCall);
            hub->magic = 0x4B424855u;
            *slot = hub;
            *made = 1;
        }
    }
    return hub;
}
KB_FN int HubUsable(const KbHub* h)
{
    return h && h->magic == 0x4B424855u && h->version == KB_HUB_VERSION && h->size == sizeof(KbHub) && h->call_size == sizeof(KbHitCall) &&
           h->calc && h->blast && h->emit;
}

/* The hooked code, as reviewed: a game update that changes it leaves the hooks off */
KB_VAR const struct { uint32_t rva; const char* hex; } kPins[] = {
    {0x129DC30u, "48 89 5c 24 08 57 48 83 ec 30 33 c0 0f 57 c0 0f 11 02 49 8b f8 48 8b da 0f 11 42 10 89 42 20 41"},
    {0x129D180u, "48 89 4c 24 08 53 55 56 57 41 55 48 83 ec 60 41 8b 40 20 33 f6 3b 05 85 6a 1e 02 49 8b f8 44 0f"},
    {0x129DD30u, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 81 ec a0 00 00 00 44"},
};

/* This kit's three hooks of its own (no shared hook: another layout, or it could not be placed) */
KB_FN int HitsInstallOwn(const char* what)
{
    if (hf->hook(self, game + 0x129DC30, (void*)Calculate, (void**)&original_calculate) ||
        hf->hook(self, game + 0x129D180, (void*)Blast, (void**)&original_blast) ||
        hf->hook(self, game + 0x129DD30, (void*)Emit, (void**)&original_emit))
    { Log("%s off: a hook could not be placed", what); return 0; }
    atomic_store(&g_hooked, 1);
    Log("%s ready (hit calculation, explosion dispatch and emission hooked by this kit)", what);
    return 1;
}
/* Places the hit hooks once game is known: joins the shared hook (hosting it when it is the first); what: the kit's name for
 * them in the log ("knockdown guard"). 1: in (g_hooked set); 0: off, and the log says why. */
KB_FN int HitsInstall(const char* what)
{
    for (unsigned i = 0; i < sizeof kPins / sizeof kPins[0]; i++)
        if (!hf->code_matches(game + kPins[i].rva, kPins[i].hex)) { Log("%s off: game.dll+0x%X is not the reviewed code", what, kPins[i].rva); return 0; }
    char lockName[64], me[48] = "a kit", path[MAX_PATH];
    HMODULE mine = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(void*)KbHitPre, &mine) &&
        GetModuleFileNameA(mine, path, sizeof path))
    {
        const char* b = strrchr(path, '\\');
        snprintf(me, sizeof me, "%s", b ? b + 1 : path);
    }
    snprintf(lockName, sizeof lockName, "Local\\yui.kitbase.hits.lock.%lu", (unsigned long)GetCurrentProcessId());
    HANDLE lock = CreateMutexA(NULL, FALSE, lockName);   /* (kept open for the process) */
    if (lock) WaitForSingleObject(lock, 5000);
    int made = 0, ok = 0;
    KbHub* hub = HubFind(1, &made);
    if (hub && made)
    {
        /* the host: the three hooks, for every kit */
        g_hub = hub;
        snprintf(hub->host, sizeof hub->host, "%s", me);
        HMODULE pin;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)(void*)HubCalculate, &pin);
        if (!hf->hook(self, game + 0x129DC30, (void*)HubCalculate, (void**)&hub->calc) &&
            !hf->hook(self, game + 0x129D180, (void*)HubBlast, (void**)&hub->blast) &&
            !hf->hook(self, game + 0x129DD30, (void*)HubEmit, (void**)&hub->emit))
            Log("%s: the shared hit hook is this kit's (the other kits join it)", what);
        else { hub->magic = 0; Log("%s: the shared hit hook could not be placed", what); }
    }
    if (HubUsable(hub) && atomic_load(&hub->count) < KB_HUB_MAX)
    {
        int k = atomic_load(&hub->count);
        HMODULE pinMe;   /* the hub calls into this DLL from now on: it stays loaded */
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCSTR)(void*)KbHitPre, &pinMe);
        hub->clients[k].pre = KbHitPre;
        hub->clients[k].post = KbHitPost;
        hub->clients[k].emit = KbHitEmit;
        snprintf(hub->clients[k].name, sizeof hub->clients[k].name, "%s", me);
        atomic_store_explicit(&hub->count, k + 1, memory_order_release);
        atomic_store(&g_hooked, 1);
        Log("%s ready (the shared hit hook, %s's; kit %d on it)", what, hub->host, k + 1);
        ok = 1;
    }
    if (lock) ReleaseMutex(lock);
    return ok ? 1 : HitsInstallOwn(what);
}

#endif
