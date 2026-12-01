/* Dual Wield Probe (yui.dual-wield-probe): research, not for release. A HellForge code mod plus a Lua addon
 * (data/9ba626afa44a3aa3.patch_0, Bingus Shared Loader + HD2Runtime). The DLL tells the addon where this machine's
 * Helldiver stands (dwp_state, read through LuaJIT's ffi); the addon looks at the engine's own Lua API (stingray.World /
 * Unit): which functions exist (link_unit, spawn_unit, node...), which engine unit is the Helldiver, its hand nodes and
 * the units around it (the weapon it holds), and logs it all to DualWieldProbe.log. It changes nothing. Positions from
 * the entity descriptors and scene graph (Helldiver Survival Rework's research, MIT), game build 25480438. */
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_gameDll, g_exe;
static int g_readsOk = -1;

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
static uintptr_t g_lastObject;   /* the unit object the last UnitRoot read */
static int UnitRoot(uint32_t unit, float out[3])
{
    g_lastObject = 0;
    uintptr_t registry = Pointer(g_exe + 0x1A100F0), generations, objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    uint8_t generation;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || count > 0x400000 || slot >= count ||
        !(generations = Pointer(registry + 0xA0)) || !ReadAt(generations + slot, &generation, 1) || generation != (uint8_t)(unit >> 22) ||
        !(objects = Pointer(registry + 0x88)) || !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit ||
        !ReadAt(object + 0x70, &count, 4) || count == 0 || count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    g_lastObject = object;
    if (!ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}

typedef struct DwpState { uint32_t version, in_mission, avatar, weapon; float pos[3]; uint32_t ok; float weapon_pos[3]; uint32_t weapon_ok; uint64_t weapon_resource; uint32_t avatar_unit, weapon_unit; uint64_t avatar_object, weapon_object;
    /* 0.3.0, written by the addon each frame the copy is in the left hand: its muzzle and where it points */
    float muzzle_pos[3], muzzle_dir[3]; uint32_t muzzle_seq, muzzle_ok;
    /* 0.6.0: the real second Liberator (F10), its entity and scene unit (0: none) */
    uint32_t second, second_unit; } DwpState;
static DwpState g_state = {3};
static atomic_uint g_avatar, g_weapon;
static _Atomic uint64_t g_weaponRes;

__declspec(dllexport) DwpState* dwp_state(void)
{
    g_state.in_mission = g_hf->game_state(g_mod) == HF_STATE_MISSION;
    g_state.avatar = atomic_load(&g_avatar);
    g_state.weapon = atomic_load(&g_weapon);
    uint8_t d[24];
    g_state.avatar_unit = g_state.weapon_unit = 0;
    g_state.ok = ReadsOk() && g_state.avatar && Descriptor(g_state.avatar, d) && (g_state.avatar_unit = Word(d + 12), UnitRoot(g_state.avatar_unit, g_state.pos));
    g_state.avatar_object = g_state.ok ? g_lastObject : 0;
    g_state.weapon_ok = ReadsOk() && g_state.weapon && Descriptor(g_state.weapon, d) && (g_state.weapon_unit = Word(d + 12), UnitRoot(g_state.weapon_unit, g_state.weapon_pos));
    g_state.weapon_object = g_state.weapon_ok ? g_lastObject : 0;
    g_state.weapon_resource = atomic_load(&g_weaponRes);
    return &g_state;
}
static void WieldSlots(const char* why);
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (!w->avatar) return;
    if (w->avatar != atomic_load(&g_avatar)) g_hf->log(g_mod, "your Helldiver: entity %u", w->avatar);
    atomic_store(&g_avatar, w->avatar);
    atomic_store(&g_weapon, w->entity);
    atomic_store(&g_weaponRes, w->resource);
    if (w->entity != w->previous && ReadsOk() && g_hf->game_state(g_mod) == HF_STATE_MISSION) WieldSlots("what you hold changed");
}
/* ---- 0.3.0: the left gun fires ---------------------------------------------------------------------------------------
 * Each growth of this player's shots fired with the Liberator in hand queues as many shots from the copy's muzzle (the
 * addon's), let out on the game thread at the Liberator's rate (about 0.094 s apart). The shots spawn_projectile fires
 * may count as this player's shots too: the ones fired since the last growth are taken off it, so they never fire more
 * (if they are not counted, the left gun fires slower: the log tells which). */
static int g_pending, g_spawnedSince, g_fired, g_told;
static double g_clock, g_next;
static uint32_t g_lastSeq, g_staleFrames;
static void OnStat(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStatEvent* e = (const HfStatEvent*)info;
    if (e->stat != HF_STAT_SHOTS || e->added <= 0) return;
    int lib = 0;
    for (uint32_t i = 0; i < e->count && i < HF_STAT_SOURCES; i++) if (e->sources[i].resource == HF_ENTITY_AR23_LIBERATOR) lib += e->sources[i].added;
    int real = lib;   /* 0.5.0: the left shots count under a source of their own (0.4.0 logs), never the Liberator's */
    if (g_told < 24)
    {
        g_told++;
        g_hf->log(g_mod, "shots +%d (Liberator +%d, no source +%d, %u sources); mine since the last: %d -> queued %d",
                  e->added, lib, e->unattributed, e->count, g_spawnedSince, real > 0 ? real : 0);
    }
    g_spawnedSince = 0;
    if (real <= 0 || atomic_load(&g_weaponRes) != HF_ENTITY_AR23_LIBERATOR) return;
    g_pending += real;
    if (g_pending > 6) g_pending = 6;
}
/* ---- 0.4.0: the Helldiver's wield slots, and its trigger pressed from code ------------------------------------------
 * The Wielder table (game+0x3326420; map at +0x30, rows at +0x60, 0x1D0 bytes: 5 slots of 0x50) and the game's own
 * trigger press and release on one of an entity's slots (game+0x786BE0, +0x786DF0: manager, entity, slot), as the Hell
 * Dead Redemption research has them. F9: your Helldiver's slot 0 is pressed for 0.3 s (your gun fires from code). */
typedef void (*TriggerFn)(uintptr_t manager, uint32_t entity, uint32_t slot);
static TriggerFn g_press, g_release;
static int g_triggerChecked;
static double g_releaseAt;
static int g_pressedSlot = -1;
static void WieldSlots(const char* why)
{
    uintptr_t mgr = Pointer(g_gameDll + 0x3326420), rows;
    uint32_t avatar = atomic_load(&g_avatar), i;
    if (!mgr || !avatar || !Lookup(mgr + 0x30, avatar, 1048576, &i) || i > 65535 || !(rows = Pointer(mgr + 0x60)))
    {
        g_hf->log(g_mod, "wield slots (%s): your Helldiver %u has no Wielder row", why, avatar);
        return;
    }
    g_hf->log(g_mod, "wield slots (%s): your Helldiver %u, Wielder row %u (you hold %u)", why, avatar, i, atomic_load(&g_weapon));
    for (int k = 0; k < 5; k++)
    {
        uint8_t e[0x50];
        if (!ReadAt(rows + 0x1D0ull * i + 0x50ull * k, e, sizeof e)) continue;
        char hex[3 * 32 + 1];
        for (int b = 0; b < 32; b++) sprintf(hex + 3 * b, "%02x ", e[b]);
        g_hf->log(g_mod, "  slot %d: %u %u | %s", k, Word(e), Word(e + 4), hex);
    }
}
static void TriggerTest(void)
{
    if (!g_triggerChecked)
    {
        g_triggerChecked = 1;
        if (g_hf->code_matches(g_gameDll + 0x786BE0, "48 89 4C 24 08 53 55 56 57 41 54 48 83 EC 30 48 8B 3D ?? ?? ?? ?? 45 33 C9 3B 15") &&
            g_hf->code_matches(g_gameDll + 0x786DF0, "40 53 57 41 54 41 57 48 83 EC 28 44 8B 0D ?? ?? ?? ?? 45 33 D2 48 89 6C 24 58 48 8B F9"))
        {
            g_press = (TriggerFn)(g_gameDll + 0x786BE0);
            g_release = (TriggerFn)(g_gameDll + 0x786DF0);
        }
        else g_hf->log(g_mod, "the trigger press and release are not the reviewed code: F9 does nothing");
    }
    uintptr_t mgr = Pointer(g_gameDll + 0x3326420);
    uint32_t avatar = atomic_load(&g_avatar);
    if (g_pressedSlot >= 0 && g_clock >= g_releaseAt)
    {
        if (g_release && mgr && avatar) g_release(mgr, avatar, (uint32_t)g_pressedSlot);
        g_hf->log(g_mod, "trigger test: slot %d released", g_pressedSlot);
        g_pressedSlot = -1;
    }
    static int was;
    int down = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (down && !was && g_press && mgr && avatar && g_pressedSlot < 0 && g_hf->game_state(g_mod) == HF_STATE_MISSION)
    {
        WieldSlots("F9");
        g_press(mgr, avatar, 0);
        g_pressedSlot = 0;
        g_releaseAt = g_clock + 0.3;
        g_hf->log(g_mod, "trigger test: your Helldiver's slot 0 pressed");
    }
    was = down;
}
/* ---- 0.5.0: the game's own Liberator spawn, captured --------------------------------------------------------------
 * Every entity spawns through game.dll+0xFDC140 (root, the new entity, its resource, its settings). The settings, 0x58
 * bytes: +0 a word (1), +4 0x7fff, +8 a 64-byte pose, +0x48 a pointer to the per-component settings (a large block,
 * zeroed but for what the caller sets), +0x50 the variant list (count, then up to 10 resource ids). The first spawns of
 * the Liberator are logged (their settings, the list, the nonzero qwords of the first 0x1000 bytes of the block) and
 * the first is kept, for 0.6.0 to spawn a second one from. Nothing here changes a spawn. */
typedef void (*SpawnFn)(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings);
static SpawnFn g_spawnOriginal;
static uint8_t g_capSettings[0x58], g_capList[0x58], g_capBlock[0x1000];
static int g_captured, g_capLogged;
static void LogBytes(const char* label, const uint8_t* b, size_t n)
{
    char line[3 * 32 + 1];
    for (size_t at = 0; at < n; at += 32)
    {
        size_t k = n - at < 32 ? n - at : 32;
        for (size_t i = 0; i < k; i++) sprintf(line + 3 * i, "%02x ", b[at + i]);
        g_hf->log(g_mod, "  %s +%03zX: %s", label, at, line);
    }
}
static int g_selfSpawn;
static void SpawnDetour(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings)
{
    if (resource == HF_ENTITY_AR23_LIBERATOR && g_capLogged < 3 && settings && !g_selfSpawn)
    {
        g_capLogged++;
        uint8_t head[0x58], list[0x58];
        static uint8_t block[0x1000];
        int okHead = ReadAt((uintptr_t)settings, head, sizeof head);
        uintptr_t pb = okHead ? *(uintptr_t*)(head + 0x48) : 0, pl = okHead ? *(uintptr_t*)(head + 0x50) : 0;
        int okList = pl && ReadAt(pl, list, sizeof list);
        size_t nb = 0;
        if (pb) for (nb = sizeof block; nb >= 0x100 && !ReadAt(pb, block, nb); nb /= 2) {}
        if (nb < 0x100) nb = 0;
        g_hf->log(g_mod, "Liberator spawn %d: entity %u, settings %p, block %p (%zu bytes read), list %p", g_capLogged, entity, (void*)settings,
                  (void*)pb, nb, (void*)pl);
        if (okHead) LogBytes("settings", head, sizeof head);
        if (okList) LogBytes("list", list, 8 + 8 * (Word(list) < 10 ? Word(list) : 10));
        int shown = 0;
        for (size_t at = 0; at + 8 <= nb && shown < 80; at += 8)
        {
            uint64_t v; memcpy(&v, block + at, 8);
            if (v) { g_hf->log(g_mod, "  block +%03zX = %016llX", at, (unsigned long long)v); shown++; }
        }
        if (!g_captured && okHead && nb)
        {
            memcpy(g_capSettings, head, sizeof head);
            if (okList) memcpy(g_capList, list, sizeof list);
            memcpy(g_capBlock, block, nb);
            g_captured = 1;
        }
    }
    g_spawnOriginal(root, entity, resource, settings);
}
/* ---- 0.6.0: a real second Liberator (F10) -------------------------------------------------------------------------
 * The game's own spawn (game.dll+0xFD9710: the new entity out, the resource, the settings) from the captured settings:
 * the first 0x8A0 bytes of the block (past that the capture is the caller's stack), its owner (+0x18) your Helldiver
 * now, the pose at your Helldiver's root, the captured variant list. Then the game's wield (+0x785DE0: the Wielder
 * table, your Helldiver, slot 1, the new entity, 0). The game's fire input presses slots 0, 1 and 2 together, so a gun
 * in slot 1 may fire with yours; if slot 1 stays unpressed while slot 0 is pressed, the probe presses it to match. */
typedef uint32_t* (*SpawnEntityFn)(uint32_t* out, uint64_t resource, uint8_t* settings);
typedef void (*WieldFn)(uintptr_t wielder, uint32_t entity, uint32_t slot, uint32_t item, uint32_t flag);
static SpawnEntityFn g_spawnEntity;
static WieldFn g_wield;
static int g_secondChecked, g_mirror = -1;
static uint32_t g_second, g_secondOwner;
static int SlotPressed(uint32_t slot)
{
    uintptr_t mgr = Pointer(g_gameDll + 0x3326420), flags;
    uint32_t i;
    uint8_t b = 0;
    if (!mgr || !Lookup(mgr + 0x30, atomic_load(&g_avatar), 1048576, &i) || i > 65535 || !(flags = Pointer(mgr + 0x58)) ||
        !ReadAt(flags + 32ull * i + slot, &b, 1)) return -1;
    return b != 0;
}
static void SecondGun(void)
{
    if (!g_secondChecked)
    {
        g_secondChecked = 1;
        if (g_hf->code_matches(g_gameDll + 0xFD9710, "4C 8B DC 49 89 5B 10 49 89 73 20 57 48 81 EC A0 00 00 00 48 8B 05") &&
            g_hf->code_matches(g_gameDll + 0x785DE0, "40 53 55 57 41 54 48 83 EC 78 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24"))
        {
            g_spawnEntity = (SpawnEntityFn)(g_gameDll + 0xFD9710);
            g_wield = (WieldFn)(g_gameDll + 0x785DE0);
        }
        else g_hf->log(g_mod, "the spawn or wield function is not the reviewed code: F10 does nothing");
    }
    uint32_t avatar = atomic_load(&g_avatar);
    if (g_second && g_secondOwner != avatar) { g_hf->log(g_mod, "second Liberator %u: your Helldiver changed, it is left alone", g_second); g_second = 0; g_mirror = -1; }
    g_state.second = g_second;
    static int was;
    int down = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    if (down && !was && !g_second && g_spawnEntity && g_wield && g_hf->game_state(g_mod) == HF_STATE_MISSION)
    {
        uintptr_t mgr = Pointer(g_gameDll + 0x3326420);
        if (!g_captured) g_hf->log(g_mod, "F10: no Liberator spawn was captured this session (have one in your loadout)");
        else if (!avatar || !g_state.ok || !mgr) g_hf->log(g_mod, "F10: your Helldiver is not known yet");
        else
        {
            static uint8_t settings[0x58], list[0x58], block[0x1000];
            memcpy(settings, g_capSettings, sizeof settings);
            memcpy(list, g_capList, sizeof list);
            memset(block, 0, sizeof block);
            memcpy(block, g_capBlock, 0x8A0);
            memcpy(block + 0x18, &avatar, 4);
            float* pose = (float*)(settings + 8);           /* identity, at your Helldiver's root */
            memset(pose, 0, 64);
            pose[0] = pose[5] = pose[10] = pose[15] = 1.0f;
            pose[12] = g_state.pos[0]; pose[13] = g_state.pos[1]; pose[14] = g_state.pos[2] + 1.0f;
            uintptr_t pb = (uintptr_t)block, pl = (uintptr_t)list;
            memcpy(settings + 0x48, &pb, 8);
            memcpy(settings + 0x50, &pl, 8);
            uint32_t e = 0xFFFFFFFF;
            g_selfSpawn = 1;
            g_spawnEntity(&e, HF_ENTITY_AR23_LIBERATOR, settings);
            g_selfSpawn = 0;
            g_hf->log(g_mod, "F10: second Liberator spawned: entity %u (owner %u)", e, avatar);
            if (e && e != 0xFFFFFFFF && e < 0x100000)
            {
                g_wield(mgr, avatar, 1, e, 0);
                g_second = e; g_secondOwner = avatar;
                WieldSlots("F10, after the wield");
                uint8_t d[64];
                if (Descriptor(e, d)) { g_state.second_unit = Word(d + 12); g_hf->log(g_mod, "  its scene unit %08X", g_state.second_unit); }
            }
        }
    }
    was = down;
    if (g_second)
    {
        int p0 = SlotPressed(0), p1 = SlotPressed(1);
        uintptr_t mgr = Pointer(g_gameDll + 0x3326420);
        static int told;
        if (p0 == 1 && p1 == 0 && g_press && mgr) { g_press(mgr, avatar, 1); g_mirror = 1; if (told++ < 3) g_hf->log(g_mod, "slot 1 was not pressed with slot 0: pressed it"); }
        else if (p0 == 0 && g_mirror == 1 && g_release && mgr) { g_release(mgr, avatar, 1); g_mirror = 0; }
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    g_clock += dt;
    if (ReadsOk()) SecondGun();
    if (ReadsOk()) TriggerTest();
    if (g_state.muzzle_seq != g_lastSeq) { g_lastSeq = g_state.muzzle_seq; g_staleFrames = 0; } else g_staleFrames++;
    if (g_second) g_pending = 0;
    if (!g_pending || g_clock < g_next) return;
    if (!g_state.muzzle_ok || g_staleFrames > 10 || g_hf->game_state(g_mod) != HF_STATE_MISSION) { g_pending = 0; return; }
    float from[3], dir[3];
    memcpy(from, g_state.muzzle_pos, sizeof from);
    memcpy(dir, g_state.muzzle_dir, sizeof dir);
    float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(len > 0.5f && len < 2.0f)) { g_pending = 0; return; }
    for (int i = 0; i < 3; i++) dir[i] /= len;
    int r = g_hf->spawn_projectile(g_mod, HF_PROJECTILE_AR23_LIBERATOR, from, dir);
    if (r == HF_ACT_WAITING) { g_next = g_clock + 0.05; return; }
    g_pending--;
    g_next = g_clock + 0.094;
    if (r && r != HF_ACT_WAITING) { g_spawnedSince++; g_fired++; }
    if (g_fired <= 5 || !r)
    {
        static int bad;
        if (r || bad++ < 5)
            g_hf->log(g_mod, "left shot %d: answer %d from (%.2f, %.2f, %.2f) along (%.2f, %.2f, %.2f)", g_fired, r, from[0], from[1], from[2],
                      dir[0], dir[1], dir[2]);
    }
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 13) return 1;
    g_hf = hf;
    g_mod = mod;
    hf->log(mod, "Dual Wield Probe 0.5.0: a Liberator in the left hand (the addon) that fires with the right one; F9 presses your trigger; F10 spawns a real second Liberator into slot 1");
    if (hf->size <= offsetof(HfApi, spawn_projectile) || !hf->spawn_projectile) { hf->log(mod, "no spawn_projectile"); return 1; }
    int ok = hf->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) & hf->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0);
    if (ReadsOk() && hf->code_matches(g_gameDll + 0xFDC140, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 30 4C 8B A1 20 F8 F3 00 48 8B F1"))
    {
        if (hf->hook(mod, g_gameDll + 0xFDC140, (void*)SpawnDetour, (void**)&g_spawnOriginal)) hf->log(mod, "the spawn hook did not take: nothing captured");
    }
    else hf->log(mod, "the spawn function is not the reviewed code: nothing captured");
    if (!ok || !hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "events or the game thread unavailable"); return 1; }
    return 0;
}
