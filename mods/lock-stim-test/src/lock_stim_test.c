/* Lock-on & Stim Test (yui.lock-stim-test): research for Veterancy System and the ability kits. Not for release.
 * Game build 25480438 only; every game address below is checked against its code first (docs/research/lock-on.md and
 * docs/research/stim.md in the source repo).
 *
 * Stim (F6 by default: stim_key, a Windows key code; F5 and F8 are HellForge's, in a mission): your Helldiver stims itself the way a P-11 dart does: game.dll+0x11C9D70 (giver's avatar
 * descriptor, target entity), called on the game thread. No stim is used up. The heal is logged (HF_ON_HEAL).
 *
 * Sentry missiles: the A/MLS-4X Rocket Sentry fires the P-33 Missile Pistol's guided missile (its ProjectileWeapon
 * +0x28, a live edit; the P-33's package is loaded first so the missile has its model). A sentry has no lock-on, so
 * every missile that flies with no target (state +0x00 = 0x7FFF in the seeking-missile manager [game+0x3326DF0]) is
 * handed one: the shooter's own Behavior target if it has one (lead: [game+0x3326740] record +0x18), else the nearest
 * living enemy ahead of the missile. Written: state +0x00 = the target's network id (game.dll+0xFD9AF0), +0x04 = 0x10
 * (its default aim point), +0x34 = 1 (guidance on). A missile whose target dies gets the next one. The P-33 missile's
 * targeting mode (its SeekingMissile record +0) must be 2 (follow an entity) for this; with force_mode2 = 1 the test
 * sets it (only the P-33's missile owns that record). Everything is logged: the record, each shooter, each hand-off.
 * 0.2.0: the GL-21 Grenade Launcher fires the P-33 missile too (launcher_missiles), each handed the nearest living
 * enemy within launcher_cone degrees of the direction it left in (where you aimed); the shooter's Behavior target is
 * only read for a Rocket Sentry. The missile carries the launcher's own grenade (its damage and blast). */
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"

#define VERSION "0.2.0"
#define ROCKET HF_ENTITY_AMLS4X_ROCKET_SENTRY
#define LAUNCHER HF_ENTITY_GL21_GRENADE_LAUNCHER
#define P33_MISSILE 0xA1470A4DAB237264ull
#define P33_PACKAGE 0x64C37A90C0D906DEull   /* packages/generated/loadout/pistol_smart_missile */
#define NO_NET 0x7FFFu

static const HfApi* g_hf;
static HfMod* g_mod;
static int s_stimKey = 0x75 /* F6 */, s_stim = 1, s_missiles = 1, s_forceMode2 = 1, s_useBehavior = 1;
static int s_weaponMissiles = 1;
static float s_range = 150, s_cone = 75, s_weaponCone = 25;

static double g_now;
static int g_inMission, g_codeOk, g_pkg, g_swapped;
static atomic_uint g_avatar;
static uint32_t (*NetId)(uint32_t entity);
static void (*StimFromOther)(void* giver, uint32_t target);
#define FOES 512
static uint32_t g_foe[FOES];
static uint64_t g_foeRes[FOES];
static unsigned g_foeNext;
static uintptr_t g_gameDll, g_exe;
static int g_readsOk = -1;
typedef struct Kind { uint64_t res; int foe; } Kind;
static Kind g_kinds[256];

static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x800000000000) && n <= UINT64_C(0x800000000000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && g_hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int ReadsOk(void)
{
    if (g_readsOk >= 0) return g_readsOk;
    const char* build = g_hf->build_id ? g_hf->build_id() : NULL;
    g_gameDll = g_hf->module_base("game.dll", NULL);
    g_exe = g_hf->module_base("helldivers2.exe", NULL);
    g_readsOk = build && !strcmp(build, "25480438") && g_gameDll && g_exe;
    return g_readsOk;
}
static int FoeKind(uint64_t res)
{
    if (!res) return 0;
    unsigned h = (unsigned)(res ^ (res >> 29)) & 255;
    for (unsigned i = 0; i < 256; i++)
    {
        Kind* k = &g_kinds[(h + i) & 255];
        if (k->res == res) return k->foe;
        if (!k->res)
        {
            uint32_t stride;
            k->res = res;
            k->foe = g_hf->component_record("BehaviorComponentData", res, &stride) != 0 && !g_hf->component_record("TurretComponentData", res, &stride) &&
                     !g_hf->component_record("AvatarComponentData", res, &stride);
            return k->foe;
        }
    }
    return 0;
}
static void AddFoe(uint32_t entity, uint64_t res)
{
    int free_ = -1;
    for (int i = 0; i < FOES; i++)
    {
        if (g_foe[i] == entity) { g_foeRes[i] = res; return; }
        if (!g_foe[i] && free_ < 0) free_ = i;
    }
    unsigned slot = free_ >= 0 ? (unsigned)free_ : g_foeNext++ % FOES;
    g_foe[slot] = entity;
    g_foeRes[slot] = res;
}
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
/* An entity's descriptor: its resource (+0), entity (+8), unit (+12) */
static int Descriptor(uint32_t entity, uint8_t out[24])
{
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    uintptr_t root = Pointer(g_gameDll + 0x346BF98);
    uint32_t index;
    if (!root || !Lookup(root + 0xF1AEB0, entity, 1048576, &index) || index >= 262144) return 0;
    return ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity;
}
/* A unit's root position in its scene graph (64-byte matrices, translation at +0x30) */
static int UnitRoot(uint32_t unit, float out[3])
{
    uintptr_t registry = Pointer(g_exe + 0x1A100F0), generations, objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    uint8_t generation;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || count > 0x400000 || slot >= count ||
        !(generations = Pointer(registry + 0xA0)) || !ReadAt(generations + slot, &generation, 1) || generation != (uint8_t)(unit >> 22) ||
        !(objects = Pointer(registry + 0x88)) || !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit ||
        !ReadAt(object + 0x70, &count, 4) || count == 0 || count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    if (!ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}
static int FoePos(int i, float p[3])
{
    uint8_t id[24];
    uint32_t e = g_foe[i];
    if (!e || !Descriptor(e, id) || Quad(id) != g_foeRes[i]) { if (e) g_foe[i] = 0; return 0; }
    return UnitRoot(Word(id + 12), p);
}


/* ---- settings --------------------------------------------------------------------------------------------------- */
static void LoadSettings(void)
{
    char path[MAX_PATH * 3];
    const char* dir = g_hf->mod_folder ? g_hf->mod_folder(g_mod) : NULL;
    if (!dir) return;
    snprintf(path, sizeof path, "%s\\lock-stim-test.ini", dir);
    wchar_t wide[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, MAX_PATH * 2)) return;
    FILE* f = _wfopen(wide, L"r");
    if (!f) { g_hf->log(g_mod, "settings: no lock-stim-test.ini, so the built-in ones"); return; }
    char line[256];
    while (fgets(line, sizeof line, f))
    {
        char key[64];
        double v;
        if (line[0] == ';' || line[0] == '#' || sscanf(line, " %63[a-z_0-9] = %lf", key, &v) != 2) continue;
        if (!strcmp(key, "stim")) s_stim = v != 0;
        else if (!strcmp(key, "stim_key") && v >= 1 && v < 255) s_stimKey = (int)v;
        else if (!strcmp(key, "sentry_missiles")) s_missiles = v != 0;
        else if (!strcmp(key, "launcher_missiles")) s_weaponMissiles = v != 0;
        else if (!strcmp(key, "launcher_cone")) s_weaponCone = (float)(v < 2 ? 2 : v > 180 ? 180 : v);
        else if (!strcmp(key, "force_mode2")) s_forceMode2 = v != 0;
        else if (!strcmp(key, "use_behavior_target")) s_useBehavior = v != 0;
        else if (!strcmp(key, "range")) s_range = (float)(v < 10 ? 10 : v > 500 ? 500 : v);
        else if (!strcmp(key, "cone")) s_cone = (float)(v < 5 ? 5 : v > 180 ? 180 : v);
    }
    fclose(f);
    g_hf->log(g_mod, "settings: read %s", path);
}

/* ---- code checks ------------------------------------------------------------------------------------------------ */
static const struct { uint32_t rva; const char* hex; const char* what; } kPins[] = {
    {0xFD9AF0, "48 83 EC 08 3B 0D ?? ?? ?? ?? 75 0B 8B 05 ?? ?? ?? ?? 48 83 C4 08 C3", "entity -> network id"},
    {0x11C9D70, "40 56 48 83 EC 30 8B 41 08 48 8B F1 3B 05 ?? ?? ?? ?? 0F 84 DC 00 00 00 48 89 5C 24 40 45 33 C9", "stim from another"},
    {0x13AD9A5, "48 8B 8C D0 10 01 00 00 F6 41 14 01 74 0E 8B 54 24 64 E8 ?? ?? ?? ?? E9", "the dart's stim call (avatar descriptors +0x110)"},
    {0x641148, "8B F7 4C 6B C6 38 F3 0F 10 40 44 4C 8D 2C 76 48 89 44 24 58", "missile spawn (state 0x38, local 0xC0)"},
    {0x642B05, "8B 14 1E 48 8D 4C 24 44 E8 ?? ?? ?? ?? 80 7C 1E 34 00", "missile update: follows state +0x00 / +0x04 / +0x34"},
    {0x642A0F, "41 8B 45 6C 41 89 47 60 41 8B 4D 00 85 C9 0F 84 ?? ?? ?? ??", "missile update: targeting mode (record +0)"},
    {0x643030, "8B C8 48 69 F9 F8 01 00 00 49 03 7C 24 60 8B 5F 18", "Behavior records (+0x60, 0x1F8, target +0x18)"},
};
static int CodeOk(void)
{
    for (unsigned i = 0; i < sizeof kPins / sizeof kPins[0]; i++)
        if (!g_hf->code_matches(g_gameDll + kPins[i].rva, kPins[i].hex))
        { g_hf->log(g_mod, "game.dll+0x%X (%s) is not the reviewed code: test off", kPins[i].rva, kPins[i].what); return 0; }
    NetId = (uint32_t (*)(uint32_t))(g_gameDll + 0xFD9AF0);
    StimFromOther = (void (*)(void*, uint32_t))(g_gameDll + 0x11C9D70);
    return 1;
}

/* ---- stim --------------------------------------------------------------------------------------------------------- */
static void* AvatarDescriptor(uint32_t avatar)
{
    /* the avatar manager's u32 map at +0xF8 ({slots, count, empty, multiplier}, probed (key * mult + i) & (count - 1),
     * as game.dll+0x172F670 does), then its descriptor at +0x110 + index * 8 (as the dart's stim call reads it) */
    uintptr_t actions = Pointer(g_gameDll + 0x3326D20), d;
    uint8_t h[20], row[8];
    if (!actions || !ReadAt(actions + 0xF8, h, sizeof h)) { g_hf->log(g_mod, "stim: the avatar manager does not read"); return NULL; }
    uintptr_t slots = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16), index = UINT32_MAX;
    if (!AddressOk(slots, 8) || !n || n > 1048576 || (n & (n - 1))) { g_hf->log(g_mod, "stim: the avatar map reads oddly (slots %llX, %u, empty %X, x%X)", (unsigned long long)slots, n, empty, mult); return NULL; }
    for (uint32_t i = 0; i < n && i < 4096; i++)
    {
        if (!ReadAt(slots + 8u * ((avatar * mult + i) & (n - 1)), row, 8)) return NULL;
        if (Word(row) == avatar) { index = Word(row + 4); break; }
        if (Word(row) == empty) break;
    }
    if (index == UINT32_MAX || index >= 65536) { g_hf->log(g_mod, "stim: entity %u is not in the avatar map (%u slots)", avatar, n); return NULL; }
    if (!(d = Pointer(actions + 0x110 + 8u * index))) { g_hf->log(g_mod, "stim: avatar %u (index %u) has no descriptor", avatar, index); return NULL; }
    uint32_t who = 0;
    ReadAt(d + 8, &who, 4);
    if (who != avatar) { g_hf->log(g_mod, "stim: avatar index %u's descriptor is entity %u, not %u", index, who, avatar); return NULL; }
    return (void*)d;
}
static double g_stimAt;
static void Stim(void)
{
    uint32_t avatar = atomic_load(&g_avatar);
    void* d = avatar ? AvatarDescriptor(avatar) : NULL;
    if (!d) { g_hf->log(g_mod, "stim: your Helldiver's descriptor was not found (entity %u)", avatar); return; }
    StimFromOther(d, avatar);
    g_stimAt = g_now;
    g_hf->log(g_mod, "stim: called the dart's stim on your Helldiver (entity %u)", avatar);
}
static void OnHeal(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfHealEvent* h = (const HfHealEvent*)info;
    if (h->local && g_now - g_stimAt < 5)
        g_hf->log(g_mod, "heal on your Helldiver: +%d (now %d of %d), %.1f s after the stim", h->amount, h->health, h->max_health, g_now - g_stimAt);
}

/* ---- sentry missiles ---------------------------------------------------------------------------------------------- */
static uintptr_t g_record;   /* the P-33 missile's SeekingMissile record */
static void ReadRecord(void)
{
    uint32_t stride = 0;
    g_record = g_hf->component_record("SeekingMissileComponentData", P33_MISSILE, &stride);
    if (!g_record) { g_hf->log(g_mod, "the P-33 missile's SeekingMissile record was not found"); return; }
    uint32_t mode = 0;
    float f[0x48 / 4];
    ReadAt(g_record, &mode, 4);
    ReadAt(g_record, f, sizeof f);
    g_hf->log(g_mod, "P-33 missile record (%u bytes): targeting mode %u; guidance on after %.2f s / %.1f m, off after %.2f s / %.1f m; "
        "movement after %.2f s, armed after %.2f s, lifetime %.1f s", stride, mode, (double)f[3], (double)f[5], (double)f[4], (double)f[6],
        (double)f[14], (double)f[15], (double)f[16]);
    if (mode != 2 && s_forceMode2)
    {
        uint32_t two = 2;
        int ok = g_hf->write(g_record, &two, 4) == 0;
        g_hf->log(g_mod, "targeting mode %u -> 2 (follow an entity) %s", mode, ok ? "set" : "REFUSED");
    }
}
static void Swap(void)
{
    HfField f = HF_FIELD(ProjectileWeapon, projectile_entity);
    HfValue v = HF_U64(P33_MISSILE);
    int r = g_hf->set_live(g_mod, ROCKET, &f, &v, 0);
    g_swapped = r != 0;
    g_hf->log(g_mod, "Rocket Sentry fires the P-33 missile: %s", r == HF_APPLIES_RESPAWN ? "set (a sentry called in from now on)" : r ? "set" : "REFUSED");
    if (s_weaponMissiles)
    {
        int w = g_hf->set_live(g_mod, LAUNCHER, &f, &v, 0);
        g_swapped |= w != 0;
        g_hf->log(g_mod, "GL-21 Grenade Launcher fires the P-33 missile: %s", w == HF_APPLIES_RESPAWN ? "set (a launcher called in or re-equipped from now on)" : w ? "set" : "REFUSED");
    }
}

typedef struct Missile { uint32_t entity, target, shooter; int handed, lost, sentry; } Missile;
static Missile g_ms[64];
static uint32_t g_shooters[16];
static unsigned g_handoffs, g_noTarget, g_fromBehavior, g_fromNearest, g_seen;

static int Alive(uint32_t e)
{
    for (int i = 0; i < FOES; i++) if (g_foe[i] == e) return 1;
    return 0;
}
static uint32_t BehaviorTarget(uint32_t shooter)
{
    uintptr_t mgr = Pointer(g_gameDll + 0x3326740), recs;
    uint32_t index, target = 0;
    if (!mgr || !Lookup(mgr + 0x40, shooter, 1048576, &index) || index >= 65536 || !(recs = Pointer(mgr + 0x60))) return 0;
    ReadAt(recs + 0x1F8u * index + 0x18, &target, 4);
    return target;
}
static uint32_t Nearest(const float at[3], const float fwd[3], float cone)
{
    float best = s_range * s_range, cosCone = cosf(cone * 3.14159265f / 180);
    uint32_t pick = 0;
    for (int i = 0; i < FOES; i++)
    {
        float p[3];
        if (!g_foe[i] || !FoePos(i, p)) continue;
        p[2] += 1.0f;
        float d[3] = {p[0] - at[0], p[1] - at[1], p[2] - at[2]};
        float d2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (d2 >= best || d2 < 1) continue;
        float fl = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
        if (fl > 0.1f && (d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2]) / (sqrtf(d2) * fl) < cosCone) continue;
        best = d2;
        pick = g_foe[i];
    }
    return pick;
}
static void Hand(uintptr_t state, Missile* m, uint32_t target, const char* how)
{
    uint32_t net = NetId(target), node = 0x10;
    uint8_t on = 1;
    if (net == NO_NET) return;
    g_hf->write(state + 0x00, &net, 4);
    g_hf->write(state + 0x04, &node, 4);
    g_hf->write(state + 0x34, &on, 1);
    m->target = target;
    m->handed++;
    g_handoffs++;
    static unsigned noted;
    if (noted++ < 40) g_hf->log(g_mod, "missile %u (from %u): target entity %u (net %u) by %s%s", m->entity, m->shooter, target, net, how, m->handed > 1 ? ", a new one" : "");
}
static void RunMissiles(void)
{
    uintptr_t mgr = Pointer(g_gameDll + 0x3326DF0), heads, states, locals;
    uint32_t count = 0;
    if (!mgr || !ReadAt(mgr + 0x10, &count, 4) || count == 0 || count > 4096) return;
    static unsigned noted;
    if (noted++ < 3) g_hf->log(g_mod, "the seeking-missile manager holds %u missile%s", count, count == 1 ? "" : "s");
    if (!(heads = Pointer(mgr + 0x38)) || !(states = Pointer(mgr + 0x50)) || !(locals = Pointer(mgr + 0x48))) return;
    for (uint32_t i = 0; i < count && i < 256; i++)
    {
        uintptr_t h = Pointer(heads + 8u * i);
        uint32_t entity = 0, net = 0, shooter = 0;
        if (!h || !ReadAt(h + 8, &entity, 4) || !entity) continue;
        uintptr_t state = states + 0x38u * i, local = locals + 0xC0u * i;
        if (!ReadAt(state, &net, 4) || !ReadAt(local + 0x84, &shooter, 4)) continue;
        Missile* m = NULL;
        for (int k = 0; k < 64 && !m; k++) if (g_ms[k].entity == entity) m = &g_ms[k];
        if (!m)
        {
            static unsigned next;
            m = &g_ms[next++ % 64];
            memset(m, 0, sizeof *m);
            m->entity = entity;
            m->shooter = shooter;
            {
                uint8_t sid[24];
                m->sentry = Descriptor(shooter, sid) && Quad(sid) == ROCKET;
            }
            g_seen++;
            int known = 0;
            for (int k = 0; k < 16; k++) known |= g_shooters[k] == shooter;
            if (!known)
            {
                static unsigned ns;
                uint8_t id[24];
                g_shooters[ns++ % 16] = shooter;
                g_hf->log(g_mod, "a missile shooter: entity %u (%016llX); its first missile %u, target net %u at launch", shooter,
                    Descriptor(shooter, id) ? (unsigned long long)Quad(id) : 0ull, entity, net);
            }
            if (net != NO_NET) { m->handed = -1; continue; }   /* the game gave it one: a player's lock */
        }
        if (m->handed < 0) continue;
        if (m->target && Alive(m->target)) continue;   /* the game may clear +0x00 for the final approach: leave it */
        float pos[3], fwd[3];
        if (!ReadAt(state + 0x18, pos, 12) || !ReadAt(local + 0x74, fwd, 12)) continue;
        uint32_t t = s_useBehavior && m->sentry ? BehaviorTarget(shooter) : 0;
        if (t && Alive(t) && t != m->target) { g_fromBehavior++; Hand(state, m, t, "the shooter's Behavior target"); continue; }
        t = Nearest(pos, fwd, m->sentry ? s_cone : s_weaponCone);
        if (t && t != m->target) { g_fromNearest++; Hand(state, m, t, m->sentry ? "the nearest enemy ahead" : "the nearest enemy along your aim"); continue; }
        if (!m->lost) { m->lost = 1; g_noTarget++; }
    }
}

/* ---- events ------------------------------------------------------------------------------------------------------- */
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!g_codeOk) return;
    if (s_missiles && g_pkg == HF_PACKAGE_LOADING)
    {
        g_pkg = g_hf->load_package(g_mod, P33_PACKAGE);
        if (g_pkg == HF_PACKAGE_RESIDENT) { g_hf->log(g_mod, "the P-33's package is in"); Swap(); }
        else if (!g_pkg) g_hf->log(g_mod, "the P-33's package did not load: the sentry keeps its rocket");
    }
    if (!g_inMission) return;
    static int was;
    int is = (GetAsyncKeyState(s_stimKey) & 0x8000) != 0;
    if (s_stim && is && !was) Stim();
    was = is;
    if (s_missiles && g_swapped) RunMissiles();
}
/* The local Helldiver (avatar) entity: the held-item checks carry it (a player event's entity is the player's own) */
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar != atomic_load(&g_avatar))
    {
        atomic_store(&g_avatar, w->avatar);
        g_hf->log(g_mod, "your Helldiver: entity %u", w->avatar);
    }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (e->resource == ROCKET) g_hf->log(g_mod, "a Rocket Sentry landed: entity %u", e->entity);
    else if (e->resource == P33_MISSILE) { static unsigned n; if (n++ < 10) g_hf->log(g_mod, "a P-33 missile spawned: entity %u", e->entity); }
    else if (e->resource && FoeKind(e->resource)) AddFoe(e->entity, e->resource);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    for (int i = 0; i < FOES; i++) if (g_foe[i] == k->victim) g_foe[i] = 0;
}
static void OnMission(HfMod* mod, const HfEventInfo* info, void* user)
{
    if (info->kind == HF_ON_MISSION_END)
    {
        if (g_inMission) g_hf->log(g_mod, "mission end: %u missiles seen, %u target hand-offs (%u from the shooter's Behavior, %u nearest), %u missiles found no enemy",
            g_seen, g_handoffs, g_fromBehavior, g_fromNearest, g_noTarget);
        g_inMission = 0;
        return;
    }
    g_inMission = 1;
    g_seen = g_handoffs = g_fromBehavior = g_fromNearest = g_noTarget = 0;
    memset(g_ms, 0, sizeof g_ms);
    memset(g_foe, 0, sizeof g_foe);
    g_hf->log(g_mod, "mission start");
}
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    if (!ReadsOk()) { g_hf->log(g_mod, "not game build 25480438: test off"); return; }
    if (!(g_codeOk = CodeOk())) return;
    g_hf->log(g_mod, "game code checked (%u sites)", (unsigned)(sizeof kPins / sizeof kPins[0]));
    if (s_missiles) { ReadRecord(); g_pkg = HF_PACKAGE_LOADING; }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 13 || hf->size < offsetof(HfApi, code_matches) + sizeof hf->code_matches) return 1;
    g_hf = hf;
    g_mod = mod;
    LoadSettings();
    if (hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL)) return 1;
    int ok = hf->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && hf->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             hf->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && hf->subscribe(mod, HF_ON_HEAL, OnHeal, NULL, 0) &&
             hf->subscribe(mod, HF_ON_MISSION_START, OnMission, NULL, 0) && hf->subscribe(mod, HF_ON_MISSION_END, OnMission, NULL, 0) &&
             hf->on_game_thread(mod, Tick, NULL);
    if (!ok) { hf->log(mod, "Lock-on & Stim Test: events or the game thread unavailable"); return 1; }
    g_inMission = hf->game_state(mod) == HF_STATE_MISSION;
    hf->log(mod, "Lock-on & Stim Test %s: stim on key #%d %s; Rocket Sentry with P-33 missiles %s (targets: %s, %.0f m, %.0f deg cone); "
        "GL-21 with P-33 missiles %s (%.0f deg cone along your aim); force mode 2 %s",
        VERSION, s_stimKey, s_stim ? "on" : "off", s_missiles ? "on" : "off", s_useBehavior ? "its Behavior target, else nearest" : "nearest",
        (double)s_range, (double)s_cone, s_missiles && s_weaponMissiles ? "on" : "off", (double)s_weaponCone, s_forceMode2 ? "on" : "off");
    return 0;
}
