/* Decoy Probe (yui.decoy-probe): research for a ghost-play decoy. Can enemies be made to target any entity, or only
 * one the game sees as a target (a side and health, like SEAF and the TM-1 Lure Mine)?
 *
 * The taunt is the Escort Probe's (0.10.0, played: 53 of 53 switched to a SEAF copy, 40+ kept it until it died): for each
 * enemy behaviour whose target is you ([game+0x3326740]: count +0x20, records +0x60, 0x1F8 each; +0x18 a 0x50-byte copy
 * of the target's entry, +0x68 the perceiver's key, +0x78 has-target), your entry is copied with the decoy's id and
 * position, added to the perceiver's list A ([game+0x3326548]: map +0x30, records +0x50, 0x13F8 each; count +0x310,
 * entries +0x318, 0x50 each, 16 at most) when missing, and written over the behaviour's target copy.
 *
 * In a mission (solo or host):
 *   Insert   cycles the decoy kind: TM-1 Lure Mine (its hits cancelled), G-3 Smoke grenade, an MG-43 lying on the ground
 *            (an object with no side and no health), a SEAF trooper (the control, proven)
 *   End      spawns that kind 15 m in front of you and, 1 s later, taunts onto it; then each second for 12 s the log says
 *            how many enemies target it and you, how many perceivers' lists still hold its entry, and whether it reads
 *            alive (health, life)
 *   Home     re-taunt every 3 s on / off (as the Andoris kit does)
 *   Delete   takes the decoys away
 * A TM-1 you throw yourself is watched for 30 s too (every 0.5 s: who targets it, which lists hold it, its health): how
 * the vanilla lure pulls enemies, with no taunt.
 * At the game's start, which components each kind has (component_record: present or not).
 * 0.1.1 (played 0.1.0: Insert pressed past the kind wanted, so all four Ends spawned lure mines): End now moves on to the
 *   next kind after each spawn, SEAF first, so four presses test all four in order; the start is SEAF.
 * 0.1.2 (played 0.1.1 twice: a taunt onto the G-3 Smoke grenade crashed the game 12 ms later, both times, at
 *   game.dll+0x8D5728: something reads the target's health, and a grenade has none): a taunt is refused onto anything
 *   without a health record, and only SEAF and the TM-1 copy are left to spawn. */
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

#define BUILD "25480438"
#define VERSION "0.1.2"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

#define SEAF UINT64_C(0x75F7E96AF7DCD303)
#define MG43_ENTITY UINT64_C(0x11C27D3BABB38956)
enum { K_SEAF, K_LURE, K_SMOKE, K_PROP, K_ALL };
#define K_N 2   /* 0.1.2: the smoke grenade and the MG-43 crash a taunt */
static const char* const kKind[K_ALL] = {"SEAF trooper (control)", "TM-1 Lure Mine (hits cancelled)", "G-3 Smoke grenade", "MG-43 on the ground (no side, no health)"};
static const uint64_t kRes[K_ALL] = {SEAF, HF_ENTITY_TM1_LURE_MINE, HF_ENTITY_G3_SMOKE, MG43_ENTITY};
static int g_kind;

#define DECOYS 6
typedef struct Decoy { uint32_t entity; int kind; double since, tauntAt, reportUntil; int taunted, watchOnly; } Decoy;
static Decoy g_d[DECOYS];
static int g_want = -1, g_retaunt;
static double g_wantSince;

/* ---- the AI records ---------------------------------------------------------------------------------------------- */
static uintptr_t InManager(uintptr_t cell, uint32_t mapOff, uint32_t recOff, uint32_t stride, uint32_t e)
{
    uintptr_t m = Pointer(game + cell), recs;
    uint32_t i;
    if (!m || !e || !Lookup(m + mapOff, e, 1048576, &i) || i >= 65536 || !(recs = Pointer(m + recOff))) return 0;
    return recs + (uintptr_t)stride * i;
}
static uintptr_t PerceptionOf(uint32_t e) { return InManager(0x3326548, 0x30, 0x50, 0x13F8, e); }
static uint32_t Behaviours(uintptr_t* recs)
{
    uintptr_t m = Pointer(game + 0x3326740);
    uint32_t n = 0;
    *recs = 0;
    if (!m || !ReadAt(m + 0x20, &n, 4) || n > 16384 || !(*recs = Pointer(m + 0x60))) return 0;
    return n;
}
/* how many enemies target e and you; how many perceivers' lists hold e (of the perceivers of enemies with a target) */
static void Count(uint32_t e, int* onIt, int* onYou, int* lists)
{
    uintptr_t recs;
    uint32_t n = Behaviours(&recs), me = atomic_load(&g_avatar);
    *onIt = *onYou = *lists = 0;
    uint32_t seen[256];
    int nseen = 0;
    for (uint32_t k = 0; k < n; k++)
    {
        uintptr_t r = recs + 0x1F8ull * k;
        uint32_t t = 0, perceiver = 0;
        uint8_t has = 0;
        if (!ReadAt(r + 0x78, &has, 1) || !has || !ReadAt(r + 0x18, &t, 4) || !t) continue;
        if (t == e) (*onIt)++;
        if (t == me) (*onYou)++;
        if (!ReadAt(r + 0x68, &perceiver, 4) || !perceiver) continue;
        int dup = 0;
        for (int j = 0; j < nseen; j++) dup |= seen[j] == perceiver;
        if (dup || nseen >= 256) continue;
        seen[nseen++] = perceiver;
        uintptr_t pr = PerceptionOf(perceiver);
        uint32_t c = 0;
        if (!pr || !ReadAt(pr + 0x310, &c, 4) || c > 16) continue;
        for (uint32_t j = 0; j < c; j++) { uint32_t id = 0; if (ReadAt(pr + 0x318 + 0x50u * j, &id, 4) && id == e) { (*lists)++; break; } }
    }
}
static int Taunt(uint32_t e, const char* why)
{
    float p[3];
    uint32_t me = atomic_load(&g_avatar);
    if (!e || !me || !EntityPos(e, p)) { Log("%s: the decoy %u's position is not readable (or your Helldiver unknown): no taunt", why, e); return 0; }
    int32_t hp = 0;
    uint32_t life = 0;
    if (!HealthOf(e, &hp, &life) || hp <= 0 || life) { Log("%s: decoy %u has no health (or is dead): no taunt (onto a smoke grenade it crashed the game)", why, e); return 0; }
    uintptr_t recs;
    uint32_t n = Behaviours(&recs);
    int found = 0, added = 0, full = 0, set = 0, had = 0;
    for (uint32_t k = 0; k < n; k++)
    {
        uintptr_t r = recs + 0x1F8ull * k;
        uint8_t ent[0x50], has = 0;
        uint32_t perceiver = 0;
        if (!ReadAt(r + 0x18, ent, sizeof ent) || *(uint32_t*)ent != me || !ReadAt(r + 0x78, &has, 1) || !has) continue;
        found++;
        ReadAt(r + 0x68, &perceiver, 4);
        *(uint32_t*)ent = e;
        memcpy(ent + 4, p, 12);
        uintptr_t pr = PerceptionOf(perceiver);
        if (pr)
        {
            uint32_t c = 0, there = 0;
            if (ReadAt(pr + 0x310, &c, 4) && c <= 16)
            {
                for (uint32_t j = 0; j < c; j++) { uint32_t id = 0; if (ReadAt(pr + 0x318 + 0x50u * j, &id, 4) && id == e) there = 1; }
                if (there) had++;
                else if (c < 16 && !hf->write(pr + 0x318 + 0x50u * c, ent, sizeof ent)) { uint32_t c1 = c + 1; if (!hf->write(pr + 0x310, &c1, 4)) added++; }
                else full++;
            }
        }
        if (!hf->write(r + 0x18, ent, sizeof ent)) set++;
    }
    Log("%s: taunt onto decoy %u: %d enemies had you; %d now have the decoy (its entry added to %d lists, %d had it, %d full)", why, e, found, set, added, had, full);
    return set;
}

/* ---- the decoys --------------------------------------------------------------------------------------------------- */
static Decoy* Free(void)
{
    Decoy* old = NULL;
    for (int i = 0; i < DECOYS; i++) { if (!g_d[i].entity) return &g_d[i]; if (!old || g_d[i].since < old->since) old = &g_d[i]; }
    Log("six decoys out: the oldest (%u) is forgotten", old->entity);
    memset(old, 0, sizeof *old);
    return old;
}
static Decoy* DecoyOf(uint32_t e) { for (int i = 0; i < DECOYS; i++) if (e && g_d[i].entity == e) return &g_d[i]; return NULL; }
static void Status(Decoy* d, const char* when)
{
    int onIt, onYou, lists;
    int32_t hp = -1;
    uint32_t life = 9;
    float p[3], me[3];
    int pos = EntityPos(d->entity, p);
    int health = HealthOf(d->entity, &hp, &life);
    double dist = pos && PlayerPose(me, NULL) ? sqrt(Dist2(me, p)) : -1;
    Count(d->entity, &onIt, &onYou, &lists);
    Log("%s %s %u +%.1f s: %d enemies target it, %d target you; %d lists hold it; position %s (%.0f m from you); health %s %d (life %u)", when, kKind[d->kind], d->entity,
        g_now - d->since, onIt, onYou, lists, pos ? "read" : "GONE", dist, health ? "read" : "none", hp, life);
}
static void SpawnFrame(void)
{
    if (g_want < 0) return;
    int r = KbLoadFor(kRes[g_want]);
    if (r != HF_PACKAGE_RESIDENT)
    {
        if (!r || g_now - g_wantSince > 8) { Log("End: the %s's package did not load (%d)", kKind[g_want], r); g_want = -1; }
        return;
    }
    float me[3], aim[3], at[3];
    if (!PlayerPose(me, aim)) { Log("End: your Helldiver is not readable"); g_want = -1; return; }
    at[0] = me[0] + aim[0] * 15; at[1] = me[1] + aim[1] * 15; at[2] = me[2] + 0.5f;
    uint32_t e = KbSpawnEntity(kRes[g_want], at, kKind[g_want]);
    if (e)
    {
        Decoy* d = Free();
        d->entity = e; d->kind = g_want; d->since = g_now; d->tauntAt = g_now + 1; d->reportUntil = g_now + 13;
        Log("End: %s spawned 15 m in front of you: entity %u; the taunt in 1 s", kKind[g_want], e);
        g_kind = (g_want + 1) % K_N;
        Log("  the next End: %s", kKind[g_kind]);
    }
    g_want = -1;
}
static void DecoyFrame(void)
{
    static double next, nextRe;
    int re = g_retaunt && g_now >= nextRe;
    if (re) nextRe = g_now + 3;
    for (int i = 0; i < DECOYS; i++)
    {
        Decoy* d = &g_d[i];
        if (!d->entity) continue;
        if (!d->watchOnly && !d->taunted && g_now >= d->tauntAt) { d->taunted = 1; Taunt(d->entity, "taunt"); }
        else if (!d->watchOnly && d->taunted && re) Taunt(d->entity, "re-taunt (every 3 s)");
    }
    if (g_now < next) return;
    next = g_now + 0.5;
    static int half;
    half = !half;
    for (int i = 0; i < DECOYS; i++)
    {
        Decoy* d = &g_d[i];
        if (!d->entity || g_now > d->reportUntil) continue;
        if (d->watchOnly || half) Status(d, d->watchOnly ? "your TM-1" : "decoy");   /* thrown TM-1 every 0.5 s, decoys every 1 s */
    }
}

/* the TM-1's own hits are cancelled (its blast still shows): dealt by, or owned by, a lure decoy of ours */
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* ev, void* user)
{
    HfDamageEvent* x = &ev->damage;
    if (!hf->entity_of_network) return;
    uint32_t by = NetOk(x->dealer) ? hf->entity_of_network(self, x->dealer) : 0, own = NetOk(x->owner) ? hf->entity_of_network(self, x->owner) : 0;
    Decoy* d = DecoyOf(by);
    if (!d) d = DecoyOf(own);
    if (!d || d->kind != K_LURE || d->watchOnly) return;
    ev->cancel = 1;
    static unsigned n;
    if (n++ < 20) Log("  the lure decoy %u's hit cancelled: target %u, %d damage", d->entity, x->target, x->amount);
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != HF_ENTITY_TM1_LURE_MINE || !g_inMission) return;
    if (DecoyOf(s->entity) || (g_want == K_LURE)) return;
    /* not one we asked for (ours are kept after the spawn call): a TM-1 you threw. Kept a little later (KbSpawnEntity's
     * return), so a spawn of ours seen here first is fixed up there: it is marked as ours when SpawnFrame keeps it */
    Decoy* d = Free();
    d->entity = s->entity; d->kind = K_LURE; d->since = g_now; d->watchOnly = 1; d->reportUntil = g_now + 30;
    Log("a TM-1 Lure Mine appeared (entity %u, not ours): watched for 30 s, no taunt", s->entity);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    Decoy* d = DecoyOf(k->victim);
    if (d) { Status(d, "KILLED:"); d->reportUntil = 0; }
}

/* at the game's start: which components each kind has */
static void Components(void)
{
    static const char* const comp[] = {"HealthComponentData", "FactionComponentData", "UnitComponentData", "TagComponentData", "SpottableComponentData",
                                       "VisibilityMaskComponentData", "DetectorComponentData", "TargetingComponentData", "GuidanceTargetComponentData",
                                       "SensorEyeComponentData", "BehaviorComponentData", "ExplosiveComponentData", "ThrowableComponentData",
                                       "StickyComponentData", "MinefieldComponentData", "CollisionEventComponentData", "AiEnemyComponentData", NULL};
    if (!hf->component_record) { Log("component_record is not available: no component list"); return; }
    for (int k = 0; k < K_N; k++)
    {
        char line[700];
        int n = 0;
        for (int c = 0; comp[c]; c++)
        {
            uint32_t stride = 0;
            uintptr_t r = hf->component_record(comp[c], kRes[k], &stride);
            if (r) n += snprintf(line + n, sizeof line - n, " %s", comp[c]);
        }
        Log("components of %s: %s", kKind[k], n ? line : " (none of the list)");
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[4];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        for (int i = 0; i < DECOYS; i++) if (g_d[i].entity) memset(&g_d[i], 0, sizeof g_d[i]);
        g_want = -1;
        return;
    }
    int f = Focused();
    int k[4] = {f && (GetAsyncKeyState(VK_INSERT) & 0x8000), f && (GetAsyncKeyState(VK_END) & 0x8000), f && (GetAsyncKeyState(VK_HOME) & 0x8000),
                f && (GetAsyncKeyState(VK_DELETE) & 0x8000)};
    if (k[0] && !prev[0]) { g_kind = (g_kind + 1) % K_N; Log("Insert: the decoy is now: %s", kKind[g_kind]); }
    if (k[1] && !prev[1] && g_want < 0) { g_want = g_kind; g_wantSince = g_now; Log("End: a %s: its package first", kKind[g_kind]); }
    if (k[2] && !prev[2]) { g_retaunt = !g_retaunt; Log("Home: re-taunt every 3 s %s", g_retaunt ? "ON" : "OFF"); }
    if (k[3] && !prev[3])
        for (int i = 0; i < DECOYS; i++)
            if (g_d[i].entity)
            {
                Status(&g_d[i], "Delete:");
                if (!g_d[i].watchOnly) Log("  taken away: %s", KbRemoveEntity(g_d[i].entity, kRes[g_d[i].kind]) ? "yes" : "refused");
                memset(&g_d[i], 0, sizeof g_d[i]);
            }
    memcpy(prev, k, sizeof prev);
    SpawnFrame();
    DecoyFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    Log("ready: in a mission, Insert cycles the decoy (now: %s), End spawns it 15 m ahead and taunts, Home re-taunt every 3 s, Delete takes them away. "
        "A TM-1 you throw is watched with no taunt.", kKind[g_kind]);
}
static void EntitiesReady(HfMod* mod, HfEvent event, void* user) { Components(); }
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Decoy Probe " VERSION ": research for a ghost-play decoy (can enemies target any entity?)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    int ok = api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && !hf_on_damage_pre(mod, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
