/* Swing Probe (yui.swing-probe): research for Blaze's own chainsaw swings. Can one weapon play other swing clips than
 * the game's, for her alone, without changing every Helldiver's?
 *
 * The Helldiver's state machine (resource 0x4D1C334D294DFA97, layer 8) plays a melee weapon's swing from one of four
 * states, entered by the event the weapon sends: melee_weapon_lat (state 323), melee_weapon_one_hand (324),
 * melee_weapon_two_hand (325), melee_weapon_shouldermounted (326). Each is a blend of 10 clips by move direction
 * (standing, then 8 directions). Which one the CQC-9 Defoliation Tool sends is the first thing this logs.
 *
 * Ctrl+Shift+J cycles three modes (the log says which):
 *   0 watch  nothing changed. Each melee event to your Helldiver is logged by name with the held weapon's resource, and
 *            every other event in the next 1.5 s.
 *   1 swap   the four states' clip lists in the loaded state machine are pointed at another state's clips (two-hand
 *            swings play one-hand clips and the reverse; lat and shoulder-mounted play two-hand / one-hand), but only
 *            while the weapon you held when you picked mode 1 is in your hands. Put it away: the game's clips are back.
 *            The state machine is found once by a memory scan for state 323's clip list (in the background, logged).
 *   2 play   the state machine is left alone. On each melee event your Helldiver also gets the other set's standing
 *            clip played directly (UnitCrossfadeAnimation, outside the state machine) on layer L. Ctrl+Shift+K cycles
 *            L through 0, 1, 2, 8, 18. Whether it shows, or the state machine overrides it, is the question.
 * Changing mode or leaving the mission puts the game's clips back (the change lives only in memory). Solo or host. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "anim_names.h"

#define WATCH 1.5
#define NSTATE 4
#define NCLIP 10

/* the four melee weapon states of layer 8, from the game's file (offsets from state 323's clip list) */
static const uint32_t kEvent[NSTATE] = {0x8383E730u, 0x3C7794BBu, 0x857D4A53u, 0x37042E4Fu};
static const char* kStateName[NSTATE] = {"lat (323)", "one hand (324)", "two hand (325)", "shoulder-mounted (326)"};
static const uint32_t kDelta[NSTATE] = {0x0, 0x1560, 0x2AC0, 0x4020};
static const int kSwapFrom[NSTATE] = {2, 2, 1, 1};   /* which state's clips each plays in mode 1 and 2 */
static const uint64_t kClips[NSTATE][NCLIP] = {
    {UINT64_C(0x392084A6E95789F2), UINT64_C(0xC36EBDD506F380F4), UINT64_C(0x44C3A101FD11392E), UINT64_C(0x690629AD604B2051), UINT64_C(0xE13280C59B10573E),
     UINT64_C(0x1FB1B25C63AFBEAC), UINT64_C(0xA81B8FB128C2394E), UINT64_C(0x7681FEF7500CD789), UINT64_C(0xC07B6D5967ECEF20), UINT64_C(0xC36EBDD506F380F4)},
    {UINT64_C(0xD49218CC91A4E973), UINT64_C(0x5959517688D7F861), UINT64_C(0x3CD81B3BD3557B64), UINT64_C(0x8D38C6B8D3BA89BB), UINT64_C(0x034DD9CBE0BEB32E),
     UINT64_C(0xE4CEFA0DCFA70776), UINT64_C(0xCC5C76EA346AAC19), UINT64_C(0x86D6B57E8F4EDC0D), UINT64_C(0x3FADCFA92474F1A3), UINT64_C(0x5959517688D7F861)},
    {UINT64_C(0xD06D126B61B72316), UINT64_C(0x9FF5406DA8B962C5), UINT64_C(0xF19DAEF878596D53), UINT64_C(0x917081F451BEB9A1), UINT64_C(0x6C1CE4E2B32B2BC4),
     UINT64_C(0x6CA145A5BE790DF9), UINT64_C(0x4668291B4F34C5C5), UINT64_C(0x2936F830AE0DF69D), UINT64_C(0x85634E5BDF4DE379), UINT64_C(0x9FF5406DA8B962C5)},
    {UINT64_C(0x5E022A4B005F4539), UINT64_C(0x9C2D2DE942D0B440), UINT64_C(0x690EF32C957B8E74), UINT64_C(0xBBCBF0161DCA698D), UINT64_C(0x6E01A730DB1091A4),
     UINT64_C(0x227808D4A6727646), UINT64_C(0x24E07912F8FF51C0), UINT64_C(0x267F7898448CF2E5), UINT64_C(0xA2FA0E93604562EE), UINT64_C(0x9C2D2DE942D0B440)},
};
static const int32_t kLayers[] = {0, 1, 2, 8, 18};
#define NLAYERS (int)(sizeof kLayers / sizeof kLayers[0])

static const char* EventName(uint32_t h)
{
    size_t lo = 0, hi = sizeof kEvents / sizeof kEvents[0];
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (kEvents[mid].hash == h) return kEvents[mid].name;
        if (kEvents[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}
static int MeleeState(uint32_t ev)
{
    for (int i = 0; i < NSTATE; i++)
        if (kEvent[i] == ev) return i;
    return -1;
}

static atomic_int g_mode;          /* 0 watch, 1 swap, 2 play */
static atomic_uint g_unit;         /* your Helldiver's scene unit */
static int g_layer;                /* index into kLayers */
static uint64_t g_heldRes;         /* the held weapon's resource */
static uint64_t g_swapRes;         /* mode 1: the weapon it swaps for */
static HfFn_UnitCrossfadeAnimation s_crossfade;

/* ---- the event trigger ---- */
typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger;
#define QN 1024
static uint32_t g_q[QN];
static atomic_int g_qUsed[QN];
static atomic_long g_head;
static long g_tail;
static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t unit = atomic_load(&g_unit);
    if (unit && (uint32_t)a == unit)
    {
        long n = atomic_fetch_add(&g_head, 1);
        if (!atomic_load(&g_qUsed[n % QN])) { g_q[n % QN] = (uint32_t)b; atomic_store(&g_qUsed[n % QN], 1); }
    }
    return s_trigger(a, b, c, d);
}
static int g_trigHooked;
static void HookTrigger(void)
{
    static double next;
    if (g_trigHooked || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    uintptr_t g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, t = unitApi ? Pointer(unitApi + 0x370) : 0;
    if (!t || t < x || t >= x + xs) return;
    g_trigHooked = 1;
    if (hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger)) Log("the event trigger (exe+0x%llx) could not be hooked: off", (unsigned long long)(t - x));
    else Log("event trigger hooked: exe+0x%llx", (unsigned long long)(t - x));
}

/* ---- finding the loaded state machine (a background scan, once) ---- */
static atomic_int g_scan;          /* 0 not started, 1 running, 2 found, 3 not found */
static atomic_uintptr_t g_lists;   /* state 323's clip list in memory */
static DWORD WINAPI ScanThread(LPVOID arg)
{
    (void)arg;
    const uint8_t* want = (const uint8_t*)kClips[0];
    size_t wantLen = sizeof kClips[0], chunk = 4u << 20;
    uint8_t* buf = (uint8_t*)malloc(chunk + 64);
    uintptr_t found = 0, a = 0x10000;
    unsigned long long scanned = 0, hits = 0;
    ULONGLONG t0 = GetTickCount64();
    MEMORY_BASIC_INFORMATION mi;
    while (buf && a < UINT64_C(0x7FFFFFFF0000) && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD p = mi.Protect & 0xFF;
        int readable = mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                       (p == PAGE_READWRITE || p == PAGE_READONLY || p == PAGE_WRITECOPY);
        if (readable && mi.RegionSize >= wantLen)
        {
            for (uintptr_t at = base; at < end && !found; at += chunk)
            {
                size_t n = end - at < chunk + wantLen ? end - at : chunk + wantLen;
                if (n < wantLen || hf->read(at, buf, n)) continue;
                scanned += n;
                for (size_t i = 0; i + wantLen <= n; i += 8)
                    if (Quad(buf + i) == kClips[0][0] && !memcmp(buf + i, want, wantLen))
                    {
                        hits++;
                        uintptr_t cand = at + i;
                        int ok = 1;
                        uint64_t got[NCLIP];
                        for (int s = 1; s < NSTATE && ok; s++)
                            ok = !hf->read(cand + kDelta[s], got, sizeof got) && !memcmp(got, kClips[s], sizeof got);
                        if (ok) { found = cand; break; }
                    }
            }
        }
        if (found || end <= a) break;
        a = end;
    }
    free(buf);
    if (found) { atomic_store(&g_lists, found); atomic_store(&g_scan, 2); }
    else atomic_store(&g_scan, 3);
    Log("state machine scan: %s after %.1f GB in %.1f s (%llu partial matches)%s", found ? "found" : "NOT found", scanned / 1e9,
        (GetTickCount64() - t0) / 1000.0, hits, found ? "" : ": mode 1 can't swap (the clip ids may not be kept as ids once loaded)");
    if (found) Log("  state 323's clip list at %llx", (unsigned long long)found);
    return 0;
}
static void StartScan(void)
{
    int idle = 0;
    if (!atomic_compare_exchange_strong(&g_scan, &idle, 1)) return;
    HANDLE h = CreateThread(NULL, 0, ScanThread, NULL, 0, NULL);
    if (h) { CloseHandle(h); Log("scanning memory for the Helldiver's state machine (in the background)"); }
    else { atomic_store(&g_scan, 3); Log("the scan thread could not start: mode 1 can't swap"); }
}

/* ---- the swap ---- */
static int g_swapped;
static void Swap(int on)
{
    uintptr_t lists = atomic_load(&g_lists);
    if (on == g_swapped || !lists) return;
    int bad = 0;
    for (int s = 0; s < NSTATE; s++)
        bad |= hf->write(lists + kDelta[s], on ? kClips[kSwapFrom[s]] : kClips[s], sizeof kClips[s]) != 0;
    uint64_t check[NCLIP];
    int ok = !bad && !hf->read(lists + kDelta[2], check, sizeof check) && !memcmp(check, on ? kClips[kSwapFrom[2]] : kClips[2], sizeof check);
    g_swapped = on;
    Log("%s%s", on ? "SWAPPED: the melee states now play the other set's clips (two hand <-> one hand)" : "the game's clips are back",
        ok ? "" : " (a write FAILED or did not stick)");
}

/* ---- the log and the direct play ---- */
static double g_watchUntil;
static int g_pendingPlay = -1;
static void Drain(void)
{
    while (g_tail < atomic_load(&g_head))
    {
        int slot = (int)(g_tail % QN);
        if (!atomic_load(&g_qUsed[slot])) break;
        uint32_t ev = g_q[slot];
        atomic_store(&g_qUsed[slot], 0);
        g_tail++;
        const char* name = EventName(ev);
        int st = MeleeState(ev);
        if (st >= 0 || ev == 0xE6201CE8u || ev == 0x1B0C7B25u)
        {
            Log("MELEE %s (%08x)%s%s, held weapon %016llx, mode %d%s", name ? name : "#?", ev, st >= 0 ? ": state " : "", st >= 0 ? kStateName[st] : "",
                (unsigned long long)g_heldRes, atomic_load(&g_mode), g_swapped ? " (swapped)" : "");
            g_watchUntil = g_now + WATCH;
            if (st >= 0 && atomic_load(&g_mode) == 2) g_pendingPlay = st;
        }
        else if (g_now < g_watchUntil) Log("  event %s%s (%08x)", name ? name : "#", name ? "" : "?", ev);
    }
}
static void PlayDirect(uint32_t unit)
{
    if (g_pendingPlay < 0) return;
    int st = g_pendingPlay;
    g_pendingPlay = -1;
    if (!s_crossfade || !unit) { Log("  play: UnitCrossfadeAnimation is not mapped"); return; }
    uint64_t clip = kClips[kSwapFrom[st]][0];
    int32_t layer = kLayers[g_layer];
    int32_t id = s_crossfade(unit, clip, layer, 0.1f, 0, 0);
    Log("  play: %016llx (the %s standing clip) on layer %d: returned %d", (unsigned long long)clip, kStateName[kSwapFrom[st]], layer, id);
}

static void OnWeaponProbe(HfMod* mod, const HfEventInfo* info, void* user)
{
    OnWeapon(mod, info, user);
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar))
    {
        g_heldRes = w->entity ? w->resource : 0;
        Log("weapon in hand: %016llx (selection %u)", (unsigned long long)g_heldRes, w->selection);
    }
}

static int KeyDown(int vk) { return Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000); }

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prevJ, prevK;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    HookTrigger();
    uint8_t d[24];
    uint32_t av = atomic_load(&g_avatar), unit = av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
    atomic_store(&g_unit, g_inMission ? unit : 0);
    if (!g_inMission) { Swap(0); return; }
    int j = KeyDown('J'), k = KeyDown('K');
    if (j && !prevJ)
    {
        int m = (atomic_load(&g_mode) + 1) % 3;
        atomic_store(&g_mode, m);
        Swap(0);
        if (m == 1) { g_swapRes = g_heldRes; StartScan(); }
        static const char* kNames[3] = {"0 watch: the game's swings, logged", "1 swap: other clips in the state machine while this weapon is in hand",
                                         "2 play: the other set's clip played directly on each swing"};
        Log("Ctrl+Shift+J: mode %s%s", kNames[m], m == 1 ? (g_swapRes ? "" : " (no weapon in hand: hold the chainsaw and pick mode 1 again)") : "");
        if (m == 1 && g_swapRes) Log("  swaps while %016llx is in hand", (unsigned long long)g_swapRes);
    }
    if (k && !prevK)
    {
        g_layer = (g_layer + 1) % NLAYERS;
        Log("Ctrl+Shift+K: mode 2 plays on layer %d", kLayers[g_layer]);
    }
    prevJ = j;
    prevK = k;
    Swap(atomic_load(&g_mode) == 1 && g_swapRes && g_heldRes == g_swapRes);
    Drain();
    PlayDirect(unit);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    s_crossfade = hf_fn_UnitCrossfadeAnimation(self);
    Log("ready: swing a melee weapon in a mission (mode 0 watch); Ctrl+Shift+J cycles 0 watch, 1 swap, 2 play; Ctrl+Shift+K the layer for 2%s",
        s_crossfade ? "" : " (UnitCrossfadeAnimation not mapped: mode 2 off)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Swing Probe " VERSION ": other swing clips for one weapon (research)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeaponProbe, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
