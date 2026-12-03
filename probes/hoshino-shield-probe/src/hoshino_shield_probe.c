/* Hoshino Shield Probe (yui.hoshino-shield-probe): research for Hoshino's kit. The SH-20 Ballistic Shield looks like the
 * Iron Horus (Blue Archive). It wears a rig, a unit of this mod's data (models/src/iron_horus_build.py) with the SH-20's
 * joints, collision and animations and nothing to see, and three bands, units of their own, are placed every frame on
 * the rig's animated joints boss, shield_top and shield_bot. So the game's draw and holster move them, and with the Iron
 * Horus mod on, that mod's fold (its author lets Yui use it). Ctrl+J hides and shows the bands. Every SH-20 changes.
 * 0.3.0 hid the SH-20's own unit instead: the Iron Horus mod's Lua shows its meshes again in third person.
 * 0.3.1 played: folded, the middle band was at the back and the bottom band inside it, too low and the wrong way up for
 * its handles to line up with the top band's; fold.ini places the bottom band (see ReadFold).
 *
 * Why separate units: HellForge 0.5.0-beta's model units draw every mesh at rest. A unit wearing the bands on those
 * joints played the clips (boss, shield_top and shield_bot each turned 180 degrees when stowed, by the log) and stayed
 * flat; so did bands posed by code. Units placed whole each frame move, as Koleda's car does.
 *
 * The Iron Horus mod's fold is four clips under the SH-20's own animation names (its Lua only hides the shield's middle
 * in first person). Folded, boss turns 180 degrees about x and moves to (0, 0.181, 0.144); shield_top and shield_bot
 * turn 180 degrees about x against it, at (0, -0.074, 0.295) and (0, 0.031, -0.085). Fold and unfold take 1 s.
 * For a minute after an SH-20 spawns, every second, the log has which joints are turned against their parents. */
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

#define VERSION "0.3.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define UNIT_TYPE 0xE0A48D0BE9A7453Full
#define RIG 0x6FA27373C69A7EF6ull         /* "yui/hoshino_shield_probe/rig" */
static const HfSet kRigSet[] = {{HF_FIELD(Unit, unit), HF_U64(RIG)}, {0}};
static const HfEditDef kRig = {sizeof kRig, .entity = HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK, .set = kRigSet};
/* the bands ("yui/hoshino_shield_probe/band_top", _mid, _bot) and the joints they ride (thin hashes of their names) */
static const uint64_t kBand[3] = {0xA2F5BA932ACC5392ull, 0x283FA715CECB524Full, 0xCE70CEA5ED171A9Aull};
static const uint32_t kRide[3] = {0x6D3309E2u, 0x9B115563u, 0x067204DFu};
static const char* const kBandName[3] = {"top", "middle", "bottom"};

/* the SH-20's joints, for the log (parent: index in this table, -1 the root node) */
static const struct { uint32_t hash; const char* name; int parent; } kJoints[] = {
    {0xF6A74A61u, "ballistic_shield_backpack", -1}, {0x315CD161u, "game_mesh", 0}, {0xA3D491D1u, "collision", 0}, {0x975CEBBDu, "skeleton", 0},
    {0x2E586D69u, "g_ballistic_shield", 1}, {0xF8B92F89u, "g_ballistic_shield_broken", 1}, {0xCAE4EE78u, "c_collision", 2},
    {0x9B115563u, "boss", 3}, {0x6D3309E2u, "shield_top", 7}, {0x067204DFu, "shield_bot", 7},
};
#define NJ (sizeof kJoints / sizeof kJoints[0])

static HfFn_WorldSpawnUnit s_spawn;
static HfFn_MainWorld s_world;
static HfFn_UnitSetUnitVisibility s_vis;
static HfFn_UnitWorldPose s_wpose;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_can;
static HfFn_UnitNode s_node;
static int s_ready;
static double g_now;

static uint32_t g_entity, g_unit, g_ride[3], g_node[NJ], g_band[3];
static int g_bandsOn = 1, g_keyJ, g_shown;
static double g_since, g_next;

/* a node's world pose (rows right, forward, up, position) from the scene graph, 0 when the unit is gone */
static int NodePose(uint32_t unit, uint32_t node, float m[16])
{
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, nodes;
    uint32_t count, slot = unit & 0x3FFFFF;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || slot >= count || !(objects = Pointer(registry + 0x88)) ||
        !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 0x70, &count, 4) || node >= count || !(nodes = Pointer(object + 0x88)))
        return 0;
    return ReadAt(nodes + 64u * node, m, 64);
}
static double Rel(const float a[16], const float b[16])   /* how far b's frame is turned against a's, in degrees */
{
    double t = 0;
    for (int r = 0; r < 3; r++) t += a[4 * r] * b[4 * r] + a[4 * r + 1] * b[4 * r + 1] + a[4 * r + 2] * b[4 * r + 2];
    double c = (t - 1) / 2;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    return acos(c) * 57.29578;
}

static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}

static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK) return;
    g_entity = s->entity;
    g_unit = 0;
    g_since = g_now;
}

static void ShowBands(int on)
{
    if (on == g_shown) return;
    for (int b = 0; b < 3; b++)
        if (g_band[b]) s_vis(g_band[b], (uint8_t)on, 1);
    g_shown = on;
}

/* the bands spawned once, at the SH-20; 0 when they are not loaded or did not spawn */
static int Spawn(uint32_t shield)
{
    if (g_band[0]) return 1;
    void* world = s_world();
    const float* at = s_wpose(shield, 0);
    if (!world || !at) return 0;
    for (int b = 0; b < 3; b++)
    {
        if (!(s_can(UNIT_TYPE, kBand[b]) & 1)) { Log("the %s band is not loaded (this mod's package)", kBandName[b]); return 0; }
        uint64_t res = kBand[b], name = 0;
        float pose[16];
        memcpy(pose, at, sizeof pose);
        void* u = s_spawn(world, &res, &name, pose, 0, 0, 1, 0);
        uint32_t h = 0;
        if (!u || !ReadAt((uintptr_t)u + 8, &h, 4) || !h) { Log("the %s band did not spawn", kBandName[b]); return 0; }
        g_band[b] = h;
    }
    g_shown = 1;
    Log("bands spawned: %08x %08x %08x", g_band[0], g_band[1], g_band[2]);
    return 1;
}

/* The fold's layout, from fold.ini in the mod folder (read again every second, so it can be tuned in game). The
 * Iron Horus mod's fold suits that mod's thinner bands: on these the bottom band ends up inside the middle one. So the
 * bottom band is placed by this code when folded: turned (fold_bottom_turn: 0 not, 1 about x, upside down and facing
 * back; 2 about the forward axis, upside down and facing out) at (0, bottom_y, bottom_z) against the shield's root.
 * top_dy, top_dz, middle_dy, middle_dz move those bands when folded (metres, root's forward and up). */
static int g_turn = 1;
static float g_botY = -0.06f, g_botZ = -0.164f, g_topDy, g_topDz, g_midDy, g_midDz;
static double g_readAt;
static void ReadFold(void)
{
    if (g_now < g_readAt) return;
    g_readAt = g_now + 1;
    const char* dir = hf->mod_folder ? hf->mod_folder(self) : NULL;
    char path[1024], line[256];
    if (!dir) return;
    snprintf(path, sizeof path, "%s\\fold.ini", dir);
    FILE* f = fopen(path, "r");
    if (!f) return;
    int turn = g_turn;
    float v[6] = {g_botY, g_botZ, g_topDy, g_topDz, g_midDy, g_midDz};
    static const char* const keys[6] = {"bottom_y", "bottom_z", "top_dy", "top_dz", "middle_dy", "middle_dz"};
    while (fgets(line, sizeof line, f))
    {
        char key[64];
        float x;
        if (sscanf(line, " %63[a-z_] = %f", key, &x) != 2) continue;
        if (!strcmp(key, "bottom_turn")) turn = (int)x;
        for (int k = 0; k < 6; k++)
            if (!strcmp(key, keys[k])) v[k] = x;
    }
    fclose(f);
    if (turn != g_turn || v[0] != g_botY || v[1] != g_botZ || v[2] != g_topDy || v[3] != g_topDz || v[4] != g_midDy || v[5] != g_midDz)
        Log("fold.ini: bottom_turn %d, bottom_y %.3f, bottom_z %.3f, top_dy %.3f, top_dz %.3f, middle_dy %.3f, middle_dz %.3f", turn,
            (double)v[0], (double)v[1], (double)v[2], (double)v[3], (double)v[4], (double)v[5]);
    g_turn = turn;
    g_botY = v[0]; g_botZ = v[1]; g_topDy = v[2]; g_topDz = v[3]; g_midDy = v[4]; g_midDz = v[5];
}

static void SetBand(int b, const float r[9], const float p[3])
{
    float l[16] = {r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], p[0], p[1], p[2], 1, 1, 1, 0};
    s_setPose(g_band[b], 0, l);
}

/* the bands on the rig's joints; how far the fold is (0 open, 1 folded) is how far shield_top is turned against boss */
static void Place(const float root[16])
{
    float m[3][16];
    for (int b = 0; b < 3; b++)
    {
        const float* w = s_wpose(g_unit, (int32_t)g_ride[b]);
        if (!w) return;
        memcpy(m[b], w, sizeof m[b]);
    }
    float t = (float)(Rel(m[1], m[0]) / 180.0);
    if (t > 1) t = 1;
    static const float* const kD[2] = {&g_topDy, &g_midDy};
    for (int b = 0; b < 2; b++)
    {
        float dy = *kD[b] * t, dz = *(kD[b] == &g_topDy ? &g_topDz : &g_midDz) * t;
        float r[9] = {m[b][0], m[b][1], m[b][2], m[b][4], m[b][5], m[b][6], m[b][8], m[b][9], m[b][10]};
        float p[3];
        for (int k = 0; k < 3; k++) p[k] = m[b][12 + k] + dy * root[4 + k] + dz * root[8 + k];
        SetBand(b, r, p);
    }
    /* the bottom band: turned by t x 180 degrees about the chosen axis of the root, moved from its joint to its place */
    float a = 3.14159265f * t * (g_turn ? 1.0f : 0.0f), c = cosf(a), sn = sinf(a);
    float rl[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    if (g_turn == 1) { rl[4] = c; rl[5] = sn; rl[7] = -sn; rl[8] = c; }
    else if (g_turn == 2) { rl[0] = c; rl[2] = -sn; rl[6] = sn; rl[8] = c; }
    float r[9], p[3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[3 * i + j] = rl[3 * i] * root[j] + rl[3 * i + 1] * root[4 + j] + rl[3 * i + 2] * root[8 + j];
    for (int k = 0; k < 3; k++)
    {
        float target = root[12 + k] + g_botY * root[4 + k] + g_botZ * root[8 + k];
        p[k] = (1 - t) * m[2][12 + k] + t * target;
    }
    if (t < 0.01f) { float r0[9] = {m[2][0], m[2][1], m[2][2], m[2][4], m[2][5], m[2][6], m[2][8], m[2][9], m[2][10]}; SetBand(2, r0, p); }
    else SetBand(2, r, p);
}

static void Watch(void)
{
    if (!g_entity || !s_ready) { ShowBands(0); return; }
    if (!g_unit)
    {
        uint8_t d[24];
        if (!Descriptor(g_entity, d) || !(g_unit = Word(d + 12))) return;
        for (int b = 0; b < 3; b++) g_ride[b] = s_node(g_unit, kRide[b]);
        for (size_t j = 0; j < NJ; j++) g_node[j] = s_node(g_unit, kJoints[j].hash);
        Log("SH-20 %u: unit %08x; the bands ride nodes %u, %u, %u", g_entity, g_unit, g_ride[0], g_ride[1], g_ride[2]);
        if (!Spawn(g_unit)) { g_entity = 0; return; }
    }
    float root[16];
    if (!NodePose(g_unit, 0, root)) { Log("the SH-20's unit is gone: bands hidden"); g_entity = 0; ShowBands(0); return; }
    ShowBands(g_bandsOn);
    if (g_bandsOn) Place(root);

    if (g_now < g_next || g_now - g_since > 60) return;
    g_next = g_now + 1;
    float m[NJ][16];
    char line[512];
    size_t k = 0;
    for (size_t j = 0; j < NJ; j++)
    {
        if (!NodePose(g_unit, g_node[j], m[j])) return;
        double a = Rel(kJoints[j].parent < 0 ? root : m[kJoints[j].parent], m[j]);
        if (a < 2) continue;
        k += (size_t)snprintf(line + k, sizeof line - k, "%s%s %.0f", k ? ", " : "", kJoints[j].name, a);
        if (k >= sizeof line) k = sizeof line - 1;
    }
    Log("  %2.0f s: turned against its parent: %s", g_now - g_since, k ? line : "nothing");
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    int down = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('J') & 0x8000);
    if (down && !g_keyJ)
    {
        g_bandsOn = !g_bandsOn;
        Log("Ctrl+J: the bands %s", g_bandsOn ? "shown" : "hidden");
    }
    g_keyJ = down;
    ReadFold();
    Watch();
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
    s_node = (HfFn_UnitNode)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    s_ready = s_spawn && s_world && s_vis && s_wpose && s_setPose && s_can && s_node;
    Log(s_ready ? "ready: equip the SH-20, draw and stow it; Ctrl+J hides and shows the bands" : "off: an engine function is missing (see above)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hoshino Shield Probe " VERSION ": the SH-20 wears the Iron Horus as three bands on its joints");
    if (api->edit_entity(mod, &kRig)) Log("the SH-20's unit could not be changed (the log above says why)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
