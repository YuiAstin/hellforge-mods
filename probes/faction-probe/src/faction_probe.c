/* Faction Probe (research, Yui 2026-11-30): can a mod spawn an enemy where it wants, turn an enemy to the Helldivers'
 * side, and put the player on another faction's side? Not a release.
 *
 *   Ctrl+Alt+F1  spawn an enemy 15 m ahead: the kind of the nearest enemy (its package is in), else a Hive Guard
 *   Ctrl+Alt+F2  turn the nearest enemy (within 40 m) to the Helldivers' side (up to 8)
 *   Ctrl+Alt+F3  the player's own side: its own mask, then 2, 4, 8, then its own again
 *
 * What it rests on (static research, game.dll build 25480438):
 * - Factions: FactionManager *(game+0x3326CB8): entity -> index map at +0x12050 (entries, count +0x12058, empty key
 *   +0x1205C, multiplier +0x12060), a u32 mask per index at *(+0x12078). Bit 0 is the Helldivers' side; the game sets
 *   0, 1, 2, 4, 8. An enemy's perception sorts what it sees: targets where its mask and theirs share no bit (theirs not
 *   0), friends where they share one.
 * - 0x8D61C0(unused, entity, mask) writes an entity's mask and sends it on (0xFD97E0, the hash 0xD7082CBF). It does
 *   not check the entity is in the map (a missing one writes at index -1): checked here first.
 * - 0x886070(unused, entity) copies the mask into the entity's perceiver: the perception manager *(game+0x3326548),
 *   its entity -> index map at +0x30 (count +0x38, empty +0x3C, multiplier +0x40), records of 0x13F8 bytes at
 *   *(+0x50), the mask copy at +0x13E8, the gather flags at +0x13EC (bit 0 targets, bit 1 friends). It does not check
 *   either: checked here first.
 * - Spawning: RequestEntitySpawn through the kit base's KbSpawnEntity (Andoris's stick bugs), its package first.
 *
 * Damage between the player and a turned enemy is cancelled both ways (the faction does not decide damage: SEAF hurt
 * the player). Every 0.5 s for 20 s after a spawn or a turn the log says where it is, its mask and perceiver mask, and
 * what it hit and what hit it. Solo or host.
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

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

typedef void (*SetMaskFn)(void* unused, uint32_t entity, uint32_t mask);
typedef void (*SyncPerceiverFn)(void* unused, uint32_t entity);
static SetMaskFn g_setMask;
static SyncPerceiverFn g_syncPerceiver;

#define WATCH 12
typedef struct Watch
{
    uint32_t entity, oldMask, hitsDealt, hitsTaken, toPlayer, fromPlayer, cancelled;
    uint64_t res;
    double until, next;
    int turned;
    float start[3];
} Watch;
static Watch g_watch[WATCH];
static uint32_t g_playerMaskOwn;
static int g_playerStep, g_playerMaskKnown;
static uint64_t g_pendingRes;
static double g_pendingUntil;
static float g_pendingAt[3];

/* ---- factions -------------------------------------------------------------------------------------------------- */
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

/* ---- what to watch --------------------------------------------------------------------------------------------- */
static Watch* WatchOf(uint32_t e)
{
    for (int i = 0; i < WATCH; i++) if (g_watch[i].entity == e && e) return &g_watch[i];
    return NULL;
}
static Watch* AddWatch(uint32_t e, uint64_t res, int turned, uint32_t oldMask)
{
    Watch* w = WatchOf(e);
    if (!w) for (int i = 0; i < WATCH && !w; i++) if (!g_watch[i].entity || g_now > g_watch[i].until + 60) w = &g_watch[i];
    if (!w) w = &g_watch[0];
    memset(w, 0, sizeof *w);
    w->entity = e; w->res = res; w->turned = turned; w->oldMask = oldMask;
    w->until = g_now + 20; w->next = g_now;
    uint8_t d[24];
    if (Descriptor(e, d)) UnitNode(Word(d + 12), 0, w->start);
    return w;
}
static void WatchFrame(void)
{
    float me[3] = {0};
    int haveMe = PlayerPose(me, NULL);
    for (int i = 0; i < WATCH; i++)
    {
        Watch* w = &g_watch[i];
        if (!w->entity || g_now < w->next || g_now > w->until) continue;
        w->next = g_now + 0.5;
        uint8_t d[24];
        float p[3];
        uint32_t mask = 0;
        char per[64];
        if (!Descriptor(w->entity, d) || Quad(d) != w->res || !UnitNode(Word(d + 12), 0, p))
        { Log("watch %u: gone", w->entity); w->entity = 0; continue; }
        int hasMask = MaskOf(w->entity, &mask);
        PerceiverText(w->entity, per, sizeof per);
        Log("watch %u (%s): %.1f m from you, moved %.1f m; mask %s%u, %s; hit others %u, hit you %u, hit by others %u, by you %u, cancelled %u",
            w->entity, w->turned ? "turned" : "spawned", haveMe ? sqrtf(Dist2(p, me)) : -1.0f, sqrtf(Dist2(p, w->start)),
            hasMask ? "" : "? ", mask, per, w->hitsDealt, w->toPlayer, w->hitsTaken, w->fromPlayer, w->cancelled);
    }
}
static uint32_t EntityOfNet(uint32_t net) { return NetOk(net) && hf->entity_of_network ? hf->entity_of_network(self, net) : 0; }
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)info;
    HfDamageEvent* d = &e->damage;
    uint32_t me = atomic_load(&g_avatar);
    uint32_t dealer = EntityOfNet(d->dealer), owner = EntityOfNet(d->owner);
    int byMe = me && (dealer == me || owner == me || Mine(d->dealer));
    Watch* victim = WatchOf(d->target);
    Watch* attacker = WatchOf(owner) ? WatchOf(owner) : WatchOf(dealer);
    if (victim)
    {
        if (byMe) victim->fromPlayer++; else victim->hitsTaken++;
        if (byMe && victim->turned) { e->cancel = 1; victim->cancelled++; }
    }
    if (attacker && attacker != victim)
    {
        if (d->target == me) attacker->toPlayer++; else attacker->hitsDealt++;
        if (d->target == me && attacker->turned) { e->cancel = 1; attacker->cancelled++; }
    }
}

/* ---- the keys -------------------------------------------------------------------------------------------------- */
static int Nearest(float maxM, int unturned, uint32_t* out, uint64_t* res)
{
    float me[3], best = maxM * maxM;
    if (!PlayerPose(me, NULL)) return 0;
    *out = 0;
    for (int i = 0; i < FOES; i++)
    {
        uint8_t d[24];
        float p[3];
        uint32_t e = g_foe[i];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p) || !Alive(e)) continue;
        Watch* w = WatchOf(e);
        if (unturned && w && w->turned) continue;
        float d2 = Dist2(p, me);
        if (d2 < best) { best = d2; *out = e; *res = g_foeRes[i]; }
    }
    return *out != 0;
}
static void KeySpawn(void)
{
    float me[3], aim[3];
    uint32_t nearest = 0;
    uint64_t res = HF_ENTITY_HIVE_GUARD;
    if (!PlayerPose(me, aim)) { Log("Ctrl+Alt+F1: you are not readable (fire a shot first)"); return; }
    if (Nearest(200, 0, &nearest, &res)) Log("Ctrl+Alt+F1: the nearest enemy's kind: 0x%016llX", (unsigned long long)res);
    else Log("Ctrl+Alt+F1: no enemy known nearby: a Hive Guard");
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (h < 0.01f) { aim[0] = 1; aim[1] = 0; h = 1; }
    g_pendingAt[0] = me[0] + aim[0] / h * 15; g_pendingAt[1] = me[1] + aim[1] / h * 15; g_pendingAt[2] = me[2] + 1;
    /* a metre over where you stand, 15 m ahead (it drops to the ground; Andoris's stick bugs are made the same way) */
    g_pendingRes = res;
    g_pendingUntil = g_now + 6;
}
static void SpawnFrame(void)
{
    if (!g_pendingRes) return;
    int r = KbLoadFor(g_pendingRes);
    if (r == HF_PACKAGE_LOADING && g_now < g_pendingUntil) return;
    uint64_t res = g_pendingRes;
    g_pendingRes = 0;
    if (r != HF_PACKAGE_RESIDENT) { Log("spawn: its package did not load (%d)", r); return; }
    uint32_t e = KbSpawnEntity(res, g_pendingAt, "the enemy");
    if (!e) return;
    uint32_t mask = 0;
    char per[64];
    int has = MaskOf(e, &mask);
    PerceiverText(e, per, sizeof per);
    Log("spawned entity %u (0x%016llX) at %.1f %.1f %.1f: mask %s%u, %s", e, (unsigned long long)res, g_pendingAt[0], g_pendingAt[1], g_pendingAt[2],
        has ? "" : "(not yet in the faction map) ", mask, per);
    AddWatch(e, res, 0, mask);
}
static void KeyTurn(void)
{
    uint32_t e = 0, mask = 0;
    uint64_t res = 0;
    int turned = 0;
    for (int i = 0; i < WATCH; i++) if (g_watch[i].entity && g_watch[i].turned) turned++;
    if (turned >= 8) { Log("Ctrl+Alt+F2: 8 are turned already"); return; }
    if (!Nearest(40, 1, &e, &res)) { Log("Ctrl+Alt+F2: no enemy within 40 m (or none known: they are learned as they spawn)"); return; }
    if (!MaskOf(e, &mask)) { Log("Ctrl+Alt+F2: entity %u is not in the faction map: left alone", e); return; }
    char before[64], after[64];
    PerceiverText(e, before, sizeof before);
    if (!SetSide(e, 1)) { Log("Ctrl+Alt+F2: the faction setter is not ready"); return; }
    uint32_t now = 0;
    MaskOf(e, &now);
    PerceiverText(e, after, sizeof after);
    Log("Ctrl+Alt+F2: turned entity %u (0x%016llX): mask %u -> %u; %s -> %s", e, (unsigned long long)res, mask, now, before, after);
    AddWatch(e, res, 1, mask);
}
static void KeyPlayer(void)
{
    static const uint32_t kSteps[4] = {2, 4, 8, 0};
    uint32_t me = atomic_load(&g_avatar), mask = 0;
    char before[64], after[64];
    if (!me || !MaskOf(me, &mask)) { Log("Ctrl+Alt+F3: your Helldiver is not in the faction map (fire a shot first)"); return; }
    if (!g_playerMaskKnown || g_playerStep == 0) { g_playerMaskOwn = mask; g_playerMaskKnown = 1; }
    uint32_t want = g_playerStep < 3 ? kSteps[g_playerStep] : g_playerMaskOwn;
    PerceiverText(me, before, sizeof before);
    SetSide(me, want);
    uint32_t now = 0;
    MaskOf(me, &now);
    PerceiverText(me, after, sizeof after);
    Log("Ctrl+Alt+F3: your side: mask %u -> %u%s; %s -> %s", mask, now, g_playerStep == 3 ? " (your own again)" : "", before, after);
    g_playerStep = (g_playerStep + 1) % 4;
}

/* ---- events and the frame -------------------------------------------------------------------------------------- */
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    uint32_t v = ((const HfKillEvent*)info)->victim;
    DropFoe(v);
    Watch* w = WatchOf(v);
    if (w) { Log("watch %u (%s): killed", v, w->turned ? "turned" : "spawned"); w->entity = 0; }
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
    static int prev[3];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was) { memset(g_foe, 0, sizeof g_foe); memset(g_watch, 0, sizeof g_watch); g_playerStep = 0; g_playerMaskKnown = 0; g_pendingRes = 0; }
        return;
    }
    int mods = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
    int k[3] = {mods && (GetAsyncKeyState(VK_F1) & 0x8000), mods && (GetAsyncKeyState(VK_F2) & 0x8000), mods && (GetAsyncKeyState(VK_F3) & 0x8000)};
    if (k[0] && !prev[0]) KeySpawn();
    if (k[1] && !prev[1]) KeyTurn();
    if (k[2] && !prev[2]) KeyPlayer();
    memcpy(prev, k, sizeof prev);
    SpawnFrame();
    WatchFrame();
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
    Log("ready: in a mission, Ctrl+Alt+F1 spawn an enemy 15 m ahead, Ctrl+Alt+F2 turn the nearest enemy to your side, Ctrl+Alt+F3 your own side (2, 4, 8, back)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Faction Probe " VERSION ": research (spawning enemies, turning them, the player's side)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
