/* Companion Probe (yui.companion-probe): research for a companion character (Yui, 2026-12-26: "like another player is
 * joining"; route C first: a real Helldiver nobody plays, so the player's armour and animations come for free; a plain
 * SEAF trooper if that does not work).
 *
 * The question: can the game hold a second Helldiver (the avatar's entity resource, 0x4D1C334D294DFA97) that no player
 * owns? Spawned by resource as the kit base spawns anything (RequestEntitySpawn).
 *
 * In a mission (solo):
 *   Ctrl+Shift+O   a Helldiver 3 m in front of you (one at a time)
 *   Ctrl+Shift+L   takes it away
 * For 20 s the log says, twice a second: whether the entity still reads as a Helldiver, its unit, where it is, its
 * health, whether it has an inventory record and what is in it; everything that spawns within 3 s of the call (armour,
 * a cape, weapons?); and every hit it takes. A crash is one of the possible answers: modloader.log has it.
 * Nothing is written to it and nothing drives it yet.
 *
 * 0.1.1 (Yui: test it through the Game Bridge): the two keys also come from a file, since the bridge's keys go to the
 * game itself and not to Windows' key state: %LOCALAPPDATA%\HellForgeMods\companion-probe.txt holding
 * "<number> spawn" or "<number> remove", done once per number (a number already there at the start is skipped).
 *   Played through the bridge: it exists (a body, 138 health, an inventory with its weapons, your look), stands idle,
 *   takes a hit and dies, and goes when removed; no crash.
 *
 * 0.2.0, making it follow (nothing drives a Helldiver no player owns, so the probe does). File words "<number> follow
 * <m>", m the way it is moved while more than 3 m from you (toward a point 2 m behind you), 0 off:
 *   1  its velocity set toward you each frame (4.5 m/s): does the game walk it?
 *   2  its position stepped each frame, velocity zero: it slides
 *   3  as 2, with the jog event while it moves and idle when it stops
 *   4  as 3, and its root turned to face the way it moves (the unit's local rotation)
 * Its place is read from its unit now (0.1.x read none). Every 0.5 s: where it is, how far, and how fast it really went.
 *   Played: 1 does nothing; 2 to 4 move it at the speed asked (whether it jogs and turns was out of the camera's view).
 *
 * 0.3.0 (Yui: "can you try giving it an AI like seafs"): two more entities, made when the game starts (add_entity):
 *   kind 1 "ai"     the Helldiver with the SEAF trooper's AI records added (parts: Behavior, AiEnemy, SensorEye)
 *   kind 2 "body"   the SEAF trooper (its AI, health and all) wearing the Helldiver's model (model_from)
 * File words "<number> spawn <kind>" (0 the plain Helldiver as before). The log says what each became, whether it has a
 * behaviour record, and each 0.5 s where it is and whether it walks by itself. Either may hang or crash the game. */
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
#define VERSION "0.3.0"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

static uint32_t g_pup, g_pupNet;
#define SEAF UINT64_C(0x75F7E96AF7DCD303)
static uint64_t g_kindRes[3] = {AVATAR, 0, 0}, g_pupRes = AVATAR;
static int g_kind;
static double g_pupSince, g_nextLine, g_callAt = -100;
static int g_want, g_hits, g_lines;
static double g_wantSince;

static int g_follow, g_moving = -1;
static float g_last[3];
static double g_lastAt;
static int PupPos(float p[3]) { uint32_t u = UnitOf(g_pup); return u && UnitNode(u, 0, p); }
static uintptr_t InventoryRec(uint32_t e)
{
    uintptr_t m = (uintptr_t)hf_global_InventoryManager(self), records;
    uint32_t i;
    if (!m || !Lookup(m + 0x28, e, 1048576, &i) || i >= 65536 || !(records = Pointer(m + 0x50))) return 0;
    return records + 0x30ull * i;
}
static void Line(const char* why)
{
    uint8_t d[24];
    float me[3], p[3] = {0, 0, 0};
    int32_t hp = -1;
    uint32_t life = 9, w[12] = {0};
    int desc = Descriptor(g_pup, d), pos = PupPos(p), health = HealthOf(g_pup, &hp, &life);
    double went = pos && g_lastAt > 0 && g_now > g_lastAt ? sqrt(Dist2(p, g_last)) / (g_now - g_lastAt) : 0;
    if (pos) { memcpy(g_last, p, sizeof g_last); g_lastAt = g_now; }
    uint32_t unit = UnitOf(g_pup);
    uintptr_t inv = InventoryRec(g_pup);
    if (inv) ReadAt(inv, w, sizeof w);
    double dist = pos && PlayerPose(me, NULL) ? sqrt(Dist2(me, p)) : -1;
    Log("%s (+%.1f s): entity %u: %s; unit %08X (object %p); at %.1f %.1f %.1f (%.1f m from you)%s; %.1f m/s, follow %d; health %d, life %u%s; network %u; %d hits", why, g_now - g_pupSince, g_pup,
        !desc ? "NO descriptor (gone)" : Quad(d) == g_pupRes ? (g_kind == 1 ? "the AI Helldiver" : g_kind == 2 ? "the trooper in her model" : "a Helldiver") : "another resource now", unit, (void*)UnitObject(unit), (double)p[0], (double)p[1], (double)p[2], dist,
        pos ? "" : " (no position)", went, g_follow, hp, life, health ? "" : " (no health record)", g_pupNet, g_hits);
    if (inv) Log("  inventory record: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    else Log("  no inventory record");
    if (g_kind) Log("  walks %d (the game's own mover says); a friend: %s", Walks(g_pup), FriendRes(g_pupRes) ? "yes" : "NO");
}
typedef void (*AnimEventFn)(void*, uint32_t, uint32_t, int, int);
static AnimEventFn g_anim;
static void Anim(uint32_t event)
{
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (g_anim && mgr && g_pup) g_anim(mgr, g_pup, event, 0, 1);
}
static void FollowFrame(float dt)
{
    float me[3], aim[3], p[3];
    if (!g_pup || !g_follow || !g_setPosition || !Alive(g_pup) || !PlayerPose(me, aim) || !PupPos(p)) return;
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    float goal[3] = {me[0], me[1], me[2]};
    if (n > 0.01f) { goal[0] -= aim[0] / n * 2; goal[1] -= aim[1] / n * 2; }
    float d[3] = {goal[0] - p[0], goal[1] - p[1], 0}, dist = sqrtf(d[0] * d[0] + d[1] * d[1]);
    static int away;
    if (dist > 3) away = 1; else if (dist < 1) away = 0;
    float zero[3] = {0, 0, 0};
    int moving = away && dist > 0.2f;
    if (moving)
    {
        float sp = dist > 12 ? 7 : 4.5f, v[3] = {d[0] / dist * sp, d[1] / dist * sp, 0};
        if (g_follow == 1) g_setVelocity(NULL, g_pup, v);
        else
        {
            float to[3] = {p[0] + v[0] * dt, p[1] + v[1] * dt, p[2] + (me[2] - p[2]) * fminf(1, dt * 2)};
            g_setPosition(NULL, g_pup, to);
            g_setVelocity(NULL, g_pup, zero);
        }
        if (g_follow == 4)
        {
            HfFn_UnitSetLocalRotation rot = hf_fn_UnitSetLocalRotation(self);
            float yaw = atan2f(-d[0], d[1]), q[4] = {0, 0, sinf(yaw / 2), cosf(yaw / 2)};
            if (rot) rot(UnitOf(g_pup), 0, q);
        }
    }
    if (g_follow >= 3 && moving != g_moving) { Anim(moving ? 0x6337D460u : 0xFF6F5373u); Log("  follow: %s", moving ? "jog" : "idle"); }
    g_moving = moving;
}
static void SpawnFrame(void)
{
    if (!g_want) return;
    uint64_t res = g_kindRes[g_kind];
    if (!res) { Log("kind %d was refused when the game started: nothing to spawn", g_kind); g_want = 0; return; }
    int r = KbLoadFor(g_kind == 2 ? SEAF : AVATAR);
    if (r == HF_PACKAGE_RESIDENT && g_kind) r = KbLoadFor(SEAF);
    if (r != HF_PACKAGE_RESIDENT)
    {
        if (!r) { Log("the Helldiver's package was refused"); g_want = 0; }
        else if (g_now - g_wantSince > 8) { Log("the Helldiver's package did not load in 8 s"); g_want = 0; }
        return;
    }
    g_want = 0;
    float me[3], aim[3], at[3];
    if (!PlayerPose(me, aim)) { Log("your Helldiver is not readable"); return; }
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (n < 0.01f) { aim[0] = 1; aim[1] = 0; n = 1; }
    at[0] = me[0] + aim[0] / n * 3; at[1] = me[1] + aim[1] / n * 3; at[2] = me[2] + 0.5f;
    Log("asking the game for a Helldiver at %.1f %.1f %.1f (yours: entity %u, network %u); if the log ends here, it crashed in the spawn", (double)at[0], (double)at[1], (double)at[2],
        atomic_load(&g_avatar), g_avatarNet);
    g_callAt = g_now;
    uint32_t e = KbSpawnEntity(res, at, g_kind == 1 ? "a Helldiver with the trooper's AI" : g_kind == 2 ? "a trooper in the Helldiver's model" : "a second Helldiver");
    g_pupRes = res;
    if (!e) return;
    if (e == atomic_load(&g_avatar)) { Log("the game answered with your own Helldiver (entity %u): no second one", e); return; }
    g_pup = e; g_pupSince = g_now; g_nextLine = 0; g_hits = 0; g_lines = 0;
    Line("spawned");
}
static void OnDamage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfDamageEvent* d = (const HfDamageEvent*)info;
    if (!g_pup || d->target != g_pup) return;
    if (g_hits++ < 30) Log("  it was hit: kind %u, element %u, %d damage (dealer %u, owner %u%s)", d->kind, d->element, d->amount, d->dealer, d->owner,
                           d->dealer == g_avatarNet || d->owner == g_avatarNet ? ": YOU" : "");
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (g_pup && s->entity == g_pup) g_pupNet = s->network;
    if (g_now - g_callAt > 3) return;
    static unsigned shown;
    if (shown++ < 60) Log("  spawned near our call: entity %u, resource %016llx, network %u%s", s->entity, (unsigned long long)s->resource, s->network, s->resource == AVATAR ? " (a Helldiver)" : "");
}
static char g_file[MAX_PATH];
static long long g_fileDone = -1;
static int FileAsk(void)   /* 1 spawn, 2 remove, 0 nothing new; follow sets g_follow */
{
    static double at;
    if (!g_file[0] || g_now < at) return 0;
    at = g_now + 0.3;
    FILE* f = fopen(g_file, "rb");
    char word[16] = "";
    long long n = -1;
    if (!f) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    int arg = 0;
    int got = fscanf(f, "%lld %15s %d", &n, word, &arg);
    if (got == 3) got = 2;
    fclose(f);
    if (got != 2 || n < 0) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    if (g_fileDone < 0) { g_fileDone = n; return 0; }   /* what was there at the start */
    if (n <= g_fileDone) return 0;
    g_fileDone = n;
    Log("file: %lld %s", n, word);
    if (!strcmp(word, "spawn")) g_kind = arg >= 0 && arg <= 2 ? arg : 0;
    if (!strcmp(word, "follow")) { g_follow = arg; g_moving = -1; g_pupSince = g_now; Log("follow %d", arg); return 0; }
    return !strcmp(word, "spawn") ? 1 : !strcmp(word, "remove") ? 2 : 0;
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[2];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { FileAsk(); if (g_pup) { Log("mission over: the Helldiver (entity %u) forgotten", g_pup); g_pup = 0; } g_want = 0; return; }
    int f = Focused(), mods = f && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    int k[2] = {mods && (GetAsyncKeyState('O') & 0x8000), mods && (GetAsyncKeyState('L') & 0x8000)};
    int ask = FileAsk();
    if (ask == 1) { k[0] = 1; prev[0] = 0; }
    if (ask == 2) { k[1] = 1; prev[1] = 0; }
    if (k[0] && !prev[0])
    {
        if (g_pup) Log("Ctrl+Shift+O: one is out already (entity %u): Ctrl+Shift+L first", g_pup);
        else if (!g_want) { g_want = 1; g_wantSince = g_now; Log("Ctrl+Shift+O: a second Helldiver (its package %016llx; 0: it names none)", (unsigned long long)KbPackageOf(AVATAR)); }
    }
    if (k[1] && !prev[1] && g_pup)
    {
        Line("Ctrl+Shift+L");
        Log("  taken away: %s", KbRemoveEntity(g_pup, g_pupRes) ? "yes" : "refused (the id is no longer a Helldiver)");
        g_pup = 0;
    }
    memcpy(prev, k, sizeof prev);
    SpawnFrame();
    FollowFrame(dt);
    if (g_pup && g_now - g_pupSince < 30 && g_now >= g_nextLine) { g_nextLine = g_now + 0.5; Line("watch"); g_lines++; }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    if (hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) g_anim = (AnimEventFn)(game + 0x808810);
    Log("ready: in a mission, Ctrl+Shift+O spawns a second Helldiver 3 m in front of you, Ctrl+Shift+L takes it away");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Companion Probe " VERSION ": can the game hold a Helldiver no player owns?");
    if (api->add_entity)
    {
        static const HfEntityPart ai[] = {{"BehaviorComponentData", SEAF}, {"AiEnemyComponentData", SEAF}, {"SensorEyeComponentData", SEAF}, {0}};
        HfEntity a = {sizeof a};
        a.base = AVATAR;
        a.name = "yui/companion_probe/ai_helldiver";
        a.parts = ai;
        g_kindRes[1] = api->add_entity(mod, &a);
        Log("kind 1 (the Helldiver with the trooper's AI records): %016llx%s", (unsigned long long)g_kindRes[1], g_kindRes[1] ? "" : " REFUSED");
        HfEntity b = {sizeof b};
        b.base = SEAF;
        b.name = "yui/companion_probe/helldiver_body";
        b.model_from = AVATAR;
        g_kindRes[2] = api->add_entity(mod, &b);
        Log("kind 2 (the trooper in the Helldiver's model): %016llx%s", (unsigned long long)g_kindRes[2], g_kindRes[2] ? "" : " REFUSED");
    }
    char local[MAX_PATH - 64];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (len && len < sizeof local) snprintf(g_file, sizeof g_file, "%s\\HellForgeMods\\companion-probe.txt", local);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE, OnDamage, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
