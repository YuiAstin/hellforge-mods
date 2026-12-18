/* Silence Probe (research, for Lappland): can an enemy's abilities be stopped for a while, all but its basic attack?
 *
 * Lappland's hits silence enemies: no breach call, flare, charge, summon, leap or spray while it lasts, only the basic
 * attack. A stun did not stop breach calls (Slow Probe 0.1.2). This probe logs every ability each enemy kind starts
 * (StartAbility, game.dll+0x7CAF40), and silences the enemies in front of you on a key:
 *
 * In a mission (solo or host):
 *   Numpad 4  silence the enemies in a 25 x 25 m zone in front of you for 8 s: their running ability is interrupted
 *             (0x7CB610, as a stagger interrupts it) and new ones are stopped as the method below says
 *   Numpad 5  the method: I interrupt (it starts, then is interrupted the next frame; the default), R refuse
 *             (StartAbility is not called: riskier, its callers may not expect it), L log only (nothing stopped)
 *   Numpad 6  what is let through: nothing, or each kind's basic attack (its most started ability before the silence)
 *   Numpad 7  every enemy silenced until pressed again: a breach or drop that still comes was not stopped by it
 *   Numpad 8  only the reinforcement calls refused, for every enemy, until pressed again
 * Every reinforcement the game dispatches (DispatchReinforcement) is logged with the abilities started in the 6 s before.
 * Every 10 s the log gives, for each enemy kind seen, the abilities it started (id x count) and, while silenced, what
 * was stopped. A mission's end gives the whole table.
 */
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

#define VERSION "0.3.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

static const char* const kMethod[3] = {"I (interrupt the next frame)", "R (refuse: StartAbility not called)", "L (log only)"};
static int g_method, g_allowBasic = 1;
/* Numpad 8: only the reinforcement calls are refused, for every enemy. The ids are the abilities seen just before a
 * dispatch and nowhere else (0.2.0's log: a Warrior's 2854 started 5.3 s before both breaches): 2852 and 2854 Warriors,
 * 2841 and 2842 Scavengers, 2730 bot lieutenants, 2640 conscripts. The last four are likely, not yet seen at a dispatch. */
static _Atomic int g_calls;
static _Atomic unsigned g_callsRefused;
static int IsCall(uint32_t id) { return id == 2854 || id == 2852 || id == 2842 || id == 2841 || id == 2730 || id == 2640; }
static _Atomic int g_all; /* Numpad 7: every enemy is silenced, so a breach or drop that still comes was not stopped */
typedef void (*InterruptFn)(void* mgr, uint32_t entity, int a, int b);
static InterruptFn g_interrupt;
static HfFn_StartAbility o_start;

/* each enemy kind's abilities: started (before and outside a silence) and stopped (while silenced) */
#define KINDS 64
#define IDS 24
typedef struct Ab { uint32_t id, started, stopped, passed; } Ab;
typedef struct KindRow { uint64_t res; Ab ab[IDS]; } KindRow;
static KindRow g_rows[KINDS];
static SRWLOCK g_lock = SRWLOCK_INIT;

/* the silenced enemies (the hook reads them on whatever thread starts an ability) */
#define SILENT 64
static _Atomic uint32_t g_silent[SILENT];
static uint64_t g_silentRes[SILENT];
static double g_silentUntil[SILENT];
static _Atomic uint32_t g_late[SILENT];   /* method I: interrupt these next frame */

static KindRow* RowOf(uint64_t res)
{
    for (int i = 0; i < KINDS; i++)
    {
        if (g_rows[i].res == res) return &g_rows[i];
        if (!g_rows[i].res) { g_rows[i].res = res; return &g_rows[i]; }
    }
    return NULL;
}
static Ab* AbOf(KindRow* r, uint32_t id)
{
    for (int i = 0; i < IDS; i++)
    {
        if (r->ab[i].id == id) return &r->ab[i];
        if (!r->ab[i].id && !r->ab[i].started && !r->ab[i].stopped && !r->ab[i].passed) { r->ab[i].id = id; return &r->ab[i]; }
    }
    return NULL;
}
static uint64_t FoeRes(uint32_t e)
{
    for (int i = 0; i < FOES; i++) if (g_foe[i] == e) return g_foeRes[i];
    return 0;
}
/* the kind's basic attack: its most started ability outside a silence */
static uint32_t Basic(KindRow* r)
{
    uint32_t best = 0, n = 0;
    for (int i = 0; i < IDS; i++) if (r->ab[i].id && r->ab[i].started > n) { n = r->ab[i].started; best = r->ab[i].id; }
    return best;
}
static int Silent(uint32_t e)
{
    for (int i = 0; i < SILENT; i++) if (atomic_load_explicit(&g_silent[i], memory_order_relaxed) == e) return 1;
    return 0;
}
/* The last ability starts, to name the ability behind a reinforcement: a dispatch logs the ones just before it. */
#define RECENT 512
typedef struct Recent { double at; uint64_t res; uint32_t entity; uint16_t ability; uint8_t fate; } Recent; /* fate: 0 ran, 1 stopped, 2 let through */
static Recent g_recent[RECENT];
static unsigned g_recentNext;
static HfFn_DispatchReinforcement o_dispatch;
static _Atomic unsigned g_dispatches;
static float DDispatch(void* encounters, uint32_t rdx, void* r8)
{
    unsigned n = atomic_fetch_add(&g_dispatches, 1) + 1;
    char line[1500];
    int k = 0;
    AcquireSRWLockExclusive(&g_lock);
    for (unsigned i = 0; i < RECENT && k < (int)sizeof line - 64; i++)
    {
        Recent* r = &g_recent[(g_recentNext + i) % RECENT];
        if (!r->res || g_now - r->at > 6.0) continue;
        KindRow* row = RowOf(r->res);
        if (row && r->ability == Basic(row) && r->fate == 0) continue; /* the kind's everyday ability says nothing */
        k += snprintf(line + k, sizeof line - k, " %016llx:%u@-%.1fs%s", (unsigned long long)r->res, r->ability, g_now - r->at,
                      r->fate == 1 ? "[stopped]" : r->fate == 2 ? "[let through]" : "");
    }
    ReleaseSRWLockExclusive(&g_lock);
    if (n <= 60) Log("REINFORCEMENT %u dispatched (%s, calls %s); the abilities enemies started in the 6 s before it, kind:ability:%s", n,
                     atomic_load(&g_all) ? "everyone silenced" : "no global silence", atomic_load(&g_calls) ? "REFUSED" : "allowed", k ? line : " none but basic ones");
    return o_dispatch(encounters, rdx, r8);
}
static uint64_t DStart(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed, uint64_t s6, uint64_t s7)
{
    uint64_t res = entity ? FoeRes(entity) : 0;
    if (!res) return o_start(abilities, entity, ability, mode, speed, s6, s7);
    int silent = atomic_load_explicit(&g_all, memory_order_relaxed) || Silent(entity), stop = 0, fate = 0;
    AcquireSRWLockExclusive(&g_lock);
    KindRow* r = RowOf(res);
    Ab* a = r ? AbOf(r, ability & 0xFFF) : NULL;
    if (a)
    {
        if (!silent) a->started++;
        else if (g_allowBasic && (ability & 0xFFF) == Basic(r)) { a->passed++; fate = 2; }
        else { a->stopped++; stop = g_method != 2; fate = 1; }
    }
    Recent* rc = &g_recent[g_recentNext++ % RECENT];
    rc->at = g_now;
    rc->res = res;
    rc->entity = entity;
    rc->ability = (uint16_t)(ability & 0xFFF);
    rc->fate = (uint8_t)fate;
    int call = atomic_load_explicit(&g_calls, memory_order_relaxed) && IsCall(ability & 0xFFF);
    if (call) rc->fate = 1;
    ReleaseSRWLockExclusive(&g_lock);
    if (call)
    {
        unsigned n = atomic_fetch_add(&g_callsRefused, 1) + 1;
        if (n <= 40 || (n & (n - 1)) == 0) Log("CALL refused: ability %u of kind %016llx (entity %u); %u refused so far", ability & 0xFFF, (unsigned long long)res, entity, n);
        return 0;
    }
    if (stop && g_method == 1) return 0;
    if (stop && g_method == 0)
        for (int i = 0; i < SILENT; i++)
        {
            uint32_t z = 0;
            if (atomic_compare_exchange_strong(&g_late[i], &z, entity)) break;
        }
    return o_start(abilities, entity, ability, mode, speed, s6, s7);
}
/* Whether the ability manager holds a record for the entity: its map at +0x18 (8 bytes a slot: entity, record index),
 * +0x20 slots (a power of two), +0x24 the empty key, +0x28 the hash's multiplier, probed one slot at a time. The game's
 * interrupt does this lookup itself and then reads the record without checking that it found one: called for an enemy
 * with no abilities it read record -1 and crashed (0.1.0, game.dll+0x7CB6B8). */
static int HasAbilities(uintptr_t mgr, uint32_t e)
{
    uint32_t head[3]; /* slots, empty key, multiplier */
    uintptr_t table = Pointer(mgr + 0x18);
    if (!table || !ReadAt(mgr + 0x20, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1))) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e) return slot[1] != 0xFFFFFFFFu;
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
static int Interrupt(uint32_t e)
{
    uintptr_t mgr = Pointer(game + 0x3326640);
    if (!g_interrupt || !mgr || !e || !HasAbilities(mgr, e)) return 0;
    g_interrupt((void*)mgr, e, 2, 1);
    return 1;
}

static int InZone(const float at[3], const float fwd[2], const float p[3])
{
    float dx = p[0] - at[0], dy = p[1] - at[1];
    float f = dx * fwd[0] + dy * fwd[1], s = -dx * fwd[1] + dy * fwd[0];
    return f >= 0 && f <= 25 && fabsf(s) <= 12.5f && fabsf(p[2] - at[2]) < 15;
}
static void SilenceZone(void)
{
    float me[3], aim[3];
    if (!PlayerPose(me, aim)) { Log("Numpad 4: your Helldiver is not known yet (fire a shot first)"); return; }
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]), fwd[2] = {1, 0};
    if (h > 0.01f) { fwd[0] = aim[0] / h; fwd[1] = aim[1] / h; }
    int n = 0, full = 0, none = 0;
    for (unsigned i = 0; i < FOES; i++)
    {
        uint32_t e = g_foe[i];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p) || !InZone(me, fwd, p) || !Alive(e)) continue;
        int slot = -1;
        for (int k = 0; k < SILENT; k++) if (atomic_load(&g_silent[k]) == e) { slot = k; break; }
        for (int k = 0; k < SILENT && slot < 0; k++) if (!atomic_load(&g_silent[k])) slot = k;
        if (slot < 0) { full++; continue; }
        g_silentRes[slot] = g_foeRes[i];
        g_silentUntil[slot] = g_now + 8;
        atomic_store(&g_silent[slot], e);
        if (!Interrupt(e)) none++;
        n++;
    }
    Log("Numpad 4: %d enemies silenced for 8 s (their running ability interrupted; %d of them have no abilities to interrupt)%s; method %s, %s", n, none, full ? " (more than the probe holds: some left out)" : "",
        kMethod[g_method], g_allowBasic ? "each kind's basic attack let through" : "nothing let through");
}
static void SilenceFrame(void)
{
    for (int k = 0; k < SILENT; k++)
    {
        uint32_t e = atomic_exchange(&g_late[k], 0);
        if (e) Interrupt(e);
        if (atomic_load(&g_silent[k]) && g_now >= g_silentUntil[k]) atomic_store(&g_silent[k], 0);
    }
}
static void Table(const char* why, int all)
{
    AcquireSRWLockExclusive(&g_lock);
    for (int i = 0; i < KINDS && g_rows[i].res; i++)
    {
        KindRow* r = &g_rows[i];
        char line[900];
        int k = 0, any = 0;
        uint32_t basic = Basic(r);
        for (int j = 0; j < IDS && k < (int)sizeof line - 48; j++)
        {
            Ab* a = &r->ab[j];
            if (!a->id || (!all && !a->started && !a->stopped && !a->passed)) continue;
            k += snprintf(line + k, sizeof line - k, " %u (x%u%s)", a->id, a->started, a->id == basic ? ", basic" : "");
            if (a->stopped) k += snprintf(line + k, sizeof line - k, "[%u]", a->stopped);
            if (a->passed) k += snprintf(line + k, sizeof line - k, "[let through %u]", a->passed);
            any = 1;
        }
        if (any) Log("%s: kind %016llx started:%s", why, (unsigned long long)r->res, line);
        if (!all) for (int j = 0; j < IDS; j++) { r->ab[j].stopped = 0; r->ab[j].passed = 0; }
    }
    ReleaseSRWLockExclusive(&g_lock);
}
static void Report(void)
{
    static double next;
    if (g_now < next) return;
    next = g_now + 10;
    int n = 0;
    for (int k = 0; k < SILENT; k++) if (atomic_load(&g_silent[k])) n++;
    Log("every 10 s: %d silenced now%s; calls %s (%u refused so far); %u reinforcement(s) dispatched so far", n, atomic_load(&g_all) ? " (and everyone, Numpad 7)" : "",
        atomic_load(&g_calls) ? "refused" : "allowed", atomic_load(&g_callsRefused), atomic_load(&g_dispatches));
    Table("abilities so far", 0);
}

static void OnKill(HfMod* mod, const HfEventInfo* info, void* user) { DropFoe(((const HfKillEvent*)info)->victim); }
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[5];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was)
        {
            Table("the mission's whole table", 1);
            for (int k = 0; k < SILENT; k++) { atomic_store(&g_silent[k], 0); atomic_store(&g_late[k], 0); }
            atomic_store(&g_all, 0);
            atomic_store(&g_calls, 0);
            memset(g_foe, 0, sizeof g_foe);
        }
        return;
    }
    int f = Focused();
    int k[5] = {f && (GetAsyncKeyState(VK_NUMPAD4) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD5) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD6) & 0x8000),
                f && (GetAsyncKeyState(VK_NUMPAD7) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD8) & 0x8000)};
    if (k[0] && !prev[0]) SilenceZone();
    if (k[1] && !prev[1]) { g_method = (g_method + 1) % 3; Log("Numpad 5: method %s", kMethod[g_method]); }
    if (k[2] && !prev[2]) { g_allowBasic = !g_allowBasic; Log("Numpad 6: %s", g_allowBasic ? "each kind's basic attack let through" : "nothing let through"); }
    if (k[3] && !prev[3])
    {
        int on = !atomic_load(&g_all);
        atomic_store(&g_all, on);
        Log("Numpad 7: %s; method %s, %s", on ? "EVERY enemy silenced until pressed again" : "global silence off", kMethod[g_method],
            g_allowBasic ? "each kind's basic attack let through" : "nothing let through");
    }
    if (k[4] && !prev[4])
    {
        int on = !atomic_load(&g_calls);
        atomic_store(&g_calls, on);
        Log("Numpad 8: %s", on ? "reinforcement CALLS refused for every enemy until pressed again (attacks untouched)" : "calls allowed again");
    }
    memcpy(prev, k, sizeof prev);
    SilenceFrame();
    Report();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    if (hf->code_matches(game + 0x7CB610, "44 89 4c 24 20 44 89 44 24 18 53 55 56 57 41 55 41 56 41 57 48 81 ec a0 00 00 00 33 f6 8b da 3b 15") &&
        hf->code_matches(game + 0x941FAC, "48 8b 0d 8d 46 9e 02 41 b9 01 00 00 00 8b d3 45 8d 41 01 e8"))
        g_interrupt = (InterruptFn)(game + 0x7CB610);
    if (hf_hook_StartAbility(self, DStart, &o_start, 0)) { o_start = NULL; Log("StartAbility could not be hooked: nothing is logged or stopped"); return; }
    if (hf_hook_DispatchReinforcement(self, DDispatch, &o_dispatch, 0)) { o_dispatch = NULL; Log("DispatchReinforcement could not be hooked: breaches and drops are not logged"); }
    Log("ability interrupt %s; StartAbility hooked; reinforcements %s", g_interrupt ? "ready" : "off (not the reviewed code)", o_dispatch ? "logged" : "not logged");
    Log("ready: in a mission, Numpad 4 silences the enemies 25 x 25 m ahead for 8 s, Numpad 5 the method, Numpad 6 the basic attack let through or not, Numpad 7 everyone silenced on/off, Numpad 8 only the reinforcement calls refused on/off");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Silence Probe " VERSION ": research for Lappland (enemies' abilities stopped, all but the basic attack)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
