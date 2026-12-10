/* Sword FX Probe (yui.sword-fx-probe): can a mod model play as a world effect? Research for Texas's Sword Rain, whose
 * falling swords are Yui's own model and fall clip. The placeholder is Mostima's wand at 4.5x, from this probe's own
 * package (yui/sword-fx). Changes nothing else.
 *
 *   Ctrl+Shift+Y  way A: a sword 8 m ahead that falls by its own clip (the unit's state machine plays "fall")
 *   Ctrl+Shift+U  way B: a sword 2 m right of that spot with no clip, moved by the probe each frame
 *   Ctrl+Shift+I  a rain: four way-A swords on a 3 m square 8 m ahead, 0.15 s apart
 *
 * Each sword is a unit spawned with WorldSpawnUnit (as Koleda's car and W's mines), turned tip-down, scaled, and
 * removed after 1.4 s. The ground is taken as your feet's height (test on flat ground). The log says what spawned and
 * what was removed. Solo or host: the units are local, other players do not see them. */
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

#define UNIT_TYPE 0xE0A48D0BE9A7453FULL   /* "unit" */
#define SCALE 4.5f                         /* the wand is 0.36 m long: about 1.6 m */
#define DROP 6.0f                          /* way B: metres it falls */
#define FALL_TIME 0.35                     /* the clip's: 6 m in 0.35 s */
#define STUCK_UNTIL 1.0
#define GONE_AT 1.4

static HfFn_WorldSpawnUnit s_spawn;
static HfFn_MainWorld s_world;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_can;
static uint64_t s_resClip, s_resStill;
static int s_ready = -1;

static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static int Ready(void)
{
    if (s_ready >= 0) return s_ready;
    s_ready = 0;
    s_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    s_resClip = hf->resource_hash("yui/sword-fx/sword");
    s_resStill = hf->resource_hash("yui/sword-fx/sword_still");
    s_ready = s_spawn && s_world && s_setPose && s_can;
    Log(s_ready ? "ready: in a mission, Ctrl+Shift+Y a sword by its clip, Ctrl+Shift+U one moved by the probe, Ctrl+Shift+I a rain of four"
                : "off: an engine function is missing");
    return s_ready;
}

/* Koleda's removal (the world's destroy through the unit API table; Portals' reviewed call site) */
static void Destroy(uint32_t handle)
{
    typedef void (*DestroyFn)(void* world, uint32_t unit);
    uintptr_t api, table;
    DestroyFn destroy;
    void* world;
    if (!handle || !game || !(api = Pointer(game + 0x3326308)) || !(table = Pointer(api + 8)) ||
        !(destroy = (DestroyFn)Pointer(table + 0x60)) || !(world = (void*)Pointer(game + 0x346BFA0))) return;
    if (!hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60")) return;
    destroy(world, handle);
}

/* tip-down: the model's +y (its tip) along world -z; UnitSetLocalPose takes a 3x3 (rows right, forward, up), the
 * position at +9 and the scale at +12 (Koleda 0.5.14) */
static void Place(uint32_t unit, const float at[3])
{
    float l[16] = {1, 0, 0, 0, 0, -1, 0, 1, 0, at[0], at[1], at[2], SCALE, SCALE, SCALE, 0};
    s_setPose(unit, 0, l);
}

typedef struct { uint32_t unit; int moved; float at[3]; double born, startAt; int told; } Sword;
#define MAXS 32
static Sword g_s[MAXS];
static unsigned g_spawned, g_failed, g_removed;
typedef struct { float at[3]; double when; } Queued;
static Queued g_q[8];

static void Spawn(const float at[3], int moved)
{
    if (!Ready()) return;
    uint64_t res = moved ? s_resStill : s_resClip;
    if (!(s_can(UNIT_TYPE, res) & 1)) { Log("%s is not loaded: is the probe's package in the session?", moved ? "yui/sword-fx/sword_still" : "yui/sword-fx/sword"); return; }
    int i = 0;
    while (i < MAXS && g_s[i].unit) i++;
    if (i == MAXS) { Log("too many swords out"); return; }
    void* world = s_world();
    if (!world) return;
    float start[3] = {at[0], at[1], at[2] + (moved ? DROP : 0)};
    float pose[16] = {1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, start[0], start[1], start[2], 1};
    uint64_t name = 0;
    void* u = s_spawn(world, &res, &name, pose, 0, 0, 1, 0);
    uint32_t h = 0;
    if (!u || !ReadAt((uintptr_t)u + 8, &h, 4) || !h) { g_failed++; Log("way %s: the sword did not spawn", moved ? "B" : "A"); return; }
    Place(h, start);
    g_s[i] = (Sword){h, moved, {at[0], at[1], at[2]}, g_now, g_now, 0};
    g_spawned++;
    Log("way %s: sword %u spawned at %.1f %.1f %.1f (%u so far)", moved ? "B (moved by the probe)" : "A (its own clip)", h, (double)at[0], (double)at[1], (double)at[2], g_spawned);
}

static void SwordFrame(void)
{
    for (int i = 0; i < MAXS; i++)
    {
        Sword* s = &g_s[i];
        if (!s->unit) continue;
        double t = g_now - s->born;
        if (t >= GONE_AT)
        {
            Destroy(s->unit);
            g_removed++;
            if (g_removed <= 20) Log("sword %u removed after %.1f s", s->unit, t);
            s->unit = 0;
            continue;
        }
        if (!s->moved) continue;
        float z;
        if (t < FALL_TIME) { float k = (float)(t / FALL_TIME); z = s->at[2] + DROP * (1 - k * k); }
        else if (t < STUCK_UNTIL) z = s->at[2];
        else z = s->at[2] - 1.35f * (float)((t - STUCK_UNTIL) / (GONE_AT - STUCK_UNTIL));
        float p[3] = {s->at[0], s->at[1], z};
        Place(s->unit, p);
    }
    for (int i = 0; i < 8; i++)
        if (g_q[i].when && g_now >= g_q[i].when) { Spawn(g_q[i].at, 0); g_q[i].when = 0; }
}

static int Ahead(float out[3], float side)
{
    float me[3], aim[3];
    if (!PlayerPose(me, aim)) { Log("you are not readable yet: fire a shot first"); return 0; }
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (!(n > 0.01f)) { aim[0] = 0; aim[1] = 1; n = 1; }
    float fx = aim[0] / n, fy = aim[1] / n;
    out[0] = me[0] + fx * 8 + fy * side;
    out[1] = me[1] + fy * 8 - fx * side;
    out[2] = me[2];
    return 1;
}
static void KeyClip(void) { float at[3]; if (Ahead(at, 0)) Spawn(at, 0); }
static void KeyMoved(void) { float at[3]; if (Ahead(at, 2)) Spawn(at, 1); }
static void KeyRain(void)
{
    float c[3];
    if (!Ahead(c, 0)) return;
    static const float off[4][2] = {{-1.5f, -1.5f}, {1.5f, 1.5f}, {1.5f, -1.5f}, {-1.5f, 1.5f}};
    for (int i = 0; i < 4; i++) { g_q[i].at[0] = c[0] + off[i][0]; g_q[i].at[1] = c[1] + off[i][1]; g_q[i].at[2] = c[2]; g_q[i].when = g_now + 0.15 * i + 0.001; }
    Log("a rain of four swords");
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prev[3];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { if (was) { memset(g_s, 0, sizeof g_s); memset(g_q, 0, sizeof g_q); } return; }
    int mods = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    int k[3] = {mods && (GetAsyncKeyState('Y') & 0x8000), mods && (GetAsyncKeyState('U') & 0x8000), mods && (GetAsyncKeyState('I') & 0x8000)};
    if (k[0] && !prev[0]) KeyClip();
    if (k[1] && !prev[1]) KeyMoved();
    if (k[2] && !prev[2]) KeyRain();
    memcpy(prev, k, sizeof prev);
    SwordFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    Ready();
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Sword FX Probe " VERSION ": a mod model as a falling-sword effect (research for Texas)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
