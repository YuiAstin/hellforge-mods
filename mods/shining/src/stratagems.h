/* Shining's own stratagems (0.7.0; Yui: "player can pick 4 stratagems the companion uses just like a normal player, and
 * it can call resupply or reinforcement too"). Included by shining.c.
 *
 * How she calls one: the game's own beacon activation with no beacon thrown (ActivateStratagemBeacon with element -1,
 * as the game does for the extraction beacon; game.dll+0x6A6600 in Yui's private code dump, offsets only). The Eagles
 * (delivery kind 0) read the thrown beacon itself and crash without one, so they are not offered.
 * What a stratagem needs loaded: the package in its settings row (+0xA8) and its payload entities' packages; a player's
 * own picks are loaded by the game at the mission's start, hers are asked for here (0.6.1: an unloaded sentry was a
 * purple question mark, the Orbital Laser had no beam).
 *
 * Her loadout: 4 picks, chosen on her screen (F6 by default; shining.ini menu_key), kept in
 * %LOCALAPPDATA%\HellForgeMods\shining-loadout.txt. The host's (or the solo player's) picks are the ones used.
 *   offensive (orbital strikes and barrages)  at the thickest group of enemies near the squad, clear of every Helldiver
 *   defensive (sentries, mines, emplacements) put down beside her (mines and arc towers further out) when enemies close in
 *   supply (support weapons, backpacks)       dropped beside the Helldiver she follows when she arrives, and again after
 *                                             a Helldiver is reinforced
 * and, like every player, Resupply and Reinforce: a Resupply after a Helldiver comes back and in a calm moment every
 * resupply_every s; a Reinforce when a Helldiver has been down for reinforce_after s and nobody else has called one.
 * Each has the game's own cooldown and uses per mission. */
#include "stratagem_names.h"
#include "items.h"
#define NSTRAT ((int)(sizeof kStrats / sizeof kStrats[0]))
#define SLOTS 4
#define SLOT_RESUPPLY 4
#define SLOT_REINFORCE 5
enum { G_OFF, G_DEF, G_SUP, G_NONE };
#define ROWS 0x37CB600u   /* game.dll: each stratagem type's settings row (HfStratagemSettings) */

static int g_ballOk;   /* the game's beacon call is the reviewed code */
static uint8_t g_stGroup[NSTRAT];
static volatile uint8_t g_stBlocked[NSTRAT];   /* found this session: HellForge cannot load it */
static atomic_int g_stKnown;
static atomic_int g_pick[SLOTS];
static atomic_int g_optResupply = 1, g_optReinforce = 1, g_loadoutDirty;
/* 0.20.0 (Yui: "make a roster selection on the right side of the F6 just like F9 but currently it's only Shining and
 * the 2 off switches: 1 turns off the companion, the other turns off any kit so the companion is essentially just a
 * Helldiver"). The pick, saved with her loadout; g_mode is the one this mission runs on (taken at mission start). */
/* (the three are declared in shining.c, ahead of Has) */
static atomic_int g_slotWait[SLOTS + 2];   /* seconds until ready, for the screen: -1 no such slot, -2 loading, -3 used up, -4 cannot be loaded */
static char g_loadoutFile[MAX_PATH];

typedef struct Slot { int type, group, out, uses, loaded, want, barrage, blocked, eagle, usesMax; double readyAt, loadSince, pendUntil, pendSince; float cooldown, rearm, pendAt[3]; } Slot;
static Slot g_slot[SLOTS + 2];
static unsigned g_calls;
static double g_offLock, g_defLock, g_supLock, g_lastResupply, g_stratAt;
static atomic_ullong g_downPeer[8];
static double g_downAt[8];
static atomic_int g_cameBack;   /* a Helldiver landed (dropped in or reinforced) since the supply slots last looked */

static uintptr_t StratRow(uint32_t type)
{
    uintptr_t row = type && type < 1200 ? Pointer(game + ROWS + (uintptr_t)type * 8) : 0;
    uint32_t is = 0;
    if (row && ReadAt(row, &is, 4) && is == type) return row;
    return type && hf->stratagem_row ? hf->stratagem_row(type) : 0;   /* a mod's type: HellForge's own table */
}
static const char* StratName(int type)
{
    if (type == HF_STRATAGEM_RESUPPLY) return "Resupply";
    if (type == HF_STRATAGEM_REINFORCEMENT_BEACON) return "Reinforce";
    for (int i = 0; i < NSTRAT; i++) if (kStrats[i].type == type) return kStrats[i].name;
    return "?";
}
static int StratIndex(int type) { for (int i = 0; i < NSTRAT; i++) if (kStrats[i].type == type) return i; return -1; }

#include "loadout.h"
#include "upgrades.h"

/* Which of the game's stratagems she can use, from their settings rows (game thread, once the rows are there). */
static void StratLearn(void)
{
    int n[4] = {0, 0, 0, 0}, rows = 0;
    g_ballOk = hf->code_matches(game + 0x6A79C0, "48 89 5C 24 10 55 56 57 48 8D AC 24 80 F6 FF FF 48 81 EC 80 0A 00 00");
    if (!g_ballOk) Log("her stratagems: the beacon call is not the reviewed code: called without a beacon, and no Eagles");
    for (int i = 0; i < NSTRAT; i++)
    {
        uintptr_t row = StratRow(kStrats[i].type);
        uint32_t delivery = 99, hud = 99;
        g_stGroup[i] = G_NONE;
        if (!row || !ReadAt(row + 0x3C, &delivery, 4) || !ReadAt(row + 0xB8, &hud, 4)) continue;
        rows++;
        /* 0.29.0 (Yui: "ignore the stratagems that aren't selectable on the player menu, like Carpet Bomb"): one the
         * game's own catalogue sells nowhere is not hers either */
        if (!GamePriceOf(kStrats[i].type) && kStrats[i].type != (int)HF_STRATAGEM_ORBITAL_PRECISION_STRIKE) { n[G_NONE]++; continue; }
        if ((delivery == 1 || delivery == 5 || (delivery == 0 && g_ballOk)) && hud == 0) g_stGroup[i] = G_OFF;
        else if (delivery == 2 && hud == 3) g_stGroup[i] = G_DEF;
        else if (delivery == 2 && hud == 2) g_stGroup[i] = G_SUP;
        n[g_stGroup[i]]++;
    }
    if (!rows) return;
    Log("her stratagems: of the game's %d, %d offensive, %d defensive and %d supply ones are hers to call (%d are not: vehicles, mission ones, ones the player's own menu does not have)", rows, n[G_OFF], n[G_DEF], n[G_SUP], n[G_NONE]);
    for (int s = 0; s < SLOTS; s++)
    {
        int at = StratIndex(atomic_load(&g_pick[s]));
        if (atomic_load(&g_pick[s]) && (at < 0 || g_stGroup[at] == G_NONE)) { Log("her loadout: slot %d's stratagem %d cannot be called without a beacon: emptied", s + 1, atomic_load(&g_pick[s])); atomic_store(&g_pick[s], 0); }
    }
    atomic_store(&g_stKnown, 1);
}

static void LoadoutRead(void)
{
    static const int first[SLOTS] = {HF_STRATAGEM_ORBITAL_PRECISION_STRIKE, HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY, 0, 0};
    for (int i = 0; i < SLOTS; i++) atomic_store(&g_pick[i], first[i]);
    FILE* f = g_loadoutFile[0] ? fopen(g_loadoutFile, "r") : NULL;
    if (!f) return;
    int p[SLOTS], rs = 1, rf = 1, mode = 0;
    if (fscanf(f, " slots %d %d %d %d resupply %d reinforce %d companion %d", &p[0], &p[1], &p[2], &p[3], &rs, &rf, &mode) >= 4)
    {
        atomic_store(&g_optMode, mode > 0 && mode < MODE_N ? mode : 0);
        for (int i = 0; i < SLOTS; i++) atomic_store(&g_pick[i], p[i] > 0 && StratIndex(p[i]) >= 0 ? p[i] : 0);
        atomic_store(&g_optResupply, rs != 0);
        atomic_store(&g_optReinforce, rf != 0);
        int gun = -1, sup = 0, pack = 0;
        if (fscanf(f, " primary %d support %d backpack %d", &gun, &sup, &pack) == 3)
        {
            atomic_store(&g_loGun, PrimIndex(gun) >= 0 ? gun : -1);
            atomic_store(&g_loSup, SupIndex(sup) >= 0 ? sup : 0);
            atomic_store(&g_loPack, PackIndex(pack) >= 0 ? pack : 0);
        }
    }
    fclose(f);
}
static void LoadoutWrite(void)
{
    FILE* f = g_loadoutFile[0] ? fopen(g_loadoutFile, "w") : NULL;
    if (!f) { Log("her loadout could not be saved"); return; }
    fprintf(f, "slots %d %d %d %d\nresupply %d\nreinforce %d\ncompanion %d\nprimary %d\nsupport %d\nbackpack %d\n", atomic_load(&g_pick[0]), atomic_load(&g_pick[1]), atomic_load(&g_pick[2]), atomic_load(&g_pick[3]), atomic_load(&g_optResupply),
            atomic_load(&g_optReinforce), atomic_load(&g_optMode), atomic_load(&g_loGun), atomic_load(&g_loSup), atomic_load(&g_loPack));
    fclose(f);
    Log("her loadout: %s, %s, %s, %s; Resupply %s, Reinforce %s (saved)", StratName(atomic_load(&g_pick[0])), StratName(atomic_load(&g_pick[1])), StratName(atomic_load(&g_pick[2])),
        StratName(atomic_load(&g_pick[3])), atomic_load(&g_optResupply) ? "on" : "off", atomic_load(&g_optReinforce) ? "on" : "off");
}

/* Her picks from the screen, for her next drop: what is not hers yet counts as none. On the ship only, as her slots. */
static void LoadoutPicks(void)
{
    if (g_loTest || g_inMission) return;
    int g = PrimIndex(atomic_load(&g_loGun)), s = SupIndex(atomic_load(&g_loSup)), p = PackIndex(atomic_load(&g_loPack));
    i_primary = g >= 0 && GunOwned(g) ? kPrimary[g].gun : -1;
    i_support = s >= 0 && Owned(StratIndex(kSupport[s].type)) ? kSupport[s].gun : -1;
    i_pack = p >= 0 && Owned(StratIndex(kPack[p].type)) ? kPack[p].pack : PACK_OWN;
}
/* A slot's stratagem changed (or the mission is new): its row's numbers, and nothing loaded yet. */
/* The ship's own numbers (0.16.0; Yui: "her call-in times and stratagem cooldown need to be from the player's numbers
 * because they share the same ship"). From Yui's private dump (offsets only): the loadout screen's Cooldown, Call-in
 * and Uses lines are worked out by three functions that start from the row and apply the ship's modules and the
 * operation's effects: game.dll+0x8796A0 (cooldown), +0x879900 (call-in time at a place) and +0x879550 (uses), each
 * (the session's manager at game+0x33264F8, no player, the type, ...), as that screen calls them. Game thread. */
static float ShipCooldown(int type, float fallback)
{
    uintptr_t m = Pointer(game + 0x33264F8);
    if (!m || !hf->code_matches(game + 0x8796A0, "48 8B C4 48 83 EC 78 0F 29 70 D8 44 0F 29 40 B8 48 89 58 08")) return fallback;
    float v = ((float (*)(void*, void*, uint32_t, char, char))(game + 0x8796A0))((void*)m, NULL, (uint32_t)type, 0, 0);
    return v >= 1 && v < 3600 ? v : fallback;
}
static float ShipCallIn(int type, const float at[3], float fallback)
{
    uintptr_t m = Pointer(game + 0x33264F8);
    float place[4] = {at[0], at[1], at[2], 0};
    if (!m || !hf->code_matches(game + 0x879900, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83")) return fallback;
    float v = ((float (*)(void*, void*, uint32_t, const float*, uint32_t))(game + 0x879900))((void*)m, NULL, (uint32_t)type, place, 0);
    return v >= 0 && v < 600 ? v : fallback;
}
static int ShipUses(int type, int fallback)
{
    uintptr_t m = Pointer(game + 0x33264F8);
    if (!m || !hf->code_matches(game + 0x879550, "40 53 55 56 57 41 56 48 81 EC 40 0A 00 00")) return fallback;
    int v = ((int (*)(void*, void*, uint32_t, char))(game + 0x879550))((void*)m, NULL, (uint32_t)type, 0);
    return v > 0 && v < 1000 ? v : fallback;
}
static void SlotSet(int i, int type)
{
    Slot* s = &g_slot[i];
    uintptr_t row = StratRow((uint32_t)type);
    int at = StratIndex(type);
    uint32_t delivery = 0, uses = 0xFFFFFFFFu;
    memset(s, 0, sizeof *s);
    if (!type || !row) return;
    s->type = type;
    s->group = i == SLOT_RESUPPLY ? G_SUP : i == SLOT_REINFORCE ? G_NONE : at >= 0 ? g_stGroup[at] : G_NONE;
    s->out = at >= 0 ? kStrats[at].out : 0;
    s->cooldown = 60;
    ReadAt(row + 0x68, &s->cooldown, 4);
    ReadAt(row + 0x3C, &delivery, 4);
    ReadAt(row + 0x50, &uses, 4);
    if (!(s->cooldown >= 5 && s->cooldown < 3600)) s->cooldown = 60;
    float rowCooldown = s->cooldown;
    s->cooldown = ShipCooldown(type, s->cooldown);
    s->barrage = delivery == 5;
    s->uses = i >= SLOTS || uses == 0xFFFFFFFFu || uses > 1000 ? -1 : ShipUses(type, (int)uses);
    /* an Eagle's uses are per rearm: when they are spent she waits the Eagle Rearm's time and has them again */
    s->eagle = delivery == 0;
    s->usesMax = s->uses;
    s->rearm = 150;
    if (s->eagle) { uintptr_t rr = StratRow(HF_STRATAGEM_EAGLE_REARM); if (rr) ReadAt(rr + 0x68, &s->rearm, 4); if (!(s->rearm >= 10 && s->rearm < 3600)) s->rearm = 150; s->rearm = ShipCooldown((int)HF_STRATAGEM_EAGLE_REARM, s->rearm); }
    s->readyAt = g_now + 4 + i * 2;
    s->loadSince = g_now;
    Log("slot %d: %s (type %d): delivery %u, cooldown %.0f s (its row %.0f), uses %d (its row %d)%s", i + 1, StratName(type), type, delivery, (double)s->cooldown, (double)rowCooldown, s->uses, (int)uses, s->eagle ? ", an Eagle" : "");
    s->want = i != SLOT_RESUPPLY;   /* her equipment comes with her; a Resupply waits for its moment */
}
/* One package of a stratagem: 2 in, 1 coming, 0 cannot be had. HellForge's load_package takes only the packages its own
 * list names, and that list lacks some of the game's loadout packages (0.7.0's runs: gatling_turret and orbital_laser
 * were refused, rocket_turret was taken). A refused one is asked of the game's package system itself (RequestPackages,
 * as Yui's Spawner does for enemies of other factions): on the game thread, once a session, never with the reference
 * map over two thirds full (a full map writes to address 0), and held like HellForge's. Whether it has arrived cannot
 * be asked (CanGetResource answers yes for a package that is not loaded), so it is given 8 s. */
static struct { uint64_t pkg; double at; } g_asked[32];
static int PackageIn(uint64_t pkg)
{
    int free_ = -1;
    for (int i = 0; i < 32; i++)
    {
        if (g_asked[i].pkg == pkg) return g_now - g_asked[i].at >= 8 ? 2 : 1;
        if (!g_asked[i].pkg && free_ < 0) free_ = i;
    }
    int r = hf->load_package(self, pkg);
    if (r) return r == HF_PACKAGE_RESIDENT ? 2 : 1;
    HfFn_RequestPackages request = hf_fn_RequestPackages(self);
    HfPackageSystem* system = hf_global_PackageSystem(self);
    uintptr_t map = 0;
    uint32_t capacity = 0, used = 0;
    if (free_ < 0 || !request || !system || !ReadAt((uintptr_t)system, &map, 8) || !ReadAt((uintptr_t)system + 8, &capacity, 4) || !map || !capacity || capacity > 65536) return 0;
    for (uint32_t i = 0; i < capacity; i++)
    {
        uint64_t key = 0;
        if (!ReadAt(map + (uintptr_t)i * 16, &key, 8)) return 0;
        if (key) used++;
    }
    if (used * 3 > capacity * 2) { Log("package %016llx not asked for: the game's reference map is %u of %u full", (unsigned long long)pkg, used, capacity); return 0; }
    request(system, &pkg, 1);
    g_asked[free_].pkg = pkg;
    g_asked[free_].at = g_now;
    Log("package %016llx: not in HellForge's list, asked of the game's package system (its map %u of %u)", (unsigned long long)pkg, used + 1, capacity);
    return 1;
}
/* Its packages: the row's own and its payload entities'. 1 once all are in. A slot with one that cannot be had is
 * blocked and she does not call it: it would come without
 * its model or effects (0.6.1: a sentry as a purple question mark, the Orbital Laser without its beam). */
static int SlotLoad(Slot* s)
{
    if (s->loaded) return 1;
    if (s->blocked && g_now < s->loadSince) return 0;
    uintptr_t row = StratRow((uint32_t)s->type), list = 0;
    uint64_t pkg = 0, missing = 0;
    uint32_t count = 0;
    int all = 1;
    if (!row) return 0;
    int checked = 0;
    char said[400];
    size_t sn = 0;
    said[0] = 0;
    if (ReadAt(row + 0xA8, &pkg, 8) && pkg && pkg != ~0ull)
    {
        int r = PackageIn(pkg);
        checked++;
        sn += (size_t)snprintf(said + sn, sizeof said - sn, "its own %016llx: %d", (unsigned long long)pkg, r);
        if (!r) missing = pkg; else if (r != 2) all = 0;
    }
    list = Pointer(row + 0x98);
    if (list && ReadAt(row + 0xA0, &count, 4) && count <= 8)
        for (uint32_t k = 0; k < count; k++)
        {
            uint64_t res = 0;
            if (!ReadAt(list + k * 8, &res, 8) || !res) continue;
            pkg = KbPackageOf(res);
            if (sn < sizeof said) sn += (size_t)snprintf(said + sn, sizeof said - sn, "%sentity %016llx package %016llx", sn ? "; " : "", (unsigned long long)res, (unsigned long long)pkg);
            if (!pkg) continue;
            checked++;
            int r = PackageIn(pkg);
            if (!r) missing = pkg; else if (r != 2) all = 0;
        }
    /* a support weapon's: the item its row names (+0xF8), whose entity has the package (0.16.0: the Commando came as
     * a purple question mark; its row has no package and its two entities, the weapon's pod and the pod, have none) */
    uint32_t item = 0;
    if (ReadAt(row + 0xF8, &item, 4) && item && item != 0xFFFFFFFFu)
    {
        uint64_t ent = 0;
        for (size_t k = 0; k < sizeof kItemEntity / sizeof *kItemEntity && !ent; k++) if (kItemEntity[k].item == item) ent = kItemEntity[k].entity;
        pkg = ent ? KbPackageOf(ent) : 0;
        if (sn < sizeof said) sn += (size_t)snprintf(said + sn, sizeof said - sn, "%sitem %08x entity %016llx package %016llx", sn ? "; " : "", item, (unsigned long long)ent, (unsigned long long)pkg);
        if (pkg)
        {
            int r = PackageIn(pkg);
            checked++;
            if (!r) missing = pkg; else if (r != 2) all = 0;
        }
    }
    if (missing)
    {
        if (!s->blocked) Log("stratagem %s: its package %016llx cannot be had: she does not call it", StratName(s->type), (unsigned long long)missing);
        int at = StratIndex(s->type);
        if (at >= 0) g_stBlocked[at] = 1;
        s->blocked = 1;
        s->loadSince = g_now + 10;
        return 0;
    }
    if (!all) return 0;
    s->loaded = 1;
    s->blocked = 0;
    Log("stratagem %s: loaded (%d package%s checked: %s)", StratName(s->type), checked, checked == 1 ? "" : "s", said);
    return 1;
}
/* The beacon's light, where she calls one (0.8.0; Yui: "research the beacon light"). From Yui's private code dump
 * (offsets only): a thrown beacon's beam is a particle effect the stratagem manager makes for each beacon element
 * (game.dll+0x6A80C0), through the engine's world calls in the game's API table (game+0x3326308, its +8: +0x280 makes
 * particles in a world from an effect resource at a pose, +0x358 finds one of the effect's variables by name id,
 * +0x368 sets one to three floats, +0x2A0 destroys the particles): the manager's world (+0x10) and beam effect (+0x20),
 * with two variables, 0x88F1AF97 where the beam starts (the beacon) and 0xE783D2BD where it ends (the thrower's ship;
 * 1000 m up when there is none). Hers stands for the stratagem's call-in time and is this machine's only. */
typedef uint32_t (*MakeParticlesFn)(void* world, void* effect, const float* pose);
typedef uint32_t (*FindVariableFn)(void* world, void* effect, uint32_t name);
typedef void (*SetVariableFn)(void* world, uint32_t particles, uint32_t variable, const float* value);
typedef void (*DestroyParticlesFn)(void* world, uint32_t particles);
static struct { uint32_t id; double until; uintptr_t world; } g_beams[8];
static uintptr_t WorldCall(unsigned at)
{
    uintptr_t fn = Pointer(Pointer(Pointer(game + 0x3326308) + 8) + at);
    size_t size = 0;
    uintptr_t base = hf->module_base("helldivers2.exe", &size);
    return fn && base && fn >= base && fn < base + size ? fn : 0;   /* the engine's own code, or nothing */
}
static void BeamAt(uintptr_t manager, const float at[3], float seconds, int type)
{
    MakeParticlesFn make = (MakeParticlesFn)WorldCall(0x280);
    FindVariableFn find = (FindVariableFn)WorldCall(0x358);
    SetVariableFn set = (SetVariableFn)WorldCall(0x368);
    uintptr_t world = Pointer(manager + 0x10), effect = 0;
    ReadAt(manager + 0x20, &effect, 8);   /* the effect's resource name, not a pointer */
    /* 0.9.1, from the research on the thrown ball (Yui's private dump, offsets only): a ball's own beam is one of three
     * particle effects by its stratagem's beam colour (settings row +0xD4: 1 red, 2 blue, 3 yellow), named in the
     * 0x18-byte entries of the table at game+0x32E26A0 (+0 the particle's name), with the same two variables. Hers takes
     * that one, so an orbital's light is red as a thrown one's is; the manager's blue one when the row names none. */
    uintptr_t row = StratRow((uint32_t)type);
    uint32_t colour = 0;
    uint64_t own = 0;
    /* only at beacon_light = 2: in 0.9.2's run the red one, made the same way, did not show (the blue one does) */
    if (s_beaconLight > 1.5f && row && ReadAt(row + 0xD4, &colour, 4) && colour >= 1 && colour <= 3 && ReadAt(game + 0x32E26A0 + (colour - 1) * 0x18ull, &own, 8) && own) effect = (uintptr_t)own;
    int slot = -1;
    static int said;
    for (int i = 0; i < 8; i++) if (!g_beams[i].id) { slot = i; break; }
    if (s_beaconLight < 0.5f || slot < 0) return;
    if (!make || !find || !set || !WorldCall(0x2A0) || !world || !effect)
    {
        if (!said) Log("beacon light: not in reach: make %p find %p set %p destroy %p (table %p, raw %p), world %p effect %p, manager %p (the beacon system %p)", (void*)make, (void*)find, (void*)set, (void*)WorldCall(0x2A0),
                       (void*)Pointer(Pointer(game + 0x3326308) + 8), (void*)Pointer(Pointer(Pointer(game + 0x3326308) + 8) + 0x280), (void*)world, (void*)effect, (void*)manager, (void*)Pointer(game + 0x33266B0));
        said = 1;
        return;
    }
    float pose[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1}, from[3] = {at[0], at[1], at[2]}, to[3] = {at[0], at[1], at[2] + 1000};
    uint32_t id = make((void*)world, (void*)effect, pose);
    if (!id) return;
    set((void*)world, id, find((void*)world, (void*)effect, 0x88F1AF97u), from);
    set((void*)world, id, find((void*)world, (void*)effect, 0xE783D2BDu), to);
    g_beams[slot].id = id;
    g_beams[slot].until = g_now + seconds;
    g_beams[slot].world = world;
    if (!said) Log("beacon light: particles %u at the spot for %.0f s", id, (double)seconds);
    said = 1;
}
static void BeamFrame(int inMission)
{
    DestroyParticlesFn destroy = (DestroyParticlesFn)WorldCall(0x2A0);
    for (int i = 0; i < 8; i++)
    {
        if (!g_beams[i].id) continue;
        if (!inMission) { g_beams[i].id = 0; continue; }   /* the mission's world went with it */
        if (g_now < g_beams[i].until) continue;
        if (destroy) destroy((void*)g_beams[i].world, g_beams[i].id);
        g_beams[i].id = 0;
    }
}
/* A stratagem with no beacon at all (0.6.1 .. 0.8.0's way, kept for Resupply and Reinforce and for a place the game's
 * beacon refuses): the beacon's activation called directly with no beacon element. thrower: a living Helldiver (the
 * game credits and scales it as that player's), or nobody. Not for Eagles: they read the beacon itself. */
static int BareCall(int type, const float at[3])
{
    HfFn_ActivateStratagemBeacon activate = hf_fn_ActivateStratagemBeacon(self);
    uintptr_t list = Pointer(game + 0x3326E68), manager = 0, row = StratRow((uint32_t)type);
    uint32_t count = 0, thrower = 0;
    int32_t kind = 0;
    if (!activate || !list || !row || !ReadAt(list + 0x5B98, &count, 4) || count > 4096 || !ReadAt(row + 0x3C, &kind, 4) || kind == 0) return 0;
    for (uint32_t i = 0; i < count && !manager; i++)
    {
        int32_t id = 0;
        if (ReadAt(list + 0x5BA0 + i * 16 + 8, &id, 4) && id == 0x8F) manager = Pointer(list + 0x5BA0 + i * 16);
    }
    if (!manager) return 0;
    uint32_t me = atomic_load(&g_avatar);
    if (me && Alive(me)) thrower = me;
    for (int i = 0; i < 8 && !thrower; i++) if (g_divers[i].hp > 0) thrower = atomic_load(&g_divers[i].e);
    if (!thrower && !ReadAt(game + 0x3483C34, &thrower, 4)) return 0;   /* the game's "no entity" */
    static uint8_t record[0x1000];
    float place[4] = {at[0], at[1], at[2], 0};
    memset(record, 0, sizeof record);
    memcpy(record + 0x610, place, 12);
    activate((void*)manager, -1, thrower, place, record, (uint32_t)type, 0xFFFFFFFFu, 0, 0, 0);
    return 1;
}
static uintptr_t BeaconSystem(void) { return Pointer(game + 0x33266B0); }
static int BallCall(int type, const float at[3]);
static int BallThrow(int type, const float from[3], const float to[3]);
/* She calls one: one of her four picks by a real ball thrown from her hand (thrown_ball), else by a real beacon when
 * the game's call is there, else with none. */
static int StratCall(Slot* s, const float at[3], const char* why)
{
    uintptr_t row = StratRow((uint32_t)s->type);
    int picked = s >= g_slot && s < g_slot + SLOTS + 2, thrown = 0, ball;   /* 0.14.0: Resupply and Reinforce by a thrown ball too (the blue pillar was the objectives' light) */
    if (picked && s_thrownBall > 0.5f && g_she)
    {
        float dx = at[0] - g_shePos[0], dy = at[1] - g_shePos[1], n = sqrtf(dx * dx + dy * dy);
        float from[3] = {g_shePos[0] + (n > 0.1f ? dx / n : 1) * 0.8f, g_shePos[1] + (n > 0.1f ? dy / n : 0) * 0.8f, g_shePos[2] + 1.9f};
        thrown = n > 1.5f && BallThrow(s->type, from, at);
    }
    ball = thrown || (picked && BallCall(s->type, at));
    if (!ball && !BareCall(s->type, at)) return 0;
    if (ball) { s->pendSince = g_now; s->pendUntil = g_now + (thrown ? 25 : 3);   /* a thrown Resupply answers 9.6 s after its throw (0.14.0's test: the call "without one" came on top of it at 9 s) */ memcpy(s->pendAt, at, 12); }
    float callIn = 5;
    if (row) ReadAt(row + 0x54, &callIn, 4);
    callIn = ShipCallIn(s->type, at, callIn);
    s->cooldown = ShipCooldown(s->type, s->cooldown);   /* as the ship has it now */
    if (!thrown && BeaconSystem()) BeamAt(BeaconSystem(), at, callIn >= 1 && callIn <= 30 ? callIn + 1.5f : 6, s->type);
    /* her kills (upgrades.h): what dies where an offensive one falls, and the sentry that lands where she put it */
    if (s->group == G_OFF) TrustZone(at, s->barrage ? 60.0f : s->eagle ? 35.0f : 25.0f, (callIn >= 1 && callIn <= 30 ? callIn : 5) + (thrown ? 4 : 0) + (s->barrage ? 80 : 30), 0);
    else if (s->group == G_DEF) TrustZone(at, 10, (callIn >= 1 && callIn <= 30 ? callIn : 5) + (thrown ? 4 : 0) + 14, 1);
    s->readyAt = g_now + s->cooldown;
    if (s->uses > 0) s->uses--;
    g_calls++;
    Log("stratagem: %s at %.0f %.0f %.0f (%s)%s; the next in %.0f s%s", StratName(s->type), (double)at[0], (double)at[1], (double)at[2], why, thrown ? ", by a thrown ball" : ball ? ", by a beacon" : "", (double)s->cooldown,
        s->uses == 0 ? (s->eagle ? ", then she rearms" : ", her last") : "");
    if (s->eagle && s->uses == 0) { s->readyAt = g_now + s->rearm; s->uses = s->usesMax; }
    return 1;
}
/* A real beacon without a throw (0.8.1; Yui: "look into the ball"). From Yui's private code dump (offsets only): the
 * game can spawn a stratagem's beacon at a place itself (game.dll+0x6A79C0, what rpc_hellpad_spawn_stratagem runs on
 * every machine): the beacon entity 10631A43E2E7F735 with a spawn record holding the stratagem type (+0x398), the
 * RPC's number (+0x39C), its second entity (+0x3A0), its first (+0x3A4) and the place (+0x3A8); its first two arguments
 * are not read. Tried in game: with no entities and number -1 the beacon activates by itself (HF_ON_STRATAGEM, at once
 * for a pod, after a second for an orbital) and the stratagem arrives as a thrown one does, Eagles included, with no
 * player's slot or HUD touched. With a player as the second entity the number is that player's stratagem slot (0 called
 * the player's own first stratagem whatever the type; -1 crashed the game), so hers never names a player. The game's
 * own rules for where a stratagem may be called apply: a spot it refuses gives no activation (12 m out on the landing
 * pad, 0.8.1's run), which is how a refusal is known here. This beacon shows no ball and no light of its own. */
typedef void (*SpawnBallFn)(void* a, void* b, uint32_t type, uint32_t first, uint32_t second, uint32_t number, const float* place);
static int BallCall(int type, const float at[3])
{
    uint32_t none = 0, none2 = 0;
    float place[4] = {at[0], at[1], at[2] + 0.3f, 0};
    if (!g_ballOk || !ReadAt(game + 0x3483C20, &none, 4) || !ReadAt(game + 0x3483C34, &none2, 4)) return 0;
    ((SpawnBallFn)(game + 0x6A79C0))(NULL, NULL, (uint32_t)type, none, none2, 0xFFFFFFFFu, place);
    return 1;
}
/* A real ball, thrown (0.10.0). From the research on the thrown ball (Yui's private dump, offsets only) and the ball's
 * entity type as his own throw showed it (16F397CA5F51F271, 0.9.3's log): the ball is an entity of its own, whose
 * system flies it, sticks it, gives it its colour and beam, and spawns the beacon when it lands. Its spawn record
 * holds what the beacon's does: +0x398 the stratagem type, +0x39C the slot (-1), +0x3A0 the thrower and +0x3A4 the
 * second entity (none: a ball that names a player asks that player's slot table when it lands), +0x3A8 the place. It
 * does nothing until it is thrown: game.dll+0x6C51F0 (unused, the ball, a target, the thrower) solves the arc from
 * where the ball is and throws it. Thrown a moment after it is made (an entity taken in its spawn frame stays put). */
#define BALL_ENTITY 0x16F397CA5F51F271ull
typedef void (*ThrowAtFn)(void* unused, uint32_t entity, const float* target, uint32_t thrower);
typedef void (*ThrowVelFn)(void* throwables, uint32_t entity, const float* pos, const float* vel, uint32_t thrower);
static struct { uint32_t e; double at; float from[3], to[3]; } g_thrown[4];
static int BallThrow(int type, const float from[3], const float to[3])
{
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    uint32_t out = 0, none = 0;
    int slot = -1;
    for (int i = 0; i < 4; i++) if (!g_thrown[i].e) { slot = i; break; }
    if (!spawn || slot < 0 || !ReadAt(game + 0x3483C34, &none, 4) || !hf->code_matches(game + 0x6C51F0, "4C 8B DC 49 89 5B 18 55 56 57 49 8D AB F8 FE FF FF 48 81 EC F0 01 00 00")) return 0;
    static uint8_t context[0x8A0];
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    memset(&info, 0, sizeof info);
    memset(context, 0, sizeof context);
    info.one = 1;
    info.network = 0x7FFF;
    info.pose[0] = info.pose[5] = info.pose[10] = info.pose[15] = 1.0f;
    info.pose[12] = from[0]; info.pose[13] = from[1]; info.pose[14] = from[2];
    info.context = context;
    uint32_t t = (uint32_t)type, minus = 0xFFFFFFFFu;
    memcpy(context + 0x398, &t, 4);
    memcpy(context + 0x39C, &minus, 4);
    memcpy(context + 0x3A0, &none, 4);
    memcpy(context + 0x3A4, &none, 4);
    memcpy(context + 0x3A8, from, 12);
    spawn(&out, BALL_ENTITY, &info);
    if (!out || out == UINT32_MAX) { Log("ball: no ball entity came back for %s", StratName(type)); return 0; }
    g_thrown[slot].e = out;
    g_thrown[slot].at = g_now + 0.2;
    memcpy(g_thrown[slot].to, to, 12);
    memcpy(g_thrown[slot].from, from, 12);
    Log("ball: %s's ball is entity %u at %.1f %.1f %.1f, to be thrown to %.1f %.1f %.1f", StratName(type), out, (double)from[0], (double)from[1], (double)from[2], (double)to[0], (double)to[1], (double)to[2]);
    return 1;
}
static void BallThrowFrame(void)
{
    for (int i = 0; i < 4; i++)
    {
        uint32_t none = 0;
        if (!g_thrown[i].e || g_now < g_thrown[i].at) continue;
        uint32_t e = g_thrown[i].e;
        g_thrown[i].e = 0;
        if (!ReadAt(game + 0x3483C34, &none, 4)) continue;
        /* a lob of her own (the game's solver throws flat and a crate in the way caught the ball 13 m short): the
         * Throwables call with a place and a velocity, game.dll+0x6C65F0 (Throwables, the ball, place, velocity, the
         * thrower); 50 degrees up, ball_gravity 13 put two 29 m throws 0 and 3 m from the mark (9.81 fell 7 m short) */
        uintptr_t throwables = 0;
        float* f = g_thrown[i].from; float* t = g_thrown[i].to;
        float dx = t[0] - f[0], dy = t[1] - f[1], dz = t[2] - f[2], d = sqrtf(dx * dx + dy * dy), drop = d * 1.19f - dz;
        if (s_ballGravity > 0.5f && d > 1 && drop > 0.5f && ReadAt(game + 0x33264C0, &throwables, 8) && throwables
            && hf->code_matches(game + 0x6C65F0, "48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 80 48 81 EC"))
        {
            float T = sqrtf(2 * drop / s_ballGravity), pos[4] = {f[0], f[1], f[2], 0}, vel[4] = {dx / T, dy / T, (dz + 0.5f * s_ballGravity * T * T) / T, 0};
            ((ThrowVelFn)(game + 0x6C65F0))((void*)throwables, e, pos, vel, none);
            Log("ball: entity %u lobbed, %.1f m in %.2f s", e, (double)d, (double)T);
        }
        else
        {
            ((ThrowAtFn)(game + 0x6C51F0))(NULL, e, t, none);
            Log("ball: entity %u thrown by the game's own aim", e);
        }
    }
}
static Slot g_ballSlot;
static float g_ballAt[3];
static void BallFrame(void)   /* the test file's "<number> ball <stratagem type>": 25 m in front of you */
{
    Slot* s = &g_ballSlot;
    if (s->type <= 0) return;
    if (!SlotLoad(s)) { if (s->blocked || g_now - s->loadSince > 30) { Log("ball test: its packages cannot be had"); s->type = 0; } return; }
    int type = s->type;
    s->type = 0;
    Log("ball test: %s (type %d) at %.1f %.1f %.1f: %s", StratName(type), type, (double)g_ballAt[0], (double)g_ballAt[1], (double)g_ballAt[2], BallCall(type, g_ballAt) ? "asked for" : "the call is not the reviewed code");
}
/* A stratagem's beacon activated on this machine (HF_ON_STRATAGEM): a ball of hers that took is known by it. */
static atomic_int g_seenType;
static float g_seenAt[3];
static double g_seenWhen;
static void StratSeen(uint32_t type, const float* at)
{
    memcpy(g_seenAt, at, 12);
    g_seenWhen = g_now;
    atomic_store(&g_seenType, (int)type);
    Log("a beacon activated: %s (type %u) at %.1f %.1f %.1f", StratName((int)type), type, (double)at[0], (double)at[1], (double)at[2]);
}
/* Research, read only (0.9.2, test file "<number> balls"): the thrown balls' own system (game+0x3326D98: +0x20 count,
 * +0x48 its instances: +0 the entity's type, +8 the entity, +0x14 flags) for the ball's entity type, and which of her
 * stratagems have bit 2 of their row's +0x78, the ones whose landing asks the thrower's slot table. */
static void BallsLook(void)
{
    uintptr_t sys = Pointer(game + 0x3326D98), list = sys ? Pointer(sys + 0x48) : 0;
    uint32_t count = 0;
    if (!sys || !ReadAt(sys + 0x20, &count, 4) || count > 256) { Log("balls: the ball system is not in reach"); return; }
    Log("balls: system %p, %u instance(s), list %p", (void*)sys, count, (void*)list);
    for (uint32_t i = 0; i < count && i < 16 && list; i++)
    {
        uintptr_t inst = Pointer(list + i * 8);
        uint64_t type = 0;
        uint32_t w[4] = {0, 0, 0, 0};
        if (inst && ReadAt(inst, &type, 8) && ReadAt(inst + 8, w, 16)) Log("balls:   %u: type %016llx, entity %u, unit %08x, net %u, flags %x", i, (unsigned long long)type, w[0], w[1], w[2], w[3]);
    }
    char set[900] = "";
    int n = 0, all = 0;
    for (int i = 0; i < NSTRAT; i++)
    {
        uintptr_t row = StratRow(kStrats[i].type);
        uint32_t f = 0;
        if (g_stGroup[i] == G_NONE || !row || !ReadAt(row + 0x78, &f, 4)) continue;
        all++;
        if (f & 4) { n++; if (strlen(set) < 840) snprintf(set + strlen(set), sizeof set - strlen(set), " %d", kStrats[i].type); }
    }
    Log("balls: %d of her %d stratagems have row +0x78 bit 2:%s", n, all, set);
}
/* The same look kept up once a second in a mission, read only: a ball's entity type is logged the first time one is
 * seen (a player has to hold or throw a stratagem for one to exist: the Game Bridge's keys did not open the stratagem
 * menu, 0.9.2's run), for the real-ball work to come. */
static void BallsWatch(void)
{
    static double next;
    static uint64_t known[4];
    if (g_now < next) return;
    next = g_now + 1;
    uintptr_t sys = Pointer(game + 0x3326D98), list = sys ? Pointer(sys + 0x48) : 0;
    uint32_t count = 0;
    if (!list || !ReadAt(sys + 0x20, &count, 4) || !count || count > 256) return;
    for (uint32_t i = 0; i < count && i < 16; i++)
    {
        uintptr_t inst = Pointer(list + i * 8);
        uint64_t type = 0;
        uint32_t w[4] = {0, 0, 0, 0};
        int k = 0;
        if (!inst || !ReadAt(inst, &type, 8) || !type || !ReadAt(inst + 8, w, 16)) continue;
        while (k < 4 && known[k] && known[k] != type) k++;
        if (k == 4 || known[k] == type) continue;
        known[k] = type;
        Log("balls: a stratagem ball's entity type: %016llx (entity %u, unit %08x, flags %x)", (unsigned long long)type, w[0], w[1], w[3]);
    }
}
static void OnPlayerDown(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i]) == e->peer) return;
    for (int i = 0; i < 8; i++) if (!atomic_load(&g_downPeer[i])) { g_downAt[i] = g_now; atomic_store(&g_downPeer[i], e->peer ? e->peer : 1); return; }
}
static void OnPlayerSpawn(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i]) == (e->peer ? e->peer : 1)) atomic_store(&g_downPeer[i], 0);
    atomic_store(&g_cameBack, 1);
}
/* Where her last pods came down: the next one keeps 6 m from them for 3 minutes (0.7.0's first run put a sentry on the
 * support weapon's pod). */
static struct { float p[3]; double until; } g_spots[8];
static unsigned g_spotNext;
static void SpotKeep(const float at[3]) { memcpy(g_spots[g_spotNext % 8].p, at, 12); g_spots[g_spotNext++ % 8].until = g_now + 180; }
static void StratReset(void)   /* a new mission, or she has just arrived */
{
    for (int i = 0; i < SLOTS + 2; i++) g_slot[i].type = -1;
    g_offLock = g_defLock = g_supLock = 0;
    g_lastResupply = g_now;
    atomic_store(&g_cameBack, 0);
    memset(g_spots, 0, sizeof g_spots);
}
/* A spot `reach` m from `from` towards (or, away < 0, away from) `to`, moved out until it is 6 m clear of every Helldiver
 * and of her: a pod lands on what stands there. */
static void SpotNear(const float from[3], const float to[3], float reach, float out[3])
{
    float dx = to[0] - from[0], dy = to[1] - from[1], n = sqrtf(dx * dx + dy * dy);
    if (n < 0.5f) { dx = 1; dy = 0; n = 1; }
    for (int tries = 0; tries < 6; tries++, reach += 3)
    {
        int clear = 1;
        out[0] = from[0] + dx / n * reach; out[1] = from[1] + dy / n * reach; out[2] = from[2];
        for (int i = 0; i < 8 && clear; i++) if (g_divers[i].hp > 0 && Dist2(out, g_divers[i].pos) < 36) clear = 0;
        for (int i = 0; i < 8 && clear; i++) if (g_now < g_spots[i].until && Dist2(out, g_spots[i].p) < 36) clear = 0;
        if (clear && Dist2(out, g_shePos) >= 16) return;
    }
}
/* Whether she has a clear line from her head to a place (1.2 m above it): the kits' wall ray, which leaves and bodies
 * do not stop. Without the raycast everything counts as seen. */
static int SheSees(const float to[3])
{
    uint32_t id = 0, she = atomic_load(&g_she);
    float from[3] = {g_shePos[0], g_shePos[1], g_shePos[2] + 1.6f}, dir[3] = {to[0] - from[0], to[1] - from[1], to[2] + 1.2f - from[2]};
    float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!g_raycast || !WorldId(&id) || len < 2) return 1;
    for (int k = 0; k < 3; k++) dir[k] /= len;
    float wall = FirstWall(id, from, dir, len - 1.5f, she ? UnitOf(she) : 0, 0, 0, NULL);
    /* a Helldiver in the way is no wall (0.8.0's run: the one she follows stood 4.8 m along the line): looked past once */
    if (wall <= len - 1.5f && g_lastWallUnit)
        for (int i = 0; i < 8; i++)
        {
            uint32_t e = atomic_load(&g_divers[i].e);
            if (e && UnitOf(e) == g_lastWallUnit) { wall = FirstWall(id, from, dir, len - 1.5f, she ? UnitOf(she) : 0, 0, g_lastWallUnit, NULL); break; }
        }
    static double saidAt;
    if (wall <= len - 1.5f && g_now >= saidAt) { saidAt = g_now + 5; Log("sight: a wall %.1f m along the %.1f m to %.0f %.0f %.0f (filter %08x, unit %08x)", (double)wall, (double)len, (double)to[0], (double)to[1], (double)to[2], g_lastWallFilter, g_lastWallUnit); }
    return wall > len - 1.5f;
}
/* Once a second while she is out, on the machine that walks her. lead: the Helldiver she follows (g_divers index), -1 none. */
static void StratFrame(int lead)
{
    if (g_now < g_stratAt) return;
    g_stratAt = g_now + 1;
    if (!atomic_load(&g_stKnown)) { StratLearn(); if (!atomic_load(&g_stKnown)) return; }
    if (atomic_exchange(&g_loadoutDirty, 0)) LoadoutWrite();
    for (int i = 0; i < SLOTS + 2; i++)
    {
        int want = i < SLOTS ? (Owned(StratIndex(atomic_load(&g_pick[i]))) ? atomic_load(&g_pick[i]) : 0) : i == SLOT_RESUPPLY ? (atomic_load(&g_optResupply) ? (int)HF_STRATAGEM_RESUPPLY : 0) : (atomic_load(&g_optReinforce) ? (int)HF_STRATAGEM_REINFORCEMENT_BEACON : 0);
        if (g_slot[i].type != want) SlotSet(i, want);
    }
    static float fp[256][3];
    static int32_t fh[256];
    static uint8_t seen[256];   /* this look: 0 not asked, 1 she sees it, 2 something is in the way */
    memset(seen, 0, sizeof seen);
    int nf = 0, near_ = 0, combat = 0;
    float mid[3] = {0, 0, 0};
    const float* leadPos = lead >= 0 ? g_divers[lead].pos : g_shePos;
    for (int i = 0; i < FOES && nf < 256; i++)
    {
        uint32_t e = g_foe[i], life = 1;
        int32_t hp = 0;
        float p[3];
        if (!e) continue;
        if (!HealthOf(e, &hp, &life) || hp <= 0 || life != 0) continue;
        if (!EntityPos(e, p) || Dist2(p, leadPos) > 90.0f * 90.0f) continue;
        memcpy(fp[nf], p, 12);
        fh[nf++] = hp;
        if (Dist2(p, leadPos) < 50.0f * 50.0f) { near_++; mid[0] += p[0]; mid[1] += p[1]; mid[2] += p[2]; }
        if (Dist2(p, leadPos) < 45.0f * 45.0f || Dist2(p, g_shePos) < 45.0f * 45.0f) combat = 1;
    }
    if (near_) { mid[0] /= near_; mid[1] /= near_; mid[2] /= near_; }
    int back = atomic_exchange(&g_cameBack, 0), someoneDown = 0;
    double longest = 0;
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i])) { someoneDown = 1; if (g_now - g_downAt[i] > longest) longest = g_now - g_downAt[i]; }
    /* this machine's own Helldiver, seen dead here (a mission the Game Bridge started sent no "player down") */
    static double meDownAt;
    uint32_t me_ = atomic_load(&g_avatar), life_ = 0;
    int32_t hp_ = 0;
    if (me_ && HealthOf(me_, &hp_, &life_) && (hp_ <= 0 || life_ != 0))
    {
        if (!meDownAt) meDownAt = g_now;
        someoneDown = 1;
        if (g_now - meDownAt > longest) longest = g_now - meDownAt;
    }
    else meDownAt = 0;
    if (back) for (int i = 0; i < SLOTS + 2; i++) if (g_slot[i].group == G_SUP) g_slot[i].want = 1;
    if (g_now - g_lastResupply >= s_resupplyEvery && !combat) g_slot[SLOT_RESUPPLY].want = 1;
    for (int i = 0; i < SLOTS + 2; i++)
    {
        Slot* s = &g_slot[i];
        float at[3];
        char why[96];
        if (s->type <= 0) { atomic_store(&g_slotWait[i], -1); continue; }
        /* a beacon of hers the game has not answered for: taken (its activation was heard), or refused there */
        if (s->pendUntil > 0)
        {
            /* a thrown ball can stick far from its mark (27 Dec: 24 m off, down a cliff; the call "without one" then came on top of it): any beacon of its type since the throw is hers */
            int thrown = s->pendUntil - s->pendSince > 5;
            int took = atomic_load(&g_seenType) == s->type && g_seenWhen >= s->pendSince - 0.1 && (thrown || Dist2(g_seenAt, s->pendAt) < 400);
            if (took && thrown && Dist2(g_seenAt, s->pendAt) > 64)
            {
                if (s->group == G_OFF) TrustZone(g_seenAt, s->barrage ? 60.0f : s->eagle ? 35.0f : 25.0f, s->barrage ? 90 : 40, 0);
                else if (s->group == G_DEF) TrustZone(g_seenAt, 10, 24, 1);
                Log("stratagem: %s's ball stuck %.0f m from its mark", StratName(s->type), (double)sqrtf(Dist2(g_seenAt, s->pendAt)));
            }
            if (took) s->pendUntil = 0;
            else if (g_now >= s->pendUntil)
            {
                s->pendUntil = 0;
                if (!s->eagle && BareCall(s->type, s->pendAt)) Log("stratagem: %s's beacon did not take at %.0f %.0f %.0f: called there without one", StratName(s->type), (double)s->pendAt[0], (double)s->pendAt[1], (double)s->pendAt[2]);
                else { Log("stratagem: %s cannot be called at %.0f %.0f %.0f: she tries again in 10 s", StratName(s->type), (double)s->pendAt[0], (double)s->pendAt[1], (double)s->pendAt[2]); s->readyAt = g_now + 10; if (s->uses >= 0 && s->uses < s->usesMax) s->uses++; }
            }
        }
        if (s->uses == 0) { atomic_store(&g_slotWait[i], -3); continue; }
        if (!SlotLoad(s)) { atomic_store(&g_slotWait[i], s->blocked ? -4 : -2); continue; }
        atomic_store(&g_slotWait[i], g_now >= s->readyAt ? 0 : (int)(s->readyAt - g_now) + 1);
        if (g_now < s->readyAt) continue;
        if (i == SLOT_REINFORCE)
        {
            if (!someoneDown || longest < s_reinforceAfter) continue;
            SpotNear(g_shePos, leadPos, 7, at);
            snprintf(why, sizeof why, "a Helldiver has been down for %.0f s", longest);
            if (StratCall(s, at, why)) s->readyAt = g_now + 20;   /* asked again while someone is still down */
            continue;
        }
        if (s->group == G_OFF)
        {
            float R = s->barrage ? 25 : 12, safe = s->barrage ? 70 : s->eagle ? 32 : 24, best = 0;
            int bi = -1, bn = 0;
            if (!combat || g_now < g_offLock) continue;
            for (int a = 0; a < nf; a++)
            {
                int n = 0, clear = Dist2(fp[a], g_shePos) >= safe * safe && Dist2(fp[a], g_shePos) <= 75.0f * 75.0f && seen[a] != 2;
                float score = 0;
                for (int d = 0; d < 8 && clear; d++) if (g_divers[d].hp > 0 && Dist2(fp[a], g_divers[d].pos) < safe * safe) clear = 0;
                if (!clear) continue;
                for (int b = 0; b < nf; b++) if (Dist2(fp[a], fp[b]) <= R * R) { n++; score += 1 + (fh[b] > 3000 ? 3000 : fh[b]) / 600.0f; }
                if (score <= best) continue;
                /* she has to see the place, as a player throwing a beacon does: asked once a look for each enemy, and only for
                 * one that would be the best yet */
                if (!seen[a]) seen[a] = SheSees(fp[a]) ? 1 : 2;
                if (seen[a] == 1) { best = score; bi = a; bn = n; }
            }
            if (bi < 0 || best < 4) continue;
            snprintf(why, sizeof why, "%d enemies there, in her sight", bn);
            if (StratCall(s, fp[bi], why)) g_offLock = g_now + 8;
            continue;
        }
        if (s->group == G_DEF)
        {
            if (near_ < 3 || g_now < g_defLock) continue;
            SpotNear(g_shePos, mid, s->out ? s->out : 7, at);
            snprintf(why, sizeof why, "%d enemies within 50 m", near_);
            if (StratCall(s, at, why)) { g_defLock = g_now + 5; SpotKeep(at); }
            continue;
        }
        if (s->group == G_SUP)
        {
            float away[3] = {leadPos[0] * 2 - mid[0], leadPos[1] * 2 - mid[1], leadPos[2]};
            /* not while the Helldiver she follows is in the air (0.7.0's run: a Resupply called 900 m up, at a Helldiver still in the pod) */
            if (!s->want || g_now < g_supLock || lead < 0 || fabsf(leadPos[2] - g_shePos[2]) > 12) continue;
            SpotNear(leadPos, near_ ? away : g_shePos, 7, at);
            if (StratCall(s, at, i == SLOT_RESUPPLY ? "a Resupply for the squad" : "equipment for the Helldiver she follows"))
            {
                s->want = 0;
                g_supLock = g_now + 3;
                SpotKeep(at);
                if (i == SLOT_RESUPPLY) g_lastResupply = g_now;
            }
        }
    }
}

#include "icons.h"

/* ---- her screen (the host's render thread: it reads and sets the atomics above, and never calls the game) ---------- */
#define C_PANEL HF_RGBA(14, 16, 26, 238)
#define C_GOLD HF_RGBA(255, 214, 120, 255)
#define C_TEXT HF_RGBA(236, 236, 240, 255)
#define C_DIM HF_RGBA(150, 152, 165, 255)
#define C_ROW HF_RGBA(34, 37, 54, 255)
#define C_HOT HF_RGBA(70, 62, 40, 255)
static int g_screen, g_menuSel;
static float g_menuScroll;
static char g_menuFind[32];
static HfImage* g_iconImg[NSTRAT];
static int In(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
static int SlotOf(int type) { for (int s = 0; s < SLOTS; s++) if (atomic_load(&g_pick[s]) == type) return s; return -1; }
static int Matches(const char* name, const char* find)
{
    size_t n = strlen(find);
    if (!n) return 1;
    for (; *name; name++)
    {
        size_t k = 0;
        while (k < n && name[k] && (name[k] | 32) == (find[k] | 32)) k++;
        if (k == n) return 1;
    }
    return 0;
}
/* A stratagem's icon in a square box: the game's own (icons.h), or its first letters on a plate when there is none. */
static void IconAt(const HfDraw* d, int i, float x, float y, float size, HfColour tint)
{
    if (i >= 0 && !g_iconImg[i] && atomic_load(&g_iconReady[i]) && g_iconPx[i]) g_iconImg[i] = d->image_create(ICON, ICON, g_iconPx[i]);
    d->rect(x, y, x + size, y + size, HF_RGBA(43, 43, 43, 255), 0, 0);
    if (i >= 0 && g_iconImg[i]) { HfRect box = {x, y, x + size, y + size}; d->image(g_iconImg[i], &box, NULL, tint); return; }
    char two[3] = {0, 0, 0};
    const char* n = i >= 0 ? kStrats[i].name : "";
    const char* sp = strrchr(n, ' ');
    two[0] = n[0]; two[1] = sp && sp[1] ? sp[1] : 0;
    d->text(x + size / 2, y + size / 2, two, size * 0.36f, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_DIM);
}
/* A name on up to two centred lines no wider than w, broken at a space. */
static void NameAt(const HfDraw* d, const char* name, float cx, float y, float w, float size, HfColour colour)
{
    char a[64], b[64];
    snprintf(a, sizeof a, "%s", name);
    b[0] = 0;
    if (d->text_width(a, size, HF_FACE_BODY) > w)
    {
        size_t cut = 0;
        for (size_t k = 0; a[k]; k++)
            if (a[k] == ' ') { char keep = a[k]; a[k] = 0; if (d->text_width(a, size, HF_FACE_BODY) <= w) cut = k; a[k] = keep; }
        if (cut) { snprintf(b, sizeof b, "%s", a + cut + 1); a[cut] = 0; }
    }
    d->text(cx, y, a, size, HF_FACE_BODY, HF_ALIGN_CENTRE, colour);
    if (b[0]) d->text(cx, y + size + 3, b, size, HF_FACE_BODY, HF_ALIGN_CENTRE, colour);
}
static int g_menuTab, g_menuArm = -1;
/* The game's own menu manners (0.17.0; Yui: "use the HD2 conventions for the menu, like sfx for the menu, hold to buy"):
 * a thing is bought by holding the mouse on it while its bar fills, and the screen ticks, clicks and refuses with the
 * game's interface sounds, posted as the loadout screen posts its own (PlayLoadoutSound, on the game thread).
 * 0.18.0: the keys. Six are the ones another mod's interface plays through the same call, under these names
 * (PSSprogression's ship_support.lua on Yui's PC: only the numbers and what it calls them were taken).
 * 0.19.0 (Yui: "the hold to buy has the initiation sound but not the sound while being held"): 0.18.0's two hold keys
 * were another page's. The warbond's hold button is its own widget (Yui's private dump, numbers only; set up at
 * game.dll+0x1948D20, played at +0x19498D0): it fills over 1.0 s and has four sounds, one as the fill begins (the
 * sound that runs with the fill), one as it drains on an early release, one as it completes, one for the mouse
 * coming onto it. The hold here is 1.0 s now, to run with that sound. Not heard here. */
#define SFX_TICK 0x39425A55u     /* navigate: the selection moving */
#define SFX_CLICK 0xA0909CEEu    /* select */
#define SFX_TAB 0x8F848B56u      /* forward */
#define SFX_OPEN 0x783C31F7u
#define SFX_CLOSE 0xE2D2C6ABu
#define SFX_BOUGHT 0xDD274583u   /* equip */
#define SFX_HOLD 0x194634A1u     /* the hold button filling */
#define SFX_HOLD_OFF 0x4005AD84u /* ... let go early: draining */
#define SFX_HELD 0xA1AF099Eu     /* ... full */
#define SFX_HOLD_HOT 0x7FF78C70u /* the mouse coming onto a hold button */
#define SFX_REFUSE 0xE13D26B0u   /* a menu's choice that is not to be had (0.17.0's reading, unheard) */
static atomic_uint g_sfxAsk;
static void Sfx(uint32_t key) { atomic_store(&g_sfxAsk, key); }
static void SfxFrame(void)   /* game thread */
{
    uint32_t key = atomic_exchange(&g_sfxAsk, 0);
    if (g_boughtNow) { g_boughtNow = 0; key = SFX_BOUGHT; }
    HfFn_PlayLoadoutSound play = key && s_menuSounds > 0.5f ? hf_fn_PlayLoadoutSound(self) : NULL;
    if (play) play(NULL, key);
}
static int g_hotLast = -1, g_menuOpen;
static unsigned g_hotFrame, g_menuFrame;
static void HotMark(int id) { if (id != g_hotLast) { g_hotLast = id; Sfx(SFX_TICK); } g_hotFrame = g_menuFrame; }
static int g_holdItem = -1, g_holdDone;
static uint64_t g_holdSince;
/* Held on a thing to buy: 0..1 of the hold, asking for the purchase when it is full */
static float Hold(const HfInput* in, int item, int hot)
{
    if (!hot || !(in->down & HF_MOUSE_LEFT)) { if (g_holdItem == item) { if (!g_holdDone) Sfx(SFX_HOLD_OFF); g_holdItem = -1; g_holdDone = 0; } return 0; }
    if (g_holdItem != item)
    {
        if (!(in->pressed & HF_MOUSE_LEFT)) return 0;
        g_holdItem = item;
        g_holdSince = GetTickCount64();
        g_holdDone = 0;
        Sfx(SFX_HOLD);
    }
    if (g_holdDone) return 1;
    float p = (float)(GetTickCount64() - g_holdSince) / 1000.0f;
    if (p < 1) return p;
    g_holdDone = 1;
    atomic_store(&g_buyAsk, item + 1);
    Sfx(SFX_HELD);
    return 1;
}
/* 13000 -> "13,000" */
static const char* Thousands(long long v, char out[24])
{
    if (v >= 1000) snprintf(out, 24, "%lld,%03lld", v / 1000, v % 1000);
    else snprintf(out, 24, "%lld", v);
    return out;
}
/* A price as the game shows one: each currency's own icon and its number. Returns the width; with draw 0 it only measures. */
static HfImage* g_curImg[CUR_N];
static int g_costZero;   /* the screen's thread only: a 0 is drawn too (the balances) */
static float CostAt(const HfDraw* d, float x, float cy, const int p[CUR_N], float size, HfColour colour, int draw)
{
    static const char* const brief[CUR_N] = {"REQ", "COMMON", "RARE", "SUPER", "MEDALS"};
    float at = x, icon = size * 1.25f;
    char num[24], text[40];
    for (int k = 0; k < CUR_N; k++)
    {
        if (p[k] < 0 || (!p[k] && !g_costZero)) continue;
        if (at > x) at += size * (g_costZero ? 1.4f : 0.7f);
        if (!g_curImg[k] && atomic_load(&g_curReady[k])) g_curImg[k] = d->image_create(ICON, ICON, g_curPx[k]);
        if (g_curImg[k])
        {
            if (draw) { HfRect box = {at, cy - icon / 2, at + icon, cy + icon / 2}; d->image(g_curImg[k], &box, NULL, HF_RGBA(255, 255, 255, 255)); }
            at += icon + size * 0.3f;
            snprintf(text, sizeof text, "%s", Thousands(p[k], num));
        }
        else snprintf(text, sizeof text, "%s %s", Thousands(p[k], num), brief[k]);   /* no icon: its name */
        if (draw) d->text(at, cy, text, size, HF_FACE_TITLE, HF_ALIGN_LEFT, colour);
        at += d->text_width(text, size, HF_FACE_TITLE);
    }
    return at - x;
}
static void LeftOf(int item, int p[CUR_N]) { for (int k = 0; k < CUR_N; k++) p[k] = Left(item, k); }
/* Her numbers at a set of levels, as UpApply makes them. */
static void NumbersAt(int promo, float trust, float* health, float* dart, float* armor)
{
    *health = i_health * kHp[promo] / kHp[3];
    *dart = i_stim * (kAtk[promo] + 80.0f * trust) / kAtk[3];
    *armor = (kDef[promo] + 20.0f * trust) * i_armor / 100;
}
#include "skill_icons.h"
static HfImage* g_skillImg[3];
/* one of her three skill icons (0 Creed, 1 Auto Protect, 2 Creed Field), dimmed while the skill is shut */
static void SkillIcon(const HfDraw* d, int k, float x, float y, float size, int shut)
{
    HfRect box = {x, y, x + size, y + size};
    if (!g_skillImg[k]) g_skillImg[k] = d->image_create(SKILL_ICON, SKILL_ICON, kSkillIcon[k]);
    if (g_skillImg[k]) d->image(g_skillImg[k], &box, NULL, shut ? HF_RGBA(255, 255, 255, 90) : HF_RGBA(255, 255, 255, 255));
}
static void UpgradesPage(const HfDraw* d, const HfInput* in, int click, float x0, float x1, float y0, float y1)
{
    char line[200];
    int lv[UP_N];
    for (int k = 0; k < UP_N; k++) lv[k] = atomic_load(&g_upLevel[k]);
    float hp, dart, armor, cx0 = x0 + 36, cx1 = x0 + 36 + 470, cy = y0 + 96;
    int kills = atomic_load(&g_trustShown);
    float trust = !UpOn() || kills >= TRUST_KILLS ? 1 : (float)kills / TRUST_KILLS;
    NumbersAt(lv[UP_PROMO], trust, &hp, &dart, &armor);
    /* her sheet */
    d->rect(cx0, cy, cx1, y1 - 100, C_ROW, HF_RGBA(80, 84, 104, 255), 1);
    d->text(cx0 + 22, cy + 34, "SHINING", 26, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
    snprintf(line, sizeof line, "%s  |  trust %.1f%%", kPromoName[lv[UP_PROMO]], (double)trust * 100);
    d->text(cx1 - 22, cy + 36, line, 18, HF_FACE_TITLE, HF_ALIGN_RIGHT, C_TEXT);
    const char* names[7] = {"Health", "A dart heals", "Armour rating", "Creed", "Auto Protect", "Creed Field", "Her stratagems"};
    char vals[7][64];
    int owned = 0, all = 0;
    for (int i = 0; i < NSTRAT; i++) if (g_stGroup[i] != G_NONE) { all++; owned += g_own[i] != 0; }
    snprintf(vals[0], 64, "%.0f", (double)hp);
    snprintf(vals[1], 64, "%.0f health", (double)dart);
    snprintf(vals[2], 64, "%.0f", (double)armor);
    snprintf(vals[3], 64, "+%.0f%% healing", (double)(i_creed * kCreedM[lv[UP_CREED]] * 100));
    if (lv[UP_PROMO] >= 2) snprintf(vals[4], 64, "a %.0f damage barrier", (double)(i_pool * kPoolM[lv[UP_PROTECT]])); else snprintf(vals[4], 64, "opens at Elite 1");
    if (lv[UP_PROMO] >= 3) snprintf(vals[5], 64, "+%.0f%% healing, +%.0f armour", (double)(i_fieldBonus * kFieldBonusM[lv[UP_FIELD]] * 100), (double)(i_fieldArmor * kFieldArmorM[lv[UP_FIELD]])); else snprintf(vals[5], 64, "opens at Elite 2");
    snprintf(vals[6], 64, "%d of %d", UpOn() ? owned : all, all);
    for (int r = 0; r < 7; r++)
    {
        float ry = cy + 86 + r * 46;
        int shut = (r == 4 && lv[UP_PROMO] < 2) || (r == 5 && lv[UP_PROMO] < 3);
        if (r >= 3 && r <= 5) SkillIcon(d, r - 3, cx0 + 22, ry - 16, 30, shut);
        d->text(cx0 + 22 + (r >= 3 && r <= 5 ? 40 : 0), ry, names[r], 18, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        d->text(cx1 - 22, ry, vals[r], 18, HF_FACE_TITLE, HF_ALIGN_RIGHT, shut ? C_DIM : C_TEXT);
        d->rect(cx0 + 22, ry + 22, cx1 - 22, ry + 23, HF_RGBA(60, 64, 84, 255), 0, 0);
    }
    d->text(cx0 + 22, y1 - 150, "Her numbers follow her Arknights sheet: HP, ATK and DEF", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    d->text(cx0 + 22, y1 - 130, "by promotion, her skills as they open and master.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    /* the five things to buy */
    float rx0 = cx1 + 20, rx1 = x1 - 36, rh = (y1 - 100 - cy - 4 * 12) / 5;
    for (int k = 0; k < UP_N; k++)
    {
        float ry = cy + k * (rh + 12);
        int cost[CUR_N], max = lv[k] >= kUpMax[k], armed = g_menuArm == k, hot, free = 1;
        const char* barred = Barred(k);
        LeftOf(k, cost);
        for (int c = 0; c < CUR_N; c++) free &= !cost[c];
        d->rect(rx0, ry, rx1, ry + rh, C_ROW, HF_RGBA(80, 84, 104, 255), 1);
        if (k >= UP_CREED) SkillIcon(d, k - UP_CREED, rx0 + 18, ry + 10, 40, (k == UP_PROTECT && lv[UP_PROMO] < 2) || (k == UP_FIELD && lv[UP_PROMO] < 3));
        d->text(rx0 + 22 + (k >= UP_CREED ? 48 : 0), ry + 30, kUpName[k], 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        if (k == UP_TRUST)
        {
            /* earned, not bought: a bar of her kills */
            char n1[24];
            float bx = rx0 + 300, bw = 420;
            d->rect(bx, ry + 22, bx + bw, ry + 38, HF_RGBA(26, 28, 40, 255), C_GOLD, 1);
            if (trust > 0) d->rect(bx, ry + 22, bx + bw * trust, ry + 38, C_GOLD, 0, 0);
            if (!UpOn()) snprintf(line, sizeof line, "FULL");
            else snprintf(line, sizeof line, "%s / 1,000 KILLS", Thousands(kills > TRUST_KILLS ? TRUST_KILLS : kills, n1));
            d->text(rx1 - 22, ry + 30, line, 17, HF_FACE_TITLE, HF_ALIGN_RIGHT, C_GOLD);
        }
        else for (int pip = 0; pip < kUpMax[k]; pip++) d->rect(rx0 + 300 + pip * 30, ry + 20, rx0 + 322 + pip * 30, ry + 40, pip < lv[k] ? C_GOLD : HF_RGBA(26, 28, 40, 255), C_GOLD, 1);
        /* what the next level gives */
        if (max && k != UP_TRUST) snprintf(line, sizeof line, "At its highest.");
        else if (k == UP_PROMO)
        {
            float h2, d2, a2;
            NumbersAt(lv[k] + 1, trust, &h2, &d2, &a2);
            snprintf(line, sizeof line, "To %s: health %.0f > %.0f, a dart %.0f > %.0f, armour %.0f > %.0f%s", kPromoName[lv[k] + 1], (double)hp, (double)h2, (double)dart, (double)d2, (double)armor, (double)a2,
                     lv[k] + 1 == 2 ? "; opens Auto Protect" : lv[k] + 1 == 3 ? "; opens Creed Field" : "");
        }
        else if (k == UP_TRUST)
        {
            float h2, d2, a2;
            NumbersAt(lv[UP_PROMO], 1, &h2, &d2, &a2);
            snprintf(line, sizeof line, "Her kills earn it: +%.0f of 80 ATK, +%.0f of 20 DEF. At 1,000: a dart %.0f, armour %.0f", (double)(80 * trust), (double)(20 * trust), (double)d2, (double)a2);
        }
        else if (k == UP_CREED) snprintf(line, sizeof line, "Creed's healing: +%.0f%% > +%.0f%%", (double)(i_creed * kCreedM[lv[k]] * 100), (double)(i_creed * kCreedM[lv[k] + 1] * 100));
        else if (k == UP_PROTECT) snprintf(line, sizeof line, "The barrier takes %.0f > %.0f damage", (double)(i_pool * kPoolM[lv[k]]), (double)(i_pool * kPoolM[lv[k] + 1]));
        else snprintf(line, sizeof line, "Creed Field: +%.0f%% > +%.0f%% healing, +%.0f > +%.0f armour", (double)(i_fieldBonus * kFieldBonusM[lv[k]] * 100), (double)(i_fieldBonus * kFieldBonusM[lv[k] + 1] * 100),
                      (double)(i_fieldArmor * kFieldArmorM[lv[k]]), (double)(i_fieldArmor * kFieldArmorM[lv[k] + 1]));
        d->text(rx0 + 22, ry + rh - 30, line, 17, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
        /* its price and its button */
        float bx0 = rx1 - 330, by0 = ry + rh / 2 - 26;
        hot = !barred && In(in, bx0, by0, rx1 - 22, by0 + 52);
        if (k == UP_TRUST || !UpOn()) continue;   /* nothing to buy with upgrades = 0 */
        if (barred) { d->text(rx1 - 22, ry + 30, barred, 17, HF_FACE_BODY, HF_ALIGN_RIGHT, C_DIM); if (In(in, bx0, by0, rx1 - 22, by0 + 52) && click) Sfx(SFX_REFUSE); continue; }
        if (hot) HotMark(k);
        float held = Hold(in, k, hot);
        (void)armed;
        d->rect(bx0, by0, rx1 - 22, by0 + 52, hot ? C_HOT : HF_RGBA(26, 28, 40, 255), C_GOLD, 2);
        if (held > 0) d->rect(bx0 + 2, by0 + 2, bx0 + 2 + (rx1 - 22 - bx0 - 4) * held, by0 + 50, HF_RGBA(255, 200, 60, 110), 0, 0);
        if (free) d->text((bx0 + rx1 - 22) / 2, by0 + 20, "FREE", 16, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_GOLD);
        else { float w = CostAt(d, 0, 0, cost, 16, C_GOLD, 0); CostAt(d, (bx0 + rx1 - 22) / 2 - w / 2, by0 + 20, cost, 16, C_GOLD, 1); }
        d->text((bx0 + rx1 - 22) / 2, by0 + 40, "HOLD TO BUY", 11, HF_FACE_TITLE, HF_ALIGN_CENTRE, hot ? C_TEXT : C_DIM);
    }
}
/* On a tile that is premium and not the player's, where its price would stand */
static void PremTag(const HfDraw* d, float tx, float y, int hot)
{
    HfColour c = hot ? C_GOLD : C_DIM;
    d->rect(tx + 6, y + 6, tx + 76, y + 26, HF_RGBA(20, 20, 24, 235), c, 1);
    d->text(tx + 41, y + 16, "PREMIUM", 12, HF_FACE_TITLE, HF_ALIGN_CENTRE, c);
}
/* The LOADOUT page (0.34.0): three slots, primary, support weapon and backpack, and what fits the one picked, as the
 * stratagems' page shows hers. Support weapons and backpacks have their stratagem's icon; a primary has its name. */
static int g_loSlot;
static float g_loScroll;
static void LoadoutPage(const HfDraw* d, const HfInput* in, int click, int rclick, float x0, float x1, float y0, float y1)
{
    static const char* const heads[3] = {"PRIMARY", "SUPPORT WEAPON", "BACKPACK"};
    static const char* const own[3] = {"Her own SMG", "None", "Her medic's pack"};
    static const char* const notes[3] = {"what she fights with; her stim pistol stays", "she takes it in hand against medium and heavy enemies, and reloads it herself",
                                         "a shield for her, boxes for the squad, or a drone"};
    const HfColour line = HF_RGBA(80, 84, 104, 255), ink = HF_RGBA(20, 20, 24, 255);
    const int fixed = g_inMission;
    float sw = (x1 - x0 - 72 - 2 * 16) / 3;
    int pickAt[3] = {PrimIndex(atomic_load(&g_loGun)), SupIndex(atomic_load(&g_loSup)), PackIndex(atomic_load(&g_loPack))};
    for (int s = 0; s < 3; s++)
    {
        float sx = x0 + 36 + s * (sw + 16), sy = y0 + 88;
        int hot = In(in, sx, sy, sx + sw, sy + 92), at = pickAt[s], strat = at < 0 || !s ? -1 : StratIndex(s == 1 ? kSupport[at].type : kPack[at].type);
        int hers = at < 0 || (s ? Owned(strat) : GunOwned(at));
        if (hot) HotMark(960 + s);
        if (hot && click) { if (g_loSlot != s) g_loScroll = 0; g_loSlot = s; Sfx(SFX_CLICK); }
        if (hot && rclick && !fixed) atomic_store(!s ? &g_loGun : s == 1 ? &g_loSup : &g_loPack, s ? 0 : -1);
        d->rect(sx, sy, sx + sw, sy + 92, hot ? C_HOT : C_ROW, s == g_loSlot ? C_GOLD : line, s == g_loSlot ? 3 : 1);
        if (strat >= 0) IconAt(d, strat, sx + 10, sy + 10, 72, HF_RGBA(255, 255, 255, 255));
        else
        {
            d->rect(sx + 10, sy + 10, sx + 82, sy + 82, HF_RGBA(26, 28, 40, 255), line, 1);
            d->text(sx + 46, sy + 46, at >= 0 ? kPrimary[at].model : "-", at >= 0 ? 13 : 30, HF_FACE_TITLE, HF_ALIGN_CENTRE, at >= 0 ? C_GOLD : C_DIM);
        }
        d->clip_push(sx + 8, sy, sx + sw - 8, sy + 92);
        d->text(sx + 94, sy + 20, heads[s], 14, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        d->text(sx + 94, sy + 45, at < 0 ? own[s] : strat >= 0 ? kStrats[strat].name : kPrimary[at].name, 20, HF_FACE_TITLE, HF_ALIGN_LEFT, at >= 0 ? C_TEXT : C_DIM);
        d->text(sx + 94, sy + 72, hers ? "" : PremShut(s ? ITEM_STRAT + strat : ITEM_GUN + at) ? "premium, not yours: she drops without it" : "not bought yet: she drops without it", 16, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        d->clip_pop();
    }
    const int s = g_loSlot, count = !s ? PRIMS : s == 1 ? SUPS : PACKS;
    float gx0 = x0 + 36, gx1 = x1 - 36 - 12, gy0 = y0 + 200, gy1 = y1 - 50, tw = 150, th = 124;
    int cols = (int)((gx1 - gx0) / tw), col = 0, shown = 0;
    float gap = cols > 1 ? ((gx1 - gx0) - cols * tw) / (cols - 1) : 0, y = gy0 - g_loScroll;
    d->clip_push(gx0 - 4, gy0, gx1 + 16, gy1);
    float w = d->text(gx0, y + 22, heads[s], 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
    d->text(gx0 + w + 16, y + 23, notes[s], 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    y += 46;
    for (int k = -1; k < count; k++)
    {
        int strat = k < 0 || !s ? -1 : StratIndex(s == 1 ? kSupport[k].type : kPack[k].type);
        const char* name = k < 0 ? own[s] : strat >= 0 ? kStrats[strat].name : !s ? kPrimary[k].name : "?";
        if (k < 0 ? g_menuFind[0] != 0 : !Matches(name, g_menuFind) && !(!s && Matches(kPrimary[k].model, g_menuFind))) continue;
        int item = !s ? ITEM_GUN + k : ITEM_STRAT + strat, locked = k >= 0 && !(!s ? GunOwned(k) : Owned(strat)), on = k == pickAt[s];
        float tx = gx0 + col * (tw + gap);
        int hot = In(in, tx, y, tx + tw, y + th - 8) && In(in, gx0, gy0, gx1, gy1);
        if (hot) HotMark(k < 0 ? 970 + s : item);
        int premium = locked && PremShut(item);     /* the player does not own it: nothing to buy here */
        float held = locked && !premium ? Hold(in, item, hot) : 0;
        if (hot && click && (premium || (!locked && fixed))) Sfx(SFX_REFUSE);
        else if (hot && click && !locked)
        {
            Sfx(SFX_CLICK);
            if (!s) atomic_store(&g_loGun, k < 0 ? -1 : kPrimary[k].gun);
            else atomic_store(s == 1 ? &g_loSup : &g_loPack, k < 0 ? 0 : s == 1 ? kSupport[k].type : kPack[k].type);
        }
        if (y + th > gy0 && y < gy1)
        {
            d->rect(tx, y, tx + tw, y + th - 8, hot ? C_HOT : C_ROW, on ? C_GOLD : 0, on ? 2 : 0);
            if (strat >= 0) IconAt(d, strat, tx + (tw - 64) / 2, y + 8, 64, locked ? HF_RGBA(255, 255, 255, 80) : HF_RGBA(255, 255, 255, 255));
            else if (k >= 0) d->text(tx + tw / 2, y + 58, kPrimary[k].model, strlen(kPrimary[k].model) > 8 ? 17 : 23, HF_FACE_TITLE, HF_ALIGN_CENTRE, locked ? C_DIM : C_GOLD);
            else d->text(tx + tw / 2, y + 48, "-", 34, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_DIM);
            NameAt(d, name, tx + tw / 2, y + 86, tw - 10, 13, locked ? C_DIM : C_TEXT);
            if (premium) PremTag(d, tx, y, hot);
            else if (locked)
            {
                int cost[CUR_N];
                LeftOf(item, cost);
                float cw = CostAt(d, 0, 0, cost, 13, C_GOLD, 0);
                d->rect(tx + 6, y + 6, tx + 12 + cw + 6, y + 26, HF_RGBA(20, 20, 24, 235), C_GOLD, 1);
                CostAt(d, tx + 12, y + 16, cost, 13, C_GOLD, 1);
                if (held > 0) d->rect(tx + 2, y + th - 16, tx + 2 + (tw - 4) * held, y + th - 10, C_GOLD, 0, 0);
                else if (hot) d->text(tx + tw / 2, y + 34, "HOLD TO BUY", 12, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_GOLD);
            }
            if (on) { d->rect(tx + tw - 30, y + 6, tx + tw - 6, y + 30, C_GOLD, 0, 0); HfPoint tick[3] = {{tx + tw - 24, y + 18}, {tx + tw - 19, y + 23}, {tx + tw - 11, y + 12}}; d->lines(tick, 3, ink, 3, 0); }
        }
        shown++;
        if (++col == cols) { col = 0; y += th; }
    }
    if (col) y += th;
    d->clip_pop();
    if (!shown) { char none[96]; snprintf(none, sizeof none, "nothing here is named \"%s\"", g_menuFind); d->text(gx0, gy0 + 70, none, 19, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM); }
    float all = y + g_loScroll - gy0, most = all - (gy1 - gy0);
    if (In(in, x0, gy0, x1, gy1)) g_loScroll -= in->wheel * th;
    if (g_loScroll > most) g_loScroll = most;
    if (g_loScroll < 0) g_loScroll = 0;
    if (most > 0)
    {
        float bar = (gy1 - gy0) * (gy1 - gy0) / all, by = gy0 + (gy1 - gy0 - bar) * g_loScroll / most;
        d->rect(x1 - 36 - 6, gy0, x1 - 36, gy1, HF_RGBA(30, 32, 46, 255), 0, 0);
        d->rect(x1 - 36 - 6, by, x1 - 36, by + bar, C_GOLD, 0, 0);
    }
}
static int MenuDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    static const char* const heads[3] = {"OFFENSIVE", "DEFENSIVE", "SUPPLY"};
    static const char* const notes[3] = {"at the thickest group of enemies she can see, clear of the squad", "put down beside her when enemies close in", "dropped beside you when she arrives and after a reinforcement"};
    if (in->closing) { atomic_store(&g_loadoutDirty, 1); if (g_menuOpen) Sfx(SFX_CLOSE); g_menuOpen = 0; return 0; }
    if (!g_menuOpen) { g_menuOpen = 1; Sfx(SFX_OPEN); }
    g_menuFrame++;
    if (g_hotFrame + 1 != g_menuFrame) g_hotLast = -1;   /* nothing was under the mouse last frame */
    int click = (in->pressed & HF_MOUSE_LEFT) != 0, rclick = (in->pressed & HF_MOUSE_RIGHT) != 0, known = atomic_load(&g_stKnown);
    /* the frame as the kits' F9: her pages at the left, the companions in a column at the right */
    const float colW = 300, colGap = 14;
    float total = d->width - 80 > 1840 ? 1840 : d->width - 80;
    float x0 = (d->width - total) / 2, x1 = x0 + total - colW - colGap, y0 = 70, y1 = 1010;
    char line[160];
    /* 0.21.0 (Yui: "player shouldn't be able to switch the stratagems she uses mid mission"): in a mission her four
     * slots and her Resupply and Reinforce switches are shown, not changed */
    const int fixed = g_inMission;
    /* the search box takes what is typed, wherever the mouse is */
    for (uint32_t k = 0; k < in->key_count && k < 16; k++)
    {
        uint32_t vk = in->keys[k];
        size_t n = strlen(g_menuFind);
        char c = (vk >= 'A' && vk <= 'Z') ? (char)(vk + 32) : (vk >= '0' && vk <= '9') ? (char)vk : vk == VK_SPACE ? ' ' : vk == VK_OEM_MINUS ? '-' : vk == VK_OEM_2 ? '/' : 0;
        if (vk == VK_TAB) { g_menuTab = (g_menuTab + 1) % 3; g_menuArm = -1; }
        else if (vk == VK_BACK && n) g_menuFind[n - 1] = 0;
        else if (vk == VK_DELETE) g_menuFind[0] = 0;
        else if (c && n + 1 < sizeof g_menuFind && !(c == ' ' && !n)) { g_menuFind[n] = c; g_menuFind[n + 1] = 0; g_menuScroll = 0; }
    }
    d->backdrop(0.55f, 0.4f, 10);
    d->rect(x0, y0, x1, y1, C_PANEL, C_GOLD, 2);
    d->text(x0 + 36, y0 + 44, "COMPANION OPTIONS", 34, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
    {
        static const char* const names[MODE_N] = {"Shining", "No kit", "Off"};
        static const char* const subs[MODE_N] = {"ACTIVE", "A PLAIN HELLDIVER", "NO COMPANION"};
        static const char* const tips[MODE_N] = {"Shining with her kit: darts, Creed, Auto Protect, Creed Field.", "She comes as a plain Helldiver: her stratagems, no skills.", "Nobody drops in with you."};
        const HfColour red = HF_RGBA(220, 70, 60, 255), ink = HF_RGBA(20, 20, 24, 255);
        float cx0 = x1 + colGap, cx1 = cx0 + colW, top = y0 + 74, th = 78;
        int picked = atomic_load(&g_optMode), over = -1;
        d->rect(cx0, y0, cx1, y1, C_PANEL, C_GOLD, 2);
        d->rect(cx0, y0, cx1, y0 + 64, C_GOLD, 0, 0);
        d->text(cx0 + 22, y0 + 32, "COMPANION", 28, HF_FACE_TITLE, HF_ALIGN_LEFT, ink);
        for (int i = 0; i < MODE_N; i++)
        {
            float ty = top + th * i, isz = th - 12, ix = cx0 + 14, iy = ty + 6, nx = ix + isz + 14, mid = ty + th / 2;
            int off = i != MODE_SHINING, on = i == picked, hot = In(in, cx0 + 2, ty, cx1 - 2, ty + th);
            if (hot) { over = i; HotMark(950 + i); }
            if (on) d->rect(cx0 + 6, ty + 2, cx1 - 6, ty + th - 2, off ? HF_RGBA(200, 60, 50, 70) : HF_RGBA(255, 232, 0, 48), off ? red : C_GOLD, 2);
            else if (hot) d->rect(cx0 + 6, ty + 2, cx1 - 6, ty + th - 2, HF_RGBA(255, 255, 255, 26), 0, 0);
            d->rect(ix, iy, ix + isz, iy + isz, HF_RGBA(30, 33, 36, 255), on ? (off ? red : C_GOLD) : HF_RGBA(90, 94, 98, 255), 2);
            if (i == MODE_OFF)
            {
                HfPoint bar[2] = {{ix + isz * 0.29f, iy + isz * 0.71f}, {ix + isz * 0.71f, iy + isz * 0.29f}};
                d->circle(ix + isz / 2, iy + isz / 2, isz * 0.3f, 0, on ? red : C_DIM, 4);
                d->lines(bar, 2, on ? red : C_DIM, 4, 0);
            }
            else d->text(ix + isz / 2, iy + isz / 2, i == MODE_SHINING ? "S" : "H", isz * 0.5f, HF_FACE_TITLE, HF_ALIGN_CENTRE, on ? (off ? red : C_GOLD) : C_DIM);
            d->text(nx, on ? mid - 10 : mid, names[i], 23, HF_FACE_TITLE, HF_ALIGN_LEFT, on ? (off ? C_TEXT : C_GOLD) : C_TEXT);
            if (on) d->text(nx, mid + 14, i == g_mode ? subs[i] : "FROM THE NEXT MISSION", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
            if (hot && click) { if (i != picked) { atomic_store(&g_optMode, i); Sfx(SFX_CLICK); } click = 0; }
        }
        if (over >= 0) d->text((cx0 + cx1) / 2, y1 - 48, tips[over], 14, HF_FACE_BODY, HF_ALIGN_CENTRE, C_TEXT);
        d->text((cx0 + cx1) / 2, y1 - 22, "A pick starts at the next mission", 16, HF_FACE_BODY, HF_ALIGN_CENTRE, C_DIM);
    }
    {
        float bx0 = x1 - 36 - 460, bx1 = x1 - 36, by0 = y0 + 22, by1 = y0 + 66;
        int hot = In(in, bx1 - 44, by0, bx1, by1);
        static float blink;
        blink += dt;
        d->rect(bx0, by0, bx1, by1, C_ROW, g_menuFind[0] ? C_GOLD : HF_RGBA(80, 84, 104, 255), g_menuFind[0] ? 2 : 1);
        d->circle(bx0 + 24, by0 + 20, 8, 0, C_DIM, 2);
        { HfPoint handle[2] = {{bx0 + 30, by0 + 26}, {bx0 + 37, by0 + 33}}; d->lines(handle, 2, C_DIM, 2, 0); }
        float w = d->text(bx0 + 50, by0 + 22, g_menuFind[0] ? g_menuFind : "type to search", 20, HF_FACE_BODY, HF_ALIGN_LEFT, g_menuFind[0] ? C_TEXT : C_DIM);
        if (g_menuFind[0] && fmodf(blink, 1.0f) < 0.5f) d->rect(bx0 + 52 + w, by0 + 10, bx0 + 54 + w, by1 - 10, C_GOLD, 0, 0);
        if (g_menuFind[0])
        {
            d->text(bx1 - 22, by0 + 22, "x", 20, HF_FACE_TITLE, HF_ALIGN_CENTRE, hot ? C_GOLD : C_DIM);
            if (hot && click) { g_menuFind[0] = 0; click = 0; }
        }
    }
    /* the three pages */
    for (int t = 0; t < 3; t++)   /* 0.30.0: the second page also with upgrades = 0 (everything at its highest): her sheet and her skills with their icons */
    {
        const char* const tabs[3] = {"STRATAGEMS", "LOADOUT", UpOn() ? "UPGRADES" : "HER SHEET"};
        float tx0 = x0 + 440 + t * 176, ty0 = y0 + 24;
        int hot = In(in, tx0, ty0, tx0 + 164, ty0 + 40);
        if (hot) HotMark(900 + t);
        if (hot && click) { g_menuTab = t; g_menuArm = -1; click = 0; Sfx(SFX_TAB); }
        d->rect(tx0, ty0, tx0 + 164, ty0 + 40, g_menuTab == t ? C_GOLD : hot ? C_HOT : C_ROW, C_GOLD, 1);
        d->text(tx0 + 82, ty0 + 20, tabs[t], 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, g_menuTab == t ? HF_RGBA(20, 20, 24, 255) : C_TEXT);
    }
    if (g_menuTab == 2) { UpgradesPage(d, in, click, x0, x1, y0, y1); goto foot; }
    if (g_menuTab == 1) { LoadoutPage(d, in, click, rclick, x0, x1, y0, y1); goto foot; }
    /* her four slots */
    float sw = (x1 - x0 - 72 - 3 * 16) / 4;
    for (int s = 0; s < SLOTS; s++)
    {
        float sx = x0 + 36 + s * (sw + 16), sy = y0 + 88;
        int type = atomic_load(&g_pick[s]), wait = atomic_load(&g_slotWait[s]), hot = In(in, sx, sy, sx + sw, sy + 92);
        if (hot && click && !fixed) g_menuSel = s;
        if (hot && rclick && !fixed) atomic_store(&g_pick[s], 0);
        d->rect(sx, sy, sx + sw, sy + 92, hot ? C_HOT : C_ROW, s == g_menuSel && !fixed ? C_GOLD : HF_RGBA(80, 84, 104, 255), s == g_menuSel && !fixed ? 3 : 1);
        if (type) IconAt(d, StratIndex(type), sx + 10, sy + 10, 72, HF_RGBA(255, 255, 255, 255));
        else { d->rect(sx + 10, sy + 10, sx + 82, sy + 82, HF_RGBA(26, 28, 40, 255), HF_RGBA(80, 84, 104, 255), 1); snprintf(line, sizeof line, "%d", s + 1); d->text(sx + 46, sy + 46, line, 30, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_DIM); }
        d->clip_push(sx + 8, sy, sx + sw - 8, sy + 92);
        snprintf(line, sizeof line, "SLOT %d", s + 1);
        d->text(sx + 94, sy + 20, line, 14, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        d->text(sx + 94, sy + 45, type ? StratName(type) : "Empty", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, type ? C_TEXT : C_DIM);
        if (type && !Owned(StratIndex(type))) snprintf(line, sizeof line, PremShut(ITEM_STRAT + StratIndex(type)) ? "premium, not yours: not called" : "not bought yet: she does not call it");
        else if (type && wait == -2) snprintf(line, sizeof line, "loading");
        else if (type && wait == -3) snprintf(line, sizeof line, "used up this mission");
        else if (type && wait == -4) snprintf(line, sizeof line, "its package cannot be loaded");
        else if (type && wait > 0) snprintf(line, sizeof line, "ready in %d s", wait);
        else if (type && wait == 0) snprintf(line, sizeof line, "ready");
        else line[0] = 0;
        d->text(sx + 94, sy + 72, line, 16, HF_FACE_BODY, HF_ALIGN_LEFT, wait == -4 ? HF_RGBA(255, 120, 90, 255) : C_DIM);
        d->clip_pop();
    }
    /* every stratagem she can call, as tiles under its heading; one list, scrolled as a whole */
    float gx0 = x0 + 36, gx1 = x1 - 36 - 12, gy0 = y0 + 200, gy1 = y1 - 100, tw = 150, th = 124;
    int cols = (int)((gx1 - gx0) / tw), shown = 0;
    float gap = cols > 1 ? ((gx1 - gx0) - cols * tw) / (cols - 1) : 0, y = gy0 - g_menuScroll;
    d->clip_push(gx0 - 4, gy0, gx1 + 16, gy1);
    for (int g = 0; g < 3 && known; g++)
    {
        int n = 0, col = 0;
        for (int i = 0; i < NSTRAT; i++) if (g_stGroup[i] == g && Matches(kStrats[i].name, g_menuFind)) n++;
        if (!n) continue;
        float w = d->text(gx0, y + 22, heads[g], 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        d->text(gx0 + w + 16, y + 23, notes[g], 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        y += 46;
        for (int i = 0; i < NSTRAT; i++)
        {
            if (g_stGroup[i] != g || !Matches(kStrats[i].name, g_menuFind)) continue;
            float tx = gx0 + col * (tw + gap);
            int at = SlotOf(kStrats[i].type), hot = In(in, tx, y, tx + tw, y + th - 8) && In(in, gx0, gy0, gx1, gy1), locked = !Owned(i);
            if (hot) HotMark(ITEM_STRAT + i);
            int premium = locked && PremShut(ITEM_STRAT + i);
            float held = locked && !premium ? Hold(in, ITEM_STRAT + i, hot) : 0;
            if (hot && click && (premium || (!locked && fixed))) Sfx(SFX_REFUSE);
            else if (hot && click && !locked)
            {
                Sfx(SFX_CLICK);
                if (at >= 0 && at != g_menuSel) atomic_store(&g_pick[at], atomic_load(&g_pick[g_menuSel]));   /* picked already: the two slots swap */
                atomic_store(&g_pick[g_menuSel], kStrats[i].type);
                g_menuSel = (g_menuSel + 1) % SLOTS;
            }
            if (y + th > gy0 && y < gy1)
            {
                d->rect(tx, y, tx + tw, y + th - 8, hot ? C_HOT : C_ROW, at >= 0 ? C_GOLD : 0, at >= 0 ? 2 : 0);
                IconAt(d, i, tx + (tw - 64) / 2, y + 8, 64, locked ? HF_RGBA(255, 255, 255, 80) : HF_RGBA(255, 255, 255, 255));
                NameAt(d, kStrats[i].name, tx + tw / 2, y + 86, tw - 10, 13, g_stBlocked[i] ? HF_RGBA(255, 120, 90, 255) : locked ? C_DIM : C_TEXT);
                if (premium) PremTag(d, tx, y, hot);
                else if (locked)
                {
                    int cost[CUR_N];
                    LeftOf(ITEM_STRAT + i, cost);
                    float w = CostAt(d, 0, 0, cost, 13, C_GOLD, 0);
                    d->rect(tx + 6, y + 6, tx + 12 + w + 6, y + 26, HF_RGBA(20, 20, 24, 235), C_GOLD, 1);
                    CostAt(d, tx + 12, y + 16, cost, 13, C_GOLD, 1);
                    /* held: the bar along the tile's foot; hovered: what to do */
                    if (held > 0) d->rect(tx + 2, y + th - 16, tx + 2 + (tw - 4) * held, y + th - 10, C_GOLD, 0, 0);
                    else if (hot) d->text(tx + tw / 2, y + 40, "HOLD TO BUY", 12, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_GOLD);
                }
                if (at >= 0) { d->rect(tx + tw - 30, y + 6, tx + tw - 6, y + 30, C_GOLD, 0, 0); snprintf(line, sizeof line, "%d", at + 1); d->text(tx + tw - 18, y + 18, line, 17, HF_FACE_TITLE, HF_ALIGN_CENTRE, HF_RGBA(20, 20, 24, 255)); }
            }
            shown++;
            if (++col == cols) { col = 0; y += th; }
        }
        if (col) y += th;
        y += 10;
    }
    d->clip_pop();
    if (!known) d->text(gx0, gy0 + 30, "the game's stratagems are not read yet: open this again in a moment", 19, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    else if (!shown) { snprintf(line, sizeof line, "nothing she can call is named \"%s\"", g_menuFind); d->text(gx0, gy0 + 30, line, 19, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM); }
    {
        float all = y + g_menuScroll - gy0, most = all - (gy1 - gy0);
        if (In(in, x0, gy0, x1, gy1)) g_menuScroll -= in->wheel * th;
        if (g_menuScroll > most) g_menuScroll = most;
        if (g_menuScroll < 0) g_menuScroll = 0;
        if (most > 0)
        {
            float bar = (gy1 - gy0) * (gy1 - gy0) / all, by = gy0 + (gy1 - gy0 - bar) * g_menuScroll / most;
            d->rect(x1 - 36 - 6, gy0, x1 - 36, gy1, HF_RGBA(30, 32, 46, 255), 0, 0);
            d->rect(x1 - 36 - 6, by, x1 - 36, by + bar, C_GOLD, 0, 0);
        }
    }
    /* Resupply and Reinforce */
    static const char* const opts[2] = {"Calls a Resupply (after a Helldiver comes back, and in calm moments)", "Reinforces a Helldiver nobody has called back"};
    for (int o = 0; o < 2; o++)
    {
        atomic_int* v = o ? &g_optReinforce : &g_optResupply;
        float ox = x0 + 36 + o * ((x1 - x0 - 72) / 2), oy = y1 - 78;
        int on = atomic_load(v), hot = In(in, ox, oy, ox + (x1 - x0 - 72) / 2 - 16, oy + 40), wait = atomic_load(&g_slotWait[SLOTS + o]);
        if (hot && click && fixed) Sfx(SFX_REFUSE);
        else if (hot && click) atomic_store(v, !on);
        d->rect(ox, oy + 6, ox + 28, oy + 34, on ? C_GOLD : C_ROW, C_GOLD, 2);
        d->text(ox + 42, oy + 20, opts[o], 19, HF_FACE_BODY, HF_ALIGN_LEFT, hot ? C_GOLD : C_TEXT);
        if (on && wait > 0) { snprintf(line, sizeof line, "%d s", wait); d->text(ox + (x1 - x0 - 72) / 2 - 30, oy + 20, line, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, C_DIM); }
    }
foot:
    {
        static float sayFor;
        static char say[140];
        if (atomic_exchange(&g_upSaid, 0)) { AcquireSRWLockShared(&g_upLock); memcpy(say, g_upSay, sizeof say); ReleaseSRWLockShared(&g_upLock); sayFor = 7; }
        if (sayFor > 0) { sayFor -= dt; d->text(x0 + 36, y1 - 18, say, 17, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD); }
        else if (fixed && g_menuTab == 1) d->text(x0 + 36, y1 - 18, "Her loadout is fixed for this mission: change it on your ship.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_GOLD);
        else if (g_menuTab == 1) d->text(x0 + 36, y1 - 18, "Click a slot, then what goes in it. Right-click empties a slot. She drops with it next time. In co-op the host's picks are used.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        else if (fixed && g_menuTab == 0) d->text(x0 + 36, y1 - 18, "Her stratagems are fixed for this mission: change them on your ship.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_GOLD);
        else d->text(x0 + 36, y1 - 18, "Click a slot, then a stratagem. Right-click empties a slot. Tab changes page, Esc closes and saves. In co-op the host's picks are used.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        if (UpOn())
        {
            if (atomic_load(&g_shopOpen))
            {
                /* what you hold, as the game shows it: the five icons and their numbers */
                int have[CUR_N];
                for (int k = 0; k < CUR_N; k++) { long long v = atomic_load(&g_have[k]); have[k] = v > 0 ? (int)v : 0; }
                g_costZero = 1;
                CostAt(d, x1 - 36 - CostAt(d, 0, 0, have, 16, C_GOLD, 0), y1 - 18, have, 16, C_GOLD, 1);
                g_costZero = 0;
            }
            else d->text(x1 - 36, y1 - 18, "Buying is on your ship only", 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, C_DIM);
        }
    }
    return 1;
}
static void MenuStart(void)
{
    if (hf->size < offsetof(HfApi, add_screen) + sizeof hf->add_screen || !hf->add_screen) { Log("her stratagem screen: this HellForge has no screens over the game; her loadout is the file's"); return; }
    HfScreen screen = {sizeof screen, "Companion options", (uint32_t)s_menuKey, HF_SCREEN_MODAL, NULL, MenuDraw, NULL, NULL};
    g_screen = hf->add_screen(self, &screen);
    if (g_screen) Log("her stratagem screen: key %u (F%d)", (unsigned)s_menuKey, (int)s_menuKey - VK_F1 + 1);
    else Log("her stratagem screen was refused (the key may be another screen's): her loadout is the file's");
}
