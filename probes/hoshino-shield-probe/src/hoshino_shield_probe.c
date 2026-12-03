/* Hoshino Shield Probe (yui.hoshino-shield-probe): research for Hoshino's kit. The SH-20 Ballistic Shield wears the
 * Iron Horus: a unit of this mod's data (hellforge-data.json) with the SH-20's collision, its three bands on the
 * SH-20's hinge joints (models/src/iron_horus_build.py), playing the animations the game has under the SH-20's name:
 * with the Iron Horus mod on as well, that mod's fold (its author lets Yui use it).
 * Every SH-20 in the session changes; turn it off when done.
 *
 * 0.1.1 played: the shield stayed flat on the back and in hand. Each SH-20 that spawns is logged: whether its unit has
 * an animation state machine and blender, and every second for a minute how its two hinges are turned against its root
 * (0 degrees flat, 180 folded). 0.1.2 logged distances, which a turn about a hinge does not change. Draw and stow it a
 * few times while it logs.
 *
 * 0.1.4 played with the Iron Horus mod on: still flat. The model's joints had the SH-20's names but not its order (the
 * game's clips may find joints by number), so 0.1.5 has them in the SH-20's order and logs each joint's number.
 *
 * 0.1.5 played: the hinges turned (50 degrees, both) and the shield stayed flat. HellForge 0.5.0-beta draws a model's
 * meshes from its root joint, so moving joints leave them at rest; branch fix-model-mesh-joints puts each mesh on a joint
 * of its own. To test before that lands, the installed copy carries data built by that branch's CLI as a patch on the
 * SH-20's bundle (fc1a5bf2f3ff15df) in data/, in place of hellforge-data.json. The game bytes stay out of the repo.
 *
 * 0.1.6 played: still flat, and top and bottom always turned together (0 or 50 degrees against the root): the whole
 * shield tilting, not a fold. 0.1.7 leaves the SH-20 as it is (MEASURE 1), so with the Iron Horus mod on it measures
 * that mod's own shield, and logs every joint turned against its parent: the joints its fold moves, and how far. */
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

#define VERSION "0.1.7"
#define MEASURE 1   /* 1: leave the SH-20 as it is and measure the shield it has */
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
static uint32_t g_node[NJ];
static double Rel(const float a[12], const float b[12])   /* how far b's frame is turned against a's, in degrees */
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
static double g_since, g_next;

/* a node's world axes, as kb_core's UnitNode reads its position: the node's 4x4 world pose, rows right, forward, up */
static int NodeAxes(uint32_t unit, uint32_t node, float m[12])
{
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, nodes;
    uint32_t count, slot = unit & 0x3FFFFF;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || slot >= count || !(objects = Pointer(registry + 0x88)) ||
        !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 0x70, &count, 4) || node >= count || !(nodes = Pointer(object + 0x88)))
        return 0;
    return ReadAt(nodes + 64u * node, m, 48);
}
static double Turn(const float a[12], const float b[12])   /* the angle between two nodes' up axes, in degrees */
{
    double d = a[8] * b[8] + a[9] * b[9] + a[10] * b[10];
    if (d > 1) d = 1;
    if (d < -1) d = -1;
    return acos(d) * 57.29578;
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
    }
    if (g_now < g_next || g_now - g_since > 60) return;
    g_next = g_now + 1;
    float root[12], m[NJ][12];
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
    s_ready = s_hasMachine && s_hasBlender && s_node && s_count;
    Log(s_ready ? "ready: equip the SH-20, then draw and stow it while it logs" : "the checks are off (see above)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hoshino Shield Probe " VERSION ");
    if (MEASURE) Log("measuring only: the SH-20 keeps its own unit (the Iron Horus mod's, when that is on)");
    else if (api->edit_entity(mod, &kShield)) Log("the SH-20's unit could not be changed (the log above says why)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
