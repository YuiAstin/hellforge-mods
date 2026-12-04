/* Anim Log Probe (yui.anim-log-probe): research, changes nothing. Logs what drives your Helldiver's animation state
 * machine, to name what the offline decode of the Helldiver's machine could not (docs: the state machine write-up):
 * - every animation event sent to your Helldiver: the engine unit API's trigger (engine interface at
 *   game.dll+0x3326308, [+0x18] table slot +0x370 (unit, event)) and the aim path ([+0x08] slot +0x5D0
 *   (context, unit, event, r9)), each with its name where known, the frame and whether the machine handles it
 *   ([+0x18] slot +0x350). Both are hooked passing every argument through.
 * - its 54 machine variables (UnitAnimationFindVariable / GetVariable), a line whenever any changes by more than
 *   0.01, at most every 0.2 s, plus a full snapshot on Ctrl+M (a marker for "now I am doing X") and on each weapon
 *   switch (with the weapon's resource, for weapon_selected).
 * The detours only queue; the game thread writes the log. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define VERSION "0.1.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "anim_names.h"

#define NVARS (sizeof kVars / sizeof kVars[0])
#define NEVENTS (sizeof kEvents / sizeof kEvents[0])

static const char* EventName(uint32_t h)
{
    size_t lo = 0, hi = NEVENTS;
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (kEvents[mid].hash == h) return kEvents[mid].name;
        if (kEvents[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}

typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger, s_aim, s_has;
static HfFn_UnitAnimationFindVariable s_find;
static HfFn_UnitAnimationGetVariable s_get;

static volatile LONG g_unit;     /* your Helldiver's scene unit */
static volatile LONG g_frame;
static volatile LONG g_avatar;

/* the queue the detours fill */
typedef struct { uint32_t kind, unit, event, frame; uint64_t extra; } Item;
#define QN 4096
static Item g_q[QN];
static volatile LONG g_head;
static LONG g_tail;
static volatile LONG g_dropped, g_others;
static void Push(uint32_t kind, uint32_t unit, uint32_t event, uint64_t extra)
{
    LONG n = InterlockedIncrement(&g_head) - 1;
    if (n - g_tail >= QN) { InterlockedIncrement(&g_dropped); return; }
    Item* it = &g_q[n % QN];
    it->unit = unit; it->event = event; it->frame = (uint32_t)g_frame; it->extra = extra;
    MemoryBarrier();
    it->kind = kind;
}

static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint64_t r = s_trigger(a, b, c, d);
    if ((uint32_t)a == (uint32_t)g_unit && g_unit) Push(1, (uint32_t)a, (uint32_t)b, r);
    else if (InterlockedIncrement(&g_others) <= 20) Push(3, (uint32_t)a, (uint32_t)b, a);
    return r;
}
static uint64_t AimDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint64_t r = s_aim(a, b, c, d);
    if ((uint32_t)b == (uint32_t)g_unit && g_unit) Push(2, (uint32_t)b, (uint32_t)c, r);
    else if (InterlockedIncrement(&g_others) <= 20) Push(4, (uint32_t)b, (uint32_t)c, b);
    return r;
}

/* ---- variables ---- */
static int32_t g_varIndex[NVARS];
static float g_var[NVARS];
static uint32_t g_varUnit;
static double g_now, g_nextVar;

static void VarsFor(uint32_t unit)
{
    if (unit == g_varUnit) return;
    g_varUnit = unit;
    int found = 0;
    for (size_t k = 0; k < NVARS; k++)
    {
        g_varIndex[k] = unit ? s_find(unit, kVars[k].hash) : -1;
        g_var[k] = g_varIndex[k] >= 0 ? s_get(unit, g_varIndex[k]) : 0;
        found += g_varIndex[k] >= 0;
    }
    Log("your Helldiver's unit %08x: %d of %u variables found", unit, found, (unsigned)NVARS);
}

static void Snapshot(const char* why)
{
    char line[4096];
    int n = snprintf(line, sizeof line, "[%s] variables:", why);
    for (size_t k = 0; k < NVARS && n < (int)sizeof line - 64; k++)
        if (g_varIndex[k] >= 0) n += snprintf(line + n, sizeof line - n, " %s=%.3g", kVars[k].name, g_var[k]);
    Log("%s", line);
}

static void Vars(void)
{
    if (!g_varUnit || g_now < g_nextVar) return;
    g_nextVar = g_now + 0.2;
    char line[4096];
    int n = 0, any = 0;
    for (size_t k = 0; k < NVARS; k++)
    {
        if (g_varIndex[k] < 0) continue;
        float v = s_get(g_varUnit, g_varIndex[k]);
        float d = v - g_var[k];
        if (d > 0.01f || d < -0.01f)
        {
            if (n < (int)sizeof line - 64) n += snprintf(line + n, sizeof line - n, " %s %.3g>%.3g", kVars[k].name, g_var[k], v);
            g_var[k] = v;
            any = 1;
        }
    }
    if (any) Log("vars:%s", line);
}

static void Drain(void)
{
    while (g_tail < g_head)
    {
        Item* it = &g_q[g_tail % QN];
        if (!it->kind) break;
        const char* name = EventName(it->event);
        if (it->kind >= 3)
        {
            /* the first 20 sent to any other unit: to check the unit argument is the scene unit the probe compares */
            Log("event (another unit %08x, the full argument %llx; yours %08x) %s %s (%08x)", it->unit, (unsigned long long)it->extra,
                (uint32_t)g_unit, it->kind == 3 ? "trigger" : "aim", name ? name : "#?", it->event);
            it->kind = 0;
            g_tail++;
            continue;
        }
        uint64_t handled = s_has ? s_has(it->unit, it->event, 0, 0) : 0;
        Log("event f%u %s %s%s (%08x) handled=%u ret=%llx", it->frame, it->kind == 1 ? "trigger" : "aim", name ? name : "#",
            name ? "" : "?", it->event, (unsigned)(handled & 0xFF), (unsigned long long)it->extra);
        it->kind = 0;
        g_tail++;
    }
    static LONG told;
    if (g_dropped != told) { Log("%ld events dropped (the queue was full)", g_dropped - told); told = g_dropped; }
}

static int g_hooked;
static void HookEngine(void)
{
    static double next;
    if (g_hooked || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    uintptr_t g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, other = g ? Pointer(g + 0x08) : 0;
    uintptr_t t = unitApi ? Pointer(unitApi + 0x370) : 0, h = unitApi ? Pointer(unitApi + 0x350) : 0, a = other ? Pointer(other + 0x5D0) : 0;
    int inExe = t && a && h && t >= x && t < x + xs && a >= x && a < x + xs && h >= x && h < x + xs;
    if (!inExe) return;
    g_hooked = 1;
    s_has = (Fn4)h;
    if (hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger)) Log("the event trigger (exe+0x%llx) could not be hooked", (unsigned long long)(t - x));
    else Log("event trigger hooked: exe+0x%llx", (unsigned long long)(t - x));
    if (hf->hook(self, a, (void*)AimDetour, (void**)&s_aim)) Log("the aim path (exe+0x%llx) could not be hooked", (unsigned long long)(a - x));
    else Log("aim path hooked: exe+0x%llx", (unsigned long long)(a - x));
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static int keyM, marks;
    InterlockedIncrement(&g_frame);
    g_now += dt;
    if (!game || !s_find || !s_get) return;
    HookEngine();
    uint8_t d[24];
    uint32_t av = (uint32_t)g_avatar, unit = av && Descriptor(av, d) ? Word(d + 12) : 0;
    if (unit != (uint32_t)g_unit) InterlockedExchange(&g_unit, (LONG)unit);
    VarsFor(unit);
    Drain();
    Vars();
    int m = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('M') & 0x8000);
    if (m && !keyM)
    {
        char why[32];
        snprintf(why, sizeof why, "mark %d", ++marks);
        Log("==== Ctrl+M: mark %d ====", marks);
        Snapshot(why);
    }
    keyM = m;
}

static void OnWeapon(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    if (e->avatar) InterlockedExchange(&g_avatar, (LONG)e->avatar);
    Log("weapon event: %u (resource %016llx, selection %u)", e->entity, (unsigned long long)e->resource, e->selection);
    if (g_varUnit) Snapshot("weapon event");
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    exe = x;
    /* not mapped by every HellForge: else found by their code (this build's, from HellForge's mappings) */
    s_find = hf_fn_UnitAnimationFindVariable(self);
    s_get = hf_fn_UnitAnimationGetVariable(self);
    if (!s_find && hf->code_matches(x + 0x201C20, "48 89 5C 24 08 57 48 83 EC 20 8B DA E8 8F BC E9 FF 48 8B C8 48 8B F8 4C 8B 00 41 FF 90 B0 01 00 00"))
        s_find = (HfFn_UnitAnimationFindVariable)(x + 0x201C20);
    if (!s_get && hf->code_matches(x + 0x201D50, "48 89 5C 24 08 57 48 83 EC 20 8B FA E8 5F BB E9 FF 48 8B C8 48 8B D8 4C 8B 00 41 FF 90 B0 01 00 00"))
        s_get = (HfFn_UnitAnimationGetVariable)(x + 0x201D50);
    if (!s_find || !s_get) { Log("off: the animation variable functions are not mapped"); return; }
    game = g;
    Log("ready: logging your Helldiver's animation events and variables; Ctrl+M writes a marker and a full snapshot");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Anim Log Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (hf_on_weapon(mod, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: the probe cannot tell which Helldiver is you");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: nothing is logged");
    return 0;
}
