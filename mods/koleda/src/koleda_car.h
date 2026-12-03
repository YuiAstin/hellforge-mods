/* koleda_car.h: the FRV Sinveiler's own look (0.5.0, test), Yui's car model.
 *
 * The FRV stays the FRV underneath: its physics, driving, seats and turret. Once it is out, its own look is hidden
 * (UnitSetUnitVisibility) and five units of the mod's package (hellforge-data.json, "yui/koleda/car") are spawned and
 * linked to it: the body on its root, each wheel on that wheel's spin joint (l_front_rotation, r_front_rotation,
 * l_rear_rotation, r_rear_rotation: the FRV's own names, recovered by their hashes), so the wheels turn and steer with
 * the FRV's. A wheel's own local rotation cancels its joint's rest turn, so it sits as modelled (its axle along X).
 * They are destroyed when the Sinveiler goes; a new mission's world takes them with it.
 *
 * The car model: models/koleda_car_body.glb and koleda_car_wheel_*.glb, built by models/src/koleda_car_build.py from
 * "Cyberpunk car" by 4d_Bob (CC BY 4.0): the body stretched onto the FRV's wheelbase, its origin on the FRV's root;
 * each wheel's on its centre. Its material a copy of the shuttle's (vehicle shader m_vehicle_base: albedo, mra, normal).
 *
 * Every engine function is the HellForge mapping's when the release maps it, otherwise called by address once its code
 * reads as the HellForge dev kit's mapping has it; any one missing: the FRV keeps its own look. Logged once a Sinveiler: the FRV's wheel joints against its root (to fit the body to them). */
#ifndef KOLEDA_CAR_H
#define KOLEDA_CAR_H

#define CAR_UNIT_TYPE 0xE0A48D0BE9A7453FULL   /* "unit" */
static const uint64_t kCarRes[6] = {0x164B97E142DD0706ULL, 0xEA4F3C1678076172ULL, 0xE344DB890C953FD1ULL, 0xB9640F1BDF40091FULL, 0x4174891C81AB0BAAULL,
                                    0x6D6E7EC4515FEC3BULL};
/* 0.5.3, a look test (0.5.2 played: the car still unseen): the FRV is not hidden; wheel_fl draws with a copy of the FRV's
 * own body material (the LUT shader, as the visible wand's), wheel_fr with Stingray's standard material, the rest with
 * the vehicle shader's copy; and a sixth unit, body_std (the body with the standard material), stands unlinked 5 m to
 * the FRV's right. Which of them shows says whether the material or the link hides the car. */
#define CAR_LOOK_TEST 0
/* models/src/koleda_car_build.py: the car 1.2x about the ground under the FRV's root, 0.283 m below it */
#define CAR_SIZE 1.2f
#define CAR_GROUND (-0.283f)
/* her size while she drives it, so her head stays inside the roof */
#define CAR_RIDER 0.8f
#define CAR_BACK (-0.25f)   /* metres the whole car sits behind the FRV (negative: ahead): 0.5.18 at +0.25 put the seats further forward of her */
static const char* const kCarName[6] = {"body", "wheel_fl", "wheel_fr", "wheel_rl", "wheel_rr", "body_std"};

#include "hellforge_functions.h"
/* The entity route: a copy of the M-103 FRV wearing the car's body, spawned as the game spawns its own vehicles (the
 * game draws what it spawns as an entity; a unit spawned on its own, ours or the FRV's, was never seen). */
static uint64_t c_carEntity;
static uint8_t c_spawnContext[0x8A0];
static __attribute__((unused)) void CarEntityAdd(const HfApi* api, HfMod* mod)
{
    if (!api->add_entity) return;
    HfEntity e = {sizeof e};
    e.base = 0x9B2140378640432EULL;
    e.name = "yui/koleda/car_frv";
    e.unit = "yui/koleda/car/body_std";
    c_carEntity = api->add_entity(mod, &e);
    api->log(mod, c_carEntity ? "the car: entity yui/koleda/car_frv (the FRV with the car's body) added" : "the car: the car entity was refused (the log above says why)");
}
static __attribute__((unused)) void CarEntitySpawn(const float* pose)
{
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    if (!c_carEntity || !spawn) { Log("the car: entity route skipped (%s)", c_carEntity ? "RequestEntitySpawn not mapped" : "no entity"); return; }
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    _Static_assert(sizeof info == 0x58, "the spawn record is 0x58 bytes");
    memset(&info, 0, sizeof info);
    memset(c_spawnContext, 0, sizeof c_spawnContext);
    info.one = 1;
    info.network = 0x7FFF;
    memcpy(info.pose, pose, sizeof info.pose);
    for (int a = 0; a < 3; a++) info.pose[12 + a] -= 10 * pose[a];
    info.pose[14] += 0.5f;
    info.context = c_spawnContext;
    uint32_t out = 0;
    spawn(&out, c_carEntity, &info);
    Log("the car: entity route, the FRV copy with the car's body 10 m to its left: %s (entity %u)", out && out != UINT32_MAX ? "spawned" : "nothing came back", out);
}
/* the FRV's spin joints for wheel_fl, fr, rl, rr (IdString32: MurmurHash64A >> 32) */
static const uint32_t kCarJoint[4] = {0x73DE6D31u, 0xCA38C70Cu, 0x568199C8u, 0xABF3980Du};
static const char* const kCarJointName[4] = {"l_front_rotation", "r_front_rotation", "l_rear_rotation", "r_rear_rotation"};

static const int c_on = 1;
static const float c_lift = 0;   /* metres the body sits over the FRV's root (fitting, from the logged wheel joints) */

static HfFn_WorldSpawnUnit c_spawn;
static HfFn_MainWorld c_world;
static HfFn_WorldLinkUnitHandles c_link;
static HfFn_UnitSetUnitVisibility c_vis;
static HfFn_UnitHasNode c_has;
static HfFn_UnitNode c_node;
static HfFn_UnitWorldRotation c_wrot;
static HfFn_UnitWorldPose c_wpose;
static HfFn_UnitSetLocalPose c_setPose;
static HfFn_CanGetResource c_can;
static int c_ready = -1;            /* -1 not looked, 0 off, 1 on */
static uint32_t c_frv, c_unit[6];   /* the FRV the car is on, and its five units */
static int c_tries;
static double c_showAgain;
static int c_partsHidden;
static double c_next;

typedef void (*ScaleFn)(uint32_t unit, int32_t node, const float* scale);
static ScaleFn c_scale;
static uint32_t c_rider;
static void* CarFn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("the car: %s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static int CarResolve(void)
{
    if (c_ready >= 0) return c_ready;
    c_ready = 0;
    if (!c_on) return 0;
    c_spawn = (HfFn_WorldSpawnUnit)CarFn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    c_world = (HfFn_MainWorld)CarFn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    c_link = (HfFn_WorldLinkUnitHandles)CarFn("WorldLinkUnitHandles", 0x3361C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B E9 41 8B D9 8B CA 41 8B F0 E8");
    c_vis = (HfFn_UnitSetUnitVisibility)CarFn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    c_has = (HfFn_UnitHasNode)CarFn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    c_node = (HfFn_UnitNode)CarFn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    c_wrot = (HfFn_UnitWorldRotation)CarFn("UnitWorldRotation", 0x1FD1D0, "48 89 5C 24 08 57 48 83 EC 30 48 8B F9 49 63 D8 8B CA E8");
    c_wpose = (HfFn_UnitWorldPose)CarFn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    c_setPose = (HfFn_UnitSetLocalPose)CarFn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    c_scale = (ScaleFn)CarFn("UnitSetLocalScale", 0x1FC8F0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 60 49 8B F8 48 63 F2 E8");
    c_can = (HfFn_CanGetResource)CarFn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    c_ready = c_spawn && c_world && c_link && c_vis && c_has && c_node && c_wrot && c_wpose && c_setPose && c_can;
    Log(c_ready ? "the car: ready (the FRV Sinveiler gets Yui's car)" : "the car: off (an engine function is missing): the FRV keeps its own look");
    return c_ready;
}

/* quaternions are x, y, z, w */
/* 0.5.13: the car follows the FRV instead of being linked to it (hidden, the FRV took what was linked with it, with or
 * without include_children): each frame its units are placed on the FRV's root and wheel joints. */
static uint32_t c_wnode[4];
static float c_wq[4][4];
static void MatMul(const float a[16], const float b[16], float o[16])   /* row vectors: a then b */
{
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            o[4 * r + c] = a[4 * r] * b[c] + a[4 * r + 1] * b[4 + c] + a[4 * r + 2] * b[8 + c] + a[4 * r + 3] * b[12 + c];
}
static void QMul(const float a[4], const float b[4], float o[4])
{
    o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}
/* a pose (rows: the rotated x, y and z axes, then the position) from a rotation and a position */
static void PoseOf(const float q[4], const float p[3], float m[16])
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                  2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                  2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    for (int i = 0; i < 3; i++) { m[4 * i] = r[3 * i]; m[4 * i + 1] = r[3 * i + 1]; m[4 * i + 2] = r[3 * i + 2]; m[4 * i + 3] = 0; }
    m[12] = p[0]; m[13] = p[1]; m[14] = p[2]; m[15] = 1;
}

/* UnitSetLocalPose takes the engine's local pose, not a 4x4: a 3x3 rotation (rows right, forward, up), the position at
 * +9, the scale at +12. A 4x4 handed to it (0.5.13) stretched the body across the sky. */
static void SetPose(uint32_t unit, const float m[16])
{
    float l[16] = {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14], 1, 1, 1, 0};
    c_setPose(unit, 0, l);
}

/* her Helldiver at CAR_RIDER while she rides the car, back to 1 when she gets out or it goes (0: her unit as it is) */
static void CarRider(uint32_t avatarUnit)
{
    if (!c_scale || CAR_LOOK_TEST) return;
    if (avatarUnit != c_rider && c_rider) { float one[3] = {1, 1, 1}; c_scale(c_rider, 0, one); Log("the car: she is her size again"); }
    if (avatarUnit) { float s[3] = {CAR_RIDER, CAR_RIDER, CAR_RIDER}; c_scale(avatarUnit, 0, s); if (avatarUnit != c_rider) Log("the car: she sits at %.0f%% of her size", (double)(CAR_RIDER * 100)); }
    c_rider = avatarUnit;
}

static void CarDestroy(uint32_t handle)
{
    typedef void (*DestroyFn)(void* world, uint32_t unit);
    uintptr_t api, table;
    DestroyFn destroy;
    void* world;
    if (!handle || !game || !(api = Pointer(game + 0x3326308)) || !(table = Pointer(api + 8)) ||
        !(destroy = (DestroyFn)Pointer(table + 0x60)) || !(world = (void*)Pointer(game + 0x346BFA0))) return;
    if (!hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60")) return;   /* (Portals' check) */
    destroy(world, handle);
}
/* the Sinveiler went: its car with it (the world is still there) */
static void CarGone(void)
{
    c_partsHidden = 0;
    CarRider(0);
    for (int i = 0; i < 6; i++) { CarDestroy(c_unit[i]); c_unit[i] = 0; }
    c_frv = 0;
    c_tries = 0;
}
/* a new mission: the old world took the units */
static void CarReset(void)
{
    c_partsHidden = 0;
    CarRider(0);
    memset(c_unit, 0, sizeof c_unit);
    c_frv = 0;
    c_tries = 0;
}

static void CarAttach(uint32_t frv)
{
    if (c_tries >= 20) return;
    c_tries++;
    for (int i = 0; i < 5; i++)
        if (!(c_can(CAR_UNIT_TYPE, kCarRes[i]) & 1)) { if (c_tries == 1 || c_tries == 20) Log("the car: yui/koleda/car/%s is not loaded (try %d)", kCarName[i], c_tries); return; }
    void* world = c_world();
    if (!world) return;
    for (int j = 0; j < 4; j++)
        if (!c_has(frv, kCarJoint[j])) { Log("the car: the FRV has no %s joint: it keeps its own look", kCarJointName[j]); c_tries = 20; return; }
    const float* root = c_wpose(frv, 0);
    float rootRot[4] = {0, 0, 0, 1};
    c_wrot(rootRot, frv, 0);
    float pose[16];
    memcpy(pose, root, sizeof pose);
    uint64_t name = 0;
    for (int i = 0; i < 5; i++)
    {
        uint64_t res = kCarRes[i];
        float at[16];
        memcpy(at, pose, sizeof at);
        void* u = c_spawn(world, &res, &name, at, 0, 0, 1, 0);
        uint32_t h = 0;
        if (!u || !ReadAt((uintptr_t)u + 8, &h, 4) || !h) { Log("the car: %s did not spawn", kCarName[i]); CarGone(); c_tries = 20; return; }
        c_unit[i] = h;
    }
    /* No entity route: an FRV copy wearing the car crashed the game as it stood (game.dll+0x6f94c1, the FRV's landing
     * code): its components look for the FRV's own joints, which the car's body does not have. */
    /* the body on the root, lifted by car_lift */
    {
        (void)world;
    }
    /* each wheel on its spin joint, turned back by the joint's rest turn against the root */
    char line[512];
    size_t k = 0;
    for (int j = 0; j < 4; j++)
    {
        uint32_t node = c_node(frv, kCarJoint[j]);
        float jr[4] = {0, 0, 0, 1}, inv[4], q[4], zero[3] = {0, 0, 0}, m[16];
        c_wrot(jr, frv, (int32_t)node);
        inv[0] = -jr[0]; inv[1] = -jr[1]; inv[2] = -jr[2]; inv[3] = jr[3];
        QMul(inv, rootRot, q);
        c_wnode[j] = node;
        memcpy(c_wq[j], q, sizeof q);
        (void)zero; (void)m;
        /* where the joint sits in the FRV's frame (for fitting the body) */
        const float* wp = c_wpose(frv, (int32_t)node);
        float d[3] = {wp[12] - root[12], wp[13] - root[13], wp[14] - root[14]}, local[3];
        for (int a = 0; a < 3; a++) local[a] = d[0] * root[4 * a] + d[1] * root[4 * a + 1] + d[2] * root[4 * a + 2];
        k += (size_t)snprintf(line + k, sizeof line - k, "%s%s (node %u) at %.3f %.3f %.3f", j ? ", " : "", kCarJointName[j], node, (double)local[0], (double)local[1], (double)local[2]);
        if (k >= sizeof line) k = sizeof line - 1;
    }
    /* 0.5.1 (0.5.0 played: the car spawned and linked, and was not seen): hiding the FRV hides what is linked to it,
     * so the car is shown again after it (the hide and the shows are queued world commands, run in order); and once
     * more a second later (CarFrame) */
    /* The third argument is Stingray's include_children: 1 hid the car linked to the FRV with it (and showing it again
     * did not undo that), so the FRV is hidden alone. */
    if (!CAR_LOOK_TEST) { c_vis(frv, 0, 0); for (int i = 0; i < 5; i++) c_vis(c_unit[i], 1, 1); }
    c_showAgain = g_now + 1.0;
    c_frv = frv;
    Log("the car: on the FRV Sinveiler (unit %08x): body %08x, wheels %08x %08x %08x %08x; %s", frv, c_unit[0], c_unit[1],
        c_unit[2], c_unit[3], c_unit[4], CAR_LOOK_TEST ? "LOOK TEST: the FRV stays seen; wheel_fl the FRV's material, wheel_fr and body_std the standard one" : "the FRV's look hidden");
    Log("the car: the FRV's wheel joints against its root (x right, y forward, z up; ours: front axle y 1.29, rear -1.29, half tracks 0.90 / 1.01, axles 0.35 up): %s", line);
}
static void CarFollow(uint32_t frv)
{
    const float* root = c_wpose(frv, 0);
    if (!root) return;
    float id[4] = {0, 0, 0, 1}, lift[3] = {0, -CAR_BACK, c_lift}, zero[3] = {0, 0, 0}, local[16], m[16];
    PoseOf(id, lift, local);
    MatMul(local, root, m);
    SetPose(c_unit[0], m);
    for (int j = 0; j < 4; j++)
    {
        const float* jw = c_wpose(frv, (int32_t)c_wnode[j]);
        if (!jw) continue;
        PoseOf(c_wq[j], zero, local);
        MatMul(local, jw, m);
        /* the car is CAR_SIZE larger than the FRV about the ground under its root: its wheels sit that much further out */
        float d[3] = {jw[12] - root[12], jw[13] - root[13], jw[14] - root[14]}, l[3];
        for (int a = 0; a < 3; a++) l[a] = d[0] * root[4 * a] + d[1] * root[4 * a + 1] + d[2] * root[4 * a + 2];
        l[2] -= CAR_GROUND;
        for (int a = 0; a < 3; a++) l[a] *= CAR_SIZE - 1;
        for (int k = 0; k < 3; k++) m[12 + k] += l[0] * root[k] + (l[1] - CAR_BACK) * root[4 + k] + l[2] * root[8 + k];
        SetPose(c_unit[1 + j], m);
    }
    /* 0.5.14 (0.5.13 played: a dark sheet across the sky): where the body ends up against what it was given, every 2 s */
    static double next;
    if (g_now >= next)
    {
        next = g_now + 2;
        PoseOf(id, lift, local);
        MatMul(local, root, m);
        const float* got = c_wpose(c_unit[0], 0);
        if (got)
            Log("the car: FRV root %.2f %.2f %.2f, x row %.2f %.2f %.2f %.2f; body given %.2f %.2f %.2f, now at %.2f %.2f %.2f, x row %.2f %.2f %.2f %.2f, w column %.2f %.2f %.2f %.2f",
                (double)root[12], (double)root[13], (double)root[14], (double)root[0], (double)root[1], (double)root[2], (double)root[3],
                (double)m[12], (double)m[13], (double)m[14], (double)got[12], (double)got[13], (double)got[14],
                (double)got[0], (double)got[1], (double)got[2], (double)got[3], (double)got[3], (double)got[7], (double)got[11], (double)got[15]);
    }
}
/* every frame in a mission: the car on the FRV Sinveiler once it is out */
static void CarFrame(uint32_t frvUnit)
{
    if (c_frv && c_frv != frvUnit) CarGone();
    /* 0.5.2 (Yui: the FRV's back rack and gun stay seen, and should not): once it has landed, its parts (the units that
     * came with it: the rack, the gun) are hidden too */
    if (c_frv && !c_partsHidden && g_landed && !CAR_LOOK_TEST)
    {
        c_partsHidden = 1;
        int n = 0;
        for (int i = 0; i < g_nparts; i++) if (g_parts[i]) { c_vis(g_parts[i], 0, 0); n++; }
        uint32_t gun = g_turretEnt ? UnitOf(g_turretEnt) : 0;
        int gunListed = 0;
        for (int i = 0; i < g_nparts; i++) gunListed |= g_parts[i] == gun;
        if (gun && !gunListed) { c_vis(gun, 0, 0); n++; }
        for (int i = 0; i < 5; i++) c_vis(c_unit[i], 1, 1);
        Log("the car: the FRV's %d part(s) hidden (its gun %08x%s)", n, gun, gun ? "" : ": not known");
    }
    if (c_frv && c_showAgain && g_now >= c_showAgain && !CAR_LOOK_TEST) { c_showAgain = 0; for (int i = 0; i < 5; i++) c_vis(c_unit[i], 1, 1); Log("the car: shown again"); }
    if (c_frv && c_frv == frvUnit) { CarFollow(frvUnit); return; }
    if (!frvUnit || g_now < c_next) return;
    c_next = g_now + 0.5;
    if (!CarResolve()) return;
    CarAttach(frvUnit);
}

#endif
