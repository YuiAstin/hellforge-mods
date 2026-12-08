/* Boss Probe (yui.boss-probe): research for a boss enemy built on the SEAF trooper (Hina, the Gehenna Prefect). Can a
 * mod spawn a SEAF trooper that fights for the enemy: shoots the Helldivers, is left alone by the enemies, and keeps
 * its side? Changes nothing else.
 *
 *   Ctrl+Alt+H  spawn the boss 20 m ahead of you: a SEAF trooper put on the side of the nearest enemy (its faction
 *               mask; none known: mask 2), taking a twentieth of every hit (a stand-in for boss health)
 *   Ctrl+Alt+J  take the boss away
 *
 * The side: the faction mask writer and perceiver sync Faction Probe found (FactionManager +0x12050 / +0x12078;
 * game.dll 0x8D61C0 writes and sends a mask, 0x886070 copies it into the perceiver). An enemy targets what shares no
 * bit with it. The boss's mask is checked every 0.5 s and written again if the game changed it (the log counts it).
 * Every second for 2 minutes the log says where it is, its mask and perceiver, the hits it dealt to you and to others,
 * and the hits it took from you and from enemies. Solo or host. */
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
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

#define SEAF UINT64_C(0x75F7E96AF7DCD303)   /* cha_battlefront_seaf, the SEAF trooper */
#define TOUGHNESS 0.05f                     /* the boss takes this share of every hit */

typedef void (*SetMaskFn)(void* unused, uint32_t entity, uint32_t mask);
typedef void (*SyncPerceiverFn)(void* unused, uint32_t entity);
static SetMaskFn g_setMask;
static SyncPerceiverFn g_syncPerceiver;

static struct
{
    uint32_t entity, mask, rewrites, toPlayer, toOthers, fromPlayer, fromOthers, foes;
    double until, next, nextCheck;
    float start[3];
    double taken;
} g_boss;
static int g_pending;
static double g_pendingUntil;
static float g_pendingAt[3];
static uint32_t g_pendingMask;

/* ---- factions ---- */
static uintptr_t MaskSlot(uint32_t e)
{
    uintptr_t fm = Pointer(game + 0x3326CB8);
    uint32_t idx;
    uintptr_t masks = fm ? Pointer(fm + 0x12078) : 0;
    if (!masks || !Lookup(fm + 0x12050, e, 1u << 20, &idx) || idx > 1u << 20) return 0;
    return masks + 4u * idx;
}
static int MaskOf(uint32_t e, uint32_t* mask)
{
    uintptr_t a = MaskSlot(e);
    uint8_t b[4];
    if (!a || !ReadAt(a, b, 4)) return 0;
    *mask = Word(b);
    return 1;
}
static uintptr_t Perceiver(uint32_t e)
{
    uintptr_t pm = Pointer(game + 0x3326548);
    uint32_t idx;
    uintptr_t recs = pm ? Pointer(pm + 0x50) : 0;
    if (!recs || !Lookup(pm + 0x30, e, 1u << 16, &idx) || idx > 1u << 16) return 0;
    return recs + 0x13F8u * idx;
}
static void PerceiverText(uint32_t e, char* out, size_t n)
{
    uintptr_t p = Perceiver(e);
    uint8_t b[8];
    if (!p) { snprintf(out, n, "no perceiver"); return; }
    if (!ReadAt(p + 0x13E8, b, 8)) { snprintf(out, n, "perceiver unreadable"); return; }
    snprintf(out, n, "perceiver mask %u, flags 0x%X", Word(b), Word(b + 4));
}
static int SetSide(uint32_t e, uint32_t mask)
{
    if (!g_setMask || !MaskSlot(e)) return 0;
    g_setMask(NULL, e, mask);
    if (g_syncPerceiver && Perceiver(e)) g_syncPerceiver(NULL, e);
    return 1;
}

/* the nearest living enemy's mask: the side the boss joins */
static int EnemyMask(uint32_t* mask, uint64_t* res)
{
    float me[3], best = 1e12f;
    int found = 0;
    if (!PlayerPose(me, NULL)) return 0;
    for (int i = 0; i < FOES; i++)
    {
        uint8_t d[24];
        float p[3];
        uint32_t e = g_foe[i], m;
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p) || !Alive(e)) continue;
        if (!MaskOf(e, &m) || !m || (m & 1)) continue;
        float d2 = Dist2(p, me);
        if (d2 < best) { best = d2; *mask = m; *res = g_foeRes[i]; found = 1; }
    }
    return found;
}

/* ---- the boss ---- */
static void Report(const char* why)
{
    uint8_t d[24];
    float p[3], me[3] = {0};
    uint32_t mask = 0;
    char per[64];
    int haveMe = PlayerPose(me, NULL);
    if (!Descriptor(g_boss.entity, d) || Quad(d) != SEAF || !UnitNode(Word(d + 12), 0, p)) { Log("boss %u: gone (%s)", g_boss.entity, why); g_boss.entity = 0; return; }
    int has = MaskOf(g_boss.entity, &mask);
    PerceiverText(g_boss.entity, per, sizeof per);
    Log("boss %u (%s): %.1f m from you, moved %.1f m; mask %s%u (wanted %u, rewritten %u times), %s; hit you %u, hit others %u; "
        "hit by you %u, by others %u; damage taken %.0f (after the 1/20)",
        g_boss.entity, why, haveMe ? sqrtf(Dist2(p, me)) : -1.0f, sqrtf(Dist2(p, g_boss.start)), has ? "" : "? ", mask, g_boss.mask,
        g_boss.rewrites, per, g_boss.toPlayer, g_boss.toOthers, g_boss.fromPlayer, g_boss.fromOthers, g_boss.taken);
}

static void BossFrame(void)
{
    if (!g_boss.entity) return;
    if (g_now >= g_boss.nextCheck)
    {
        uint32_t m = 0;
        g_boss.nextCheck = g_now + 0.5;
        if (MaskOf(g_boss.entity, &m) && m != g_boss.mask)
        {
            Log("boss %u: its mask became %u: written back to %u", g_boss.entity, m, g_boss.mask);
            SetSide(g_boss.entity, g_boss.mask);
            g_boss.rewrites++;
        }
    }
    if (g_now >= g_boss.next && g_now <= g_boss.until) { g_boss.next = g_now + 1; Report("watch"); }
}

static void KeySpawn(void)
{
    float me[3], aim[3];
    uint64_t res = 0;
    if (g_boss.entity) { Log("Ctrl+Alt+H: a boss is out already (Ctrl+Alt+J takes it away)"); return; }
    if (!PlayerPose(me, aim)) { Log("Ctrl+Alt+H: you are not readable (fire a shot first)"); return; }
    g_pendingMask = 2;
    if (EnemyMask(&g_pendingMask, &res)) Log("Ctrl+Alt+H: the nearest enemy (0x%016llX) has mask %u: the boss joins it", (unsigned long long)res, g_pendingMask);
    else Log("Ctrl+Alt+H: no enemy known nearby: the boss takes mask 2");
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (h < 0.01f) { aim[0] = 1; aim[1] = 0; h = 1; }
    g_pendingAt[0] = me[0] + aim[0] / h * 20; g_pendingAt[1] = me[1] + aim[1] / h * 20; g_pendingAt[2] = me[2] + 1;
    g_pending = 1;
    g_pendingUntil = g_now + 6;
}

static void SpawnFrame(void)
{
    if (!g_pending) return;
    int r = KbLoadFor(SEAF);
    if (r == HF_PACKAGE_LOADING && g_now < g_pendingUntil) return;
    g_pending = 0;
    if (r != HF_PACKAGE_RESIDENT) { Log("boss: the SEAF trooper's package did not load (%d)", r); return; }
    uint32_t e = KbSpawnEntity(SEAF, g_pendingAt, "the boss");
    if (!e) return;
    uint32_t before = 0;
    char per[64];
    int had = MaskOf(e, &before);
    memset(&g_boss, 0, sizeof g_boss);
    g_boss.entity = e;
    g_boss.mask = g_pendingMask;
    g_boss.until = g_now + 120;
    memcpy(g_boss.start, g_pendingAt, sizeof g_boss.start);
    int ok = SetSide(e, g_pendingMask);
    PerceiverText(e, per, sizeof per);
    Log("boss %u spawned at %.1f %.1f %.1f: mask %s%u -> %u (%s), %s", e, g_pendingAt[0], g_pendingAt[1], g_pendingAt[2],
        had ? "" : "(not yet in the faction map) ", before, g_pendingMask, ok ? "written" : "NOT written: retried every 0.5 s", per);
}

static void KeyRemove(void)
{
    if (!g_boss.entity) { Log("Ctrl+Alt+J: no boss out"); return; }
    Report("taken away");
    if (!KbRemoveEntity(g_boss.entity, SEAF)) Log("Ctrl+Alt+J: boss %u could not be taken away", g_boss.entity);
    g_boss.entity = 0;
}

/* ---- events ---- */
static uint32_t EntityOfNet(uint32_t net) { return NetOk(net) && hf->entity_of_network ? hf->entity_of_network(self, net) : 0; }
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)info;
    HfDamageEvent* d = &e->damage;
    if (!g_boss.entity) return;
    uint32_t me = atomic_load(&g_avatar);
    uint32_t dealer = EntityOfNet(d->dealer), owner = EntityOfNet(d->owner);
    int byMe = me && (dealer == me || owner == me || Mine(d->dealer));
    int byBoss = dealer == g_boss.entity || owner == g_boss.entity;
    if (d->target == g_boss.entity && !byBoss)
    {
        if (byMe) g_boss.fromPlayer++; else g_boss.fromOthers++;
        d->amount *= TOUGHNESS;
        g_boss.taken += d->amount;
    }
    else if (byBoss && d->target != g_boss.entity)
    {
        if (d->target == me) g_boss.toPlayer++; else g_boss.toOthers++;
    }
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    uint32_t v = ((const HfKillEvent*)info)->victim;
    DropFoe(v);
    if (v == g_boss.entity && v) { Report("killed"); g_boss.entity = 0; }
}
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
    static int prev[2];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was) { memset(g_foe, 0, sizeof g_foe); memset(&g_boss, 0, sizeof g_boss); g_pending = 0; }
        return;
    }
    int mods = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
    int k[2] = {mods && (GetAsyncKeyState('H') & 0x8000), mods && (GetAsyncKeyState('J') & 0x8000)};
    if (k[0] && !prev[0]) KeySpawn();
    if (k[1] && !prev[1]) KeyRemove();
    memcpy(prev, k, sizeof prev);
    SpawnFrame();
    BossFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    if (hf->code_matches(game + 0x8D61C0, "41 56 48 83 ec 20 3b 15 ?? ?? ?? ?? 45 8b f0 4c 8b 15 e2 0a a5 02") &&
        hf->code_matches(game + 0x8D625B, "ba bf 2c 08 d7 49 8b 82 78 20 01 00 44 89 34 88"))
        g_setMask = (SetMaskFn)(game + 0x8D61C0);
    if (hf->code_matches(game + 0x886070, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 56 41 57 44 8b 05 ?? ?? ?? ?? 45 33 d2 48 8b 1d af 04 aa 02"))
        g_syncPerceiver = (SyncPerceiverFn)(game + 0x886070);
    Log("faction setter %s, perceiver sync %s", g_setMask ? "ready" : "off (not the reviewed code)", g_syncPerceiver ? "ready" : "off (not the reviewed code)");
    Log("ready: in a mission, fire a shot, then Ctrl+Alt+H spawns the boss 20 m ahead, Ctrl+Alt+J takes it away");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Boss Probe " VERSION ": a SEAF trooper on the enemy's side (research)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
