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
 *
 * 0.2.0 (0.1.0 played: the CQC-9, held in the support slot, sends melee_generic, none of the four; the scan took 80 s
 *   and UnitCrossfadeAnimation was not mapped by name): melee_generic's states join the swap: layer 18's upper-body
 *   states 4, 20, 46, 62 (5 clips blended by aim_horizontal) and 32, 42 (one clip) play the two-hand swing's standing
 *   clip instead. The scan starts on its own at the first mission (mode 1 swaps once it is done; the log says when).
 *   UnitCrossfadeAnimation is found by its code when HellForge does not map it. Every event to your Helldiver is
 *   logged now (repeats folded), so the chainsaw's own sawing (fire) shows too.
 *
 * 0.3.0 (0.2.0 played: swapped, still the old swing): the CQC-9's swings are their own moves. Each swing sends a pair of
 *   events, alternating (#3beedd43 + #a8a77297, then #eba137f8 + #46a591eb): one plays the swing on the upper body
 *   (layer 9: states 226 and 230 clip 0xCB9A5AD7E030B0A4, states 228 and 232 clip 0x952AADD5222D97C4, mask 40), the
 *   other the step under it (layers 0 and 1). Mode 1 now swaps the two upper-body swing clips for the two-hand weapon
 *   swing's standing clip (a big, plain difference) and leaves everything else alone. The scan looks at large regions
 *   first.
 *
 * 0.4.0 (0.3.0 played: works, the stand-in points the chainsaw back at her head): Yui's own clips. swing-probe.ini names
 *   them (swing_a, swing_b: clip ids, decimal or 0x hex; 0 keeps the stand-in); their patch goes in data/, as the
 *   kits ship theirs. A swing set to its own id plays that one; swing_b = 0 with swing_a set plays swing A for both.
 *
 * 0.5.0 (0.4.0 played: her swing shows, oddly; Yui: the left-arm IK): the chainsaw's four swing states hold IK chain 4
 *   (the left arm onto the weapon) at weight 1.0, so the game pulled her left hand back to the saw through her
 *   one-handed swing. While swapped, their chain-4 weight is 0 (left_ik in swing-probe.ini: 0 to 1, default 0).
 *
 * 0.5.1 (0.5.0's session ended 4 s after the scan found the machine: the swap never ran): the scan reads with
 *   ReadProcessMemory (one kernel copy per 4 MB, not a checked read per call) and starts as soon as your Helldiver is
 *   there, on the ship too, so it is done before the drop. Its progress is logged every 2 GB.
 *
 * 0.6.0 (0.5.x played: still the game's swing, left to right, arms out): layer 9's swing clips only move the right
 *   hand's fingers, attach_hand_r and weapon_aim (mask 40), so they hold the saw. The body's swing is the other event
 *   of each pair: full-body states on layers 0 and 1 (A: L0 52, L1 15 17 19 53 55 57; B: L0 51, L1 14 16 18 52 54 56;
 *   one clip, or 5 or 10 blended by stance and move direction). Mode 1 now puts Yui's clip in all of them too, so her
 *   whole body plays it. hand_clip in swing-probe.ini: 1 (default) her clip in the hand slots as well, 0 the game's.
 *
 * 0.6.1 (0.6.0 played: mode 1 was picked with the pistol in hand, so it swapped for the pistol and put the game's
 *   clips back when the chainsaw came out): mode 1 swaps while the CQC-9 Defoliation Tool (bf4cfd2aeabfb5a4) is in
 *   hand, whatever was held when the mode was picked.
 *
 * 0.6.2 (0.6.1 played: her swing shows, but she stops walking while swinging): the body states on layer 1 blend 10
 *   clips, standing plus 8 move directions (move_speed, move_angle). Her clip is a standing swing, so by default it now
 *   takes only the standing slot; the 9 moving slots keep the game's walking swings (moving = 0 in swing-probe.ini;
 *   moving = 1 puts hers in all of them, as 0.6.x did).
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

#define VERSION "0.6.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "anim_names.h"

#define NSTATE 4
#define NCLIP 10

/* the four melee weapon states of layer 8, from the game's file (offsets from state 323's clip list) */
static const uint32_t kEvent[NSTATE] = {0x8383E730u, 0x3C7794BBu, 0x857D4A53u, 0x37042E4Fu};
static const char* kStateName[NSTATE] = {"lat (323)", "one hand (324)", "two hand (325)", "shoulder-mounted (326)"};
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
static const int kSwapFrom[NSTATE] = {2, 2, 1, 1};   /* which state's clips each plays in mode 1 and 2 */
#define EV_MELEE_GENERIC 0x1B0C7B25u

/* every clip list the swap changes: where (from state 323's list), how many, the game's clips, the stand-in */
typedef struct { uint32_t delta, n; const uint64_t* game; int from; const char* what; } Target;
static const uint64_t kSaw1[1] = {UINT64_C(0xCB9A5AD7E030B0A4)}, kSaw2[1] = {UINT64_C(0x952AADD5222D97C4)};
static uint64_t g_swingA, g_swingB;   /* Yui's clips (swing-probe.ini), 0: the stand-in */
static float g_leftIk = 0.0f;          /* the left-arm IK weight in the swings while swapped (the game's: 1) */
/* chain 4's weight in the four swing states' IK lists (offsets from state 323's clip list) */
static const uint32_t kIkWeight[4] = {0x4975C, 0x49F04, 0x4A6AC, 0x4AE54};
static const uint64_t kStepA0[5] = {UINT64_C(0x8E608EDBA425A259)}, kStepB0[5] = {UINT64_C(0x8A59CC2FC7950DF1)};
static const Target kTargets[] = {
    {0x0, NCLIP, kClips[0], -2, "L8 S323 lat (the scan's anchor, never written)"},
    {0x49428, 1, kSaw1, -1, "L9 S226 chainsaw swing A"}, {0x4A378, 1, kSaw1, -1, "L9 S230 chainsaw swing A"},
    {0x49BD0, 1, kSaw2, -1, "L9 S228 chainsaw swing B"}, {0x4AB20, 1, kSaw2, -1, "L9 S232 chainsaw swing B"},
    /* the body: full-body states (the game's clips are read from memory before the first swap) */
    {(uint32_t)-0x226928, 5, NULL, -3, "L0 S52 body A"}, {(uint32_t)-0x20CF48, 1, NULL, -3, "L1 S15 body A"},
    {(uint32_t)-0x20C3A8, 10, NULL, -3, "L1 S17 body A"}, {(uint32_t)-0x20B608, 10, NULL, -3, "L1 S19 body A"},
    {(uint32_t)-0x201160, 1, NULL, -3, "L1 S53 body A"}, {(uint32_t)-0x200560, 10, NULL, -3, "L1 S55 body A"},
    {(uint32_t)-0x1FF760, 10, NULL, -3, "L1 S57 body A"},
    {(uint32_t)-0x226E78, 5, NULL, -4, "L0 S51 body B"}, {(uint32_t)-0x20D418, 1, NULL, -4, "L1 S14 body B"},
    {(uint32_t)-0x20CA78, 10, NULL, -4, "L1 S16 body B"}, {(uint32_t)-0x20BCD8, 10, NULL, -4, "L1 S18 body B"},
    {(uint32_t)-0x201660, 1, NULL, -4, "L1 S52 body B"}, {(uint32_t)-0x200C60, 10, NULL, -4, "L1 S54 body B"},
    {(uint32_t)-0x1FFE60, 10, NULL, -4, "L1 S56 body B"},
};
#define NTARGET (int)(sizeof kTargets / sizeof kTargets[0])
static uint64_t g_saved[NTARGET][NCLIP];   /* the game's clips of each list, read before the first swap */
static int g_haveSaved;
static int g_handClip = 1, g_moving = 0;
/* the stand-in: the two-hand weapon swing's standing clip, in every slot */
#define STANDIN_GENERIC UINT64_C(0xD06D126B61B72316)
static void StandIn(const Target* t, uint64_t* out)
{
    uint64_t b = g_swingB ? g_swingB : g_swingA;
    uint64_t own = t->game == kSaw1 || t->from == -3 ? g_swingA : t->game == kSaw2 || t->from == -4 ? b : 0;
    int hand = t->game == kSaw1 || t->game == kSaw2;
    int ti = (int)(t - kTargets);
    for (uint32_t i = 0; i < t->n; i++)
        if ((t->from == -3 || t->from == -4) && t->n == NCLIP && i > 0 && !g_moving && g_haveSaved) out[i] = g_saved[ti][i];
        else out[i] = t->from >= 0 ? kClips[t->from][i] : t->from == -2 ? t->game[i] : (hand && !g_handClip) ? t->game[i] : own ? own : STANDIN_GENERIC;
}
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
    for (int pass = 0; pass < 2 && !found; pass++)
    for (a = 0x10000; buf && !found && a < UINT64_C(0x7FFFFFFF0000) && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD p = mi.Protect & 0xFF;
        int readable = mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                       (p == PAGE_READWRITE || p == PAGE_READONLY || p == PAGE_WRITECOPY);
        int big = mi.RegionSize >= (8u << 20);
        if (readable && mi.RegionSize >= wantLen && (pass == 0 ? big : !big))
        {
            for (uintptr_t at = base; at < end && !found; at += chunk)
            {
                size_t n = end - at < chunk + wantLen ? end - at : chunk + wantLen;
                SIZE_T got = 0;
                if (n < wantLen || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, buf, n, &got) || got != n) continue;
                if ((scanned >> 31) != ((scanned + n) >> 31)) Log("  scan: %.0f GB read", (scanned + n) / 1e9);
                scanned += n;
                for (size_t i = 0; i + wantLen <= n; i += 8)
                    if (Quad(buf + i) == kClips[0][0] && !memcmp(buf + i, want, wantLen))
                    {
                        hits++;
                        uintptr_t cand = at + i;
                        int ok = 1;
                        uint64_t got[NCLIP];
                        for (int s = 1; s < NTARGET && ok; s++)
                            if (kTargets[s].game)
                                ok = !hf->read(cand + kTargets[s].delta, got, 8 * kTargets[s].n) && !memcmp(got, kTargets[s].game, 8 * kTargets[s].n);
                        /* the body lists: their first clip must be the game's */
                        uint64_t first = 0;
                        if (ok) ok = !hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD96D8u, &first, 8) && first == kStepA0[0];
                        if (ok) ok = !hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD9188u, &first, 8) && first == kStepB0[0];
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
    if (!g_haveSaved)
    {
        for (int i = 0; i < NTARGET; i++)
            if (hf->read(lists + (uintptr_t)(intptr_t)(int32_t)kTargets[i].delta, g_saved[i], 8 * kTargets[i].n)) { Log("could not read %s: no swap", kTargets[i].what); return; }
        g_haveSaved = 1;
    }
    for (int i = 1; i < NTARGET; i++)
    {
        uint64_t want[NCLIP], got[NCLIP];
        const Target* t = &kTargets[i];
        uintptr_t at = lists + (uintptr_t)(intptr_t)(int32_t)t->delta;
        if (on) StandIn(t, want);
        else memcpy(want, g_saved[i], 8 * t->n);
        if (hf->write(at, want, 8 * t->n) || hf->read(at, got, 8 * t->n) || memcmp(got, want, 8 * t->n))
        {
            bad++;
            Log("  %s: the write FAILED or did not stick", t->what);
        }
    }
    for (int i = 0; i < 4; i++)
    {
        float w = on ? g_leftIk : 1.0f, got = -1;
        if (hf->write(lists + kIkWeight[i], &w, 4) || hf->read(lists + kIkWeight[i], &got, 4) || got != w) { bad++; Log("  left-arm IK weight %d: the write FAILED", i); }
    }
    if (on) Log("  left-arm IK in the swings: %.2f (the game's 1.00)", (double)g_leftIk);
    g_swapped = on;
    Log("%s%s", on ? "SWAPPED: the chainsaw's two swings, body and hand, play the clips named above" : "the game's clips are back",
        bad ? " (some writes failed)" : "");
}

/* ---- the log and the direct play ---- */
static int g_pendingPlay = -1;
static void Drain(void)
{
    static uint32_t last;
    static unsigned repeats;
    while (g_tail < atomic_load(&g_head))
    {
        int slot = (int)(g_tail % QN);
        if (!atomic_load(&g_qUsed[slot])) break;
        uint32_t ev = g_q[slot];
        atomic_store(&g_qUsed[slot], 0);
        g_tail++;
        if (ev == last) { repeats++; continue; }
        if (repeats) Log("    (x%u more)", repeats);
        repeats = 0;
        last = ev;
        const char* name = EventName(ev);
        int st = MeleeState(ev);
        if (st >= 0 || ev == 0xE6201CE8u || ev == EV_MELEE_GENERIC)
        {
            Log("MELEE %s (%08x)%s%s, held weapon %016llx, mode %d%s", name ? name : "#?", ev, st >= 0 ? ": state " : "", st >= 0 ? kStateName[st] : "",
                (unsigned long long)g_heldRes, atomic_load(&g_mode), g_swapped ? " (swapped)" : "");
            if (atomic_load(&g_mode) == 2) g_pendingPlay = st >= 0 ? kSwapFrom[st] : 2;
        }
        else Log("  event %s%s (%08x)", name ? name : "#", name ? "" : "?", ev);
    }
}
static void PlayDirect(uint32_t unit)
{
    if (g_pendingPlay < 0) return;
    int set = g_pendingPlay;
    g_pendingPlay = -1;
    if (!s_crossfade || !unit) { Log("  play: UnitCrossfadeAnimation is not there"); return; }
    uint64_t clip = kClips[set][0];
    int32_t layer = kLayers[g_layer];
    int32_t id = s_crossfade(unit, clip, layer, 0.1f, 0, 0);
    Log("  play: %016llx (the %s standing clip) on layer %d: returned %d", (unsigned long long)clip, kStateName[set], layer, id);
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
    if (unit) StartScan();
    if (!g_inMission) { Swap(0); return; }
    int j = KeyDown('J'), k = KeyDown('K');
    if (j && !prevJ)
    {
        int m = (atomic_load(&g_mode) + 1) % 3;
        atomic_store(&g_mode, m);
        Swap(0);
        if (m == 1) g_swapRes = UINT64_C(0xBF4CFD2AEABFB5A4);   /* the CQC-9 Defoliation Tool */
        static const char* kNames[3] = {"0 watch: the game's swings, logged", "1 swap: her clips while the CQC-9 is in hand",
                                         "2 play: the other set's clip played directly on each swing"};
        Log("Ctrl+Shift+J: mode %s", kNames[m]);
        if (m == 1 && g_swapRes) Log("  swaps while %016llx is in hand%s", (unsigned long long)g_swapRes, atomic_load(&g_scan) == 2 ? "" : " (once the scan is done)");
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
static uint64_t IniClip(const char* text, const char* key)
{
    const char* p = strstr(text, key);
    while (p && p != text && p[-1] != '\n') p = strstr(p + 1, key);
    if (!p) return 0;
    p += strlen(key);
    while (*p == ' ' || *p == '\t' || *p == '=') p++;
    return strtoull(p, NULL, 0);
}
static void ReadIni(void)
{
    char path[1024], text[4096] = {0};
    const char* dir = hf->mod_folder ? hf->mod_folder(self) : NULL;
    if (!dir) return;
    snprintf(path, sizeof path, "%s/swing-probe.ini", dir);
    FILE* f = fopen(path, "rb");
    if (!f) { Log("no swing-probe.ini: the stand-in plays"); return; }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    g_swingA = IniClip(text, "swing_a");
    g_swingB = IniClip(text, "swing_b");
    const char* h = strstr(text, "\nhand_clip");
    if (h) { h += 10; while (*h == ' ' || *h == '=') h++; g_handClip = atoi(h) != 0; }
    Log("hand slots: %s", g_handClip ? "her clip" : "the game's");
    const char* mv = strstr(text, "\nmoving");
    if (mv) { mv += 7; while (*mv == ' ' || *mv == '=') mv++; g_moving = atoi(mv) != 0; }
    Log("moving swings: %s", g_moving ? "her clip" : "the game's (hers only when standing)");
    const char* k = strstr(text, "\nleft_ik");
    if (k) { k += 8; while (*k == ' ' || *k == '=') k++; g_leftIk = strtof(k, NULL); if (!(g_leftIk >= 0 && g_leftIk <= 1)) g_leftIk = 0; }
    Log("swing A: %s %016llx, swing B: %s %016llx", g_swingA ? "Yui's" : "the stand-in", (unsigned long long)(g_swingA ? g_swingA : STANDIN_GENERIC),
        g_swingB || g_swingA ? "Yui's" : "the stand-in", (unsigned long long)(g_swingB ? g_swingB : g_swingA ? g_swingA : STANDIN_GENERIC));
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    ReadIni();
    s_crossfade = hf_fn_UnitCrossfadeAnimation(self);
    if (!s_crossfade && hf->code_matches(x + 0x200D80, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 81 EC 90 00 00 00 0F 29 B4 24 80 00 00 00"))
        s_crossfade = (HfFn_UnitCrossfadeAnimation)(x + 0x200D80);
    Log("ready: swing a melee weapon in a mission (mode 0 watch); Ctrl+Shift+J cycles 0 watch, 1 swap, 2 play; Ctrl+Shift+K the layer for 2%s",
        s_crossfade ? "" : " (UnitCrossfadeAnimation not found: mode 2 off)");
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
