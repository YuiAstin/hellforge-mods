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
 * "<number> spawn" or "<number> remove", done once per number (a number already there at the start is skipped). */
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
#define VERSION "0.1.1"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

static uint32_t g_pup, g_pupNet;
static double g_pupSince, g_nextLine, g_callAt = -100;
static int g_want, g_hits, g_lines;
static double g_wantSince;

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
    int desc = Descriptor(g_pup, d), pos = EntityPos(g_pup, p), health = HealthOf(g_pup, &hp, &life);
    uint32_t unit = UnitOf(g_pup);
    uintptr_t inv = InventoryRec(g_pup);
    if (inv) ReadAt(inv, w, sizeof w);
    double dist = pos && PlayerPose(me, NULL) ? sqrt(Dist2(me, p)) : -1;
    Log("%s (+%.1f s): entity %u: %s; unit %08X (object %p); at %.1f %.1f %.1f (%.1f m from you)%s; health %d, life %u%s; network %u; %d hits", why, g_now - g_pupSince, g_pup,
        !desc ? "NO descriptor (gone)" : Quad(d) == AVATAR ? "a Helldiver" : "another resource now", unit, (void*)UnitObject(unit), (double)p[0], (double)p[1], (double)p[2], dist,
        pos ? "" : " (no position)", hp, life, health ? "" : " (no health record)", g_pupNet, g_hits);
    if (inv) Log("  inventory record: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11]);
    else Log("  no inventory record");
}
static void SpawnFrame(void)
{
    if (!g_want) return;
    int r = KbLoadFor(AVATAR);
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
    uint32_t e = KbSpawnEntity(AVATAR, at, "a second Helldiver");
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
static int FileAsk(void)   /* 1 spawn, 2 remove, 0 nothing new */
{
    static double at;
    if (!g_file[0] || g_now < at) return 0;
    at = g_now + 0.3;
    FILE* f = fopen(g_file, "rb");
    char word[16] = "";
    long long n = -1;
    if (!f) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    int got = fscanf(f, "%lld %15s", &n, word);
    fclose(f);
    if (got != 2 || n < 0) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    if (g_fileDone < 0) { g_fileDone = n; return 0; }   /* what was there at the start */
    if (n <= g_fileDone) return 0;
    g_fileDone = n;
    Log("file: %lld %s", n, word);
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
        Log("  taken away: %s", KbRemoveEntity(g_pup, AVATAR) ? "yes" : "refused (the id is no longer a Helldiver)");
        g_pup = 0;
    }
    memcpy(prev, k, sizeof prev);
    SpawnFrame();
    if (g_pup && g_now - g_pupSince < 20 && g_now >= g_nextLine) { g_nextLine = g_now + 0.5; Line("watch"); g_lines++; }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    Log("ready: in a mission, Ctrl+Shift+O spawns a second Helldiver 3 m in front of you, Ctrl+Shift+L takes it away");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Companion Probe " VERSION ": can the game hold a Helldiver no player owns?");
    char local[MAX_PATH - 64];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (len && len < sizeof local) snprintf(g_file, sizeof g_file, "%s\\HellForgeMods\\companion-probe.txt", local);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE, OnDamage, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
