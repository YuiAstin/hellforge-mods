/* Her loadout's guns (0.34.0; Yui: "give it a loadout of primary, backpack and support weapon"). The research is
 * docs/research/seaf-and-objectives.md, section 1, and the code is SEAF Arsenal's (probes/seaf-arsenal), tested in the
 * game on 2026-12-28: a SEAF reads its gun from +0 of its InventoryComponentData record as it spawns, so her record (her
 * own: "InventoryComponentData" is in her entity's own_components) gets the gun before her pod sets her down, with the
 * gun's package in memory. The medic's own gun there is its SMG (Yui: "just replace the SMG she's holding"); her stim
 * pistol is not in that slot. guns.h: the guns marked 1 fired in a SEAF's hands.
 * Three things in the game assume a Helldiver holds the gun and are guarded here, as in SEAF Arsenal.
 * Include after kitbase/kb_core.h. */
#ifndef ARSENAL_H
#define ARSENAL_H
#include "guns.h"
static int i_primary = -1;
static int i_support = -1;      /* the same, for her support slot (+0x10) */
enum { PACK_OWN, PACK_SHIELD, PACK_SUPPLY, PACK_DOG, PACK_ROVER, PACK_K9, PACK_HOTDOG, PACK_BREATH, PACK_N };
static int i_pack;              /* her backpack (+0x20): one of these */
static int g_loTest;            /* a test word picks for her: the screen's picks wait */
static uint32_t g_arShots;      /* shining.ini primary: -1 her own SMG, else the gun's number in guns.h */
static int g_arOn;
static uintptr_t g_arExe;

static uintptr_t ArHealthRec(uint32_t entity)
{
    uintptr_t m = Pointer(game + 0x3326688);
    uint8_t h[88];
    if (!entity || !m || !ReadAt(m + 4112, h, sizeof h)) return 0;
    uint32_t live, cap, empty, mult;
    uint64_t buckets, records;
    memcpy(&live, h + 16, 4); memcpy(&cap, h + 40, 4); memcpy(&empty, h + 44, 4); memcpy(&mult, h + 48, 4);
    memcpy(&buckets, h + 32, 8); memcpy(&records, h + 72, 8);
    if (!buckets || !records || !cap || cap > 65536 || (cap & (cap - 1)) || live > 4096) return 0;
    for (uint32_t k = 0; k < cap; k++)
    {
        uint32_t b[2];
        if (!ReadAt((uintptr_t)buckets + 8u * ((entity * mult + k) & (cap - 1)), b, 8) || b[0] == empty) return 0;
        if (b[0] == entity) return b[1] < live ? (uintptr_t)records + 440u * b[1] : 0;
    }
    return 0;
}
static int ArAlive(uint32_t entity)
{
    uint32_t life = 9;
    uintptr_t r = ArHealthRec(entity);
    return r && ReadAt(r + 412, &life, 4) && life == 0;
}
/* is this entity a Helldiver (the avatar manager's own table)? Not known: yes, and the game is left to it */
static int ArHelldiver(uint32_t entity)
{
    uintptr_t m = Pointer(game + 0x3326D20);
    uint8_t h[24];
    if (!m || !ReadAt(m + 0xF8, h, sizeof h)) return 1;
    uintptr_t buckets;
    uint32_t cap, empty, mult;
    memcpy(&buckets, h, 8); memcpy(&cap, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&mult, h + 16, 4);
    if (!cap || (cap & (cap - 1)) || cap > 65536) return 1;
    for (uint32_t k = 0; k < cap; k++)
    {
        uint32_t b[2];
        if (!ReadAt(buckets + 8u * ((k + mult * entity) & (cap - 1)), b, 8)) return 1;
        if (b[0] == empty) return 0;
        if (b[0] == entity) return 1;
    }
    return 0;
}
/* A gun's package, asked of the game's own package system (HellForge's load_package knows no NPC package) */
static int ArPackage(int gun)
{
    static uint8_t asked[GUNS + 1];
    HfFn_RequestPackages request = hf_fn_RequestPackages(self);
    void* sys = hf_global_PackageSystem(self);
    if (!g_arOn || !request || !sys || gun < 0 || gun >= GUNS) return 0;
    if (!asked[gun]) { asked[gun] = 1; request(sys, &kGuns[gun].package, 1); }
    return ((int (*)(uint64_t))(g_arExe + 0x321330))(kGuns[gun].package) == 1;
}
/* the R-36 Eruptor's firing ability (2660) sets and clears a Helldiver's flag, and ability 50 (the VG-70 Variable's and
 * MGX-42's fire mode 7) looks its shooter up among the Helldivers: both end the game for a SEAF, so they are skipped */
static void (*s_arFlag)(uint8_t* descriptor, uint32_t flag);
static void (*s_arUnflag)(uint8_t* descriptor, uint32_t flag);
static uint8_t (*s_arTotal)(uint8_t* ctx, uint32_t tick);
static void ArFlagDetour(uint8_t* descriptor, uint32_t flag)
{
    uint32_t e;
    if (descriptor) { memcpy(&e, descriptor + 8, 4); if (!ArHelldiver(e)) return; }
    s_arFlag(descriptor, flag);
}
static void ArUnflagDetour(uint8_t* descriptor, uint32_t flag)
{
    uint32_t e;
    if (descriptor) { memcpy(&e, descriptor + 8, 4); if (!ArHelldiver(e)) return; }
    s_arUnflag(descriptor, flag);
}
static uint8_t ArTotalDetour(uint8_t* ctx, uint32_t tick)
{
    uint32_t weapon, holder = 0;
    memcpy(&weapon, ctx + 8, 4);
    ((uint32_t* (*)(void*, uint32_t*, uint32_t))(game + 0x5896F0))(NULL, &holder, weapon);
    if (holder && !ArHelldiver(holder)) return 1;
    return s_arTotal(ctx, tick);
}
/* lock-on (the Spear's, W.A.S.P.'s, Warrant's, P-33's) scans from the local player's camera and crashes for anyone
 * else's weapon: a weapon no Helldiver holds gets a lock-on record with lock-on off, as the Commando's own is */
static uint8_t* (*s_arLock)(uint8_t* descriptor);
static struct { uint8_t* from; uint8_t off[0x7C]; } g_arLock[32];
static uint8_t* ArLockDetour(uint8_t* descriptor)
{
    uint8_t* rec = s_arLock(descriptor);
    uint32_t weapon, holder = 0;
    if (!rec || !descriptor) return rec;
    memcpy(&weapon, descriptor + 8, 4);
    ((uint32_t* (*)(void*, uint32_t*, uint32_t))(game + 0x5896F0))(NULL, &holder, weapon);
    if (!holder || holder >= 0x40000000 || !ArAlive(holder) || ArHelldiver(holder)) return rec;
    for (int i = 0; i < 32; i++)
    {
        if (g_arLock[i].from == rec) return g_arLock[i].off;
        if (g_arLock[i].from) continue;
        memcpy(g_arLock[i].off, rec, 0x7C);
        g_arLock[i].off[0x1C] = 0;
        g_arLock[i].from = rec;
        return g_arLock[i].off;
    }
    return rec;
}
/* what she is fighting: her Behavior record's target ([game+0x3326740], +0x18) */
static uint32_t ArTargetOf(uint32_t entity)
{
    uintptr_t m = Pointer(game + 0x3326740), recs, buckets;
    uint32_t h[3], target = 0;
    if (!m || !(recs = Pointer(m + 0x60)) || !(buckets = Pointer(m + 0x40)) || !ReadAt(m + 0x48, h, 12) || !h[0] || h[0] > 1048576 || (h[0] & (h[0] - 1))) return 0;
    for (uint32_t k = 0; k < 128; k++)
    {
        uint32_t b[2];
        if (!ReadAt(buckets + 8u * ((entity * h[2] + k) & (h[0] - 1)), b, 8) || b[0] == h[1]) return 0;
        if (b[0] == entity) return b[1] < 65536 && ReadAt(recs + 0x1F8u * b[1] + 0x18, &target, 4) ? target : 0;
    }
    return 0;
}
/* each guided missile she fires gets her own target (docs/research/homing.md); a new one only when that dies */
static void ArMissiles(uint32_t she)
{
    static struct { uint32_t entity, target; } ms[32];
    static unsigned next;
    uintptr_t m = Pointer(game + 0x3326DF0), heads, states, locals;
    uint32_t count = 0;
    HfFn_EntityToNetwork net = hf_fn_EntityToNetwork(self);
    if (!she || !net || !m || !ReadAt(m + 0x10, &count, 4) || !count || count > 256) return;
    if (!(heads = Pointer(m + 0x38)) || !(states = Pointer(m + 0x50)) || !(locals = Pointer(m + 0x48))) return;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t h = Pointer(heads + 8u * i), state = states + 0x38u * i;
        uint32_t entity = 0, shooter = 0, node = 0x10;
        uint8_t on = 1;
        int slot;
        if (!h || !ReadAt(h + 8, &entity, 4) || !entity || !ReadAt(locals + 0xC0u * i + 0x84, &shooter, 4) || shooter != she) continue;
        for (slot = 0; slot < 32 && ms[slot].entity != entity; slot++) { }
        if (slot == 32) { slot = (int)(next++ % 32); ms[slot].entity = entity; ms[slot].target = 0; }
        if (ms[slot].target && ArAlive(ms[slot].target)) continue;
        uint32_t t = ArTargetOf(she), tn;
        if (!t || t == ms[slot].target || !ArAlive(t) || (tn = net(t)) >= 0x7FFF || !tn) continue;
        hf->write(state + 0x00, &tn, 4);
        hf->write(state + 0x04, &node, 4);
        hf->write(state + 0x34, &on, 1);
        ms[slot].target = t;
    }
}
/* Her record's slots, read in the game (0.34.0's "inv" test): +0x00 primary (the medic's SMG), +0x08 secondary (her
 * stim pistol), +0x10 support (the specialists' EAT), +0x18 grenade, +0x20 backpack (the medic's pack; a trooper's is 0).
 * A slot gets its pick once the pick's package is in memory: on the ship and in a mission, before her pod lands. What
 * she spawns with is what was written by then; a change is for her next drop.
 * The Guard Dog is 255EBC5767D7CEEC, with the drone A0FF2F9A0CA6992A. The SDK's HF_ENTITY_AXAR23_GUARD_DOG
 * (DFC8B9519169B67A) is a pack the game has no drone for: its DepositComponentData +0x18 names 125BA73B28DBB3E3, an
 * entity that does not exist, and the game (0x87F0C0) spawns it unchecked and ends at 0x5813E8. */
static const uint64_t kArPacks[PACK_N] = {0, UINT64_C(0x12C8D71AC3897A5C), UINT64_C(0x4EF9A47109239A58), UINT64_C(0x255EBC5767D7CEEC), UINT64_C(0xAF9B683CCB6DDC02), UINT64_C(0xC28DA712B12E3DFA), UINT64_C(0x3015626AA69F8D4D), UINT64_C(0xBFFCB4CD971A8EDA)};
/* the drone each flies (its DepositComponentData +0x18) */
static const uint64_t kArDrones[PACK_N] = {0, 0, 0, UINT64_C(0xA0FF2F9A0CA6992A), UINT64_C(0x5BEEC97F4C7F4AE9), UINT64_C(0x4B071633584E4594), UINT64_C(0x979E9BC6D48D1FC6), UINT64_C(0xB9BAF571FC8F9959)};
static uint32_t g_arDrone, g_arDroneShots;
static const char* const kArPackName[PACK_N] = {"her own", "SH-32 Shield Generator Pack", "B-1 Supply Pack", "AX/AR-23 Guard Dog", "AX/LAS-5 Rover", "AX/ARC-3 K-9", "AX/FLAM-75 Hot Dog", "AX/TX-13 Dog Breath"};
static int g_arPackOn, g_arBoxes;       /* what she dropped with, and the Supply Pack's boxes left */
static HfFn_ProjectileFire s_arFire;
static uint32_t g_arShe;
/* What she fires, by the weapon's own type: one row a weapon entity */
static struct { uint32_t entity; uint64_t resource; uint32_t shots, said; } g_arGuns[8];
static void ArCount(uint32_t weapon)
{
    int i = 0;
    for (; i < 8 && g_arGuns[i].entity && g_arGuns[i].entity != weapon; i++) { }
    if (i == 8) { memset(g_arGuns, 0, sizeof g_arGuns); i = 0; }
    if (!g_arGuns[i].entity)
    {
        uint8_t d[24];
        g_arGuns[i].entity = weapon;
        g_arGuns[i].resource = Descriptor(weapon, d) ? Quad(d) : 0;
    }
    g_arGuns[i].shots++;
}
static const char* ArGunName(uint64_t resource)
{
    for (int i = 0; i < GUNS; i++) if (kGuns[i].resource == resource) return kGuns[i].name;
    return resource == UINT64_C(0xCA4BBEF63C869C18) ? "the medic's SMG" : "?";
}
/* Her inventory's live record (InventoryManager: 0x30 bytes; +0 primary, +4 secondary, +8 support, +0xC
 * backpack, as entities; +0x1C the slot in her hands: 1, 2, 3) */
static uintptr_t ArInv(uint32_t e)
{
    uintptr_t m = (uintptr_t)hf_global_InventoryManager(self), records;
    uint32_t i;
    if (!e || !m || !Lookup(m + 0x28, e, 1048576, &i) || i >= 65536 || !(records = Pointer(m + 0x50))) return 0;
    return records + 0x30ull * i;
}
/* Her support weapon. A SEAF medic's AI (behaviour 617) has no action for one; a specialist's (618, its actions at
 * 0x422650) has 2331: take slot 3, fire once, drop it. So she is given hers here: against a medium or heavy enemy (HealthSettings
 * +0x28: 1 to 3; the specialist's own rule asks for 2) slot 3 is put in her hands with the game's weapon switch,
 * her ordinary fire action shoots it, and her primary comes back when it is gone. Empty, she keeps it: her own reload fills it (4 s with the
 * Anti-Materiel Rifle, in the game); one still empty after 9 s is left alone for the rest of the drop. Never while her
 * stim pistol is out (slot 2). Her grenade throw puts slot 1 back by itself; it is taken again a moment later. */
static uint32_t ArClass(uint32_t e)
{
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    HfFn_HealthSettings settings = hf_fn_HealthSettings(self);
    uint8_t* d = e && desc && settings && ArHealthRec(e) ? desc(e) : NULL;
    uint8_t* s = d ? settings(d) : NULL;
    uint32_t v = 0;
    return s && ReadAt((uintptr_t)s + 0x28, &v, 4) ? v : 0;
}
static int g_arWield;       /* the test word "wield <slot>": that slot now, 0 hers to choose */
/* A gun in her hands or on her back. SwitchWeapon only says which slot is used; the model stays where it was (Yui: "the
 * weapon stay on her back"). The game's own changes for a SEAF (0x11187C0, 0x11A7900) follow it with
 * game.dll+0x8C0E90 (the equipment, [game+0x3326DC0], the gun, 0 in hand / 1 put away, 0.0): its draw or holster move and
 * the gun fixed to the hand or the back. The state is at the gun's record +0x10 (map +0x20, 0x30 bytes each at +0x40). */
static int g_arEquipOk;
static int g_arMine;                /* this machine walks her */
static atomic_int g_arHeld = 1;     /* the slot she fights with, 1 or 3: hers here, the host's on a joined machine */
static int ArEquipState(uint32_t item)
{
    uintptr_t m = Pointer(game + 0x3326DC0), recs;
    uint32_t i, state;
    if (!item || item >= 0x40000000 || !m || !Lookup(m + 0x20, item, 65536, &i) || i >= 65536 || !(recs = Pointer(m + 0x40)) || !ReadAt(recs + 0x30ull * i + 0x10, &state, 4)) return -1;
    return (int)state;
}
static int ArEquip(uint32_t item, uint32_t state)
{
    uintptr_t m = Pointer(game + 0x3326DC0);
    if (!g_arEquipOk || !m || ArEquipState(item) < 0) return 0;
    ((void (*)(uintptr_t, uint32_t, uint32_t, float))(game + 0x8C0E90))(m, item, state, 0.0f);
    return 1;
}
static int32_t ArHealth(uint32_t e) { int32_t h = 0; uintptr_t r = ArHealthRec(e); return r && ReadAt(r + 20, &h, 4) ? h : -1; }
/* Her finger on the trigger. A SEAF's AI pulls it in taps of 0.25 s, 0.85 s apart. A gun that builds up first (the Laser
 * Cannon and the other heat guns with a charge to reach, HfWeaponHeat +0x94; a wind-up gun) waits in the wielder's state 3 and
 * never gets to 4, so it was held on a target and never fired (seen in the game). The game's release (0x786DF0: the
 * wielders, the entity, the slot) is held back for her with such a gun while her AI keeps tapping, and done here: 2 s after
 * the gun is up, near its overheat, or once her AI, her target or the gun is gone. */
typedef void (*ArReleaseFn)(uintptr_t wielders, uint32_t entity, uint32_t slot);
static ArReleaseFn s_arRelease;
static uint32_t g_arHoldGun;            /* the gun whose release is held back */
static double g_arHoldAt, g_arHoldAsk, g_arHoldUp, g_arHoldRest;
static uint32_t ArWielded(uint32_t e)   /* the item in its hands */
{
    uintptr_t w = Pointer(game + 0x3326420), p;
    uint32_t i, item = 0;
    if (!e || !w || !Lookup(w + 0x30, e, 65536, &i) || i >= 65536 || !(p = Pointer(w + 0x60)) || !ReadAt(p + 0x1D0ull * i, &item, 4)) return 0;
    return item && item < 0x40000000 ? item : 0;
}
/* 0: the gun fires at once; 1: it builds up, and is not there yet; 2: it is up. *hot: its heat, of what it takes */
static int ArBuildUp(uint32_t gun, float* hot)
{
    uintptr_t h = (uintptr_t)hf_global_WeaponHeats(self), u = (uintptr_t)hf_global_WeaponWindUps(self), p, d;
    uint32_t i;
    float v = 0, need = 0, cap = 0, heat = 0;
    *hot = 0;
    if (!gun) return 0;
    if (u && Lookup(u + 0x28, gun, 65536, &i) && i < 65536) return (p = Pointer(u + 0x48)) && ReadAt(p + 8ull * i + 4, &v, 4) && v >= 1.0f ? 2 : 1;
    HfFn_WeaponHeatRecord rec = hf_fn_WeaponHeatRecord(self);
    if (!h || !rec || !Lookup(h + 0x28, gun, 65536, &i) || i >= 65536 || !(d = Pointer(h + 0x40)) || !(d = Pointer(d + 8ull * i))) return 0;
    uintptr_t r = (uintptr_t)rec((void*)d);
    if (!r || !ReadAt(r + 0x94, &need, 4) || !ReadAt(r + 96, &cap, 4) || need <= 0) return 0;
    if ((p = Pointer(h + 0x58)) && ReadAt(p + 12ull * i + 4, &heat, 4) && cap > 0) *hot = heat / cap;
    return (p = Pointer(h + 0x50)) && ReadAt(p + 0x48ull * i + 0xC, &v, 4) && v >= need ? 2 : 1;
}
static int ArPressed(uint32_t e)
{
    uintptr_t w = Pointer(game + 0x3326420), p;
    uint32_t i;
    uint8_t press = 0;
    return e && w && Lookup(w + 0x30, e, 65536, &i) && i < 65536 && (p = Pointer(w + 0x58)) && ReadAt(p + 0x20ull * i, &press, 1) && press == 1;
}
static double g_arBurst = 2;            /* how long the held gun fires once it is up */
static int g_arHoldStop;                /* trigger.h: her line of fire is no longer good */
/* Guns that charge while the trigger is held and fire when it is let go (HfWeaponCharge): the Railgun, Epoch, Accelerator,
 * Purifier, Loyalist; the Arc Thrower and the Meltagun go off by themselves at full charge (+0xB8). Held past the overcharge
 * (+0x30) the ones with +0xB9 blow up in her hands. The charge stops at full (+0x18) unless the gun is in
 * its unsafe mode (0x73C8F0), so `goal`, when to let go, is just under full: the Railgun held 3.9 s in the game did not blow up. Returns 0 for any
 * other gun, 1 for one let go by hand, 2 for one that goes off by itself. Live: [WeaponCharges] +0x40, 0x28 each, +4 seconds. */
static float g_arChargeMost;            /* the longest it may be held, s: 0.5 s short of blowing up */
static int ArCharges(uint32_t gun, float* now_, float* first, float* goal)
{
    uintptr_t m = (uintptr_t)hf_global_WeaponCharges(self), d, r, p;
    uint32_t i;
    float l1 = 0, l2 = 0, l3 = 0;
    uint8_t flags[2] = {0};
    HfFn_WeaponChargeRecord rec = hf_fn_WeaponChargeRecord(self);
    *now_ = 0;
    if (!gun || !m || !rec || !Lookup(m + 0x20, gun, 65536, &i) || i >= 65536 || !(d = Pointer(m + 0x38)) || !(d = Pointer(d + 8ull * i))) return 0;
    if (!(r = (uintptr_t)rec((void*)d)) || !ReadAt(r, &l1, 4) || !ReadAt(r + 0x18, &l2, 4) || !ReadAt(r + 0x30, &l3, 4) || !ReadAt(r + 0xB8, flags, 2)) return 0;
    if ((p = Pointer(m + 0x40))) ReadAt(p + 0x28ull * i + 4, now_, 4);
    if (l2 < 0.05f || l2 > 6) return 0;
    *first = l1;
    *goal = l2 * 0.97f;
    g_arChargeMost = flags[1] && l3 - 0.5f > l2 ? l3 - 0.5f : l2 + 2;
    if (g_arChargeMost > *goal + 2) g_arChargeMost = *goal + 2;
    return flags[0] ? 2 : 1;
}
static int g_arHoldCharge;              /* ArCharges' answer for the gun being held */
static void ArReleaseDetour(uintptr_t wielders, uint32_t entity, uint32_t slot)
{
    if (g_arOn && g_arMine && entity && entity == g_arShe && slot == 0 && g_now >= g_arHoldRest)
    {
        uint32_t gun = ArWielded(entity);
        float hot, a, b, c;
        if (gun && gun == g_arHoldGun) { g_arHoldAsk = g_now; return; }
        if (gun && ArPressed(entity) && ArTargetOf(entity) && ((g_arHoldCharge = ArCharges(gun, &a, &b, &c)) || (ArBuildUp(gun, &hot) && hot < 0.5f)))
        {
            g_arHoldGun = gun;
            g_arHoldAt = g_arHoldAsk = g_now;
            g_arHoldUp = 0;
            g_arBurst = 2;
            g_arHoldStop = 0;
            return;
        }
    }
    s_arRelease(wielders, entity, slot);
}
static int g_arLetGoOk;     /* the build-up's stop (0x77F4C0) and the trigger's (0x7417A0) are the reviewed code */
/* The game's release works on the gun in her hands. One that left them while held (she changed guns, a grenade) keeps its
 * trigger down and its charge building: it is let go by name. */
static void ArLetGo(uint32_t she, double now, const char* why, float hot)
{
    static uint32_t bursts, silent;
    static double sayAt;
    uint32_t gun = g_arHoldGun, i;
    uintptr_t w = Pointer(game + 0x3326420), wm = (uintptr_t)hf_global_WeaponManager(self);
    if (!gun) return;
    if (!g_arHoldUp && now - g_arHoldAt > 1.5)     /* held long enough, and nothing came out: what it was waiting for */
    {
        uintptr_t h = (uintptr_t)hf_global_WeaponHeats(self), p;
        uint8_t build = 9, live[12] = {0};
        float charge = -1;
        silent++;
        if (h && Lookup(h + 0x28, gun, 65536, &i) && i < 65536)
        {
            if ((p = Pointer(h + 0x48))) ReadAt(p + i, &build, 1);
            if ((p = Pointer(h + 0x50))) ReadAt(p + 0x48ull * i + 0xC, &charge, 4);
            if ((p = Pointer(h + 0x58))) ReadAt(p + 12ull * i, live, 12);
        }
        uint8_t press = 9; uint32_t state = 9, reload = 0;
        if (w && Lookup(w + 0x30, she, 65536, &i)) { if ((p = Pointer(w + 0x58))) ReadAt(p + 0x20ull * i, &press, 1); if ((p = Pointer(w + 0x68))) ReadAt(p + 4ull * i, &state, 4); }
        for (uint32_t m = 1; m < 256; m <<= 1) if (((uint8_t (*)(uintptr_t, uint32_t, uint32_t))(game + 0x7776F0))(Pointer(game + 0x3326A70), gun, m)) reload |= m;
        if (silent <= 20) Log("her finger: %.1f s and no shot (%s): in her hands %s, press %u, wielder %u, building %u, charge %.2f, overheated %u, charging %u, reload %x", now - g_arHoldAt, why, ArWielded(she) == gun ? "yes" : "no", press, state & 7, build, (double)charge, live[8], live[9], reload);
    }
    if (g_arLetGoOk && ArWielded(she) != gun)
    {
        ((void (*)(uint64_t, uint32_t))(game + 0x77F4C0))(0, gun);
        if (wm && Lookup(wm + 0x28, gun, 65536, &i)) ((void (*)(uintptr_t, uint32_t))(game + 0x7417A0))(wm, gun);
    }
    if (w && she && s_arRelease) s_arRelease(w, she, 0);
    bursts += g_arHoldUp != 0;
    if (now >= sayAt) { sayAt = now + 10; Log("her finger: held %.1f s, %.1f s of it firing, heat %.0f%%, let go: %s; %u bursts so far", now - g_arHoldAt, g_arHoldUp ? now - g_arHoldUp : 0, (double)hot * 100, why, bursts); }
    g_arHoldGun = 0;
    g_arHoldRest = now + (hot > 0.85f ? 2.5 : g_arBurst < 1 ? 0.35 : 0.5);
}
static void ArHold(uint32_t she, double now)
{
    if (!g_arHoldGun) return;
    float hot;
    uint32_t target = ArTargetOf(she);
    int up = ArBuildUp(g_arHoldGun, &hot), same = ArWielded(she) == g_arHoldGun;
    if (up == 2 && !g_arHoldUp) g_arHoldUp = now;
    float charge = 0, first = 0, goal = 0;
    int kind = ArCharges(g_arHoldGun, &charge, &first, &goal);
    static float most;
    if (now - g_arHoldAt < 0.05) most = 0;
    if (charge > most) most = charge;
    /* charged: let go once the gun points at the target; after a second more, at whatever it points at if that is near the
     * target and no Helldiver or wall is in the way (g_arHoldStop 2); and always short of blowing up */
    static double readyAt;
    if (now - g_arHoldAt < 0.05) readyAt = 0;
    if (kind == 1 && charge >= goal && !readyAt) readyAt = now;
    if (kind == 1 && same && ArAlive(she) && now - g_arHoldAt < 7)
    {
        int go = readyAt && (!g_arHoldStop || (g_arHoldStop == 1 && now - readyAt > 1) || now - readyAt > 3 || charge >= g_arChargeMost);
        if (!go) return;
        g_arHoldUp = now;
        g_arBurst = 0.3;
        static double toldAt;
        if (now >= toldAt) toldAt = now + 10, Log("her finger: charged %.2f s (ready at %.2f), waited %.1f s: let go, %s", (double)charge, (double)goal, now - readyAt, !g_arHoldStop ? "on it" : g_arHoldStop == 1 ? "near it" : "not on it");
        ArLetGo(she, now, "charged", 0);
        return;
    }
    if (kind == 2 && most > 0.05f && charge < most * 0.5f) { most = charge; g_arHoldUp = now; g_arBurst = 1.5; }     /* it went off by itself: one more */
    const char* why = !she || !ArAlive(she) ? "she is down" : !same ? "another gun in her hands" : !target || !ArAlive(target) ? "no target" : hot > 0.85f ? "near its overheat" :
        g_arHoldStop ? "no clear shot" : g_arHoldUp && now - g_arHoldUp > g_arBurst ? "a burst" : now - g_arHoldAsk > 1.3 ? "her AI stopped" : now - g_arHoldAt > 7 ? "too long" : NULL;
    if (why) ArLetGo(she, now, why, hot);
}
/* What stops her support weapon from firing (test only, with "wield 3"): her AI's press on the wielder ([game+0x3326420],
 * state +0x58, 0x20 each), the wielder's readiness (+0x68, 4 ready), the gun's trigger byte (WeaponManager +0x58), the
 * game's may-fire (0x744AD0), its reload state (0x7776F0) and its heat ([game+0x3326D48] +0x58, 12 bytes: +4). */
static void ArLook(uint32_t she, uint32_t gun, uint32_t target, uint32_t slot)
{
    static char was[160];
    static uint32_t runs[2];
    char line[160];
    uintptr_t w = Pointer(game + 0x3326420), wm = (uintptr_t)hf_global_WeaponManager(self), h = Pointer(game + 0x3326D48), p, q;
    uint32_t i, state = 9, held = 0, reload = 0;
    uint8_t press = 9, trig = 9, may;
    float heat = -1;
    if (w && Lookup(w + 0x30, she, 65536, &i) && (p = Pointer(w + 0x58)) && (q = Pointer(w + 0x68))) { ReadAt(p + 0x20ull * i, &press, 1); ReadAt(q + 4ull * i, &state, 4); state &= 7; if ((p = Pointer(w + 0x60))) ReadAt(p + 0x1D0ull * i, &held, 4); }
    if (wm && Lookup(wm + 0x28, gun, 65536, &i) && (p = Pointer(wm + 0x58))) ReadAt(p + i, &trig, 1);
    if (h && Lookup(h + 0x28, gun, 65536, &i) && (p = Pointer(h + 0x58))) ReadAt(p + 12ull * i + 4, &heat, 4);
    may = wm ? ((uint8_t (*)(uintptr_t, uint32_t))(game + 0x744AD0))(wm, gun) : 9;
    for (uint32_t b = 1; b < 256; b <<= 1) if (((uint8_t (*)(uintptr_t, uint32_t, uint32_t))(game + 0x7776F0))(Pointer(game + 0x3326A70), gun, b)) reload |= b;
    runs[0]++; runs[1] += trig == 1;
    snprintf(line, sizeof line, "slot %u, press %u, wielder %u, holds %s, trigger %u, may fire %u, reload %x, heat step %d", slot, press, state, held == gun ? "it" : "another", trig, may, reload, (int)(heat / 10));
    if (strcmp(line, was)) { strcpy(was, line); Log("look: %s, heat %.1f, target %u at %d health; trigger down %u of %u looks", line, (double)heat, target, ArHealth(target), runs[1], runs[0]); }
}
static void ArSupport(uint32_t she, double now)
{
    static uint32_t swapTo, shotAt;     /* a change under way: the slot, taken once the other gun is put away */
    static int32_t shotHealth;
    static double swapAt, handsAt;
    static double at, since;
    static uint32_t last, lastTarget, had;
    static int32_t lastRounds = -99;
    static double emptyAt;
    static int spent, loaded;      /* loaded: it has shown rounds, so 0 is empty */
    if (g_arWield == 3)
    {
        uintptr_t v = ArInv(she);
        uint32_t it, sl;
        if (v && ReadAt(v + 8, &it, 4) && ReadAt(v + 0x1C, &sl, 4) && it && it < 0x40000000) ArLook(she, it, ArTargetOf(she), sl);
    }
    if (now < at) return;
    at = now + 0.25;
    uintptr_t inv = ArInv(she);
    HfFn_SwitchWeapon sw = hf_fn_SwitchWeapon(self);
    HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(self);
    void* weapons = hf_global_WeaponManager(self);
    void* im = hf_global_InventoryManager(self);
    uint32_t item[4], sel;
    if (!inv || !sw || !im || !ArAlive(she) || !ReadAt(inv, item, 16) || !ReadAt(inv + 0x1C, &sel, 4)) return;
    if (she != had) { had = she; last = 0; since = now; emptyAt = 0; spent = 0; loaded = 0; swapTo = 0; shotAt = 0; handsAt = now + 2; Log("her inventory: primary %u, secondary %u, support %u, backpack %u; slot %u in hand; primary %d, support %d (0 in hand, 1 put away)", item[0], item[1], item[2], item[3], sel, ArEquipState(item[0]), ArEquipState(item[2])); }
    uint32_t target = ArTargetOf(she), kind = ArClass(target);
    /* medium or heavy by its class, or by its health: a mod's boss can be built on a small one's records (Hina Boss is class 0
     * with 2000) */
    static uint32_t bigOne;
    if (target && ArHealth(target) >= 800) bigOne = target;
    int big = (kind >= 1 && kind <= 8) || (target && target == bigOne);
    int carries = item[2] && item[2] != UINT32_MAX && item[2] < 0x40000000;
    /* a heat gun has no rounds: the game's count is its heat, 0 once it is cool, and is never "empty" */
    uint32_t hi;
    int heatGun = carries && hf_global_WeaponHeats(self) && Lookup((uintptr_t)hf_global_WeaponHeats(self) + 0x28, item[2], 65536, &hi);
    int32_t left = carries && !heatGun && rounds && weapons ? rounds(weapons, item[2]) : -1;
    /* overheated (the Quasar Cannon after every shot, 15 s): her primary until it is cool */
    uint8_t cooling = 0;
    uintptr_t hp;
    if (heatGun && hi < 65536 && (hp = Pointer((uintptr_t)hf_global_WeaponHeats(self) + 0x58))) ReadAt(hp + 12ull * hi + 8, &cooling, 1);
    if (target != lastTarget) { lastTarget = target; if (target) Log("her target: entity %u, class %u, %d health", target, kind, ArHealth(target)); }
    if (left > 0) loaded = 1;
    if (sel != 3 || left != 0 || !loaded) emptyAt = now;
    else if (!spent && now - emptyAt > 9) { spent = 1; Log("her support weapon is empty and does not reload: her primary from here on"); }
    if (sel != last) since = now;
    if (sel != last || (carries && left != lastRounds && sel == 3)) { Log("in her hands: slot %u (support weapon: %d rounds, -1 for a heat gun)", sel, left); last = sel; lastRounds = left; }
    if (shotAt && (target != shotAt || sel != 3))   /* a beam or flame counts no rounds: what the fight did to her target */
    {
        Log("with her support weapon in hand: target %u went from %d to %d health", shotAt, shotHealth, ArHealth(shotAt));
        shotAt = 0;
    }
    if (!shotAt && sel == 3 && target) { shotAt = target; shotHealth = ArHealth(target); }
    if (swapTo)
    {
        if (sel != 1 && sel != 3) { swapTo = 0; return; }     /* she stims: the game has her hands */
        if (now < swapAt) return;
        if (swapTo != sel) sw(im, she, swapTo);
        int ok = ArEquip(item[swapTo == 3 ? 2 : 0], 0);
        Log("she takes slot %u in hand (target %u, class %u, %d rounds in the support weapon): %s", swapTo, target, kind, left, ok ? "drawn" : "the model was not moved");
        since = now;
        handsAt = now + 1.2;
        swapTo = 0;
        return;
    }
    /* what the game's own moves left behind. A grenade or a stratagem ball puts her gun away for about 2.5 s and brings it back
     * itself, so only what has been wrong for 3 s is touched: earlier, the gun was drawn in the middle of her throw. */
    if ((sel == 1 || sel == 3) && carries && now >= handsAt)
    {
        static double wrongAt;
        uint32_t used = item[sel == 3 ? 2 : 0], other = item[sel == 3 ? 0 : 2];
        int o = ArEquipState(other), u = sel == 3 ? ArEquipState(used) : 0;
        if (o != 0 && u != 1) wrongAt = 0;
        else if (!wrongAt) wrongAt = now;
        else if (now - wrongAt > 3)
        {
            if (o == 0) ArEquip(other, 1);
            if (u == 1) ArEquip(used, 0);
            Log("her hands put right: slot %u used, its gun was %d, the other %d", sel, u, o);
            wrongAt = 0;
        }
    }
    if (sel == 2) handsAt = now + 1.2;
    uint32_t want = g_arWield ? (uint32_t)g_arWield : !g_arMine ? (uint32_t)atomic_load(&g_arHeld) : carries && !spent && cooling != 1 && target && big && ArAlive(target) ? 3u : 1u;
    if (sel == 2 || (sel != 1 && sel != 3) || want == sel || (want == 3 && !carries)) { if (want == sel) { since = now; if (g_arMine) atomic_store(&g_arHeld, (int)sel); } return; }
    if (now - since < (want == 3 ? 0.7 : 1.5)) return;      /* no flicker between the two */
    since = now;
    if (g_arMine) atomic_store(&g_arHeld, (int)want);
    if (g_arHoldGun) ArLetGo(she, now, "a change of gun", 0);
    g_arHoldRest = now + 1.5;      /* and none is held while they change */
    ArEquip(item[sel == 3 ? 2 : 0], 1);
    swapTo = want;
    swapAt = now + 0.5;
}
static void ArFireDetour(void* p, uint32_t weapon, uint8_t r8, uint64_t r9, uint32_t s5, uint32_t type, uint64_t s7, uint32_t s8, float s9, float s10, float s11)
{
    uint32_t holder = 0;
    if (g_arOn && g_arShe && weapon)
    {
        ((uint32_t* (*)(void*, uint32_t*, uint32_t))(game + 0x5896F0))(NULL, &holder, weapon);
        if (holder == g_arShe) { g_arShots++; ArCount(weapon); }
        else if (g_arDrone && holder == g_arDrone) g_arDroneShots++;
    }
    s_arFire(p, weapon, r8, r9, s5, type, s7, s8, s9, s10, s11);
}
/* A worn shield is let on by game.dll+0x650B90 (the shields, a shield's binding, a flag for ones worn by nobody) only
 * when its wearer is in the Helldivers' own table ([game+0x3326D20] +0xF8), so the Shield Generator Pack on her back
 * stood at 150 and off, and stopped nothing (in the game). For her pack the answer is yes while it is not broken; its
 * bubble, what it takes, breaking and coming back are then the game's own. */
static uint32_t g_arShield;
static uint8_t (*s_arShieldOn)(uint8_t* shields, uint8_t* binding, uint8_t loose);
static uint8_t ArShieldOnDetour(uint8_t* shields, uint8_t* binding, uint8_t loose)
{
    uint8_t on = s_arShieldOn(shields, binding, loose);
    uint32_t e = 0, idx = 0;
    if (on || loose || !binding || !g_arShield) return on;
    memcpy(&e, binding + 8, 4);
    if (e != g_arShield || !Lookup((uintptr_t)shields + 0x30, e, 65536, &idx) || idx > 4096) return on;
    uint8_t* live;
    memcpy(&live, shields + 0x58, 8);
    return live && !live[0x14u * idx + 2] && ArAlive(g_arShe) ? 1 : on;
}
/* Her pack's live record: the deposits ([game+0x33265E8]: +0x10 how many, +0x38 a descriptor each, +0x50 eight bytes
 * each: what is left, and its drone as a network id). The pack is one of the entities made right after her. */
static uintptr_t g_arDeposit;
static void ArPackLook(uint32_t she, double now)
{
    static double at;
    uintptr_t m = Pointer(game + 0x33265E8), heads, amounts;
    uint32_t n = 0;
    if (now < at) return;
    at = now + 0.25;
    if (g_arPackOn == PACK_SHIELD)   /* its shield's own health, while it changes */
    {
        static float was = -1;
        HfShieldManager* sm = hf_global_ShieldManager(self);
        uintptr_t inv = ArInv(she), live = sm ? Pointer((uintptr_t)sm + 0x58) : 0;
        uint32_t pack = 0, idx = 0;
        uint8_t s[0x14];
        float hp;
        if (!inv || !live || !ReadAt(inv + 0xC, &pack, 4) || !pack || !Lookup((uintptr_t)sm + 0x30, pack, 65536, &idx) || idx > 4096 || !ReadAt(live + 0x14u * idx, s, sizeof s)) return;
        memcpy(&hp, s + 4, 4);
        static uint32_t flagsWas = ~0u;
        uint32_t flags = s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16;
        g_arShield = pack;
        if (hp != was || flags != flagsWas) { was = hp; flagsWas = flags; Log("her shield: %.0f (asked %u, on %u, broken %u)", (double)hp, s[0], s[1], s[2]); }
        return;
    }
    if (g_arPackOn == PACK_OWN || !m || !ReadAt(m + 0x10, &n, 4) || n > 512 || !(heads = Pointer(m + 0x38)) || !(amounts = Pointer(m + 0x50))) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uintptr_t h = Pointer(heads + 8u * i);
        uint64_t res = 0;
        uint32_t e = 0, a[2];
        if (!h || !ReadAt(h, &res, 8) || res != kArPacks[g_arPackOn] || !ReadAt(h + 8, &e, 4) || (e & 0x3FFFFF) <= (she & 0x3FFFFF) || (e & 0x3FFFFF) > (she & 0x3FFFFF) + 16) continue;
        if (!ReadAt(amounts + 8u * i, a, 8)) return;
        if (!g_arDeposit) Log("her %s: entity %u, %u in it, its drone network id %u", kArPackName[g_arPackOn], e, a[0], a[1]);
        g_arDeposit = amounts + 8u * i;
        if (g_arPackOn == PACK_SUPPLY) g_arBoxes = a[0] <= 4 ? (int)a[0] : 4;
        HfFn_EntityOfNetwork of = hf_fn_EntityOfNetwork(self);
        uint32_t drone = 0;
        if (kArDrones[g_arPackOn] && of && a[1] && a[1] < 0x7FFF) of(&drone, a[1]);
        if (drone && drone != g_arDrone && drone < 0x40000000) { g_arDrone = drone; Log("her %s is out: entity %u", kArPackName[g_arPackOn], drone); }
        return;
    }
    if (g_arDeposit) { g_arDeposit = 0; Log("her %s's record is gone", kArPackName[g_arPackOn]); }
}
static void ArTick(uint64_t her_resource, uint32_t she, int mission, double now)
{
    static uint64_t was[3];
    static int have, written[3] = {-2, -2, -2};
    static const int at[3] = {0x00, 0x10, 0x20};
    static const char* const slot[3] = {"primary", "support", "backpack"};
    static double sayAt, shotsAt;
    static uint32_t shotsSaid;
    if (!g_arOn) return;
    g_arShe = she;
    if (mission) ArMissiles(she);
    if (mission && she) { ArHold(she, now); ArSupport(she, now); ArPackLook(she, now); }
    else g_arHoldGun = 0;
    {
        static uint32_t droneSaid;
        static double droneAt;
        if (g_arDroneShots != droneSaid && now >= droneAt) { droneAt = now + 5; droneSaid = g_arDroneShots; Log("her %s has fired %u rounds", kArPackName[g_arPackOn], g_arDroneShots); }
    }
    if (g_arShots != shotsSaid && now >= shotsAt)
    {
        shotsAt = now + 3;
        shotsSaid = g_arShots;
        for (int i = 0; i < 8 && g_arGuns[i].entity; i++)
            if (g_arGuns[i].shots != g_arGuns[i].said) { g_arGuns[i].said = g_arGuns[i].shots; Log("she fires: %s (%016llx, entity %u), %u rounds", ArGunName(g_arGuns[i].resource), (unsigned long long)g_arGuns[i].resource, g_arGuns[i].entity, g_arGuns[i].shots); }
    }
    int want[3] = {i_primary >= 0 && i_primary < GUNS && kGuns[i_primary].use ? i_primary : -1, i_support >= 0 && i_support < GUNS ? i_support : -1, i_pack > 0 && i_pack < PACK_N ? i_pack : -1};
    for (int k = 0; k < 3; k++)
    {
        if (want[k] == written[k] || (written[k] == -2 && want[k] < 0)) continue;
        if (want[k] >= 0 && !(k < 2 ? ArPackage(want[k]) : KbLoadFor(kArPacks[want[k]]) == HF_PACKAGE_RESIDENT)) continue;
        uint32_t n = 0, m = 0;
        uintptr_t inv = hf->component_record("InventoryComponentData", her_resource, &n), medic = hf->component_record("InventoryComponentData", UINT64_C(0x14453B8FCB040099), &m);
        if (!inv || n != 144 || inv == medic)
        {
            if (now >= sayAt) { sayAt = now + 20; Log("her loadout: her own inventory record is not there yet (%llx, %u; the medic's %llx)", (unsigned long long)inv, n, (unsigned long long)medic); }
            return;
        }
        if (!have) { if (!ReadAt(inv, &was[0], 8) || !ReadAt(inv + 0x10, &was[1], 8) || !ReadAt(inv + 0x20, &was[2], 8)) return; have = 1; }
        uint64_t res = want[k] < 0 ? was[k] : k < 2 ? kGuns[want[k]].resource : kArPacks[want[k]];
        if (hf->write(inv + (uintptr_t)at[k], &res, 8)) continue;
        written[k] = want[k];
        Log("her loadout: %s %s (%016llx), for her next drop", slot[k], want[k] < 0 ? "her own" : k < 2 ? kGuns[want[k]].name : kArPackName[want[k]], (unsigned long long)res);
    }
}
static void ArInstall(void)
{
    g_arExe = (uintptr_t)GetModuleHandleA(NULL);
    if (!g_arExe || !hf->code_matches(g_arExe + 0x321330, "48 83 EC 28 48 8B 05 ?? ?? ?? ?? 48 8B D1 48 8B 88 00 04 00 00")) { Log("her loadout: the engine's package check is not the reviewed code: her own gun stays"); return; }
    if (!hf->code_matches(game + 0x11B11F0, "48 85 C9 0F 84 91 01 00 00 41 56 48") || !hf->code_matches(game + 0x11B13A0, "48 85 C9 0F 84 A7 01 00 00 41 57 48 83 EC 50 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 38 F6 41 14 01 4C 8B FA 0F 84 72") ||
        !hf->code_matches(game + 0x109E6C0, "40 53 48 83 EC 50 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 38 48 8B D9") || !hf->code_matches(game + 0x506FE0, "48 83 EC 28 4C 8B D1 48 85 C9 75 07 33 C0 48 83 C4 28 C3 8B 41 08") ||
        !hf->code_matches(game + 0x5896F0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 44 3B 05 ?? ?? ?? ?? 4C 8B 1D"))
        { Log("her loadout: the game's code is not the reviewed one: her own gun stays"); return; }
    if (hf->hook(self, game + 0x11B13A0, (void*)ArFlagDetour, (void**)&s_arFlag) || hf->hook(self, game + 0x11B11F0, (void*)ArUnflagDetour, (void**)&s_arUnflag) ||
        hf->hook(self, game + 0x109E6C0, (void*)ArTotalDetour, (void**)&s_arTotal) || hf->hook(self, game + 0x506FE0, (void*)ArLockDetour, (void**)&s_arLock))
        { Log("her loadout: the guards could not be set: her own gun stays"); return; }
    if (!hf->code_matches(game + 0x650B90, "48 89 5C 24 20 55 56 57 41 55 41 56 48 83 EC 20 4C 8B EA 4C 8B C9 45 84 C0 74 5B 48 8B 0A") || hf->hook(self, game + 0x650B90, (void*)ArShieldOnDetour, (void**)&s_arShieldOn))
        Log("her loadout: a Shield Generator Pack will not work on her (the game's code is not the reviewed one)");
    g_arEquipOk = hf->code_matches(game + 0x8C0E90, "4C 8B DC 53 55 57 48 81 EC E0 00 00 00 45 0F 29 43 B8 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 90 00 00 00");
    if (!g_arEquipOk) Log("her loadout: a changed gun stays on her back (the game's code is not the reviewed one)");
    if (!hf->code_matches(game + 0x786DF0, "40 53 57 41 54 41 57 48 83 EC 28 44 8B 0D ?? ?? ?? ?? 45 33 D2 48 89 6C 24 58 48 8B F9 48 89 74 24 60") || hf->hook(self, game + 0x786DF0, (void*)ArReleaseDetour, (void**)&s_arRelease))
        Log("her loadout: guns that build up before they fire (the Laser Cannon) stay silent in her hands (the game's trigger could not be hooked)");
    g_arLetGoOk = hf->code_matches(game + 0x77F4C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 20 45 33 C9 B9 FF FF FF FF 3B 15") && hf->code_matches(game + 0x7417A0, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 48 83 EC 20 45 33 E4 8B DA 3B 15");
    if (hf_hook_ProjectileFire(self, ArFireDetour, &s_arFire, 0)) Log("her loadout: her shots are not counted (ProjectileFire could not be hooked)");
    g_arOn = 1;
    Log("her loadout: on (%d guns known)", GUNS);
}
/* She has come (called as she spawns, ahead of her things) */
static void ArArrived(uint32_t she, int mine)
{
    g_arShe = she;
    g_arMine = mine;
    if (mine) atomic_store(&g_arHeld, 1);
    g_arDrone = 0;
    g_arDeposit = 0;
    g_arShield = 0;
    g_arDroneShots = 0;
    g_arPackOn = i_pack > 0 && i_pack < PACK_N ? i_pack : PACK_OWN;
    g_arBoxes = g_arPackOn == PACK_SUPPLY ? 4 : 0;
}
#endif
