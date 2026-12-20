/* Silence Probe (research, for Lappland): can an enemy's abilities be stopped for a while, all but its basic attack?
 *
 * Lappland's hits silence enemies: no breach call, flare, charge, summon, leap or spray while it lasts, only the basic
 * attack. A stun did not stop breach calls (Slow Probe 0.1.2). This probe logs every ability each enemy kind starts
 * (StartAbility, game.dll+0x7CAF40), and silences the enemies in front of you on a key:
 *
 * In a mission (solo or host):
 *   Numpad 4  silence the enemies up to 60 m in front of you (40 m wide) for 20 s: their running ability is
 *             interrupted, their call abilities and their encounter requests (the breach or drop) are refused
 *             (0x7CB610, as a stagger interrupts it) and new ones are stopped as the method below says
 *   Numpad 5  the method: C cooldown (the default: the enemy's own ability options are held on cooldown, so its
 *             behaviour never chooses them), I interrupt (it starts, then is interrupted the next frame), R refuse
 *             (StartAbility is not called: its caller asks again every frame), L log only (nothing stopped)
 *   Numpad 6  what a silenced enemy keeps: its plain attacks (the default: only its special options are held, those
 *             with a long cooldown, a shared slot or an area lock), or nothing
 *   Numpad 7  every enemy silenced until pressed again: a breach or drop that still comes was not stopped by it
 *   Numpad 8  the director's encounter requests refused (the breach or drop behind an enemy's call), until pressed again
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

#define VERSION "0.7.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

static const char* const kMethod[4] = {"I (interrupt the next frame)", "R (refuse: StartAbility not called)", "L (log only)",
                                       "C (cooldown: the enemy's own ability options held unavailable)"};
static int g_method = 3, g_allowBasic = 1; /* cooldown; plain attacks kept: a silenced enemy loses its special abilities */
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
#define SILENCE_SECONDS 20.0
static _Atomic uint32_t g_silent[SILENT];
static uint64_t g_silentRes[SILENT];
static double g_silentUntil[SILENT];
static float g_silentAt[SILENT][3]; /* where each silenced enemy stands, for the request hook (another thread) */
/* The abilities that play a reinforcement call (0.2.0 to 0.4.0's logs: a Warrior's 2854 started 3.0 s before its
 * request; 2852 goes with it). The others are likely by their ids, not yet seen at a request. */
static int IsCall(uint32_t id) { return id == 2854 || id == 2852 || id == 2842 || id == 2841 || id == 2730 || id == 2640; }
static _Atomic unsigned g_callAbilities;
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
/* Numpad 8: the encounter requests are refused (docs/research/game-director.md: an alerted enemy's behaviour asks the
 * director for an encounter, game.dll+0x957390, and the breach or drop comes from that; the call ability is only what
 * plays, and refusing it did not stop a breach, 0.3.0). The game's own refusal writes its "no entity" id to *out and
 * returns out (0x957BB8); the hook does the same. */
static _Atomic int g_calls;
static _Atomic unsigned g_callsRefused, g_requests;
typedef uint32_t* (*EncounterRequestFn)(void* director, uint32_t* out, const float* position, void* params);
static EncounterRequestFn o_request;
typedef struct Asked { float at[3]; double when; int refused; uint32_t flag; } Asked;
static Asked g_asked[16];
static _Atomic unsigned g_askedNext, g_askedSeen;
static uint32_t* DRequest(void* director, uint32_t* out, const float* position, void* params)
{
    int refuse = atomic_load(&g_calls);
    for (int k = 0; k < SILENT && !refuse && position; k++)
    {
        if (!atomic_load_explicit(&g_silent[k], memory_order_relaxed)) continue;
        float dx = g_silentAt[k][0] - position[0], dy = g_silentAt[k][1] - position[1], dz = g_silentAt[k][2] - position[2];
        if (dx * dx + dy * dy + dz * dz < 2.0f * 2.0f) refuse = 2;   /* the request comes from where its caller stands (0.4.0: 0.0 m) */
    }
    unsigned n = atomic_fetch_add(&g_askedNext, 1);
    Asked* a = &g_asked[n % 16];
    if (position) memcpy(a->at, position, sizeof a->at);
    a->when = g_now;
    a->refused = refuse;
    a->flag = 0;
    if (params) ReadAt((uintptr_t)params + 0x20, &a->flag, 4);
    atomic_fetch_add(&g_requests, 1);
    if (!refuse) return o_request(director, out, position, params);
    atomic_fetch_add(&g_callsRefused, 1);
    uint32_t none = 0;
    ReadAt(game + 0x3483C4C, &none, 4);
    if (out) *out = none;
    return out;
}
/* on the game thread: each request with the enemy standing nearest to it (the caller, if the position is the caller's) */
static void RequestsFrame(void)
{
    unsigned next = atomic_load(&g_askedNext), seen = atomic_load(&g_askedSeen);
    if (next - seen > 16) seen = next - 16;
    for (; seen != next; seen++)
    {
        Asked* a = &g_asked[seen % 16];
        float best = 1e9f;
        uint64_t kind = 0;
        uint32_t who = 0;
        for (unsigned i = 0; i < FOES; i++)
        {
            uint32_t e = g_foe[i];
            uint8_t d[24];
            float p[3];
            if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p)) continue;
            float dx = p[0] - a->at[0], dy = p[1] - a->at[1], dz = p[2] - a->at[2], dd = dx * dx + dy * dy + dz * dz;
            if (dd < best) { best = dd; kind = g_foeRes[i]; who = e; }
        }
        char calls[200] = "";
        int k = 0;
        AcquireSRWLockExclusive(&g_lock);
        for (unsigned i = 0; i < RECENT && who && k < (int)sizeof calls - 24; i++)
        {
            Recent* r = &g_recent[(g_recentNext + i) % RECENT];
            if (r->entity == who && r->res && a->when - r->at < 8.0 && a->when - r->at >= 0) k += snprintf(calls + k, sizeof calls - k, " %u@-%.1fs", r->ability, a->when - r->at);
        }
        ReleaseSRWLockExclusive(&g_lock);
        Log("ENCOUNTER request %u %s at (%.1f, %.1f, %.1f), params flag %u; nearest enemy %.1f m away: kind %016llx (entity %u), its abilities in the 8 s before:%s", seen + 1,
            a->refused == 2 ? "REFUSED (a silenced enemy's)" : a->refused ? "REFUSED" : "allowed", (double)a->at[0], (double)a->at[1], (double)a->at[2], a->flag, who ? (double)sqrtf(best) : -1.0,
            (unsigned long long)kind, who, k ? calls : " none");
    }
    atomic_store(&g_askedSeen, next);
}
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
    if (n <= 60) Log("REINFORCEMENT %u dispatched (%s, requests %s); the abilities enemies started in the 6 s before it, kind:ability:%s", n,
                     atomic_load(&g_all) ? "everyone silenced" : "no global silence", atomic_load(&g_calls) ? "REFUSED" : "allowed", k ? line : " none but basic ones");
    return o_dispatch(encounters, rdx, r8);
}
/* method C: what a silenced enemy still started, for the game thread to look up against its options */
typedef struct Slip { uint32_t entity, ability; uint64_t res; } Slip;
static Slip g_slip[64];
static _Atomic unsigned g_slipNext, g_slipSeen;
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
        else { a->stopped++; stop = g_method < 2; fate = 1; }
    }
    if (silent && g_method == 3)
    {
        Slip* sl = &g_slip[atomic_fetch_add(&g_slipNext, 1) % 64];
        sl->entity = entity; sl->ability = ability & 0xFFF; sl->res = res;
    }
    Recent* rc = &g_recent[g_recentNext++ % RECENT];
    rc->at = g_now;
    rc->res = res;
    rc->entity = entity;
    rc->ability = (uint16_t)(ability & 0xFFF);
    rc->fate = (uint8_t)fate;
    int call = IsCall(ability & 0xFFF) && (silent || atomic_load_explicit(&g_calls, memory_order_relaxed));
    if (call) rc->fate = 1;
    ReleaseSRWLockExclusive(&g_lock);
    if (call)
    {
        unsigned n = atomic_fetch_add(&g_callAbilities, 1) + 1;
        if (n <= 40 || (n & (n - 1)) == 0) Log("CALL ability %u refused for kind %016llx (entity %u); %u so far", ability & 0xFFF, (unsigned long long)res, entity, n);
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
    return f >= 0 && f <= 60 && fabsf(s) <= 20.0f && fabsf(p[2] - at[2]) < 20;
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
        g_silentUntil[slot] = g_now + SILENCE_SECONDS;
        atomic_store(&g_silent[slot], e);
        if (!Interrupt(e)) none++;
        n++;
    }
    Log("Numpad 4: %d enemies silenced for 20 s: no call, by ability or request (%d of them have no abilities)%s; their other abilities: method %s, %s", n, none, full ? " (more than the probe holds: some left out)" : "",
        kMethod[g_method], g_allowBasic ? "plain attacks kept (specials only)" : "every option held");
}
/* An enemy's own ability options, per entity (read in the dump: the combat behaviour's update, game.dll+0xAA42D0).
 * The behaviour manager [game+0x33266C8] maps entities to an index (+0x2330 a map of 8-byte slots, +0x2338 slots,
 * +0x233C the empty key, +0x2340 the hash's multiplier) and keeps 0xA50 bytes of combat state per index (+0x2350):
 *   +0x50 its option rows (0x60 bytes each: +0 the ability, +4 how it starts, +0x24..+0x30 cooldown ranges, +0x38 a
 *         cooldown group, +0x5C flags), the kind's shared table;   +0x58 how many;
 *   +0x5C a score per option;   +0x9C a cooldown per option, in seconds, counted down each frame.
 * The behaviour only chooses an option whose cooldown is at 0, so an option held above 0 is one this enemy cannot use:
 * its ability table changed for it alone, with nothing started and nothing refused. */
#define BEHAVIOURS 0x33266C8u
static uintptr_t CombatStateOf(uint32_t e, uint32_t* state)
{
    uintptr_t mgr = Pointer(game + BEHAVIOURS), table = mgr ? Pointer(mgr + 0x2330) : 0, states = mgr ? Pointer(mgr + 0x2350) : 0;
    uint32_t head[3]; /* slots, empty key, multiplier */
    if (!table || !states || !ReadAt(mgr + 0x2338, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1))) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e)
        {
            if (slot[1] == 0xFFFFFFFFu) return 0;
            /* +0x2360: 0x14 bytes per index, the first word the behaviour state the update switches on (9 is combat) */
            if (state) { uintptr_t st = Pointer(mgr + 0x2360); *state = 0xFFFFFFFFu; if (st) ReadAt(st + (uintptr_t)slot[1] * 0x14, state, 4); }
            return states + (uintptr_t)slot[1] * 0xA50;
        }
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
static uintptr_t CombatState(uint32_t e) { return CombatStateOf(e, NULL); }
/* the kind's settings record (0x511CC0's lookup: a table of 0x13C hashed 16-byte slots at [game+0x346BF98]+0xF12DE8,
 * records of 0x2DC bytes from +0x13C0): +0x184 the ability its behaviour state 8 starts */
static uint32_t KindAbility184(uint64_t res)
{
    uintptr_t base = Pointer(Pointer(game + 0x346BF98) + 0xF12DE8);
    if (!base || !res) return 0;
    uint32_t at = (uint32_t)(res % 0x13C);
    for (int n = 0; n < 0x13C; n++, at = (at + 1) % 0x13C)
    {
        uint64_t slot[2];
        if (!ReadAt(base + (uintptr_t)at * 16, slot, sizeof slot) || !slot[0]) return 0;
        if (slot[0] != res) continue;
        uint32_t v = 0;
        ReadAt(base + 0x13C0 + (uintptr_t)(uint32_t)slot[1] * 0x2DC + 0x184, &v, 4);
        return v;
    }
    return 0;
}
static uint64_t g_dumped[KINDS];
static uint32_t g_special[KINDS]; /* per kind, a bit per option that is a special ability */
/* Which options are special abilities, from their own rows (Yui's rule: whatever has a timer). A plain attack comes
 * back within a few seconds and belongs to its enemy alone. A special has a long cooldown (4 s or more at its longest,
 * +0x24..+0x30), or shares a slot with the others of its group (+0x44: one caller at a time), or locks an area for a
 * while (+0x54): calls, summons, leaps, charges and spit carry at least one of these in every table logged so far. */
static int SpecialRow(const uint32_t w[24])
{
    float f[24];
    memcpy(f, w, sizeof f);
    float longest = f[9];
    for (int k = 10; k <= 12; k++) if (f[k] > longest) longest = f[k];
    return w[17] != 0 || w[21] != 0 || longest >= 4.0f;
}
static _Atomic unsigned g_held;
static void OptionsOf(uint32_t e, uint64_t res, int hold)
{
    uint32_t bstate = 0, count = 0;
    uintptr_t st = CombatStateOf(e, &bstate), rows = st ? Pointer(st + 0x50) : 0;
    if (st) ReadAt(st + 0x58, &count, 4);
    int valid = rows && count && count <= 24;
    if (!st)
    {
        /* a kind this table does not cover: say what was there, once it has been seen for a while */
        static uint64_t odd[KINDS];
        static unsigned seen[KINDS];
        for (int i = 0; i < KINDS; i++)
        {
            if (odd[i] && odd[i] != res) continue;
            if (!odd[i]) odd[i] = res;
            if (++seen[i] == 600) Log("NO COMBAT STATE for kind %016llx (entity %u): the behaviour manager does not hold it", (unsigned long long)res, e);
            break;
        }
        return;
    }
    int known = 0, free = -1;
    for (int i = 0; i < KINDS; i++) { if (g_dumped[i] == res) known = 1; else if (!g_dumped[i] && free < 0) free = i; }
    int kind = -1;
    for (int i = 0; i < KINDS; i++) if (g_dumped[i] == res) kind = i;
    if (valid && !known && free >= 0)
    {
        g_dumped[free] = res;
        kind = free;
        Log("OPTIONS of kind %016llx: %u%s", (unsigned long long)res, count, count > 16 ? " (more than the 16 cooldowns an enemy has: the ones past 16 cannot be held)" : "");
        for (uint32_t i = 0; i < count; i++)
        {
            uint32_t w[24];
            float f[24];
            if (!ReadAt(rows + (uintptr_t)i * 0x60, w, sizeof w)) break;
            memcpy(f, w, sizeof f);
            if (SpecialRow(w)) g_special[free] |= 1u << i;
            Log("  option %u (%s): ability %u, start %u, range %.1f..%.1f, cooldown %.1f..%.1f / %.1f..%.1f, group %u, slot %u, zone %u, words +0x14 %x +0x18 %x +0x1C %x +0x20 %x +0x34 %x +0x3C %x +0x40 %x +0x48 %x +0x4C %x +0x50 %x +0x58 %x flags %x",
                i, SpecialRow(w) ? "SPECIAL" : "plain", w[0], w[1], (double)f[3], (double)f[4], (double)f[9], (double)f[10], (double)f[11], (double)f[12], w[14], w[17], w[21],
                w[5], w[6], w[7], w[8], w[13], w[15], w[16], w[18], w[19], w[20], w[22], w[23]);
        }
    }
    if (!hold) return;
    /* plain attacks kept: only the kind's special options are held (all 16 until its table has been read once) */
    uint32_t mask = g_allowBasic && kind >= 0 ? g_special[kind] : 0xFFFFFFFFu;
    /* all 16 cooldowns, also before the enemy's options are set: it chooses in the same update that sets them, so an
     * enemy first held after that had one ability through (0.6.1: each new enemy's first attack, a Commander's summon) */
    uint32_t slots = valid && !(count > 16) ? count : 16;
    for (uint32_t i = 0; i < slots; i++)
    {
        float cd = 0, hold1 = 2.0f;
        if (!(mask >> i & 1) || !ReadAt(st + 0x9C + i * 4, &cd, 4) || cd >= 1.0f) continue;
        if (!hf->write(st + 0x9C + i * 4, &hold1, 4)) atomic_fetch_add(&g_held, 1);
    }
}
static void SlipsFrame(void)
{
    unsigned next = atomic_load(&g_slipNext), seen = atomic_load(&g_slipSeen);
    static unsigned told;
    if (next - seen > 64) seen = next - 64;
    for (; seen != next; seen++)
    {
        Slip* sl = &g_slip[seen % 64];
        uint32_t bstate = 0, count = 0;
        uintptr_t st = CombatStateOf(sl->entity, &bstate), rows = st ? Pointer(st + 0x50) : 0;
        if (st) ReadAt(st + 0x58, &count, 4);
        int at = -1;
        float cd = -1;
        int special = 0;
        for (uint32_t i = 0; rows && i < count && i < 24; i++)
        {
            uint32_t w[24];
            if (ReadAt(rows + (uintptr_t)i * 0x60, w, sizeof w) && w[0] == sl->ability) { at = (int)i; special = SpecialRow(w); if (i < 16) ReadAt(st + 0x9C + i * 4, &cd, 4); break; }
        }
        /* an option that was chosen all the same (before its cooldowns could be held): interrupted, as a stagger would */
        int cut = at >= 0 && (special || !g_allowBasic) && Interrupt(sl->entity);
        if (told++ < 200)
            Log("STARTED while silenced%s: ability %u of kind %016llx (entity %u), behaviour state %u; %s%d%s, its cooldown now %.1f (options %u)", cut ? " (interrupted)" : "", sl->ability,
                (unsigned long long)sl->res, sl->entity, bstate, at >= 0 ? "its option " : "not in its options ", at, at < 0 ? "" : special ? " (special)" : " (plain)", (double)cd, count);
    }
    atomic_store(&g_slipSeen, next);
}
static void OptionsFrame(void)
{
    SlipsFrame();
    int all = atomic_load(&g_all);
    for (unsigned i = 0; i < FOES; i++)
    {
        uint32_t e = g_foe[i];
        uint8_t d[24];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i]) continue;
        OptionsOf(e, g_foeRes[i], g_method == 3 && (all || Silent(e)));
    }
}
static void SilenceFrame(void)
{
    for (int k = 0; k < SILENT; k++)
    {
        uint32_t e = atomic_exchange(&g_late[k], 0);
        if (e) Interrupt(e);
        if (atomic_load(&g_silent[k]) && g_now >= g_silentUntil[k]) atomic_store(&g_silent[k], 0);
        uint32_t s = atomic_load(&g_silent[k]);
        uint8_t d[24];
        float p[3];
        if (s && Descriptor(s, d) && UnitNode(Word(d + 12), 0, p)) memcpy(g_silentAt[k], p, sizeof p);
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
    unsigned held = atomic_exchange(&g_held, 0);
    if (held) Log("options: %u time(s) an ability option was put back on cooldown for a silenced enemy in the last 10 s", held);
    Log("every 10 s: %d silenced now%s; calls %s (%u requests, %u refused; %u call abilities refused); %u reinforcement(s) dispatched so far", n, atomic_load(&g_all) ? " (and everyone, Numpad 7)" : "",
        atomic_load(&g_calls) ? "refused for all" : "allowed", atomic_load(&g_requests), atomic_load(&g_callsRefused), atomic_load(&g_callAbilities), atomic_load(&g_dispatches));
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
    if (k[1] && !prev[1]) { g_method = (g_method + 1) % 4; Log("Numpad 5: method %s", kMethod[g_method]); }
    if (k[2] && !prev[2]) { g_allowBasic = !g_allowBasic; Log("Numpad 6: %s", g_allowBasic ? "plain attacks kept (specials only)" : "every option held"); }
    if (k[3] && !prev[3])
    {
        int on = !atomic_load(&g_all);
        atomic_store(&g_all, on);
        Log("Numpad 7: %s; method %s, %s", on ? "EVERY enemy silenced until pressed again" : "global silence off", kMethod[g_method],
            g_allowBasic ? "plain attacks kept (specials only)" : "every option held");
    }
    if (k[4] && !prev[4])
    {
        int on = !atomic_load(&g_calls);
        atomic_store(&g_calls, on);
        Log("Numpad 8: %s", on ? "no calls from ANY enemy until pressed again: the call abilities and the encounter requests are refused" : "calls allowed again");
    }
    memcpy(prev, k, sizeof prev);
    SilenceFrame();
    OptionsFrame();
    RequestsFrame();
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
    if (!hf->code_matches(game + 0x957390, "40 55 53 41 55 41 56 41 57 48 8d ac 24 a0 f6 ff ff 48 81 ec 60 0a 00 00") ||
        hf->hook_ex(self, game + 0x957390, (void*)DRequest, (void**)&o_request, 0) || !o_request)
    { o_request = NULL; Log("the encounter request could not be hooked: Numpad 8 does nothing"); }
    else Log("encounter request hooked (game.dll+0x957390)");
    Log("ability interrupt %s; StartAbility hooked; reinforcements %s", g_interrupt ? "ready" : "off (not the reviewed code)", o_dispatch ? "logged" : "not logged");
    Log("ready: in a mission, Numpad 4 silences the enemies up to 60 m ahead (40 m wide) for 20 s, Numpad 5 the method, Numpad 6 plain attacks kept or not, Numpad 7 everyone silenced on/off, Numpad 8 no calls from any enemy on/off");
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
