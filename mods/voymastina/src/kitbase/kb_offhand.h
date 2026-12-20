/* kitbase layer 2: a model in her other hand, hung on one of her joints as the game hangs a weapon's attachments.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md ("A model in her other hand").
 *
 * A unit set at a hand's joint from the kit's update trails the hand by a frame: the kit reads last frame's joint.
 * A linked unit is placed by the engine after the animation, with the hand. The way is Dual Pistols' (endeavourxj,
 * Nexus 19716: its left pistol's attachments), read as method: no code or assets of it are here.
 * The unit is a model only (no physics, no entity). Game thread. Not yet played. Include after kb_core.h. */
#ifndef KB_OFFHAND_H
#define KB_OFFHAND_H

#include "kb_core.h"

typedef struct KbOff
{
    uint32_t unit, owner;   /* the model's unit; the unit it hangs on (0: loose) */
    int32_t node;           /* the owner's joint it hangs on */
    float hold[12];         /* in that joint's frame: the model's x, y and z axes, then its place (m) */
    unsigned made, linked;  /* this mission: spawned, hung */
} KbOff;

typedef void* (*KbOffSpawnFn)(void* world, const uint64_t* resource, const uint64_t* name, const float* pose, uint32_t s5, uint64_t s6, uint8_t s7, uint64_t s8);
typedef void* (*KbOffWorldFn)(void);
typedef void* (*KbOffObjFn)(uint32_t unit);
typedef const float* (*KbOffPoseFn)(uint32_t unit, int32_t node);
typedef void (*KbOffSetPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef uint8_t (*KbOffHasFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*KbOffNodeFn)(uint32_t unit, uint32_t name);
typedef uint8_t (*KbOffAliveFn)(uint32_t unit);
typedef uint64_t (*KbOffCanGetFn)(uint64_t type, uint64_t name);
typedef void (*KbOffLinkFn)(void* world, uint32_t child, int32_t child_node, uint32_t parent, uint32_t parent_node);
typedef void (*KbOffUnlinkFn)(void* world, void* unit);
typedef void (*KbOffMovingFn)(void* world, void* unit, uint32_t frames);
typedef void (*KbOffShowFn)(uint32_t unit, uint8_t visible, uint8_t r8);
typedef uint64_t (*KbOffResFn)(uint32_t unit);
typedef void* (*KbOffGraphFn)(void* unit_object);

KB_VAR KbOffSpawnFn kb_offSpawn;
KB_VAR KbOffWorldFn kb_offWorld;
KB_VAR KbOffObjFn kb_offObj;
KB_VAR KbOffPoseFn kb_offWorldPose;
KB_VAR KbOffSetPoseFn kb_offSetPose;
KB_VAR KbOffHasFn kb_offHas;
KB_VAR KbOffNodeFn kb_offNode;
KB_VAR KbOffAliveFn kb_offAlive;
KB_VAR KbOffCanGetFn kb_offCanGet;
KB_VAR KbOffLinkFn kb_offLink;
KB_VAR KbOffUnlinkFn kb_offUnlink;
KB_VAR KbOffMovingFn kb_offMoving;
KB_VAR KbOffPoseFn kb_offLocalPose;
KB_VAR KbOffShowFn kb_offShow;
KB_VAR KbOffResFn kb_offRes;
KB_VAR int kb_offTell;   /* lines of detail still to log (a copy's first build sets it) */
KB_VAR int kb_offReady, kb_offCopyReady;   /* (the copy: a unit of the game's with what hangs on it, see KbOffCopy) */

/* an engine function: HellForge's by name, else the reviewed code at its place in this build */
KB_FN void* KbOffFn(const char* name, uintptr_t rva, const char* code)
{
    void* f = hf->function ? (void*)hf->function(self, name) : NULL;
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("other hand: %s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
/* once, after exe is known. 1: ready. */
KB_FN int KbOffInstall(void)
{
    kb_offSpawn = (KbOffSpawnFn)KbOffFn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    kb_offWorld = (KbOffWorldFn)KbOffFn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    kb_offObj = (KbOffObjFn)KbOffFn("UnitFromHandle", 0x9D8C0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 35 ?? ?? ?? ?? 8B D9 48 8D 8E D0 00 00 00 FF 15");
    kb_offWorldPose = (KbOffPoseFn)KbOffFn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    kb_offSetPose = (KbOffSetPoseFn)KbOffFn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    kb_offHas = (KbOffHasFn)KbOffFn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    kb_offNode = (KbOffNodeFn)KbOffFn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    kb_offAlive = (KbOffAliveFn)KbOffFn("UnitAlive", 0x1FEEB0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 85 C0 0F 95 C0 48 83 C4 28 C3");
    kb_offCanGet = (KbOffCanGetFn)KbOffFn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    kb_offLink = (KbOffLinkFn)KbOffFn("WorldLinkUnitHandles", 0x3361C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B E9 41 8B D9 8B CA 41 8B F0 E8");
    kb_offUnlink = (KbOffUnlinkFn)KbOffFn("WorldUnlinkUnit", 0x1AF780, "40 53 48 83 EC 20 FF 81 6C 09 23 00 48 8B DA 48 8B 02 48 89 7C 24 38 48 8B F9 48 8B CA FF 90 20 02 00 00");
    kb_offMoving = (KbOffMovingFn)KbOffFn("WorldSetUnitMoving", 0x1AF180, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 02 48 8B FA 48 8B D9 41 8B D0 48 8B CF FF 90 B0 00 00 00");
    kb_offReady = kb_offSpawn && kb_offWorld && kb_offObj && kb_offWorldPose && kb_offSetPose && kb_offHas && kb_offNode && kb_offAlive && kb_offCanGet &&
                  kb_offLink && kb_offUnlink && kb_offMoving;
    kb_offLocalPose = (KbOffPoseFn)KbOffFn("UnitLocalPose", 0x1FC520, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1 E1 06 48 03");
    kb_offShow = (KbOffShowFn)KbOffFn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    kb_offRes = (KbOffResFn)KbOffFn("UnitResourceName", 0x1FC120, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B 40 30 48 8B 00 48 83 C4 28 C3");
    kb_offCopyReady = kb_offReady && kb_offLocalPose && kb_offShow && kb_offRes;
    Log("other hand: %s", kb_offReady ? "ready (a model hangs on her joint as an attachment does)" : "off (the kit sets its model each frame instead)");
    return kb_offReady;
}

/* the engine's name hash (the upper half of its 64-bit murmur), as a unit's joints are named */
KB_FN uint32_t KbOffName(const char* str)
{
    const uint64_t m = UINT64_C(0xC6A4A7935BD1E995);
    size_t len = strlen(str), whole = len / 8 * 8;
    uint64_t h = (uint64_t)len * m;
    for (size_t i = 0; i < whole; i += 8)
    {
        uint64_t k;
        memcpy(&k, str + i, 8);
        k *= m; k ^= k >> 47; k *= m;
        h ^= k; h *= m;
    }
    if (whole != len) { uint64_t t = 0; memcpy(&t, str + whole, len - whole); h ^= t; h *= m; }
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
KB_FN int KbOffLive(uint32_t unit) { return unit && kb_offReady && (kb_offAlive(unit) & 1); }

/* a unit of a loaded resource, made at a place (16 floats, a world pose); 0: it did not spawn */
KB_FN uint32_t KbOffSpawned(void* world, uint64_t resource, const float* at)
{
    float pose[16];
    uint64_t res = resource, none = 0;
    uint32_t unit = 0;
    memcpy(pose, at, sizeof pose);
    void* obj = kb_offSpawn(world, &res, &none, pose, 0, 0, 1, 0);
    if (!obj || !ReadAt((uintptr_t)obj + 8, &unit, 4) || !KbOffLive(unit))
    {
        static unsigned told;
        if (told++ < 3) Log("other hand: a model did not spawn (resource %016llx)", (unsigned long long)resource);
        return 0;
    }
    return unit;
}
/* off its owner: before the owner goes (her death), or while the model is not shown. The model stays where it was. */
KB_FN void KbOffLoose(KbOff* o)
{
    if (!o->owner) return;
    o->owner = 0;
    if (!KbOffLive(o->unit)) { o->unit = 0; return; }
    void* obj = kb_offObj(o->unit);
    void* world = kb_offWorld();
    /* (+0x1D0: the unit it hangs on; none when the engine took it off already, with its owner) */
    if (obj && world && Pointer((uintptr_t)obj + 0x1D0)) kb_offUnlink(world, obj);
}
/* The model in place on owner's joint, made and hung when it is not yet (again after a respawn: a new owner).
 * resource: its unit resource, loaded by the kit. hold: see KbOff. 1: in place; 0: not yet, or it cannot be. */
KB_FN int KbOffPut(KbOff* o, uint64_t resource, uint32_t owner, const char* joint, const float hold[12])
{
    if (!kb_offReady || !resource || !KbOffLive(owner)) { KbOffLoose(o); return 0; }
    if (o->unit && !KbOffLive(o->unit)) { o->unit = 0; o->owner = 0; }
    if (o->owner && o->owner != owner) KbOffLoose(o);
    void* world = kb_offWorld();
    if (!world) return 0;
    if (!o->owner)
    {
        uint32_t name = KbOffName(joint);
        if (!(kb_offHas(owner, name) & 1)) { static unsigned told; if (told++ < 3) Log("other hand: unit %08x has no joint %s", owner, joint); return 0; }
        o->node = (int32_t)kb_offNode(owner, name);
    }
    if (!o->unit)
    {
        const float* at = kb_offWorldPose(owner, o->node);
        if (!at || !(kb_offCanGet(UINT64_C(0xE0A48D0BE9A7453F) /* "unit" */, resource) & 1)) return 0;
        if (!(o->unit = KbOffSpawned(world, resource, at))) return 0;
        o->made++;
        memset(o->hold, 0, sizeof o->hold);
    }
    int fresh = !o->owner;
    if (fresh)
    {
        void* obj = kb_offObj(o->unit);
        if (!obj) return 0;
        kb_offMoving(world, obj, 1);
        kb_offLink(world, o->unit, 0, owner, (uint32_t)o->node);
        o->owner = owner;
        o->linked++;
    }
    if (fresh || memcmp(o->hold, hold, sizeof o->hold))
    {
        /* the engine's local pose: the axes, the place, the scale; under a link it is in the joint's frame */
        float pose[16];
        memcpy(pose, hold, 12 * sizeof(float));
        pose[12] = pose[13] = pose[14] = 1;
        pose[15] = 0;
        kb_offSetPose(o->unit, 0, pose);
        memcpy(o->hold, hold, sizeof o->hold);
    }
    return 1;
}
/* a mission's end: its world and units are gone */
KB_FN void KbOffForget(KbOff* o, const char* what)
{
    if (o->made) Log("other hand: %s made %u times, hung %u times this mission", what, o->made, o->linked);
    memset(o, 0, sizeof *o);
}

/* ---- a copy of one of the game's units with what hangs on it (a weapon and its attachments) -----------------------
 * The game hangs a weapon's magazine, sight and the rest on its joints as units of their own. The copy is the same:
 * a unit of the weapon's resource on her joint, and under it a unit for each one hanging on the original (two levels),
 * on the same joint at the same local pose. While the copy shows, the original and what hangs on it are hidden (the
 * holstered weapon on her back). A unit's object: +0x1D8 the first unit hanging on it, +0x1E0 the next one hanging on
 * the same unit; its scene graph (the object's virtual +0xE8) +0x38: each node's parent, the root's as
 * (joint << 16 | 2) when it hangs on another unit. Game build 25480438. Not yet played. */
#define KB_OFF_PARTS 12
typedef struct KbOffCopy
{
    KbOff root;
    uint32_t src;   /* the unit copied */
    struct { uint32_t src, unit; int parent; } part[KB_OFF_PARTS];   /* (parent: -1 the copy's root, else a part) */
    int parts, built, shown;
    ULONGLONG hidAt, toldAt;   /* (toldAt: when the copy's place is logged, a moment after it is made) */
    unsigned builds;
} KbOffCopy;

/* the joint of its owner a unit hangs on; -1: it hangs on none */
KB_FN int KbOffHangsOn(void* obj)
{
    uintptr_t vt = Pointer((uintptr_t)obj), fn = vt ? Pointer(vt + 0xE8) : 0;
    uint32_t raw = 0;
    if (!fn) return -1;
    uintptr_t graph = (uintptr_t)((KbOffGraphFn)fn)(obj), parents = graph ? Pointer(graph + 0x38) : 0;
    if (!parents || !ReadAt(parents, &raw, 4) || (raw & 0xFFFF) != 2) return -1;
    return (int)(raw >> 16);
}
/* the units hanging on a unit, and the joint each hangs on; how many */
KB_FN int KbOffKids(uint32_t unit, uint32_t out[], int joint[], int max)
{
    void* obj = KbOffLive(unit) ? kb_offObj(unit) : NULL;
    int n = 0;
    if (!obj) return 0;
    for (uintptr_t c = Pointer((uintptr_t)obj + 0x1D8), guard = 0; c && guard < 32 && n < max; c = Pointer(c + 0x1E0), guard++)
    {
        uint32_t h = 0;
        int read = ReadAt(c + 8, &h, 4), live = read && KbOffLive(h), same = live && kb_offObj(h) == (void*)c;
        int j = same ? KbOffHangsOn((void*)c) : -1;
        if (kb_offTell > 0)
        {
            kb_offTell--;
            Log("other hand: on unit %08x hangs %08x (resource %016llx): %s, joint %d", unit, h, live ? (unsigned long long)kb_offRes(h) : 0ull,
                !read ? "unreadable" : !live ? "not alive" : !same ? "another object" : j < 0 ? "its scene graph names no owner" : "taken", j);
        }
        if (j < 0) continue;
        out[n] = h;
        joint[n++] = j;
    }
    return n;
}
/* a unit and what hangs on it (two levels), shown or hidden */
KB_FN void KbOffSee(uint32_t unit, int on)
{
    uint32_t a[16], b[16];
    int ja[16], jb[16];
    if (!KbOffLive(unit)) return;
    kb_offShow(unit, (uint8_t)on, 1);
    int na = KbOffKids(unit, a, ja, 16);
    for (int i = 0; i < na; i++)
    {
        kb_offShow(a[i], (uint8_t)on, 1);
        int nb = KbOffKids(a[i], b, jb, 16);
        for (int k = 0; k < nb; k++) kb_offShow(b[k], (uint8_t)on, 1);
    }
}
/* the copy away: off her joint and hidden, the original shown again */
KB_FN void KbOffCopyLoose(KbOffCopy* c)
{
    KbOffLoose(&c->root);
    if (!c->shown) return;
    c->shown = 0;
    if (KbOffLive(c->root.unit)) kb_offShow(c->root.unit, 0, 1);
    for (int i = 0; i < c->parts; i++) if (KbOffLive(c->part[i].unit)) kb_offShow(c->part[i].unit, 0, 1);
    KbOffSee(c->src, 1);
}
/* one unit hanging on the original, copied onto the copy's unit `on` at the same joint and local pose */
KB_FN int KbOffCopyPart(KbOffCopy* c, void* world, uint32_t src, int joint, uint32_t on, int parent)
{
    uint64_t res = kb_offRes(src);
    const float* at = kb_offWorldPose(src, 0);
    const float* local = kb_offLocalPose(src, 0);
    if (c->parts >= KB_OFF_PARTS || !res || !at || !local || !(kb_offCanGet(UINT64_C(0xE0A48D0BE9A7453F), res) & 1)) return 0;
    float pose[16];
    memcpy(pose, local, sizeof pose);
    uint32_t unit = KbOffSpawned(world, res, at);
    void* obj = unit ? kb_offObj(unit) : NULL;
    if (!obj) return 0;
    kb_offMoving(world, obj, 1);
    kb_offLink(world, unit, 0, on, (uint32_t)joint);
    kb_offSetPose(unit, 0, pose);
    c->part[c->parts].src = src;
    c->part[c->parts].unit = unit;
    c->part[c->parts].parent = parent;
    return ++c->parts;
}
/* The copy of src in place on owner's joint (see KbOffPut), the original hidden. Each frame while it shows.
 * 1: in place. */
KB_FN int KbOffCopyPut(KbOffCopy* c, uint32_t src, uint32_t owner, const char* joint, const float hold[12])
{
    if (!kb_offCopyReady || !KbOffLive(src)) { KbOffCopyLoose(c); return 0; }
    if (c->src != src || (c->root.unit && !KbOffLive(c->root.unit)))
    {
        /* another weapon (or the copy is gone): the old copy is left hidden, and a new one is made */
        KbOffCopyLoose(c);
        c->root.unit = 0;
        c->parts = c->built = 0;
        c->src = src;
    }
    uint64_t res = kb_offRes(src);
    if (!res || !KbOffPut(&c->root, res, owner, joint, hold)) { KbOffCopyLoose(c); return 0; }
    void* world = kb_offWorld();
    if (!c->built && world)
    {
        uint32_t kid[KB_OFF_PARTS];
        void* so = kb_offObj(src);
        const float* sw = kb_offWorldPose(src, 0);
        const float* ow = kb_offWorldPose(owner, 0);
        if (c->builds < 3)
        {
            kb_offTell = 24;
            Log("other hand: copying unit %08x (resource %016llx): it hangs on %s; the first unit on it %s; it is %.2f m from its owner's root",
                src, (unsigned long long)res, so && Pointer((uintptr_t)so + 0x1D0) ? "a unit" : "nothing", so && Pointer((uintptr_t)so + 0x1D8) ? "is there" : "none",
                sw && ow ? (double)sqrtf((sw[12] - ow[12]) * (sw[12] - ow[12]) + (sw[13] - ow[13]) * (sw[13] - ow[13]) + (sw[14] - ow[14]) * (sw[14] - ow[14])) : -1.0);
        }
        int at[KB_OFF_PARTS], n = KbOffKids(src, kid, at, KB_OFF_PARTS);
        for (int i = 0; i < n; i++) KbOffCopyPart(c, world, kid[i], at[i], c->root.unit, -1);
        for (int i = 0, first = c->parts; i < first; i++)
        {
            n = KbOffKids(c->part[i].src, kid, at, KB_OFF_PARTS);
            for (int k = 0; k < n; k++) KbOffCopyPart(c, world, kid[k], at[k], c->part[i].unit, i);
        }
        kb_offTell = 0;
        c->built = 1;
        c->builds++;
        c->toldAt = GetTickCount64() + 300;
        Log("other hand: unit %08x copied as %08x with %d of the units hanging on it", src, c->root.unit, c->parts);
    }
    ULONGLONG now = GetTickCount64();
    if (!c->shown)
    {
        c->shown = 1;
        c->hidAt = 0;
        kb_offShow(c->root.unit, 1, 1);
        for (int i = 0; i < c->parts; i++) if (KbOffLive(c->part[i].unit)) kb_offShow(c->part[i].unit, 1, 1);
    }
    if (c->toldAt && now >= c->toldAt)
    {
        const float* cw = kb_offWorldPose(c->root.unit, 0);
        const float* jw = kb_offWorldPose(owner, c->root.node);
        void* co = kb_offObj(c->root.unit);
        c->toldAt = 0;
        if (cw && jw)
            Log("other hand: the copy %08x is at (%.2f %.2f %.2f), her joint %d at (%.2f %.2f %.2f); the copy hangs on %s", c->root.unit, (double)cw[12],
                (double)cw[13], (double)cw[14], c->root.node, (double)jw[12], (double)jw[13], (double)jw[14], co && Pointer((uintptr_t)co + 0x1D0) ? "a unit" : "nothing");
    }
    /* the game shows a weapon again when it changes its state: hidden again twice a second */
    if (now - c->hidAt > 500) { c->hidAt = now; KbOffSee(src, 0); }
    return 1;
}
/* a mission's end */
KB_FN void KbOffCopyForget(KbOffCopy* c, const char* what)
{
    if (c->builds) Log("other hand: %s copied %u times this mission (%d parts the last time)", what, c->builds, c->parts);
    KbOffForget(&c->root, what);
    memset(c, 0, sizeof *c);
}

#endif
