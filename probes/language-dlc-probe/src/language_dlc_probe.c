/* Language DLC Probe (yui.language-dlc-probe): research, not for release.
 *
 * Each language record in game.dll (table game+0x37C5650, voice index map game+0x37C55D0) holds its Steam DLC app id
 * at +0x28. Before the options apply a language, game.dll asks the platform object [[game+0x3326308]+0x148] about that
 * DLC through its vtable slots +0x60, +0x68, +0x70, +0x78 and +0x90, each called with the DLC id in ecx and no object
 * (game+0x13E92F0, 0x13E93A0, 0x13E9430, 0x13E94A0, 0x13EE530). This hooks those five functions (in helldivers2.exe)
 * with pass-through detours and logs every call: slot, DLC id, answer. F10 toggles a 'no' from slot +0x60 for the
 * language DLCs, so the menu's handling of a missing language can be seen. Game build 25480438 only. */
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_gameDll;
static atomic_int g_deny;
static int g_hooked;

static const uint32_t LanguageDlc[] = { 2506210, 2506220, 2506240, 2506250, 2506260, 2506270, 2506280, 2506300, 4199890 };
static int IsLanguageDlc(uint32_t id)
{
    for (size_t i = 0; i < sizeof LanguageDlc / sizeof *LanguageDlc; i++) if (LanguageDlc[i] == id) return 1;
    return 0;
}

static int ReadAt(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && a < UINT64_C(0x800000000000) && g_hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) ? v : 0; }

typedef uint64_t (*Slot)(uint64_t, uint64_t, uint64_t, uint64_t);
#define SLOTS 5
static const unsigned Offset[SLOTS] = { 0x60, 0x68, 0x70, 0x78, 0x90 };
static Slot g_original[SLOTS];
static uintptr_t g_target[SLOTS];

static uint64_t Call(int i, uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t id = (uint32_t)a;
    uint64_t r;
    int denied = i == 0 && atomic_load(&g_deny) && IsLanguageDlc(id);
    r = denied ? 0 : g_original[i](a, b, c, d);
    /* the menu may ask every frame: a line when a (slot, DLC) pair is first seen or its answer changes */
    static struct { int slot; uint32_t id; uint64_t r; unsigned calls; } seen[128];
    static SRWLOCK lock = SRWLOCK_INIT;
    int log = 0;
    unsigned calls = 0;
    AcquireSRWLockExclusive(&lock);
    int k = 0;
    while (k < 128 && seen[k].calls && !(seen[k].slot == i && seen[k].id == id)) k++;
    if (k < 128)
    {
        if (!seen[k].calls || seen[k].r != r) log = 1;
        seen[k].slot = i; seen[k].id = id; seen[k].r = r; calls = ++seen[k].calls;
    }
    ReleaseSRWLockExclusive(&lock);
    if (log)
        g_hf->log(g_mod, "slot +0x%X dlc %u -> %llu (al %u), call %u%s", Offset[i], id, (unsigned long long)r, (unsigned)(r & 0xFF), calls,
            denied ? " [F10: answered no]" : "");
    return r;
}
#define DETOUR(n) static uint64_t Detour##n(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { return Call(n, a, b, c, d); }
DETOUR(0) DETOUR(1) DETOUR(2) DETOUR(3) DETOUR(4)
static void* const Detours[SLOTS] = { (void*)Detour0, (void*)Detour1, (void*)Detour2, (void*)Detour3, (void*)Detour4 };

/* The platform object is made after the game starts: hooked once it is there. */
static void HookSlots(void)
{
    uintptr_t platform = Pointer(Pointer(g_gameDll + 0x3326308) + 0x148), vtable = platform ? Pointer(platform) : 0;
    if (!vtable) return;
    g_hooked = 1;
    for (int i = 0; i < SLOTS; i++)
    {
        g_target[i] = Pointer(vtable + Offset[i]);
        int shared = 0;
        for (int j = 0; j < i; j++) if (g_target[j] == g_target[i]) shared = 1;
        if (!g_target[i] || shared) { g_hf->log(g_mod, "slot +0x%X: %s", Offset[i], shared ? "same function as an earlier slot, not hooked twice" : "empty"); continue; }
        uintptr_t exe = g_hf->module_base("helldivers2.exe", NULL);
        if (g_hf->hook(g_mod, g_target[i], Detours[i], (void**)&g_original[i]))
            g_hf->log(g_mod, "slot +0x%X at %p: the hook did not take", Offset[i], (void*)g_target[i]);
        else
            g_hf->log(g_mod, "slot +0x%X hooked at helldivers2.exe+0x%llX", Offset[i], (unsigned long long)(g_target[i] - exe));
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)dt; (void)user;
    static int off;
    if (off) return;
    if (!g_gameDll)
    {
        /* game.dll loads after the mods: checked once it is there */
        g_gameDll = g_hf->module_base("game.dll", NULL);
        if (!g_gameDll) return;
        const char* build = g_hf->build_id ? g_hf->build_id() : NULL;
        if (!build || strcmp(build, "25480438")) { off = 1; g_hf->log(g_mod, "Language DLC Probe needs game build 25480438 (this is %s): off", build ? build : "unknown"); return; }
        g_hf->log(g_mod, "game.dll is loaded: waiting for the platform object");
    }
    if (!g_hooked) HookSlots();
    static int f10;
    int down = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    if (down && !f10)
    {
        int deny = !atomic_load(&g_deny);
        atomic_store(&g_deny, deny);
        g_hf->log(g_mod, "F10: slot +0x60 answers %s for the language DLCs", deny ? "NO" : "as the platform does");
    }
    f10 = down;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->version < 13) { hf->log(mod, "Language DLC Probe needs mod SDK 13: off"); return 1; }
    if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "the game thread is unavailable: off"); return 1; }
    hf->log(mod, "Language DLC Probe 0.1.1: change the text or voice language in the options; F10 toggles a 'no' for the language DLCs");
    return 0;
}
