/* Hoshino Shield Probe (yui.hoshino-shield-probe): research for Hoshino's kit. The SH-20 Ballistic Shield wears the
 * Iron Horus: a unit of this mod's data (hellforge-data.json) with the SH-20's collision and its twelve joints in the
 * SH-20's order, so the game's clips for the SH-20 play on it (with the Iron Horus mod on, that mod's fold: its author
 * lets Yui use it). Every SH-20 in the session changes; turn it off when done.
 *
 * The Iron Horus mod's fold is four clips (no code: its Lua only hides the shield's middle in first person). Folded,
 * boss turns 180 degrees about x and moves to (0, 0.181, 0.144); shield_top and shield_bot turn 180 degrees about x
 * against it, at (0, -0.074, 0.295) and (0, 0.031, -0.085); the fold and unfold take 1 s.
 *
 * Tried: the bands on boss, shield_top and shield_bot stayed flat however the joints were named, ordered or the meshes
 * hung (HellForge 0.5.0-beta draws model meshes from the root joint; the installed copy carries data built by branch
 * fix-model-mesh-joints in data/, the repo keeps the spec). So the bands hang on joints of their own (hs_boss, hs_top,
 * hs_bot, after the twelve), which this code poses every frame. Ctrl+J steps how:
 *   copy:   the clips' turns of boss, shield_top and shield_bot (the game's draw and stow, the Iron Horus mod's fold)
 *   folded: the Iron Horus fold above, held
 *   flat:   the rest pose, held
 * Every second for a minute after an SH-20 spawns it logs how the clips turn boss, shield_top and shield_bot. */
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

#define VERSION "0.2.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define IRON_HORUS 0x52D7E3D6B05D45D3ull   /* "yui/hoshino_shield_probe/iron_horus" */
#define SHIELD_TOP 0x6D3309E2u              /* thin hashes of the joints' names */
#define SHIELD_BOT 0x067204DFu

/* the SH-20's joints in its own order (numbers 2 to 11; 0 and 1 are StingrayEntityRoot and FbxAxisSystem_ConvertNode) */
static const struct { uint32_t hash; const char* name; int parent; } kJoints[] = {
    {0xF6A74A61u, "ballistic_shield_backpack", -1}, {0x315CD161u, "game_mesh", 0}, {0xA3D491D1u, "collision", 0}, {0x975CEBBDu, "skeleton", 0},
    {0x2E586D69u, "g_ballistic_shield", 1}, {0xF8B92F89u, "g_ballistic_shield_broken", 1}, {0xCAE4EE78u, "c_collision", 2},
    {0x9B115563u, "boss", 3}, {0x6D3309E2u, "shield_top", 7}, {0x067204DFu, "shield_bot", 7},
};
#define NJ (sizeof kJoints / sizeof kJoints[0])
#define J_SKELETON 3
#define J_BOSS 7
#define J_TOP 8
#define J_BOT 9
static uint32_t g_node[NJ];
static const uint32_t kBand[3] = {0x2F05C290u, 0x863312A2u, 0x322690D0u};   /* thin hashes of kBandName */
static const char* const kBandName[3] = {"hs_boss", "hs_top", "hs_bot"};
static uint32_t g_band[3];
static int g_mode;                     /* 0 copy, 1 folded, 2 flat */
static const char* const kMode[3] = {"copy the clips", "Iron Horus fold, held", "flat, held"};
static int g_keyJ;
static double Rel(const float a[16], const float b[16])   /* how far b's frame is turned against a's, in degrees */
{
    double t = 0;
    for (int r = 0; r < 3; r++) t += a[4 * r] * b[4 * r] + a[4 * r + 1] * b[4 * r + 1] + a[4 * r + 2] * b[4 * r + 2];
    double c = (t - 1) / 2;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    return acos(c) * 57.29578;
}

static const HfSet kShieldSet[] = {{HF_FIELD(Unit, unit), HF_U64(IRON_HORUS)}, {0}};
static const HfEditDef kShield = {sizeof kShield, .entity = HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK, .set = kShieldSet};

typedef uint8_t (*HasFn)(uint32_t unit);
typedef uint32_t (*NodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*CountFn)(uint32_t unit);
static HasFn s_hasMachine, s_hasBlender;
static NodeFn s_node;
static CountFn s_count;
static int s_ready;
static double g_now;

static uint32_t g_entity, g_unit, g_top, g_bot;
static void Pose(void);
static double g_since, g_next;

/* a node's world axes, as kb_core's UnitNode reads its position: the node's 4x4 world pose, rows right, forward, up */
static int NodeAxes(uint32_t unit, uint32_t node, float m[16])
{
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, nodes;
    uint32_t count, slot = unit & 0x3FFFFF;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || slot >= count || !(objects = Pointer(registry + 0x88)) ||
        !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 0x70, &count, 4) || node >= count || !(nodes = Pointer(object + 0x88)))
        return 0;
    return ReadAt(nodes + 64u * node, m, 64);
}
typedef void (*PoseFn)(uint32_t unit, int32_t node, const float* pose);
static PoseFn s_setPose;
/* child's pose against its parent from both world poses (rows right, forward, up, position), in UnitSetLocalPose's
 * layout: the 3x3 rows, the position, the scale */
static void Local(const float p[16], const float c[16], float out[16])
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) out[3 * i + j] = c[4 * i] * p[4 * j] + c[4 * i + 1] * p[4 * j + 1] + c[4 * i + 2] * p[4 * j + 2];
    float d[3] = {c[12] - p[12], c[13] - p[13], c[14] - p[14]};
    for (int j = 0; j < 3; j++) out[9 + j] = d[0] * p[4 * j] + d[1] * p[4 * j + 1] + d[2] * p[4 * j + 2];
    out[12] = out[13] = out[14] = 1;
    out[15] = 0;
}
/* the Iron Horus fold, held (boss, shield_top, shield_bot), and the rest pose: 180 degrees about x is rows (1,0,0),
 * (0,-1,0), (0,0,-1) */
static const float kFolded[3][16] = {
    {1, 0, 0, 0, -1, 0, 0, 0, -1, 0, 0.181f, 0.144f, 1, 1, 1, 0},
    {1, 0, 0, 0, -1, 0, 0, 0, -1, 0, -0.074f, 0.295f, 1, 1, 1, 0},
    {1, 0, 0, 0, -1, 0, 0, 0, -1, 0, 0.031f, -0.085f, 1, 1, 1, 0},
};
static const float kFlat[3][16] = {
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0},
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.092f, 0.265f, 1, 1, 1, 0},
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.092f, -0.252f, 1, 1, 1, 0},
};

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

/* poses the bands' joints, every frame */
static void Pose(void)
{
    float m[NJ][16], l[16];
    int ok = 1;
    for (int j = J_SKELETON; j <= J_BOT && ok; j++) ok = (j == J_SKELETON || j >= J_BOSS) ? NodeAxes(g_unit, g_node[j], m[j]) : 1;
    if (!ok || g_band[0] >= 64 || g_band[1] >= 64 || g_band[2] >= 64) return;
    for (int b = 0; b < 3; b++)
    {
        if (g_mode == 1) { s_setPose(g_unit, (int32_t)g_band[b], kFolded[b]); continue; }
        if (g_mode == 2) { s_setPose(g_unit, (int32_t)g_band[b], kFlat[b]); continue; }
        if (b == 0) Local(m[J_SKELETON], m[J_BOSS], l);
        else Local(m[J_BOSS], m[b == 1 ? J_TOP : J_BOT], l);
        s_setPose(g_unit, (int32_t)g_band[b], l);
    }
}

static void Watch(void)
{
    if (!g_entity || !s_ready) return;
    if (!g_unit)
    {
        uint8_t d[24];
        if (!Descriptor(g_entity, d) || !(g_unit = Word(d + 12))) return;
        g_top = s_node(g_unit, SHIELD_TOP);
        g_bot = s_node(g_unit, SHIELD_BOT);
        Log("SH-20 %u: unit %08x, %u nodes, state machine %s, blender %s; shield_top node %u, shield_bot node %u", g_entity,
            g_unit, s_count(g_unit), s_hasMachine(g_unit) ? "yes" : "NO", s_hasBlender(g_unit) ? "yes" : "NO", g_top, g_bot);
        char line[512];
        size_t k = 0;
        for (size_t j = 0; j < NJ; j++)
        {
            g_node[j] = s_node(g_unit, kJoints[j].hash);
            k += (size_t)snprintf(line + k, sizeof line - k, "%s%s %u (SH-20: %u)", j ? ", " : "", kJoints[j].name, s_node(g_unit, kJoints[j].hash), (unsigned)j + 2);
            if (k >= sizeof line) k = sizeof line - 1;
        }
        Log("  joint numbers: %s", line);
        for (int b = 0; b < 3; b++) g_band[b] = s_node(g_unit, kBand[b]);
        Log("  band joints (12, 13, 14 expected): %s %u, %s %u, %s %u; posing: %s", kBandName[0], g_band[0], kBandName[1], g_band[1],
            kBandName[2], g_band[2], kMode[g_mode]);
    }
    Pose();
    if (g_now < g_next || g_now - g_since > 60) return;
    g_next = g_now + 1;
    float root[16], m[NJ][16];
    if (!NodeAxes(g_unit, 0, root)) { Log("  the SH-20's unit is gone"); g_entity = 0; return; }
    char line[512];
    size_t k = 0;
    for (size_t j = 0; j < NJ; j++)
    {
        if (!NodeAxes(g_unit, g_node[j], m[j])) { Log("  joint %s unreadable", kJoints[j].name); g_entity = 0; return; }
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
    if (down && !g_keyJ) { g_mode = (g_mode + 1) % 3; Log("posing: %s", kMode[g_mode]); }
    g_keyJ = down;
    Watch();
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    s_hasMachine = (HasFn)Fn("UnitHasAnimationStateMachine", 0x2016B0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 FF 92 B0 01 00 00 33 C9 48 85 C0 0F 95 C1 8B C1 48");
    s_hasBlender = (HasFn)Fn("UnitHasAnimationBlender", 0x2016E0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 FF 92 A8 01 00 00 33 C9 48 85 C0 0F 95 C1 8B C1 48");
    s_node = (NodeFn)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    s_count = (CountFn)Fn("UnitNumSceneGraphItems", 0x2047B0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 FF 92 E8 00 00 00 8B 40 10 48 83 C4 28 C3");
    s_setPose = (PoseFn)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_ready = s_hasMachine && s_hasBlender && s_node && s_count && s_setPose;
    Log(s_ready ? "ready: equip the SH-20, draw and stow it; Ctrl+J steps the posing (copy, folded, flat)" : "the checks are off (see above)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hoshino Shield Probe " VERSION ": the SH-20 Ballistic Shield wears the Iron Horus");
    if (api->edit_entity(mod, &kShield)) Log("the SH-20's unit could not be changed (the log above says why)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
