/* Sound Bank Probe (yui.sound-bank-probe): does a sound bank HellForge builds from a mod's WAV files (a data spec's
 * `sounds`, HellForge 0.5) play in game, and is it placed in 3D? Build 25480438.
 *
 * The data spec builds two banks into a package of the probe's own (loaded for the session), each with one event playing
 * the same thunder (5 s, mono): one under the obj_hellbomb bank's root mixer 0x297CD954, one under the shared stratagem
 * bank's root mixer 0x2D200575 (the two root actor-mixers found in those banks). The mixer gives the sound its bus, 3D
 * placement and distance curve, so the two may sound different.
 *
 * Keys post an event the way HellForge's abilities post theirs (abilities.c: the Wwise plugin's API +0x338 on the
 * WwiseWorld, a source made on a unit's root node with +0x590 and its game object with +0x5A0):
 *   Ctrl+U          the hellbomb-mixer thunder on the world's default source (heard everywhere: is the bank there at all?)
 *   Ctrl+Shift+U    the stratagem-mixer thunder, the same way
 *   Ctrl+Y          the hellbomb-mixer thunder on your Helldiver (3D, at you)
 *   Ctrl+Shift+Y    the stratagem-mixer thunder on a hidden unit 30 m ahead of you (3D: quieter, from that side?)
 * The log says each post's playing id (0: the sound engine refused the event, so the bank did not load). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define SOUND_API 0x3326318u     /* *(game+this): the Wwise plugin's API table */
#define GAME_CONTEXT 0x3326340u  /* *(game+this) +0x10F8: the WwiseWorld */
#define WWISE_WORLD 0x10F8u
#define DEFAULT_SOURCE 0x4148u   /* the WwiseWorld's default source: heard everywhere */
#define API_POST 0x338u
#define API_SOURCE 0x590u        /* a source on a unit's node */
#define API_OBJECT 0x5A0u        /* a source's game object (-1: gone) */
#define WORLD_API 0x3326308u     /* *(*(game+this) + 8): the World C API table */
#define ARC_SYS 0x346D5B0u       /* *(game+this): the arc system; its +0 is the World */
#define PKG_ARC_THROWER 0x2A9FB8F5D0576EAEull   /* holds the hidden unit's mesh */
#define HOST_UNIT 0x69B4296484F7539Aull         /* the Arc Thrower's bolt, shrunk out of sight */

typedef uint64_t (*PostFn)(void* world, uint32_t event, void* object, uint64_t flags);
typedef uint32_t (*SourceFn)(void* world, uint64_t unit, uint32_t node);
typedef void* (*ObjectFn)(void* world, uint32_t source);
typedef uint32_t (*SpawnUnitFn)(void* world, uint64_t res, const float* m);
typedef void (*DestroyUnitFn)(void* world, uint32_t unit);
typedef void (*SetVecFn)(void* world, uint32_t unit, uint32_t node, const float* v);

static uint32_t g_event[2];   /* 0: hellbomb mixer, 1: stratagem mixer */
static const char* const kEventName[2] = {"yui_sbp_thunder_hellbomb", "yui_sbp_thunder_stratagem"};
static volatile int g_ready;
static double g_now;
static uint32_t g_host;       /* the hidden unit carrying a far sound */
static double g_hostUntil;

static uintptr_t WorldApi(uint32_t off)
{
    uintptr_t t = Pointer(game + WORLD_API), table = t ? Pointer(t + 8) : 0;
    return table ? Pointer(table + off) : 0;
}
static void* SceneWorld(void) { uintptr_t sys = Pointer(game + ARC_SYS); return sys ? (void*)Pointer(sys) : NULL; }

/* posts event k on unit (0: the default source); returns the playing id */
static uint64_t Post(int k, uint32_t unit, const char* where)
{
    uintptr_t api = Pointer(game + SOUND_API), context = Pointer(game + GAME_CONTEXT), world = context ? Pointer(context + WWISE_WORLD) : 0;
    PostFn post = api ? (PostFn)Pointer(api + API_POST) : NULL;
    if (!api || !world || !post) { Log("%s: the sound engine was not found", where); return 0; }
    void* object = NULL;
    if (unit)
    {
        SourceFn source = (SourceFn)Pointer(api + API_SOURCE);
        ObjectFn objectOf = (ObjectFn)Pointer(api + API_OBJECT);
        uint32_t s = source ? source((void*)world, unit, 0) : 0xFFFFFFFFu;
        if (s != 0xFFFFFFFFu && objectOf) object = objectOf((void*)world, s);
        if (object == (void*)(intptr_t)-1) object = NULL;
        if (!object) { Log("%s: no sound source on unit %08x", where, unit); return 0; }
    }
    else
    {
        uint32_t s = 0;
        if (!ReadAt(world + DEFAULT_SOURCE, &s, 4) || !s) { Log("%s: no default source", where); return 0; }
        object = (void*)(uintptr_t)s;
    }
    uint64_t id = post((void*)world, g_event[k], object, 0);
    Log("%s: %s (event %08x) posted, playing id %llu%s", where, kEventName[k], g_event[k], (unsigned long long)id,
        id ? "" : " (0: the sound engine does not know the event: its bank did not load)");
    return id;
}

static uint32_t MyUnit(void)
{
    uint8_t id[24];
    uint32_t avatar = atomic_load(&g_avatar);
    return Descriptor(avatar, id) && Quad(id) == AVATAR ? Word(id + 12) : 0;
}

/* a hidden unit 30 m ahead, kept 10 s (the sound lasts 5) */
static uint32_t FarHost(void)
{
    float me[3], aim[3];
    void* world = SceneWorld();
    SpawnUnitFn spawn = (SpawnUnitFn)WorldApi(0x40);
    SetVecFn pos = (SetVecFn)WorldApi(0x590), scale = (SetVecFn)WorldApi(0x5A0);
    if (!world || !spawn || !pos || !scale || !PlayerPose(me, aim)) { Log("Ctrl+Shift+Y: your Helldiver or the world was not found"); return 0; }
    if (hf->load_package(self, PKG_ARC_THROWER) != HF_PACKAGE_RESIDENT) { Log("Ctrl+Shift+Y: the host unit's package is still loading; press again"); return 0; }
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    float at[3] = {me[0] + (h > 0.1f ? aim[0] / h : 1) * 30, me[1] + (h > 0.1f ? aim[1] / h : 0) * 30, me[2] + 1};
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static const float tiny[3] = {0.001f, 0.001f, 0.001f};
    if (g_host) { DestroyUnitFn destroy = (DestroyUnitFn)WorldApi(0x60); if (destroy) destroy(world, g_host); g_host = 0; }
    uint32_t u = spawn(world, HOST_UNIT, identity);
    if (!u) { Log("Ctrl+Shift+Y: the host unit was refused"); return 0; }
    pos(world, u, 0, at);
    scale(world, u, 0, tiny);
    g_host = u;
    g_hostUntil = g_now + 10;
    Log("Ctrl+Shift+Y: the sound at (%.1f %.1f %.1f), 30 m ahead of you", (double)at[0], (double)at[1], (double)at[2]);
    return u;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[2];
    static const int keys[2] = {'U', 'Y'};
    g_now += dt;
    if (!g_ready) return;
    if (g_host && g_now >= g_hostUntil)
    {
        DestroyUnitFn destroy = (DestroyUnitFn)WorldApi(0x60);
        void* world = SceneWorld();
        if (destroy && world) destroy(world, g_host);
        g_host = 0;
    }
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000), shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    for (int k = 0; k < 2; k++)
    {
        int down = ctrl && (GetAsyncKeyState(keys[k]) & 0x8000), fresh = down && !prev[k];
        prev[k] = down;
        if (!fresh) continue;
        if (k == 0) { Post(shift ? 1 : 0, 0, shift ? "Ctrl+Shift+U (default source)" : "Ctrl+U (default source)"); continue; }
        if (!shift)
        {
            uint32_t me = MyUnit();
            if (!me) Log("Ctrl+Y: your Helldiver was not found (fire a weapon once)");
            else Post(0, me, "Ctrl+Y (on your Helldiver)");
            continue;
        }
        uint32_t host = FarHost();
        if (host) Post(1, host, "Ctrl+Shift+Y (30 m ahead)");
    }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    /* the World API's table load (as Arc Size Probe checked it) */
    if (!hf->code_matches(g + 0x13F2AE9, "48 8D 81 F8 55 9E 01 48 89 05 B9 AA 07 02") ||
        !hf->code_matches(g + 0x13B451B, "48 8B 05 E6 1D F7 01 4C 8B CF 48 8B 0E 45 33 C0"))
    {
        Log("off: the World API code is not the reviewed code");
        return;
    }
    game = g;
    exe = x;
    g_ready = 1;
    Log("ready: Ctrl+U the hellbomb-mixer thunder heard everywhere, Ctrl+Shift+U the stratagem-mixer one; Ctrl+Y the hellbomb one "
        "on your Helldiver, Ctrl+Shift+Y the stratagem one 30 m ahead (in a mission, after firing a weapon once)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    for (int k = 0; k < 2; k++) g_event[k] = hf_wwise_id(kEventName[k]);
    Log("Sound Bank Probe " VERSION ": events %08x (hellbomb mixer) and %08x (stratagem mixer)", g_event[0], g_event[1]);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: Ctrl+Y cannot find your Helldiver");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the keys do nothing");
    return 0;
}
