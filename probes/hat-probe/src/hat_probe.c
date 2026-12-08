/* Hat Probe (yui.hat-probe): research for putting a model on the Helldiver's head. Yui's DUM cone hat.
 *
 * The hat is a unit of the mod's own package (hellforge-data.json, "yui/hat/dum": Yui's dum_hat.glb with a copy of
 * Stingray's standard material), spawned with the engine's WorldSpawnUnit once the local Helldiver is out, and placed
 * every frame on his head node (IdString32 "head", 0x8C5570C9; photomode.md lists it as node 90) with UnitSetLocalPose,
 * the way Koleda's car follows the FRV (models-world-notes.md). The head bone's axes are not known, so which of its axes
 * the hat stands along, its height above the node and a turn about that axis are set with keys and logged.
 *
 * Keys (in a mission, game window focused):
 *   Insert     the hat's up axis: the head's +Z, -Z, +X, -X, +Y, -Y
 *   PageUp/Dn  the hat 1 cm higher / lower along that axis
 *   Home       the hat on / off
 *   End        log the head's axes and the hat's place now
 * Settings and the head node's axes are logged when the hat goes on. Credit: the engine functions are HellForge's
 * mapping, called by address where the release does not name them, as Koleda does. */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define BUILD "25480438"
#define VERSION "0.1.6"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define Log(...) do { if (g_lines++ < 1500) hf->log(self, __VA_ARGS__); } while (0)

static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x7FFFFFFF0000) && n <= UINT64_C(0x7FFFFFFF0000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* index)
{
    uint8_t h[20], row[8];
    if (!ReadAt(at, h, sizeof h)) return 0;
    uintptr_t entries = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16);
    if (!AddressOk(entries, 8) || !n || n > limit || (n & (n - 1)) || key == empty) return 0;
    for (unsigned i = 0; i < n && i < 128; i++)
    {
        if (!ReadAt(entries + 8u * ((key * mult + i) & (n - 1)), row, 8)) return 0;
        if (Word(row) == key) { *index = Word(row + 4); return *index != UINT32_MAX; }
        if (Word(row) == empty) return 0;
    }
    return 0;
}
static uint8_t* (*g_recordFn)(uint32_t entity);
static int g_recordSeen, g_recordAsks;
static uint32_t UnitOf(uint32_t entity)
{
    uint8_t out[24];
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    if (!g_recordFn)
    {
        uintptr_t root = Pointer(game + 0x346BF98);
        uint32_t index;
        if (root && Lookup(root + 0xF1AEB0, entity, 1048576, &index) && index < 262144 &&
            ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity) { g_recordSeen = 1; return Word(out + 12); }
        if (g_recordSeen) return 0;
        if (g_recordAsks < 6 && hf->size >= offsetof(HfApi, function) + sizeof hf->function)
        {
            g_recordAsks++;
            g_recordFn = (uint8_t* (*)(uint32_t))hf->function(self, "EntityDescriptor");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity ? Word(out + 12) : 0;
}
static int Focused(void)
{
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* ---- the engine ----------------------------------------------------------------------------------------------------- */
#define UNIT_TYPE 0xE0A48D0BE9A7453FULL      /* "unit" */
#define HAT_RES 0xEF07C02F68B366B4ULL        /* "yui/hat/dum" */
#define HEAD 0x8C5570C9u                      /* IdString32 "head" */
static HfFn_WorldSpawnUnit e_spawn;
static HfFn_MainWorld e_world;
static HfFn_UnitHasNode e_has;
static HfFn_UnitNode e_node;
static HfFn_UnitWorldPose e_wpose;
static HfFn_UnitSetLocalPose e_setPose;
static HfFn_UnitSetUnitVisibility e_vis;
static HfFn_WorldLinkUnitHandles e_link;
static HfFn_CanGetResource e_can;
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static int Resolve(void)
{
    e_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    e_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    e_vis = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    e_has = (HfFn_UnitHasNode)Fn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    e_node = (HfFn_UnitNode)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    e_wpose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    e_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    e_link = (HfFn_WorldLinkUnitHandles)Fn("WorldLinkUnitHandles", 0x3361C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B E9 41 8B D9 8B CA 41 8B F0 E8");
    e_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    return e_spawn && e_world && e_vis && e_has && e_node && e_wpose && e_setPose && e_can;
}
static void Destroy(uint32_t handle)   /* the world table's destroy entry, as Portals and Koleda */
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

/* ---- the hat -------------------------------------------------------------------------------------------------------- */
static atomic_uint g_avatar;
static void OnLand(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity) atomic_store(&g_avatar, p->entity);
}
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}
static int s_on = 1, s_axis = 0;   /* 0.1.3: always +Z (0.1.0: the head's +Z is its up); Insert now picks linked or followed */
static int s_follow;
static float s_lift = 0.19f;       /* 0.1.5: metres above the head node along its up (x); Yui fitted 0.23 and 0.15 (0.1.4), the middle until more fits come in */
static int g_linked;
static const char* const kAxis[6] = {"+Z", "-Z", "+X", "-X", "+Y", "-Y"};
static uint32_t g_hat, g_wearer, g_headNode;
static int g_tries;
static double g_onAt = -1;   /* 0.1.3: when the hat went on, for a log a second later */

/* the hat's pose from the head's world matrix (rows: x, y, z axes, position): the hat's own z (its up, after HellForge's
 * import of the glb's y-up) along the chosen head axis, its x and y the head's other two */
static void HatPose(const float* h, float out[16])
{
    /* 0.1.4 (0.1.3's log and Yui's screenshot): the head node's UP is its x row (world z 0.97-1.00 standing), its z is
     * sideways; so the hat's rows are the head's y, z, x, and the lift is along the head's x */
    float m[16] = {h[4], h[5], h[6], 0, h[8], h[9], h[10], 0, h[0], h[1], h[2], 0,
                   h[12] + h[0] * s_lift, h[13] + h[1] * s_lift, h[14] + h[2] * s_lift, 1};
    memcpy(out, m, sizeof m);
}
static void SetPose(uint32_t unit, const float m[16])   /* the engine's local pose: 3x3, position at +9, scale at +12 */
{
    float l[16] = {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14], 1, 1, 1, 0};
    e_setPose(unit, 0, l);
}
static void LinkPose(void)
{
    float l[16] = {0, 1, 0, 0, 0, 1, 1, 0, 0, s_lift, 0, 0, 1, 1, 1, 0};   /* 0.1.4: rows y, z, x of the head; lifted along its x (its up) */
    if (g_hat) e_setPose(g_hat, 0, l);
}
static void HatOff(const char* why)
{
    if (g_hat) { Destroy(g_hat); Log("the hat off (%s)", why); }
    g_hat = 0; g_wearer = 0;
}
static void LogAxes(const char* why)
{
    const float* h = g_wearer ? e_wpose(g_wearer, (int32_t)g_headNode) : NULL;
    if (!h) return;
    Log("%s: head node %u at %.2f %.2f %.2f; its x %.2f %.2f %.2f, y %.2f %.2f %.2f, z %.2f %.2f %.2f; the hat along %s, %.2f m up", why, g_headNode,
        (double)h[12], (double)h[13], (double)h[14], (double)h[0], (double)h[1], (double)h[2], (double)h[4], (double)h[5], (double)h[6],
        (double)h[8], (double)h[9], (double)h[10], kAxis[s_axis], (double)s_lift);
    /* 0.1.2 (Yui: HD2 has two body types): the head node's height above the unit's root, along the root's up (z);
     * the two bodies should give two different numbers when standing still, so the fits can be told apart */
    const float* hp = g_hat ? e_wpose(g_hat, 0) : NULL;
    if (hp)
    {
        float o[3] = {hp[12] - h[12], hp[13] - h[13], hp[14] - h[14]};
        Log("%s: HAT from the head node along the head's x %.3f, y %.3f, z %.3f m (should be %.2f, 0, 0); the hat's up %.2f %.2f %.2f, the head's up (x) %.2f %.2f %.2f",
            why, (double)(o[0] * h[0] + o[1] * h[1] + o[2] * h[2]), (double)(o[0] * h[4] + o[1] * h[5] + o[2] * h[6]),
            (double)(o[0] * h[8] + o[1] * h[9] + o[2] * h[10]), (double)s_lift, (double)hp[8], (double)hp[9], (double)hp[10],
            (double)h[0], (double)h[1], (double)h[2]);
    }
    const float* r = e_wpose(g_wearer, 0);
    if (!r) return;
    float d[3] = {h[12] - r[12], h[13] - r[13], h[14] - r[14]};
    float px = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], py = d[0] * r[4] + d[1] * r[5] + d[2] * r[6], pz = d[0] * r[8] + d[1] * r[9] + d[2] * r[10];
    Log("%s: BODY head node from the root along the root's x %.3f, y %.3f, z %.3f m (straight-line %.3f m; root at %.2f %.2f %.2f, its z %.2f %.2f %.2f); stand still for a clean number; hat %.2f m up",
        why, (double)px, (double)py, (double)pz, (double)sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]),
        (double)r[12], (double)r[13], (double)r[14], (double)r[8], (double)r[9], (double)r[10], (double)s_lift);
}
static void HatOn(uint32_t unit)
{
    if (g_tries >= 30) return;
    g_tries++;
    if (!(e_can(UNIT_TYPE, HAT_RES) & 1)) { if (g_tries == 1 || g_tries == 30) Log("yui/hat/dum is not loaded (try %d)", g_tries); return; }
    if (!e_has(unit, HEAD)) { Log("the Helldiver's unit %08x has no head node", unit); g_tries = 30; return; }
    void* world = e_world();
    const float* h = world ? e_wpose(unit, (int32_t)e_node(unit, HEAD)) : NULL;
    if (!h) return;
    float m[16];
    g_headNode = e_node(unit, HEAD);
    HatPose(h, m);
    uint64_t res = HAT_RES, name = 0;
    void* u = e_spawn(world, &res, &name, m, 0, 0, 1, 0);
    uint32_t hh = 0;
    if (!u || !ReadAt((uintptr_t)u + 8, &hh, 4) || !hh) { Log("the hat did not spawn"); g_tries = 30; return; }
    g_hat = hh; g_wearer = unit;
    e_vis(g_hat, 1, 1);
    /* 0.1.1 (Yui: it lags behind the head while running): linked to the head node, so the engine carries it with the
     * bone; its own pose is then local to the head: no turn (0.1.0's +Z stood it upright, as Yui saw), lifted along
     * the head's z (which PageUp/PageDown moved up and down in 0.1.0) */
    g_linked = 0;
    if (e_link && !s_follow)
    {
        e_link(world, g_hat, 0, unit, g_headNode);
        g_linked = 1;
        LinkPose();
    }
    Log("the hat on: unit %08x on the Helldiver %08x's head (node %u), %s", g_hat, unit, g_headNode, g_linked ? "linked to it" : "following it each frame");
    LogAxes("the hat on");
    g_onAt = g_now;
}
static int g_inMission;
static int g_refitReset;
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[5];
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission) { g_inMission = m; g_refitReset = 1; g_hat = 0; g_wearer = 0; g_tries = 0; Log(m ? "mission start" : "mission end"); }
    if (!m) return;
    int f = Focused();
    int k[5] = {f && (GetAsyncKeyState(VK_INSERT) & 0x8000), f && (GetAsyncKeyState(VK_PRIOR) & 0x8000), f && (GetAsyncKeyState(VK_NEXT) & 0x8000),
                f && (GetAsyncKeyState(VK_HOME) & 0x8000), f && (GetAsyncKeyState(VK_END) & 0x8000)};
    if (k[0] && !prev[0]) { s_follow = !s_follow; Log("Insert: the hat %s", s_follow ? "followed each frame (not linked)" : "linked to the head"); HatOff("Insert"); g_tries = 0; }
    if (k[1] && !prev[1]) { s_lift += 0.01f; Log("PageUp: %.2f m up", (double)s_lift); if (g_linked) LinkPose(); }
    if (k[2] && !prev[2]) { s_lift -= 0.01f; Log("PageDown: %.2f m up", (double)s_lift); if (g_linked) LinkPose(); }
    if (k[3] && !prev[3]) { s_on = !s_on; if (!s_on) HatOff("Home"); else { g_tries = 0; Log("Home: the hat on"); } }
    if (k[4] && !prev[4]) LogAxes("End");
    if (g_onAt >= 0 && g_now - g_onAt > 1.0) { g_onAt = -1; LogAxes("a second after the hat went on"); }
    memcpy(prev, k, sizeof prev);
    uint32_t unit = UnitOf(atomic_load(&g_avatar));
    if (g_hat && unit != g_wearer) HatOff(unit ? "a new Helldiver" : "the Helldiver is gone");
    if (!s_on || !unit) return;
    if (!g_hat) { HatOn(unit); return; }
    /* 0.1.3 (Yui: 0.1.2's linked hat sat in the head and PageUp did nothing): the engine seems to reset the linked
     * unit's local pose, so the lift is put back every frame */
    if (g_linked)
    {
        LinkPose();
        /* 0.1.6 (Yui: on the 2nd mission the hat was gone until Home; the log had it 354 m from the head a second after
         * it went on): if the linked hat is ever over 1 m from the head, it is put on again (5 times a mission at most) */
        static double nextCheck;
        static int refits;
        if (g_refitReset) { g_refitReset = 0; refits = 0; }
        if (g_now >= nextCheck)
        {
            nextCheck = g_now + 0.5;
            const float* hp = e_wpose(g_hat, 0);
            const float* hd = e_wpose(unit, (int32_t)g_headNode);
            if (hp && hd)
            {
                float d[3] = {hp[12] - hd[12], hp[13] - hd[13], hp[14] - hd[14]};
                float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (dist > 1.0f && refits < 5)
                {
                    refits++;
                    Log("the hat came off the head (%.1f m away): putting it on again (%d)", (double)dist, refits);
                    HatOff("came off");
                    g_tries = 0;
                }
            }
        }
        return;
    }
    const float* h = e_wpose(unit, (int32_t)g_headNode);
    if (!h) return;
    float pose[16];
    HatPose(h, pose);
    SetPose(g_hat, pose);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    if (!Resolve()) { g_ready = -1; Log("REFUSED: an engine function is missing"); return; }
    g_ready = 1;
    Log("ready: the DUM hat goes on the local Helldiver's head (Insert: linked or followed, PageUp/PageDown: height, Home: on/off, End: log)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("Hat Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0)) Log("some events are unavailable");
    return 0;
}
