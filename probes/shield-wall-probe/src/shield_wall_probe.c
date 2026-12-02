/* Shield Wall Probe (yui.shield-wall-probe): research for Hoshino's planted shield (Blue Archive, the Iron Horus). Can
 * the SH-51 Directional Shield's wall stand on its own, without its backpack, in front of a spot, as cover? Solo or
 * host; turn it off when done.
 *
 *   Ctrl+,        a wall 4 m in front of you, facing where you look: the probe's own copy of the game's wall
 *                 (directional_energy_shield 0xB56FA3F5510000AB) with HellForge's shield.blocks_grenades on
 *   Ctrl+.        the game's own wall, the same way (to tell the copy's changes from the wall's own behaviour)
 *   Ctrl+Shift+,  removes the probe's walls
 *
 * Its package (the SH-51 backpack's LoadoutPackage) is loaded first. Each wall is logged when made and every 2 s while
 * it stands: whether it reads as alive, where its unit is, its health record. Watch: does it show, do bullets stop on
 * it from the front, do grenades bounce off the copy, do enemies walk through (HellForge's blocks_enemies only covers
 * the FX-12 relay's bubble: not set here). */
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
#include "hellforge_components.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.1.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define WALL 0xB56FA3F5510000ABull        /* directional_energy_shield: the SH-51's wall */
#define BACKPACK 0xA4E796F84801B40Aull    /* HF_ENTITY_SH51_DIRECTIONAL_SHIELD: its LoadoutPackage */
#define AHEAD 4.0f
#define MAX_WALLS 8

static int g_ready;
static HfRef g_copy;                      /* the probe's wall, with blocks_grenades */
static uint64_t g_package;
static int g_pkgState;                    /* 0 not asked, 1 loading, 2 resident, -1 failed */
static uint64_t g_want;                   /* a wall asked for, waiting on the package */
static uint32_t g_walls[MAX_WALLS];
static uint64_t g_wallRes[MAX_WALLS];
static double g_wallAt[MAX_WALLS], g_nextLog;
static uint8_t g_context[0x8A0];

/* No own_all: the wall has a component HellForge cannot copy, and refuses the whole entity for it; setting the flag
 * gives the copy its own Shield record anyway. */
static const HfSet kCopySet[] = {{HF_FIELD(Shield, blocks_grenades), HF_U8(1)}, {0}};
static HfEntityDef g_copyDef = {.size = sizeof(HfEntityDef), .name = "yui/shield_wall_probe/wall", .base = WALL, .set = kCopySet};

static const char* Which(uint64_t res) { return res == WALL ? "the game's wall" : "the copy (stops grenades)"; }

static void Make(uint64_t res)
{
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    float p[3], aim[3];
    uint32_t out = 0;
    if (!spawn) { Log("RequestEntitySpawn is not mapped: no wall"); return; }
    if (!PlayerPose(p, aim)) { Log("your position is unreadable: no wall"); return; }
    float fx = aim[0], fy = aim[1], l = sqrtf(fx * fx + fy * fy);
    if (l < 1e-3f) { fx = 0; fy = 1; l = 1; }
    fx /= l; fy /= l;
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    _Static_assert(sizeof info == 0x58, "the spawn record is 0x58 bytes");
    memset(&info, 0, sizeof info);
    memset(g_context, 0, sizeof g_context);
    info.one = 1;
    info.network = 0x7FFF;
    /* rows: right, forward, up, position: the wall faces where you look */
    info.pose[0] = fy; info.pose[1] = -fx;
    info.pose[4] = fx; info.pose[5] = fy;
    info.pose[10] = 1;
    info.pose[12] = p[0] + fx * AHEAD; info.pose[13] = p[1] + fy * AHEAD; info.pose[14] = p[2];
    info.pose[15] = 1;
    info.context = g_context;
    spawn(&out, res, &info);
    if (!out || out == UINT32_MAX) { Log("%s: no entity came back", Which(res)); return; }
    int slot = -1;
    for (int i = 0; i < MAX_WALLS && slot < 0; i++) if (!g_walls[i]) slot = i;
    if (slot < 0) slot = 0;
    g_walls[slot] = out;
    g_wallRes[slot] = res;
    g_wallAt[slot] = g_now;
    Log("%s: entity %u at %.1f %.1f %.1f, facing %.2f %.2f. Does it show? Shoot it, throw a grenade at it, let enemies come", Which(res), out,
        (double)info.pose[12], (double)info.pose[13], (double)info.pose[14], (double)fx, (double)fy);
}
static void Ask(uint64_t res)
{
    if (g_pkgState == 2) { Make(res); return; }
    if (g_pkgState == -1) { Log("the wall's package could not be loaded: trying without it"); Make(res); return; }
    g_want = res;
    if (g_pkgState == 0)
    {
        uint32_t stride = 0;
        uintptr_t r = hf->component_record("LoadoutPackageComponentData", BACKPACK, &stride);
        if (!r || !ReadAt(r + 8, &g_package, 8) || !g_package || g_package == ~0ull) { Log("the SH-51 has no loadout package record: spawning without one"); g_pkgState = -1; return; }
        g_pkgState = 1;
        Log("loading the SH-51's package %016llx ...", (unsigned long long)g_package);
    }
}
static void PackageFrame(void)
{
    static double next;
    if (g_pkgState != 1 || g_now < next) return;
    next = g_now + 0.25;
    int r = hf->load_package(self, g_package);
    if (r == HF_PACKAGE_RESIDENT) { g_pkgState = 2; Log("the package is in"); }
    else if (r == 0) { g_pkgState = -1; Log("the package was refused (the log above says why)"); }
    if (g_pkgState != 1 && g_want) { uint64_t w = g_want; g_want = 0; Make(w); }
}
static void RemoveAll(void)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    int n = 0;
    for (int i = 0; i < MAX_WALLS; i++)
        if (g_walls[i]) { if (remove && em) { remove(em, g_walls[i]); n++; } g_walls[i] = 0; }
    Log("Ctrl+Shift+,: %d wall(s) removed%s", n, remove && em ? "" : " (RemoveEntity not there: left standing)");
}
static void WallLog(void)
{
    if (g_now < g_nextLog) return;
    g_nextLog = g_now + 2.0;
    for (int i = 0; i < MAX_WALLS; i++)
    {
        if (!g_walls[i]) continue;
        uint8_t d[24];
        float p[3] = {0, 0, 0};
        int have = Descriptor(g_walls[i], d);
        uint32_t unit = have ? Word(d + 12) : 0;
        if (unit) UnitNode(unit, 0, p);
        Log("  %s %u, %.0f s: %s%s, unit %08x at %.1f %.1f %.1f", Which(g_wallRes[i]), g_walls[i], g_now - g_wallAt[i],
            have ? "stands" : "GONE", have && Quad(d) != g_wallRes[i] ? " (reads as another entity)" : "", unit, (double)p[0], (double)p[1], (double)p[2]);
        if (!have) g_walls[i] = 0;
    }
}

static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR || !s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[3];
    g_now += dt;
    if (!g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was) { memset(g_walls, 0, sizeof g_walls); g_pkgState = 0; g_want = 0; Log("mission over"); }
        return;
    }
    int f = Focused(), ctrl = f && (GetAsyncKeyState(VK_CONTROL) & 0x8000), shift = f && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    int k[3] = {ctrl && !shift && (GetAsyncKeyState(VK_OEM_COMMA) & 0x8000), ctrl && !shift && (GetAsyncKeyState(VK_OEM_PERIOD) & 0x8000),
                ctrl && shift && (GetAsyncKeyState(VK_OEM_COMMA) & 0x8000)};
    /* An entity the loader refused after registering crashes the game when spawned: its Shield record is the proof. */
    if (k[0] && !prev[0])
    {
        uint32_t stride = 0;
        if (g_copy && hf->component_record("ShieldComponentData", g_copy, &stride)) Ask((uint64_t)g_copy);
        else Log("Ctrl+,: the copy is not in the game's data (refused at load): Ctrl+. for the game's own");
    }
    if (k[1] && !prev[1]) Ask(WALL);
    if (k[2] && !prev[2]) RemoveAll();
    memcpy(prev, k, sizeof prev);
    PackageFrame();
    WallLog();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    g_ready = 1;
    Log("ready: Ctrl+, the copy (stops grenades), Ctrl+. the game's wall, Ctrl+Shift+, removes them");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Shield Wall Probe " VERSION ": research (a directional shield wall standing on its own, as cover)");
    g_copy = api->register_entity(mod, &g_copyDef);
    Log(g_copy ? "the wall copy is entity %016llx (shield.blocks_grenades on)" : "the wall copy was refused (the log above says why)", (unsigned long long)g_copy);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
