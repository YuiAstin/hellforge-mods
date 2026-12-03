/* Hoshino Bubble Probe (yui.hoshino-bubble-probe): research for Hoshino's defence-mode EX. Ctrl+B raises a bubble
 * around the local Helldiver: the FX-12 relay's bubble unit (a sphere of radius 1, copied into this mod's package so it
 * loads without the relay), placed on her every frame at the chosen size. While it is up, every hit on her is
 * cancelled and counted; the 25th pops it. Ctrl+N steps the size: backpack, in-between, relay.
 * The bubble only draws and counts: enemies and their shots still pass through it.
 * 0.1.0 played: nothing happened on Ctrl+B. It read the hf_on_ helpers' 0 (subscribed) as a failure and never asked
 * for the game thread. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"

#define VERSION "0.1.3"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define BUBBLE 0x4D7E6F80A78503D0ull     /* "yui/hoshino_bubble_probe/bubble" */
#define UNIT_TYPE 0xE0A48D0BE9A7453Full
#define HITS 25
#define LIFT 1.0f                        /* the centre this far over her feet: about her chest */

static const float kRadius[3] = {1.6f, 3.5f, 6.5f};
static const char* const kSize[3] = {"backpack", "in-between", "relay"};

static HfFn_WorldSpawnUnit s_spawn;
static HfFn_MainWorld s_world;
static HfFn_UnitSetUnitVisibility s_vis;
static HfFn_UnitWorldPose s_wpose;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_can;
static int s_ready;

static volatile LONG g_avatar;           /* the local Helldiver's entity (the weapon event's) */
static volatile LONG g_hits;             /* hits soaked while up */
static volatile LONG g_up;
static uint32_t g_unit;                  /* the bubble's unit, spawned once and shown or hidden */
static int g_size = 2;                  /* relay: the in-between size blocked the camera */
static double g_now, g_raised;
static int g_keyB, g_keyN;

static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}

static uint32_t AvatarUnit(void)
{
    uint8_t d[24];
    uint32_t av = (uint32_t)g_avatar;
    return av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
}

/* a pose in UnitSetLocalPose's layout: rotation rows, position, scale */
static void Place(uint32_t me)
{
    const float* m = s_wpose(me, 0);
    if (!m) return;
    float r = kRadius[g_size];
    float l[16] = {1, 0, 0, 0, 1, 0, 0, 0, 1, m[12], m[13], m[14] + LIFT, r, r, r, 0};
    s_setPose(g_unit, 0, l);
}

static void Drop(const char* why)
{
    if (!InterlockedExchange(&g_up, 0)) return;
    if (g_unit) s_vis(g_unit, 0, 1);
    Log("bubble down (%s): %ld hits soaked in %.1f s", why, (long)g_hits, g_now - g_raised);
}

static void Raise(void)
{
    uint32_t me = AvatarUnit();
    if (!me) { Log("no Helldiver yet (switch weapons once so the probe sees her)"); return; }
    if (!g_unit)
    {
        if (!(s_can(UNIT_TYPE, BUBBLE) & 1)) { Log("the bubble unit is not loaded (the mod's package)"); return; }
        void* world = s_world();
        uint64_t res = BUBBLE, name = 0;
        float at[16];
        memcpy(at, s_wpose(me, 0), sizeof at);
        void* u = world ? s_spawn(world, &res, &name, at, 0, 0, 1, 0) : NULL;
        uint32_t h = 0;
        if (!u || !ReadAt((uintptr_t)u + 8, &h, 4) || !h) { Log("the bubble did not spawn"); return; }
        g_unit = h;
        Log("bubble unit spawned: %08x", g_unit);
    }
    g_hits = 0;
    g_raised = g_now;
    Place(me);
    s_vis(g_unit, 1, 1);
    InterlockedExchange(&g_up, 1);
    Log("bubble up: %s, radius %.1f m; soaks %d hits", kSize[g_size], (double)kRadius[g_size], HITS);
}

static void OnWeapon(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    if (e->avatar != (uint32_t)g_avatar) { InterlockedExchange(&g_avatar, (LONG)e->avatar); g_unit = 0; }
}

static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    if (!g_up || !g_avatar || e->damage.target != (uint32_t)g_avatar) return;
    if (e->damage.kind == 8 || e->damage.kind == 9) return;   /* drowning and bleeding out are not hits */
    int32_t amount = e->damage.amount;
    e->cancel = 1;
    e->damage.amount = 0;   /* both: 0.1.2 cancelled every hit, and Yui says they still got through */
    LONG n = InterlockedIncrement(&g_hits);
    Log("  hit %ld/%d soaked: kind %u, amount %d, dealer %u", (long)n, HITS, e->damage.kind, amount, e->damage.dealer);
}

static int Pressed(int vk, int* was)
{
    int down = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000);
    int edge = down && !*was;
    *was = down;
    return edge;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!s_ready) return;
    if (Focused())
    {
        if (Pressed('B', &g_keyB)) { if (g_up) Drop("Ctrl+B"); else Raise(); }
        if (Pressed('N', &g_keyN)) { g_size = (g_size + 1) % 3; Log("size: %s, radius %.1f m", kSize[g_size], (double)kRadius[g_size]); }
    }
    if (!g_up) return;
    if (g_hits >= HITS) { Drop("popped"); return; }
    uint32_t me = AvatarUnit();
    if (!me) { Drop("she is gone"); g_unit = 0; return; }
    Place(me);
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    s_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_vis = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    s_wpose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    s_ready = s_spawn && s_world && s_vis && s_wpose && s_setPose && s_can;
    Log(s_ready ? "ready: Ctrl+B raises or drops the bubble, Ctrl+N changes its size" : "off: an engine function is missing (see above)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hoshino Bubble Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* the hf_on_ helpers return 0 when subscribed; on_game_thread returns 1 when hooked */
    if (hf_on_weapon(mod, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: the probe cannot tell which Helldiver is you");
    if (hf_on_damage_pre(mod, OnDamagePre, NULL, 0)) Log("the damage-before event is unavailable: hits are not soaked");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the keys do nothing");
    return 0;
}
