/* Shared Mods: mods found on the battlefield, fitted to your Helldiver and (with a character kit installed) to each kit.
 *
 *   0.4.0 (DESIGN.md, Yui 2026-12-21): every Helldiver mod has a gear type (Diver, the armoury's weapon types, Support Gun,
 *   Launcher, Beam, Spray, Throwable, Companion, Utility) and works only on gear of that type; the four slots are shared
 *   by them all. A hit's type is its dealer's (the arsenal's entity, kGear below; shared-mods.ini category.<entity> lines
 *   over it). The placeholders: Damage for every type that deals damage, Piercing (+1 AP, rare) for the projectile guns,
 *   Resistance for the Diver. 0.3.x's Gun Damage and Armor Piercing became the Assault Rifle's. A mod whose type was
 *   not in the last mission's loadout shows as inactive.
 *
 *   0.6.0: a mod another mod gives (Grants: a line in shared-mods-grants.txt): Lock & Load, from beating Hina.
 *   0.6.2: every installed character is on the screen, also past the 16 the shared roster holds (kb_options.h).
 *   0.6.1: payments through the shared kit code (kb_wallet.h).
 *
 *   Two kinds. Helldiver mods fit any Helldiver, kit or not (one loadout for now: g_hd has room for more). Kit mods fit
 *   a character kit (each kit its own loadout) and are only dropped and shown while a kit is installed.
 *   Drops. A kill credited to this machine's player can drop a mod (drop_chance; heavies, enemies with at least
 *   heavy_health health, heavy_chance and better odds of the rarer ones). A rare one is kept at once; a common or
 *   uncommon one is carried until the mission ends, and kept only if it ended well: lost if the mission failed or was
 *   left (abandoned, quit, disconnected). The game's own exit from a mission (StateGame on_exit, game.dll+0xACDF50) says
 *   which: its bytes +0x12 (the mission came to a result) and +0x13 (that result a success), as the game's mission-end
 *   telemetry reads them (+0xACE84A).
 *   Shop. On the ship, a copy can be bought with the player's own requisition and common samples (kb_wallet.h).
 *   Ranks. A second copy of a mod ranks it up: rank r needs 1 + r(r+1)/2 copies (rank 5: 16). Each rank adds to it.
 *   Fitting. F9: the kits' options screen, hosted by Shared Mods (its id sorts first, so it starts before every kit;
 *   each kit joins with its own rows), with a SHARED MODS tab. Four slots and a capacity for the Helldiver, and for the
 *   kit picked in the character column. With no kit installed, the tab alone.
 *   Effects. Helldiver mods are applied here, to this machine's Helldiver: gun damage (its guns' hits, kinds 0, 1, 3),
 *   armour penetration (the game's hit calculation, kitbase/kb_hits.h), damage taken. Kit mods are published for the
 *   kits (kitbase/kb_extras.h: SharedMods(id)); a kit reads them at a mission's start.
 *
 * Saved to %LOCALAPPDATA%\HellForgeMods\shared-mods.ini (mods found, the loadouts); settings in shared-mods.ini in the mod
 * folder. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"

#include "kitbase/kb_core.h"
#include "kitbase/kb_roster.h"
#include "kitbase/kb_wallet.h"
#include "kitbase/kb_hits.h"
#include "lock_load.h"
#include "kitbase/kb_extras.h"
#include "kitbase/kb_options.h"            /* the screen itself: Shared Mods hosts it (KbOptionsHost) */

#define VERSION "0.6.2"
#define BUILD "25480438"
#define SLOTS 4
#define RANK_MAX 5

/* ---- the mods ------------------------------------------------------------------------------------------------------ */
enum { R_COMMON, R_UNCOMMON, R_RARE };
static const char* const kRarity[3] = {"COMMON", "UNCOMMON", "RARE"};
enum { SCOPE_HD, SCOPE_KIT };          /* fits a Helldiver, or a character kit */
/* 0.4.0 (DESIGN.md): every mod has a type and works only on gear of that type; the four slots are shared by them all */
enum { C_DIVER, C_AR, C_MARKSMAN, C_SMG, C_SHOTGUN, C_EXPLOSIVE, C_ENERGY, C_SPECIAL, C_PISTOL, C_MELEE, C_THROWABLE,
       C_SUPPORT_GUN, C_LAUNCHER, C_BEAM, C_SPRAY, C_COMPANION, C_UTILITY, C_ABILITY, C_N };
static const char* const kCatName[C_N] = {"Diver", "Assault Rifle", "Marksman Rifle", "Submachine Gun", "Shotgun", "Explosive",
    "Energy-Based", "Special", "Pistol", "Melee", "Throwable", "Support Gun", "Launcher", "Beam", "Spray", "Companion", "Utility", "Ability"};
static const char* const kCatKey[C_N] = {"diver", "assault_rifle", "marksman", "smg", "shotgun", "explosive", "energy", "special",
    "pistol", "melee", "throwable", "support_gun", "launcher", "beam", "spray", "companion", "utility", "ability"};
static int CatByKey(const char* k) { for (int c = 0; c < C_N; c++) if (!_stricmp(kCatKey[c], k)) return c; return -1; }
#define MODS_MAX 64
typedef struct ModDef
{
    char key[40];       /* in the save file */
    char name[40];
    int scope, rarity, cat;
    float per;          /* what each rank gives (rank 0 once, rank 5 six times); 0: a flat effect, flat */
    float flat;
    char what[48];      /* printf of the percentage (or of flat) */
    int kind;           /* K_... */
} ModDef;
enum { K_DAMAGE, K_PIERCE, K_RESIST, K_COOLDOWN, K_DURATION, K_SKILL_DAMAGE, K_LOCK_LOAD };
static ModDef g_mods[MODS_MAX];
static int g_nmod;
#define kMods g_mods
#define M_N g_nmod
static int M_COOLDOWN = -1, M_DURATION = -1, M_DAMAGE = -1;
static int AddMod(const char* key, const char* name, int scope, int rarity, int cat, int kind, float per, float flat, const char* what)
{
    if (g_nmod >= MODS_MAX) return -1;
    ModDef* d = &g_mods[g_nmod];
    snprintf(d->key, sizeof d->key, "%s", key); snprintf(d->name, sizeof d->name, "%s", name); snprintf(d->what, sizeof d->what, "%s", what);
    d->scope = scope; d->rarity = rarity; d->cat = cat; d->kind = kind; d->per = per; d->flat = flat;
    return g_nmod++;
}
/* placeholders until the real designs (3 to 5 a type, DESIGN.md): a damage mod for every gear type that deals damage,
 * +1 armour penetration (rare) for the projectile guns, Resistance for the Diver, and the kits' three */
static void BuildMods(void)
{
    char key[40], name[40], what[48];
    AddMod("resistance", "Resistance", SCOPE_HD, R_COMMON, C_DIVER, K_RESIST, 0.04f, 0, "Damage taken -%.0f%%");
    for (int c = C_AR; c <= C_COMPANION; c++)
    {
        snprintf(key, sizeof key, "%s_damage", kCatKey[c]);
        snprintf(name, sizeof name, "%s Damage", kCatName[c]);
        snprintf(what, sizeof what, "%s damage +%%.0f%%%%", c == C_COMPANION ? "Dog" : "Its");
        AddMod(key, name, SCOPE_HD, R_COMMON, c, K_DAMAGE, 0.10f, 0, what);
    }
    static const int pierce[] = {C_AR, C_MARKSMAN, C_SMG, C_SHOTGUN, C_ENERGY, C_SPECIAL, C_PISTOL, C_SUPPORT_GUN};
    for (size_t i = 0; i < sizeof pierce / sizeof pierce[0]; i++)
    {
        int c = pierce[i];
        snprintf(key, sizeof key, "%s_piercing", kCatKey[c]);
        snprintf(name, sizeof name, "%s Piercing", kCatName[c]);
        AddMod(key, name, SCOPE_HD, R_RARE, c, K_PIERCE, 0, 1, "Armor penetration +%.0f");
    }
    char lock[48];
    snprintf(lock, sizeof lock, "Free reload, then +%%.0f%%%% damage");
    AddMod("lock_and_load", "Lock & Load", SCOPE_HD, R_RARE, C_DIVER, K_LOCK_LOAD, 0, s_llBuff * 100, lock);
    M_COOLDOWN = AddMod("cooldown", "Cooldown", SCOPE_KIT, R_COMMON, C_ABILITY, K_COOLDOWN, 0.05f, 0, "Skill cooldowns -%.0f%%");
    M_DURATION = AddMod("duration", "Duration", SCOPE_KIT, R_UNCOMMON, C_ABILITY, K_DURATION, 0.08f, 0, "Skill durations +%.0f%%");
    M_DAMAGE = AddMod("skill_damage", "Skill Damage", SCOPE_KIT, R_RARE, C_ABILITY, K_SKILL_DAMAGE, 0.10f, 0, "Skill damage +%.0f%%");
}

/* ---- what type a piece of gear is: by its entity resource (the arsenal's), the table below, then shared-mods.ini's
 * category.<resource> = <type> lines over it. Kept as the armoury types them, with lasers as Beam and the weapons with no
 * projectile as Spray (DESIGN.md). A guess where the armoury was not checked: shared-mods.ini fixes it. */
typedef struct GearCat { uint64_t res; int8_t cat; } GearCat;
static const GearCat kGear[] = {
    /* primaries */
    {0x968211c0033dce64ull, C_AR}, {0x43cb1033961a2276ull, C_AR}, {0xcf5f176e0e322be1ull, C_AR}, {0xa7ee1ebf58fcdf1full, C_AR},
    {0xcdf28be026bb7d84ull, C_AR}, {0xce063aa33d95a812ull, C_AR}, {0x84354339522c932dull, C_AR}, {0x708ea298c82093d0ull, C_AR},
    {0xbc29613666df696bull, C_AR}, {0x5fecab819f96a3e8ull, C_AR}, {0xa8a91eb54892b6b2ull, C_AR}, {0xa955c4ea6f6d4203ull, C_AR},
    {0xf992ce97577c8a7full, C_AR},
    {0x03e67a19b07c6523ull, C_MARKSMAN}, {0x4c786785c79d44e7ull, C_MARKSMAN}, {0xe6d932be83729076ull, C_MARKSMAN},
    {0x7b75e5132ffd4ca6ull, C_MARKSMAN}, {0xf0338468dcdb6a6cull, C_MARKSMAN}, {0x0f83639ab8c86165ull, C_MARKSMAN},
    {0xe5796355a8fd67e0ull, C_MARKSMAN}, {0x1abbff60d26ba391ull, C_MARKSMAN},
    {0x4e4a613eb9bf5c24ull, C_SMG}, {0x4ba41b6f9f405cc2ull, C_SMG}, {0x0807aea5217e4767ull, C_SMG}, {0x94bd931b5fb4ee95ull, C_SMG},
    {0x9571ca51f0daf35bull, C_SMG}, {0x186ea95de7306b1aull, C_SMG},
    {0x46183b50961d1328ull, C_SHOTGUN}, {0xc12a34f375bd5a87ull, C_SHOTGUN}, {0x5ebaea70c0d060b9ull, C_SHOTGUN},
    {0xd323de60855898acull, C_SHOTGUN}, {0x41eac4a03987faa0ull, C_SHOTGUN}, {0x4f749e2ee26f532dull, C_SHOTGUN},
    {0x4e310b1fe4c52b52ull, C_SHOTGUN}, {0x90ddc374f4e3d756ull, C_SHOTGUN}, {0xdcd1c835407ef7baull, C_SHOTGUN},
    {0x72170a55a1f37ff1ull, C_SHOTGUN}, {0xbcc2177439d231beull, C_SHOTGUN},
    {0xb6aff2195568767full, C_EXPLOSIVE}, {0xf49227a0630a3f7full, C_EXPLOSIVE}, {0x80f1a156d9fa1e36ull, C_EXPLOSIVE},
    {0x006e44327bb953feull, C_EXPLOSIVE},
    {0xeea5e3cef1e12c14ull, C_ENERGY}, {0xfb3a19078694708aull, C_ENERGY}, {0x30061f91af477f5eull, C_ENERGY},
    {0x05d8d8c073b9d502ull, C_ENERGY}, {0xd279077de9d2ca75ull, C_ENERGY},
    {0x27ee1ed8f6fb6356ull, C_BEAM}, {0x8645f167b3c813a2ull, C_BEAM}, {0x295beb26dc4f8ff1ull, C_BEAM}, {0xc85f576d5e086147ull, C_BEAM},
    {0x7e3145a5baa4b948ull, C_BEAM}, {0x3c86e871923f3970ull, C_BEAM},
    {0x4fb0f8c02f55c82bull, C_SPRAY}, {0x8a307bd1811a5fe9ull, C_SPRAY}, {0x076dd5d4f4360204ull, C_SPRAY},
    /* secondaries */
    {0xdbb6c961c59fadc1ull, C_PISTOL}, {0xe91f569c2ad8af01ull, C_PISTOL}, {0xaa69a60d74a3ec54ull, C_PISTOL}, {0x14d5d4506056c7a4ull, C_PISTOL},
    {0xbde1f2534280300dull, C_PISTOL}, {0x05e4e5c2db6e44a2ull, C_PISTOL}, {0x4d58c77087b774c5ull, C_PISTOL}, {0x0b882808c6f498e8ull, C_PISTOL},
    {0x3575aabc5f1f9326ull, C_PISTOL}, {0x8d3d52a3b2f19402ull, C_PISTOL}, {0xd6b1fb05b9109353ull, C_PISTOL}, {0x1a437158e1b8d2a1ull, C_PISTOL},
    {0xc780bcd79547da0full, C_PISTOL}, {0xcf8934ff6567a42dull, C_PISTOL},
    {0x2b28e17ffed05f7cull, C_SPECIAL}, {0x52e4334e6a128caful, C_SPECIAL}, {0x9eb160830321bfd6ull, C_SPECIAL},
    {0x3f92ba65ef65cca9ull, C_SPRAY}, {0x7b06196e90154c88ull, C_BEAM},
    {0xfcd8a6e67eac635aull, C_MELEE}, {0x605cb07fa7e25badull, C_MELEE}, {0x7e1f76163c667e4bull, C_MELEE}, {0xe3b6aedd07fcb464ull, C_MELEE},
    {0x49e5e458a8838afdull, C_MELEE},
    /* support weapons */
    {0x89c5493e08ca4207ull, C_SUPPORT_GUN}, {0xb16c9d490aa59b77ull, C_SUPPORT_GUN}, {0x2152d5147b0ac418ull, C_SUPPORT_GUN},
    {0x11c27d3babb38956ull, C_SUPPORT_GUN}, {0x43a58cb89cfa197cull, C_SUPPORT_GUN}, {0x2e9d0bdc48b09e60ull, C_SUPPORT_GUN},
    {0xa6a735accb4a327full, C_SUPPORT_GUN}, {0xa3eab550f78d19a2ull, C_SUPPORT_GUN}, {0x52071f49263415e4ull, C_SUPPORT_GUN},
    {0x3828e2051aa9e897ull, C_SUPPORT_GUN}, {0xf3656459bd657ebaull, C_SUPPORT_GUN}, {0xc9cfd24acf8258b8ull, C_SUPPORT_GUN},
    {0x26e40437ea275296ull, C_LAUNCHER}, {0xa8cffb316f0b5c5full, C_LAUNCHER}, {0x88c2d09ad85a7c9full, C_LAUNCHER},
    {0x5990123d142b16cbull, C_LAUNCHER}, {0xfe3b29b2cfa63f9bull, C_LAUNCHER}, {0xe8d5f49ad7780e54ull, C_LAUNCHER},
    {0x80932fa0ed6901d3ull, C_LAUNCHER}, {0xb2b5e0d185605f9eull, C_LAUNCHER}, {0x02eecd0b1fa49630ull, C_LAUNCHER},
    {0x7617642765ac38c7ull, C_LAUNCHER}, {0xc53fa97d1df4fa96ull, C_LAUNCHER}, {0x35a61296619cc47eull, C_LAUNCHER},
    {0x9f80d67a12a7e40full, C_LAUNCHER}, {0x25aa2fd4643cf4eeull, C_LAUNCHER}, {0xcc786f6491fe7e65ull, C_LAUNCHER},
    {0x9b75217d8312dd67ull, C_LAUNCHER}, {0xa40c3e18dbb23028ull, C_LAUNCHER}, {0x71871765c84cf4c5ull, C_LAUNCHER},
    {0x96de9cd50f7306e6ull, C_SPRAY}, {0x39ab99895147a3bfull, C_SPRAY}, {0x88f61afff48ac8a4ull, C_SPRAY}, {0x78a8185f63a70795ull, C_SPRAY},
    {0xd54b9505c0f72873ull, C_BEAM}, {0x6cfcc7f8801a0266ull, C_BEAM},
    {0x5f3ec9bda2bd8553ull, C_MELEE}, {0xbf4cfd2aeabfb5a4ull, C_MELEE}, {0xe85e623f93f96fb3ull, C_MELEE}, {0xb0f1b354ba1d38d8ull, C_MELEE},
    /* throwables */
    {0x14368dc8784220b0ull, C_THROWABLE}, {0x8e325c933e55bf62ull, C_THROWABLE}, {0xdb922a7afc42894bull, C_THROWABLE},
    {0x2968deba6d6c2f09ull, C_THROWABLE}, {0x4ce9eab785a79b7bull, C_THROWABLE}, {0x0416984f4922757bull, C_THROWABLE},
    {0x46333fc9e3d4bd34ull, C_THROWABLE}, {0x6b11fc757618c57eull, C_THROWABLE}, {0x7f7ae7334028eb15ull, C_THROWABLE},
    {0x5c14f27759dd3be0ull, C_THROWABLE}, {0x7686544f539bb9b7ull, C_THROWABLE}, {0x04653ab33f3ffb44ull, C_THROWABLE},
    {0xeb725c39fc38b87cull, C_THROWABLE}, {0xa20683199dfc19e8ull, C_THROWABLE}, {0xee4c107b941ab7f4ull, C_THROWABLE},
    {0x075b19b068fb1045ull, C_THROWABLE}, {0x03f31caf3a7d8f4eull, C_THROWABLE}, {0x2d398d1ec35e0838ull, C_THROWABLE},
    {0x1b9ac59697006337ull, C_THROWABLE}, {0xb5d30e4bd0b60379ull, C_THROWABLE}, {0x5de8fd02a05b4b0aull, C_THROWABLE},
    {0xdab81b0d80b511c7ull, C_THROWABLE}, {0x1b19099361cbfb23ull, C_THROWABLE}, {0x0080869506299773ull, C_THROWABLE},
    {0xc5c05fcb5747c799ull, C_THROWABLE}, {0xf7b35a9c5ae340b6ull, C_THROWABLE}, {0x3fa94f58f596bc0bull, C_THROWABLE},
    /* backpacks: the dogs, then the rest */
    {0xbffcb4cd971a8edaull, C_COMPANION}, {0xdfc8b9519169b67aull, C_COMPANION}, {0x255ebc5767d7ceecull, C_COMPANION},
    {0xe88a5aa58abb9d81ull, C_COMPANION}, {0x3015626aa69f8d4dull, C_COMPANION}, {0xc28da712b12e3dfaull, C_COMPANION},
    {0xaf9b683ccb6ddc02ull, C_COMPANION},
    {0x5ec80f4f1cdb66cfull, C_UTILITY}, {0x967ed15e0bae363bull, C_UTILITY}, {0x2a18f81c44a26771ull, C_UTILITY}, {0xa4e796f84801b40aull, C_UTILITY},
    {0x26bdd85a77b73c51ull, C_UTILITY}, {0x59c5ca839449b379ull, C_UTILITY}, {0x0a55e504092b981dull, C_UTILITY}, {0x9ace8638421abc8eull, C_UTILITY},
    {0x12c8d71ac3897a5cull, C_UTILITY}, {0x4ef9a47109239a58ull, C_UTILITY}, {0xb49756795d9b0e68ull, C_UTILITY},
};
#define GEAR_OVERRIDES 64
static GearCat g_gearOver[GEAR_OVERRIDES];
static int g_ngearOver;
static int CatOfRes(uint64_t res)
{
    if (!res) return -1;
    for (int i = 0; i < g_ngearOver; i++) if (g_gearOver[i].res == res) return g_gearOver[i].cat;
    for (size_t i = 0; i < sizeof kGear / sizeof kGear[0]; i++) if (kGear[i].res == res) return kGear[i].cat;
    return -1;
}

/* given once, not found: no drops, no shop, no ranks */
static int Given(int m) { return kMods[m].kind == K_LOCK_LOAD; }
static int CopiesFor(int rank) { return 1 + rank * (rank + 1) / 2; }
static int RankOf(int copies)
{
    int r = -1;
    while (r < RANK_MAX && copies >= CopiesFor(r + 1)) r++;
    return r;   /* -1: not found */
}
static float Effect(int m, int rank) { return rank < 0 ? 0 : kMods[m].per > 0 ? kMods[m].per * (float)(rank + 1) : kMods[m].flat; }
static float Shown(int m, int rank) { return kMods[m].per > 0 ? Effect(m, rank) * 100 : kMods[m].flat; }
static int Cost(int m, int rank) { return 2 + 2 * kMods[m].rarity + (rank < 0 ? 0 : rank); }

/* ---- settings ------------------------------------------------------------------------------------------------------ */
static float s_dropChance = 0.006f, s_heavyChance = 0.06f, s_heavyHealth = 1200;
static float s_odds[2][3] = {{0.70f, 0.22f, 0.08f}, {0.40f, 0.35f, 0.25f}};   /* common, uncommon, rare: a kill, a heavy */
static int s_capacity = 30, s_kitCapacity = 30;
/* what a copy costs in the shop: requisition, common samples (both 0: that rarity isn't sold) */
static int s_price[3][2] = {{3000, 0}, {7000, 0}, {13000, 100}};

/* ---- the collection (g_lock: the game thread finds, the screen fits) ----------------------------------------------- */
#define KITS 32
#define HD_LOADOUTS 1                  /* the Helldiver's loadouts: one for now (stub: more to come, picked by g_hdActive) */
typedef struct Loadout { char id[32]; int8_t slot[SLOTS]; } Loadout;   /* -1 empty */
static SRWLOCK g_lock = SRWLOCK_INIT;
static int g_copies[MODS_MAX];      /* kept */
static int g_pending[MODS_MAX];     /* found this mission, kept if it ends well */
static int g_paid[MODS_MAX][2];     /* paid towards the next copy (requisition, samples): a purchase cut short goes on */
static Loadout g_hd[HD_LOADOUTS];   /* the Helldiver's ("helldiver.<n>" in the save) */
static int g_hdActive;              /* the one worn (always 0 until there are more) */
static Loadout g_kit[KITS];         /* each kit's ("kit.<id>") */
static int g_nkit;
static char g_save[MAX_PATH * 2];
static atomic_int g_dirty;          /* a change to save */
static uint32_t g_seenCats, g_lastCats;   /* gear types in her loadout this mission, and in the last one (bits; saved) */
static unsigned g_found[3], g_kept, g_lost;

static void Empty(Loadout* l, const char* id)
{
    memset(l, 0, sizeof *l);
    snprintf(l->id, sizeof l->id, "%s", id);
    for (int s = 0; s < SLOTS; s++) l->slot[s] = -1;
}
static Loadout* KitOf(const char* id, int make)
{
    if (!id || !id[0]) return NULL;
    for (int i = 0; i < g_nkit; i++) if (!strncmp(g_kit[i].id, id, 31)) return &g_kit[i];
    if (!make || g_nkit >= KITS) return NULL;
    Loadout* l = &g_kit[g_nkit++];
    Empty(l, id);
    return l;
}
static Loadout* Hd(void) { return &g_hd[g_hdActive >= 0 && g_hdActive < HD_LOADOUTS ? g_hdActive : 0]; }
static int Used(const Loadout* l)
{
    int c = 0;
    for (int s = 0; l && s < SLOTS; s++) if (l->slot[s] >= 0) c += Cost(l->slot[s], RankOf(g_copies[l->slot[s]]));
    return c;
}

/* a kit installed (one with the kits' roster; the Off doesn't count): kit mods drop and show only then */
static int KitsInstalled(void)
{
    KbRoster* r = Roster();
    if (!r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return 0;
    int n = 0;
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) n += strcmp(r->id[i], "~off") != 0;
    RosterUnlock();
    return n > 0;
}

/* what each kit's slots give, for the kits (kb_extras.h); under g_lock */
static void Publish(void)
{
    KbSmPub* p = SmPub();
    if (!p) return;
    InterlockedIncrement(&p->seq);
    MemoryBarrier();
    p->version = 1;
    uint32_t n = 0;
    for (int i = 0; i < g_nkit && n < KB_SM_KITS; i++)
    {
        KbSmBonus b;
        SmNone(&b, g_kit[i].id);
        for (int s = 0; s < SLOTS; s++)
        {
            int m = g_kit[i].slot[s];
            if (m < 0) continue;
            float e = Effect(m, RankOf(g_copies[m]));
            if (m == M_COOLDOWN) b.cooldown *= 1 - e;
            if (m == M_DURATION) b.duration *= 1 + e;
            if (m == M_DAMAGE) b.damage *= 1 + e;
        }
        p->kit[n++] = b;
    }
    p->count = n;
    p->magic = KB_SM_MAGIC;
    MemoryBarrier();
    InterlockedIncrement(&p->seq);
}

/* ---- the save file ------------------------------------------------------------------------------------------------- */
static int ModByKey(const char* k)
{
    /* 0.3.x's Gun Damage and Armor Piercing (every gun) became the assault rifle's (0.4.0: every mod a type) */
    if (!strcmp(k, "gun_damage")) k = "assault_rifle_damage";
    else if (!strcmp(k, "armor_piercing")) k = "assault_rifle_piercing";
    for (int m = 0; m < M_N; m++) if (!strcmp(kMods[m].key, k)) return m;
    return -1;
}
static char* Trim(char* s)
{
    while (*s == ' ' || *s == '\t') s++;
    char* e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}
/* "a,b,-,-" into the loadout: mods of its kind only, found, one of each */
static void ReadSlots(Loadout* l, char* v, int scope)
{
    for (int s = 0; l && s < SLOTS; s++)
    {
        char* comma = strchr(v, ',');
        if (comma) *comma = 0;
        int m = ModByKey(Trim(v));
        l->slot[s] = (int8_t)(m >= 0 && kMods[m].scope == scope && g_copies[m] > 0 ? m : -1);
        for (int o = 0; o < s; o++) if (l->slot[o] == l->slot[s]) l->slot[s] = -1;
        if (!comma) break;
        v = comma + 1;
    }
}
static void WriteSlots(FILE* o, const char* key, const Loadout* l)
{
    fprintf(o, "%s = ", key);
    for (int s = 0; s < SLOTS; s++) fprintf(o, "%s%s", s ? "," : "", l->slot[s] >= 0 ? kMods[l->slot[s]].key : "-");
    fprintf(o, "\n");
}
static void Load(void)
{
    for (int i = 0; i < HD_LOADOUTS; i++) { char n[16]; snprintf(n, sizeof n, "%d", i); Empty(&g_hd[i], n); }
    FILE* f = g_save[0] ? OpenUtf8(g_save, L"r") : NULL;
    if (!f) { Log("nothing saved yet (%s): no mods found", g_save); return; }
    char line[512];
    /* the copies first: a loadout keeps only mods found */
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        int m = strncmp(k, "copies.", 7) ? -1 : ModByKey(k + 7);
        int pm = strncmp(k, "paid.", 5) ? -1 : ModByKey(k + 5), a = 0, b = 0;
        if (pm >= 0 && sscanf(v, "%d , %d", &a, &b) == 2 && a >= 0 && b >= 0) { g_paid[pm][0] = a; g_paid[pm][1] = b; }
        if (m >= 0) { int c = atoi(v) < 0 ? 0 : atoi(v), most = Given(m) ? 1 : 9999; g_copies[m] = g_copies[m] + c > most ? most : g_copies[m] + c; }
    }
    rewind(f);
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        if (!strncmp(k, "kit.", 4)) ReadSlots(KitOf(k + 4, 1), v, SCOPE_KIT);
        else if (!strcmp(k, "helldiver.last_types")) g_lastCats = (uint32_t)strtoul(v, NULL, 16);
        else if (!strcmp(k, "helldiver.active")) g_hdActive = atoi(v) >= 0 && atoi(v) < HD_LOADOUTS ? atoi(v) : 0;
        else if (!strncmp(k, "helldiver.", 10) && k[10] >= '0' && k[10] <= '9')
        {
            int i = atoi(k + 10);
            if (i >= 0 && i < HD_LOADOUTS) ReadSlots(&g_hd[i], v, SCOPE_HD);
        }
    }
    fclose(f);
    char found[160] = "";
    for (int m = 0; m < M_N; m++)
    {
        size_t n = strlen(found);
        if (g_copies[m]) snprintf(found + n, sizeof found - n, "%s%d %s", n ? ", " : "", g_copies[m], kMods[m].name);
    }
    Log("loaded %s: %s; %d kit loadout%s", g_save, found[0] ? found : "no mods", g_nkit, g_nkit == 1 ? "" : "s");
}
static void Save(void)
{
    if (!g_save[0]) return;
    char dir[MAX_PATH * 2];
    snprintf(dir, sizeof dir, "%s", g_save);
    char* cut = strrchr(dir, '\\');
    if (cut) { *cut = 0; wchar_t w[MAX_PATH * 2]; if (MultiByteToWideChar(CP_UTF8, 0, dir, -1, w, MAX_PATH * 2)) CreateDirectoryW(w, NULL); }
    AcquireSRWLockShared(&g_lock);
    FILE* o = OpenUtf8(g_save, L"w");
    if (!o) { ReleaseSRWLockShared(&g_lock); Log("could not save to %s", g_save); return; }
    fprintf(o, "; Shared Mods %s: the mods found (copies; rank r needs 1 + r(r+1)/2), the Helldiver's loadouts and each kit's.\n"
               "; Written by the mod at a mission's end and when the screen closes. Delete it to start over.\n", VERSION);
    for (int m = 0; m < M_N; m++) fprintf(o, "copies.%s = %d\n", kMods[m].key, g_copies[m]);
    for (int m = 0; m < M_N; m++) if (g_paid[m][0] || g_paid[m][1]) fprintf(o, "paid.%s = %d, %d\n", kMods[m].key, g_paid[m][0], g_paid[m][1]);
    fprintf(o, "helldiver.active = %d\n", g_hdActive);
    fprintf(o, "helldiver.last_types = %x\n", g_lastCats);
    for (int i = 0; i < HD_LOADOUTS; i++) { char k[24]; snprintf(k, sizeof k, "helldiver.%d", i); WriteSlots(o, k, &g_hd[i]); }
    for (int i = 0; i < g_nkit; i++) { char k[48]; snprintf(k, sizeof k, "kit.%s", g_kit[i].id); WriteSlots(o, k, &g_kit[i]); }
    fclose(o);
    ReleaseSRWLockShared(&g_lock);
}
static void ReadIni(const char* path)
{
    FILE* f = OpenUtf8(path, L"r");
    if (!f) { Log("shared-mods.ini not found: the built-in settings"); return; }
    char line[512];
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        double d = atof(v);
        if (!strncmp(k, "category.", 9))
        {
            uint64_t res = strtoull(k + 9, NULL, 16);
            int c = CatByKey(v);
            if (res && c >= 0 && c != C_ABILITY && c != C_DIVER && g_ngearOver < GEAR_OVERRIDES) { g_gearOver[g_ngearOver].res = res; g_gearOver[g_ngearOver].cat = (int8_t)c; g_ngearOver++; }
            else Log("shared-mods.ini: %s = %s not understood (a resource in hex, and a type: assault_rifle, marksman, smg, shotgun, explosive, energy, special, pistol, melee, throwable, support_gun, launcher, beam, spray, companion, utility)", k, v);
            continue;
        }
        if (!strcmp(k, "drop_chance") && d >= 0 && d <= 1) s_dropChance = (float)d;
        else if (!strcmp(k, "heavy_chance") && d >= 0 && d <= 1) s_heavyChance = (float)d;
        else if (!strcmp(k, "heavy_health") && d >= 1) s_heavyHealth = (float)d;
        else if (!strcmp(k, "capacity") && d >= 1 && d <= 200) s_capacity = (int)d;
        else if (!strcmp(k, "kit_capacity") && d >= 1 && d <= 200) s_kitCapacity = (int)d;
        else if (!strcmp(k, "price_common") || !strcmp(k, "price_uncommon") || !strcmp(k, "price_rare"))
        {
            int q = 0, c = 0, *price = s_price[k[6] == 'c' ? R_COMMON : k[6] == 'u' ? R_UNCOMMON : R_RARE];
            if (sscanf(v, "%d , %d", &q, &c) >= 1 && q >= 0 && q <= 50000 && c >= 0 && c <= 500) { price[0] = (q + 9) / 10 * 10; price[1] = (c + 9) / 10 * 10; }
            else Log("shared-mods.ini: %s = %s not understood (requisition up to 50000, common samples up to 500)", k, v);
        }
        else if (!strcmp(k, "lock_and_load"))
        {
            float b = 0, t = 0, c = 0;
            if (sscanf(v, "%f , %f , %f", &b, &t, &c) == 3 && b >= 0 && b <= 500 && t >= 0 && t <= 120 && c >= 0 && c <= 600) { s_llBuff = b / 100; s_llSeconds = t; s_llCooldown = c; }
            else Log("shared-mods.ini: %s = %s not understood (damage %%, seconds, cooldown)", k, v);
        }
        else if (!strcmp(k, "odds") || !strcmp(k, "heavy_odds"))
        {
            float c = 0, u = 0, r = 0;
            if (sscanf(v, "%f , %f , %f", &c, &u, &r) == 3 && c >= 0 && u >= 0 && r >= 0 && c + u + r > 0)
            {
                float* o = s_odds[k[0] == 'h'];
                o[0] = c / (c + u + r); o[1] = u / (c + u + r); o[2] = r / (c + u + r);
            }
        }
    }
    fclose(f);
}

/* ---- the drop notice (a screen of its own, no key: opened for a few seconds when a mod drops) ----------------------- */
static int g_notice;                /* its screen */
static struct { char title[64], line[96]; int rarity; unsigned long long at; int closing; } g_note;   /* at: GetTickCount64 of the drop */
static SRWLOCK g_noteLock = SRWLOCK_INIT;
static const HfColour kRarityRgb[3] = {HF_RGBA(225, 228, 230, 255), HF_RGBA(90, 170, 255, 255), HF_RGBA(255, 150, 40, 255)};
static HfColour Fade(HfColour c, float a) { return (c & 0x00FFFFFFu) | ((uint32_t)(((c >> 24) & 255) * a) << 24); }
static int NoticeDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    /* 0.2.0 counted dt from the screen's first frame, which came minutes after it was made: past 5 s at once, it closed
     * and was opened again every frame for the rest of the mission. Now the clock, and a close asked once. */
    if (in->closing) { g_note.closing = 0; return 0; }
    AcquireSRWLockExclusive(&g_noteLock);
    double t = (double)(GetTickCount64() - g_note.at) / 1000.0;
    char title[64], line[96];
    memcpy(title, g_note.title, sizeof title); memcpy(line, g_note.line, sizeof line);
    int r = g_note.rarity;
    ReleaseSRWLockExclusive(&g_noteLock);
    if (t >= 5) { if (!g_note.closing) { g_note.closing = 1; hf->screen_show(self, g_notice, 0); } return 1; }
    float a = t < 0.2 ? (float)(t / 0.2) : t > 4.4 ? (float)((5 - t) / 0.6) : 1;
    const float w = 460, x1 = d->width - 40, x0 = x1 - w, y0 = 250, y1 = y0 + 84;
    d->rect(x0, y0, x1, y1, HF_RGBA(14, 16, 18, (uint32_t)(225 * a)), Fade(kRarityRgb[r], a), 2);
    d->rect(x0, y0, x0 + 8, y1, Fade(kRarityRgb[r], a), 0, 0);
    d->text(x0 + 24, y0 + 26, title, 24, HF_FACE_TITLE, HF_ALIGN_LEFT, Fade(kRarityRgb[r], a));
    d->text(x0 + 24, y0 + 58, line, 19, HF_FACE_BODY, HF_ALIGN_LEFT, HF_RGBA(240, 240, 240, (uint32_t)(255 * a)));
    return 1;
}
static void Notice(int rarity, const char* title, const char* line)
{
    AcquireSRWLockExclusive(&g_noteLock);
    snprintf(g_note.title, sizeof g_note.title, "%s", title);
    snprintf(g_note.line, sizeof g_note.line, "%s", line);
    g_note.rarity = rarity;
    g_note.at = GetTickCount64();
    g_note.closing = 0;
    ReleaseSRWLockExclusive(&g_noteLock);
    if (g_notice) hf->screen_show(self, g_notice, 1);   /* already open: it shows the new drop for another 5 s */
}

/* ---- the mission --------------------------------------------------------------------------------------------------- */
static uint64_t g_peer;             /* this machine's player */
static int g_kits;                  /* a kit installed, this mission */
/* the Helldiver's loadout this mission (read at its start) */
static float g_taken = 1;
static float g_dmg[C_N], g_ap[C_N];          /* this mission's: damage x and armour penetration + by gear type */
static int g_anyDmg, g_anyAp;
static unsigned g_catHits[C_N], g_catPierced[C_N];
static double g_catExtra[C_N];
static uint32_t g_heldGun;                   /* its entity, 0 with none */
static uint64_t g_heldRes;                   /* what her Helldiver holds now (weapon events) */
static char g_acting[32];
static unsigned g_kills, g_heavies, g_resisted, g_pierced;
static double g_resistedDamage;
static int g_settled;               /* this mission's carried mods were kept or lost */
static int g_endWait;               /* game updates left to wait for the exit hook after a mission */
static uint64_t g_rng = 0x9E3779B97F4A7C15ull;
static double Random(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0;
}

static float MaxHealth(uint64_t res)
{
    uint32_t stride = 0;
    uintptr_t h = res ? hf->component_record("HealthComponentData", res, &stride) : 0;
    int32_t hp = 0;
    return h && ReadAt(h, &hp, 4) && hp >= 1 && hp < 10000000 ? (float)hp : 0;
}

/* the kit acting this mission: the picked one, else the first by id; none with the Off picked */
static void ActingKit(char out[32])
{
    out[0] = 0;
    KbRoster* r = Roster();
    if (!r || r->magic != KB_ROSTER_MAGIC || !r->count || !RosterLock()) return;
    int picked = -1;
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) if (r->active[0] && !strncmp(r->id[i], r->active, 31)) picked = (int)i;
    if (picked < 0) picked = 0;
    snprintf(out, 32, "%s", r->id[picked]);
    RosterUnlock();
    if (!strcmp(out, "~off")) out[0] = 0;
}

static void Settle(int keep, const char* why)
{
    if (g_settled) return;
    g_settled = 1;
    int carried = 0;
    char list[160] = "";
    AcquireSRWLockExclusive(&g_lock);
    for (int m = 0; m < M_N; m++)
    {
        if (!g_pending[m]) continue;
        carried += g_pending[m];
        size_t n = strlen(list);
        snprintf(list + n, sizeof list - n, "%s%d %s", n ? ", " : "", g_pending[m], kMods[m].name);
        if (keep) g_copies[m] += g_pending[m];
        g_pending[m] = 0;
    }
    if (keep && carried) Publish();   /* a rank up changes what a fitted mod gives */
    ReleaseSRWLockExclusive(&g_lock);
    if (keep) g_kept += (unsigned)carried; else g_lost += (unsigned)carried;
    Log("mission over (%s): %s%s; %u kills credited here (%u heavies)", why, carried ? (keep ? "kept " : "lost ") : "no mods carried", list, g_kills, g_heavies);
    char by[512] = "";
    for (int c = 0; c < C_N; c++)
        if (g_catHits[c] || g_catPierced[c])
        {
            size_t n = strlen(by);
            snprintf(by + n, sizeof by - n, "%s%s %u hits +%.0f damage, %u pierced", n ? "; " : "", kCatName[c], g_catHits[c], g_catExtra[c], g_catPierced[c]);
        }
    if (g_llOn) Log("this mission's Lock & Load: %u reloads, %u hits +%.0f damage", g_llReloads, g_llHits, g_llExtra);
    char types[256] = "";
    for (int c = 0; c < C_N; c++) if (g_seenCats >> c & 1) { size_t n = strlen(types); snprintf(types + n, sizeof types - n, "%s%s", n ? ", " : "", kCatName[c]); }
    Log("this mission's Helldiver mods: %s; Resistance %u hits (-%.0f damage); her gear's types: %s", by[0] ? by : "no hit changed", g_resisted, g_resistedDamage, types[0] ? types : "none seen");
    if (carried) atomic_store(&g_dirty, 1);
    if (carried) Notice(keep ? R_UNCOMMON : R_COMMON, keep ? "MODS EXTRACTED" : "MODS LOST", list);
}

/* the game leaving a mission: StateGame on_exit (game.dll+0xACDF50; the state is rcx). Its +0x12 and +0x13 as the game's
 * mission-end telemetry reads them (+0xACE854): +0x12 0 "abandoned"; else +0x13 0 "failed", other "partial".
 * Played 2026-11-29: a mission extracted from read 1 and 1. */
static void (*OnExitReal)(void* state, void* b);
static void OnExitHook(void* state, void* b)
{
    uint8_t flags[2] = {0, 0};
    int read = state && ReadAt((uintptr_t)state + 0x12, flags, 2);
    if (g_inMission || !g_settled)
    {
        const char* why = !read ? "the game's result could not be read" : !flags[0] ? "abandoned or left" : !flags[1] ? "failed" : "a result";
        Log("the game left the mission: +0x12 %u, +0x13 %u (%s)", flags[0], flags[1], why);
        Settle(read && flags[0] && flags[1], why);
    }
    OnExitReal(state, b);
}

static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (!g_inMission || !g_peer || k->creditor != g_peer) return;
    /* one roll a victim: the last few kills seen (an event can come twice for the same death) */
    static uint32_t seen[16];
    static unsigned at;
    for (int i = 0; i < 16; i++) if (seen[i] == k->victim) return;
    seen[at++ & 15] = k->victim;
    uint8_t vd[24];
    if (!Descriptor(k->victim, vd)) return;
    uint64_t res = Quad(vd);
    if (res == AVATAR) return;                       /* a Helldiver */
    float hp = MaxHealth(res);
    if (hp <= 0) return;                             /* not something with health of its own (a part, a prop) */
    int heavy = hp >= s_heavyHealth;
    g_kills++;
    g_heavies += (unsigned)heavy;
    if (Random() >= (heavy ? s_heavyChance : s_dropChance)) return;
    const float* odds = s_odds[heavy];
    double roll = Random();
    int rarity = roll < odds[0] ? R_COMMON : roll < odds[0] + odds[1] ? R_UNCOMMON : R_RARE;
    /* the mods of that rarity this game has room for (kit mods with a kit installed); none: the next rarity down */
    int pool[MODS_MAX], n = 0;
    for (; rarity >= 0 && !n; rarity -= n ? 0 : 1)
        for (int m = 0; m < M_N; m++) if (kMods[m].rarity == rarity && !Given(m) && (kMods[m].scope == SCOPE_HD || g_kits)) pool[n++] = m;
    if (!n) return;
    int m = pool[(int)(Random() * n) % n];
    g_found[rarity]++;
    char title[64], line[96];
    AcquireSRWLockExclusive(&g_lock);
    int before = RankOf(g_copies[m] + g_pending[m]);
    if (rarity == R_RARE) g_copies[m]++; else g_pending[m]++;
    int after = RankOf(g_copies[m] + g_pending[m]);
    if (rarity == R_RARE) Publish();
    ReleaseSRWLockExclusive(&g_lock);
    snprintf(title, sizeof title, "%s %s MOD: %s", kRarity[rarity], kMods[m].scope == SCOPE_KIT ? "KIT" : "HELLDIVER", kMods[m].name);
    if (rarity == R_RARE) snprintf(line, sizeof line, after > before && before >= 0 ? "Kept. Rank %d now." : "Kept.", after);
    else snprintf(line, sizeof line, after > before && before >= 0 ? "Extract to keep it (rank %d then)." : "Extract to keep it.", after);
    Notice(rarity, title, line);
    Log("%s dropped %s (%s, from %s %u, type %016llx, max health %.0f); %s", heavy ? "a heavy" : "a kill", kMods[m].name, kRarity[rarity], heavy ? "heavy" : "enemy",
        k->victim, (unsigned long long)res, (double)hp, rarity == R_RARE ? "kept at once" : "carried until the mission ends");
    if (rarity == R_RARE) atomic_store(&g_dirty, 1);
}

static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (p->peer && p->peer != g_peer) { g_peer = p->peer; Log("this machine's player: peer %016llx", (unsigned long long)g_peer); }
    if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; LearnNet(); }
}
/* what she holds (kitbase's OnWeapon keeps the three weapons by selection; this keeps the one in hand too) */
static void OnWeaponSm(HfMod* mod, const HfEventInfo* info, void* user)
{
    OnWeapon(mod, info, user);
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar)) { g_heldRes = w->entity ? w->resource : 0; g_heldGun = w->entity; }
}
/* the gear types in her loadout this mission: her three weapons, what she holds, her items (backpack, support), each
 * second; a piece of gear with no type is logged once */
static void SeeGear(uint64_t res)
{
    if (!res) return;
    int c = CatOfRes(res);
    if (c >= 0) { g_seenCats |= 1u << c; return; }
    static uint64_t told[24];
    static int ntold;
    for (int i = 0; i < ntold; i++) if (told[i] == res) return;
    if (ntold < 24) { told[ntold++] = res; Log("her gear %016llx has no type (shared-mods.ini category.%016llx = <type> gives it one)", (unsigned long long)res, (unsigned long long)res); }
}
static void SeeLoadout(void)
{
    static double next;
    if (g_now < next) return;
    next = g_now + 1;
    for (int k = 1; k <= 3; k++) SeeGear(g_weaponRes[k]);
    SeeGear(g_heldRes);
    for (int k = 0; k < 4; k++) { uint8_t d[24]; uint32_t e = atomic_load(&g_myItems[k]); if (e && Descriptor(e, d)) SeeGear(Quad(d)); }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR || !s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}

/* 0.4.0: the gear type of a hit of hers, or -1. Hers: dealt by her Helldiver, by something she holds or carries, or
 * owned by her (a grenade's, a launcher's, a dog's blast names her as its owner). Its type: the dealer's resource
 * (kGear); dealt by her Helldiver itself, what she holds now. Each dealer's answer is kept 2 s. Hits of hers whose
 * dealer has no type are logged, a dozen kinds of them, to fill the table. */
static int TypeOfEntity(uint32_t e)
{
    uint8_t d[24];
    return e && Descriptor(e, d) ? CatOfRes(Quad(d)) : -1;
}
static int HitCat(const HfDamageEvent* d)
{
    uint32_t me = atomic_load(&g_avatar);
    if (!me) return -1;
    if (!NetOk(g_avatarNet)) MineHit(d);   /* how her Helldiver's network id is learned (the hit hook's word) */
    int ownedByMe = NetOk(g_avatarNet) && d->owner == g_avatarNet;
    if (NetOk(g_avatarNet) && d->dealer == g_avatarNet) return CatOfRes(g_heldRes);
    if (!NetOk(d->dealer) || hf->size < offsetof(HfApi, entity_of_network) + sizeof hf->entity_of_network) return ownedByMe ? CatOfRes(g_heldRes) : -1;
    static struct { uint32_t net; int cat; unsigned long long ms; } cache[32];
    static unsigned next;
    const unsigned long long now = GetTickCount64();
    for (int i = 0; i < 32; i++) if (cache[i].net == d->dealer && now - cache[i].ms < 2000) return cache[i].cat;
    uint32_t e = hf->entity_of_network(self, d->dealer);
    int cat = -1;
    if (e != 0xFFFFFFFFu && e)
    {
        int hers = e == me || Mine(e) || ownedByMe;
        if (hers) cat = e == me ? CatOfRes(g_heldRes) : TypeOfEntity(e);
        uint32_t by = 0;
        if (hers && cat < 0 && WielderOf(e, &by) && by && by != e && by != me) cat = TypeOfEntity(by);   /* a part of a weapon she holds */
        if (hers && cat < 0)
        {
            static struct { uint64_t res; uint32_t kind; } told[12];
            static int ntold;
            uint8_t dd[24];
            uint64_t res = Descriptor(e, dd) ? Quad(dd) : 0;
            int known = 0;
            for (int i = 0; i < ntold; i++) known |= told[i].res == res && told[i].kind == d->kind;
            if (!known && ntold < 12)
            {
                told[ntold].res = res; told[ntold].kind = d->kind; ntold++;
                Log("a hit of hers with no gear type: kind %u, dealer entity %u, resource %016llx (holding %016llx): shared-mods.ini category.%016llx = <type> would type it",
                    d->kind, e, (unsigned long long)res, (unsigned long long)g_heldRes, (unsigned long long)res);
            }
        }
    }
    unsigned at = next++ & 31;
    cache[at].net = d->dealer; cache[at].cat = cat; cache[at].ms = now;
    return cat;
}

/* gear damage (her hits, by their gear's type) and damage taken */
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)(void*)info;
    HfDamageEvent* d = &e->damage;
    if (!g_inMission || e->cancel || d->amount <= 0) return;
    uint32_t me = atomic_load(&g_avatar);
    if (!me) return;
    if (d->target == me)
    {
        if (g_taken >= 1) return;
        double a = floor(d->amount * (double)g_taken + 0.5);
        g_resisted++;
        g_resistedDamage += d->amount - a;
        d->amount = a < 1 ? 1 : (int32_t)a;
        return;
    }
    double more = LlDamage(d);
    if (more > 1) { double b = floor(d->amount * more + 0.5); d->amount = b > 2147483000.0 ? 2147483000 : (int32_t)b; }
    if (!g_anyDmg) return;
    int cat = HitCat(d);
    if (cat < 0 || g_dmg[cat] == 1) return;
    double a = floor(d->amount * (double)g_dmg[cat] + 0.5);
    g_catHits[cat]++;
    g_catExtra[cat] += a - d->amount;
    d->amount = a > 2147483000.0 ? 2147483000 : (int32_t)a;
}

/* armour penetration: her projectiles' hits (the game's hit calculation, kb_hits.h), each of the hit's three values up */
static void HitBefore(KbHitCall* c)
{
    if (c->kind != KB_HIT_CALC || !g_anyAp || !g_inMission) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80), owner = Word(h + 0x100);
    if (kind != 0 || !target || target == me) return;
    if (!(dealer == me || (owner == me && (!dealer || Mine(dealer))))) return;
    int cat = dealer == me || !dealer ? CatOfRes(g_heldRes) : TypeOfEntity(dealer);
    float ap = cat >= 0 ? g_ap[cat] : 0;
    if (ap <= 0) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] + ap > 10 ? (c->saved[k] > 10 ? c->saved[k] : 10) : c->saved[k] + ap;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    g_pierced++;
    g_catPierced[cat]++;
}

/* a mod whose gear type was not in her last mission's loadout (only once a mission has shown her loadout) */
static int Inactive(int m) { int c = kMods[m].cat; return g_lastCats && c != C_DIVER && c != C_ABILITY && !(g_lastCats >> c & 1); }
static void Fitted(const Loadout* l, char* out, size_t size)
{
    out[0] = 0;
    for (int s = 0; l && s < SLOTS; s++)
        if (l->slot[s] >= 0)
        {
            size_t n = strlen(out);
            snprintf(out + n, size - n, "%s%s %d", n ? ", " : "", kMods[l->slot[s]].name, RankOf(g_copies[l->slot[s]]));
        }
    if (!out[0]) snprintf(out, size, "nothing");
}

/* ---- reinforcement log (research for a stealth-extraction bonus; logs only, changes nothing) ----------------------
 * Every enemy reinforcement (a bug breach, an Automaton or Illuminate dropship) goes through the director's encounter
 * update: PickReinforcementComposition (game.dll+0x957E10) picks what comes for a place, DispatchReinforcement
 * (+0x8B7900) sends it. Both are hooked through HellForge's named hooks and pass on unchanged; each call is logged with
 * the mission time, its arguments, a dump of what DispatchReinforcement's third argument points at, and the caller.
 * Stratagem beacons (the extraction's among them) are logged beside them, so a mission's log shows which
 * reinforcements came from alerts and which from objectives or the extraction. */
static HfFn_PickReinforcementComposition g_pickOrig;
static HfFn_DispatchReinforcement g_dispatchOrig;
static unsigned g_picks, g_dispatches;
static double g_missionAt;
static uintptr_t GameRva(uintptr_t a)
{
    static uintptr_t base;
    if (!base) base = hf->module_base("game.dll", NULL);
    return base && a >= base && a < base + 0x6000000 ? a - base : 0;
}
static uint32_t PickDetour(void* hivemind, void* rdx, const float* position, uint32_t r9)
{
    uint32_t r = g_pickOrig(hivemind, rdx, position, r9);
    if (g_inMission && g_picks++ < 200)
    {
        float p[3] = {0, 0, 0};
        if (position) hf->read((uintptr_t)position, p, sizeof p);
        Log("reinforce pick #%u at %.1f s: composition %u for %.1f %.1f %.1f (rdx %p, r9 %08x, from game+%llx)", g_picks, g_now - g_missionAt, r, (double)p[0],
            (double)p[1], (double)p[2], rdx, r9, (unsigned long long)GameRva((uintptr_t)__builtin_return_address(0)));
    }
    return r;
}
static float DispatchDetour(void* encounters, uint32_t rdx, void* r8)
{
    uint8_t before[0x38], after[0x38];
    uintptr_t recs = 0, rec = 0;
    int haveRec = encounters && hf->read((uintptr_t)encounters + 0x978, &recs, 8) == 0 && recs && hf->read((rec = recs + (uintptr_t)rdx * 0x38), before, sizeof before) == 0;
    float t = g_dispatchOrig(encounters, rdx, r8);
    if (g_inMission && haveRec && hf->read(rec, after, sizeof after) == 0)
    {
        uint32_t kind, source, sentB, sentA;
        memcpy(&kind, before + 0x0C, 4); memcpy(&source, before + 0x10, 4); memcpy(&sentB, before + 0x2C, 4); memcpy(&sentA, after + 0x2C, 4);
        if (g_dispatches < 200)
            Log("encounter %u (kind %u, source %08x): deliveries %u -> %u%s", rdx, kind, source, sentB, sentA, sentA > sentB ? "  << SENT" : "");
    }
    if (g_inMission && g_dispatches++ < 200)
    {
        uint32_t w[16];
        memset(w, 0, sizeof w);
        int ok = r8 && hf->read((uintptr_t)r8, w, sizeof w) == 0;
        char dump[200] = "";
        for (int i = 0; ok && i < 16; i++) { size_t l = strlen(dump); snprintf(dump + l, sizeof dump - l, "%s%08x", i ? " " : "", w[i]); }
        Log("REINFORCEMENT #%u at %.1f s: dispatch rdx %08x, r8 %p [%s], returns %.2f s (from game+%llx)", g_dispatches, g_now - g_missionAt, rdx, r8,
            ok ? dump : "unread", (double)t, (unsigned long long)GameRva((uintptr_t)__builtin_return_address(0)));
    }
    return t;
}
/* TriggerEncounter (game.dll+0x8F6990, 9 arguments: game mode, kind, position, entity, source entity, a second position,
 * a force byte, min and max distance): every encounter request goes through it, and its caller tells an enemy's alert
 * (the AI wrappers 0x4B01D0..0x4B0370, the AI event handler 0x39F3D0) from an objective's or the extraction's. Logged
 * from an assembly stub that keeps the call as it came (the arguments read from the caller's stack). */
__attribute__((used)) void* g_triggerOrig;
static unsigned g_triggers;
__attribute__((used)) void TriggerLog(uintptr_t ret, uint32_t kind, uintptr_t pos, uintptr_t sp)
{
    if (!g_inMission || g_triggers++ >= 300) return;
    float p[3] = {0, 0, 0};
    uint32_t source = 0;
    uint8_t force = 0;
    float mn = 0, mx = 0;
    if (pos) hf->read(pos, p, sizeof p);
    hf->read(sp + 0x28, &source, 4);
    hf->read(sp + 0x38, &force, 1);
    hf->read(sp + 0x40, &mn, 4);
    hf->read(sp + 0x48, &mx, 4);
    Log("encounter request #%u at %.1f s: kind %u at %.1f %.1f %.1f, source entity %08x, force %u, distance %.0f..%.0f (from game+%llx)", g_triggers,
        g_now - g_missionAt, kind, (double)p[0], (double)p[1], (double)p[2], source, force, (double)mn, (double)mx, (unsigned long long)GameRva(ret));
}
void TriggerStub(void);
__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl TriggerStub\n"
    "TriggerStub:\n"
    "    push rcx\n"
    "    push rdx\n"
    "    push r8\n"
    "    push r9\n"
    "    sub rsp, 0x68\n"
    "    movdqu [rsp+0x20], xmm0\n"
    "    movdqu [rsp+0x30], xmm1\n"
    "    movdqu [rsp+0x40], xmm2\n"
    "    movdqu [rsp+0x50], xmm3\n"
    "    lea r9, [rsp+0x88]\n"          /* the caller's rsp at entry: the return address at +0, the 5th argument at +0x28 */
    "    mov rcx, [r9]\n"
    "    mov r8, [rsp+0x70]\n"          /* the saved r8: the position */
    "    mov edx, [rsp+0x78]\n"         /* the saved rdx: the kind */
    "    call TriggerLog\n"
    "    movdqu xmm0, [rsp+0x20]\n"
    "    movdqu xmm1, [rsp+0x30]\n"
    "    movdqu xmm2, [rsp+0x40]\n"
    "    movdqu xmm3, [rsp+0x50]\n"
    "    add rsp, 0x68\n"
    "    pop r9\n"
    "    pop r8\n"
    "    pop rdx\n"
    "    pop rcx\n"
    "    jmp qword ptr [rip + g_triggerOrig]\n"
    ".att_syntax prefix\n");

static void OnStratagemLog(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (!g_inMission) return;
    Log("stratagem %u%s called at %.1f s, at %.1f %.1f %.1f", e->type,
        e->type == HF_STRATAGEM_EXTRACTION_BEACON || e->type == HF_STRATAGEM_EMERGENCY_EXTRACTION_BEACON || e->type == HF_STRATAGEM_IMMEDIATE_EXTRACTION_BEACON ? " (EXTRACTION)" : "",
        g_now - g_missionAt, (double)e->position[0], (double)e->position[1], (double)e->position[2]);
}
static void ReinforceLogInit(void)
{
    int a = hf_hook_PickReinforcementComposition(self, PickDetour, &g_pickOrig, 0);
    int b = hf_hook_DispatchReinforcement(self, DispatchDetour, &g_dispatchOrig, 0);
    hf->subscribe(self, HF_ON_STRATAGEM, OnStratagemLog, NULL, 0);
    uintptr_t game = hf->module_base("game.dll", NULL);
    const char* why = !game ? "no game.dll" : !hf->code_matches(game + 0x8F6990, "40 55 53 57 41 55 41 57 48 8D AC 24 F0 F6 FF FF") ? "not the reviewed code"
                    : hf->hook(self, game + 0x8F6990, (void*)TriggerStub, &g_triggerOrig) || !g_triggerOrig ? "refused" : NULL;
    Log("encounter-request log (TriggerEncounter): %s", why ? why : "on");
    Log("reinforcement log: pick hook %s, dispatch hook %s", a == 0 && g_pickOrig ? "on" : "REFUSED", b == 0 && g_dispatchOrig ? "on" : "REFUSED");
}

static void MissionStart(void)
{
    if (g_picks || g_dispatches) Log("reinforcement log: %u picks, %u dispatches last mission", g_picks, g_dispatches);
    g_picks = g_dispatches = g_triggers = 0;
    g_missionAt = g_now;
    g_kills = g_heavies = g_resisted = g_pierced = 0;
    g_resistedDamage = 0;
    g_settled = 0;
    memset(g_found, 0, sizeof g_found);
    g_kits = KitsInstalled();
    ActingKit(g_acting);
    g_taken = 1;
    for (int c = 0; c < C_N; c++) { g_dmg[c] = 1; g_ap[c] = 0; g_catHits[c] = g_catPierced[c] = 0; g_catExtra[c] = 0; }
    g_anyDmg = g_anyAp = 0;
    g_seenCats = 0;
    char hd[128], kit[128];
    int lock = 0;
    AcquireSRWLockShared(&g_lock);
    const Loadout* l = Hd();
    for (int s = 0; s < SLOTS; s++)
    {
        int m = l->slot[s];
        if (m < 0) continue;
        float e = Effect(m, RankOf(g_copies[m]));
        if (kMods[m].kind == K_DAMAGE) { g_dmg[kMods[m].cat] *= 1 + e; g_anyDmg = 1; }
        if (kMods[m].kind == K_LOCK_LOAD) lock = 1;
        if (kMods[m].kind == K_RESIST) g_taken *= 1 - e;
        if (kMods[m].kind == K_PIERCE) { g_ap[kMods[m].cat] += e; g_anyAp = 1; }
    }
    Fitted(l, hd, sizeof hd);
    Fitted(KitOf(g_acting, 0), kit, sizeof kit);
    ReleaseSRWLockShared(&g_lock);
    if (lock && !strcmp(g_acting, "hina")) { lock = 0; Log("Lock & Load: Hina has it already, so the mod rests"); }
    LlMission(lock);
    Log("mission start: Helldiver %s (damage taken x%.2f)%s%s%s%s", hd, (double)g_taken,
        g_kits ? "; kit " : "; no kit installed", g_kits ? (g_acting[0] ? g_acting : "none acting") : "", g_kits && g_acting[0] ? ": " : "", g_kits && g_acting[0] ? kit : "");
}

/* ---- the shop: a copy bought with the game's own currencies ------------------------------------------------------------
 * A price is paid in parts (kb_wallet.h: at most 5,000 requisition at once), one at a time; each part paid is saved, and the
 * copy is given with the last. A part refused stops it: what was paid stays towards that mod. On the ship only. */
static atomic_int g_buyAsk;             /* mod + 1: the screen's click, taken by the game thread */
static atomic_int g_buying;             /* mod + 1 while its payments run */
static atomic_int g_shopOpen;           /* on the ship, with the balances read */
static atomic_llong g_haveReq, g_haveCommon;
static int g_part, g_partAmount;        /* the payment out: which currency (0, 1), how much */
static char g_shopSay[120];             /* for the screen, under g_lock */
static atomic_int g_shopSaid;
static void ShopSay(const char* fmt, ...)
{
    char b[120];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    Log("shop: %s", b);
    AcquireSRWLockExclusive(&g_lock);
    memcpy(g_shopSay, b, sizeof g_shopSay);
    ReleaseSRWLockExclusive(&g_lock);
    atomic_store(&g_shopSaid, 1);
}
static int Left(int m, int currency) { int l = s_price[kMods[m].rarity][currency] - g_paid[m][currency]; return l > 0 ? l : 0; }
static int Sold(int m) { return !Given(m) && (s_price[kMods[m].rarity][0] || s_price[kMods[m].rarity][1]); }
static void ShopNext(int m)
{
    int samples = Left(m, 1), requisition = Left(m, 0);
    if (!samples && !requisition)
    {
        AcquireSRWLockExclusive(&g_lock);
        g_paid[m][0] = g_paid[m][1] = 0;
        if (g_copies[m] < 9999) g_copies[m]++;
        int copies = g_copies[m];
        Publish();
        ReleaseSRWLockExclusive(&g_lock);
        atomic_store(&g_buying, 0);
        atomic_store(&g_dirty, 1);
        ShopSay("Bought: %s (%d cop%s, rank %d).", kMods[m].name, copies, copies == 1 ? "y" : "ies", RankOf(copies));
        return;
    }
    g_part = samples ? 1 : 0;
    g_partAmount = (int)KbPaySend(g_part ? KB_COMMON : KB_REQUISITION, (uint32_t)(samples ? samples : requisition));
    if (g_partAmount) return;
    atomic_store(&g_buying, 0);
    ShopSay("The payment could not be sent. Nothing more was taken.");
}
static void ShopTick(void)
{
    static double nextLook;
    int ship = kb_walletOn && hf->game_state(self) == HF_STATE_SHIP;
    if (g_now >= nextLook || !ship)
    {
        nextLook = g_now + 0.25;
        int64_t q = ship ? KbRequisition() : -1, c = ship ? KbCommon() : -1;
        atomic_store(&g_haveReq, q);
        atomic_store(&g_haveCommon, c);
        atomic_store(&g_shopOpen, q >= 0 && c >= 0);
    }
    int m = atomic_load(&g_buying) - 1, answer = KbPayAnswer();
    if (answer && m >= 0)
    {
        if (answer > 0)
        {
            AcquireSRWLockExclusive(&g_lock);
            g_paid[m][g_part] += g_partAmount;
            ReleaseSRWLockExclusive(&g_lock);
            Log("shop: %s: %d %s paid, %d requisition and %d common samples to go", kMods[m].name, g_partAmount, g_part ? "common samples" : "requisition", Left(m, 0), Left(m, 1));
            Save();
            ShopNext(m);
        }
        else
        {
            atomic_store(&g_buying, 0);
            ShopSay("The payment was refused%s.", g_paid[m][0] || g_paid[m][1] ? ": what you paid stays towards this mod" : ": nothing was taken");
        }
    }
    int ask = atomic_exchange(&g_buyAsk, 0) - 1;
    if (ask < 0 || ask >= M_N || atomic_load(&g_buying)) return;
    if (!ship) { ShopSay("The shop is open on your ship only."); return; }
    if (!Sold(ask) || RankOf(g_copies[ask]) >= RANK_MAX) return;
    if (KbRequisition() < Left(ask, 0)) { ShopSay("Not enough requisition: it costs %d.", Left(ask, 0)); return; }
    if (KbCommon() < Left(ask, 1)) { ShopSay("Not enough common samples: it costs %d.", Left(ask, 1)); return; }
    atomic_store(&g_buying, ask + 1);
    ShopNext(ask);
}
/* 13000 -> "13,000" */
static const char* Thousands(long long v, char out[24])
{
    if (v >= 1000) snprintf(out, 24, "%lld,%03lld", v / 1000, v % 1000);
    else snprintf(out, 24, "%lld", v);
    return out;
}
static void PriceText(int m, char* out, size_t size)
{
    char q[24];
    int r = Left(m, 0), c = Left(m, 1);
    if (r && c) snprintf(out, size, "%s REQ + %d SAMPLES", Thousands(r, q), c);
    else if (c) snprintf(out, size, "%d SAMPLES", c);
    else snprintf(out, size, "%s REQ", Thousands(r, q));
}

/* ---- the screen: the SHARED MODS tab of the kits' options screen (kb_extras.h), or Shared Mods' own -------------- */
static int g_filter = -1;           /* the gear type the list shows (-1: all) */
static float g_gridScroll;
static int g_sel = -1;              /* the slot chosen: section x SLOTS + slot (-1: a pick goes to the first empty one) */
static LONG g_seenOpens = -1, g_seenCloses = -1;
static double g_msgUntil, g_clock;
static char g_msg[120];
static int g_confirm = -1;          /* the mod whose BUY was clicked once */
static double g_confirmUntil;
static int In(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
static void Say(const char* m) { snprintf(g_msg, sizeof g_msg, "%s", m); g_msgUntil = g_clock + 3; }
static void Pips(const HfDraw* d, float x, float y, int rank, HfColour on, HfColour off)
{
    for (int i = 0; i < RANK_MAX + 1; i++) d->rect(x + i * 14, y - 4, x + i * 14 + 9, y + 4, i <= rank ? on : off, 0, 0);
}
typedef struct Ui { const HfDraw* d; const HfInput* in; float a; HfColour yellow, white, grey, ink, dim, red, rar[3]; int click, rclick; const char* tip; } Ui;

/* one loadout's four slots, in a row from y; section 0 the Helldiver's, 1 the kit's. 1: changed */
static int Slots(Ui* u, Loadout* l, int section, const char* label, int capacity, float x0, float x1, float y)
{
    const HfDraw* d = u->d;
    const HfInput* in = u->in;
    int used = Used(l), changed = 0;
    char head[96];
    snprintf(head, sizeof head, "CAPACITY %d / %d", used, capacity);
    d->text(x0, y, label, 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u->yellow);
    d->text(x1, y, head, 18, HF_FACE_TITLE, HF_ALIGN_RIGHT, used > capacity ? u->red : u->grey);
    const float sy0 = y + 20, sh = 104, gap = 14, sw = (x1 - x0 - gap * (SLOTS - 1)) / SLOTS;
    const uint32_t A = (uint32_t)(u->a * 255);
    for (int s = 0; s < SLOTS; s++)
    {
        float cx0 = x0 + s * (sw + gap), cx1 = cx0 + sw, cy1 = sy0 + sh;
        int m = l->slot[s], over = In(in, cx0, sy0, cx1, cy1), sel = g_sel == section * SLOTS + s;
        d->rect(cx0, sy0, cx1, cy1, HF_RGBA(24, 26, 28, A), sel ? u->yellow : over ? u->white : m >= 0 ? u->rar[kMods[m].rarity] : u->dim, sel ? 3 : 2);
        if (m >= 0)
        {
            int rank = RankOf(g_copies[m]);
            char e[48], c[24];
            snprintf(e, sizeof e, kMods[m].what, (double)Shown(m, rank));
            snprintf(c, sizeof c, "%d", Cost(m, rank));
            d->rect(cx0, sy0, cx1, sy0 + 6, u->rar[kMods[m].rarity], 0, 0);
            d->text(cx0 + 14, sy0 + 30, kMods[m].name, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, u->white);
            d->text(cx1 - 14, sy0 + 30, c, 20, HF_FACE_TITLE, HF_ALIGN_RIGHT, u->grey);
            d->text(cx0 + 14, sy0 + 62, e, 18, HF_FACE_BODY, HF_ALIGN_LEFT, u->white);
            d->text(cx1 - 14, sy0 + 88, Inactive(m) ? "NOT IN LAST LOADOUT" : kCatName[kMods[m].cat], 14, HF_FACE_TITLE, HF_ALIGN_RIGHT, Inactive(m) ? u->red : u->grey);
            Pips(d, cx0 + 14, sy0 + 88, rank, u->rar[kMods[m].rarity], Given(m) ? 0 : u->dim);
        }
        else d->text((cx0 + cx1) / 2, (sy0 + cy1) / 2, sel ? "PICK A MOD BELOW" : "EMPTY", 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, sel ? u->yellow : u->grey);
        if (!over) continue;
        u->tip = m >= 0 ? "Click: choose this slot (a mod picked below goes here). Right click: take the mod out."
                        : "Click: choose this slot, then pick a mod below.";
        if (u->click) g_sel = sel ? -1 : section * SLOTS + s;
        if (u->rclick && m >= 0) { l->slot[s] = -1; changed = 1; }
    }
    return changed;
}

static void TabBody(const HfDraw* d, const HfInput* in, float dt, const KbOpBox* box, const char* kit, const char* kitName)
{
    KbExtras* x = kb_extras;
    if (x && x->opens != g_seenOpens) { g_seenOpens = x->opens; g_sel = -1; g_msgUntil = 0; g_confirm = -1; }
    g_clock += dt;
    const float a = box->alpha;
    const uint32_t A = (uint32_t)(a * 255);
    Ui u = {d, in, a, HF_RGBA(255, 232, 0, A), HF_RGBA(240, 240, 240, A), HF_RGBA(150, 154, 158, A), HF_RGBA(14, 16, 18, A), HF_RGBA(60, 64, 68, A),
            HF_RGBA(220, 70, 60, A), {0, 0, 0}, (in->pressed & HF_MOUSE_LEFT) != 0, (in->pressed & HF_MOUSE_RIGHT) != 0, box->tip};
    for (int i = 0; i < 3; i++) u.rar[i] = Fade(kRarityRgb[i], a);
    const float x0 = box->x0, y0 = box->y0, x1 = box->x1, y1 = box->y1, W = x1 - x0;
    const int kits = KitsInstalled();
    d->rect(x0, y0, x1, y1, HF_RGBA(14, 16, 18, (uint32_t)(238 * a)), u.yellow, 2);
    d->rect(x0, y0, x1, y0 + 64, u.yellow, 0, 0);
    d->text(x0 + 28, y0 + 32, "SHARED MODS", 34, HF_FACE_TITLE, HF_ALIGN_LEFT, u.ink);
    d->text(x1 - 28, y0 + 32, kits ? (kit[0] ? (kitName[0] ? kitName : kit) : "NO KIT PICKED") : "HELLDIVER", 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, u.ink);

    AcquireSRWLockExclusive(&g_lock);
    if (atomic_exchange(&g_shopSaid, 0)) Say(g_shopSay);
    if (g_confirm >= 0 && g_clock > g_confirmUntil) g_confirm = -1;
    const int buying = atomic_load(&g_buying) - 1, shop = atomic_load(&g_shopOpen);
    Loadout* hd = Hd();
    Loadout* kl = kits && kit[0] ? KitOf(kit, 0) : NULL;
    Loadout blank;                  /* a kit not fitted yet: its slots shown empty, made on its first mod */
    Empty(&blank, kit);
    int changed = Slots(&u, hd, 0, "HELLDIVER", s_capacity, x0 + 28, x1 - 28, y0 + 92);
    float gy0 = y0 + 92 + 20 + 104 + 30;
    if (kits)
    {
        if (kit[0]) changed |= Slots(&u, kl ? kl : &blank, 1, "KIT (this character's four)", s_kitCapacity, x0 + 28, x1 - 28, gy0);
        else d->text(x0 + 28, gy0, "KIT: pick a character in the column to fit its kit mods.", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u.yellow);
        gy0 += kit[0] ? 20 + 104 + 30 : 40;
    }

    /* every mod: found (its copies and rank), carried this mission, or not found yet; kit mods only with a kit installed */
    d->text(x0 + 28, gy0, "MODS", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u.yellow);
    if (shop)
    {
        char q[24], bal[96];
        snprintf(bal, sizeof bal, "REQUISITION %s   |   COMMON SAMPLES %lld", Thousands(atomic_load(&g_haveReq), q), (long long)atomic_load(&g_haveCommon));
        d->text(x1 - 28, gy0, bal, 18, HF_FACE_TITLE, HF_ALIGN_RIGHT, u.white);
    }
    d->rect(x0 + 28, gy0 + 14, x1 - 28, gy0 + 16, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    gy0 += 28;
    /* 0.4.0: a chip a gear type (ALL first), wrapping; the list below shows the chosen type's mods */
    {
        float cx = x0 + 28, cy = gy0;
        for (int c = -1; c < C_N; c++)
        {
            int any = c < 0;
            for (int m = 0; m < M_N && !any; m++) any = kMods[m].cat == c && (kMods[m].scope == SCOPE_HD || kits);
            if (!any) continue;
            const char* label = c < 0 ? "ALL" : kCatName[c];
            float w = 22 + 9.5f * (float)strlen(label);
            if (cx + w > x1 - 28) { cx = x0 + 28; cy += 34; }
            int on = g_filter == c, over = In(in, cx, cy, cx + w, cy + 28);
            int dim = c >= 0 && g_lastCats && c != C_DIVER && c != C_ABILITY && !(g_lastCats >> c & 1);
            d->rect(cx, cy, cx + w, cy + 28, on ? u.yellow : HF_RGBA(24, 26, 28, A), on ? u.yellow : over ? u.white : u.dim, 2);
            d->text(cx + w / 2, cy + 14, label, 15, HF_FACE_TITLE, HF_ALIGN_CENTRE, on ? u.ink : dim ? u.grey : u.white);
            if (over) { u.tip = c < 0 ? "Every mod." : "This type's mods only (a mod works only on gear of its type)."; if (u.click) { g_filter = c; g_gridScroll = 0; } }
            cx += w + 8;
        }
        gy0 = cy + 42;
    }
    const int cols = W > 1000 ? 4 : 3;
    const float gap = 14, gw = (W - 56 - gap * (cols - 1)) / cols, gh = 164;
    int shown = 0;
    const float gridTop = gy0, gridBottom = y1 - 70;
    if (in->x >= x0 && in->x < x1 && in->y >= gridTop && in->y < gridBottom) g_gridScroll -= in->wheel * (gh + gap);
    int listed = 0;
    for (int m = 0; m < M_N; m++) listed += !(kMods[m].scope == SCOPE_KIT && !kits) && (g_filter < 0 || kMods[m].cat == g_filter);
    float most = ((listed + cols - 1) / cols) * (gh + gap) - (gridBottom - gridTop);
    if (g_gridScroll > most) g_gridScroll = most;
    if (g_gridScroll < 0) g_gridScroll = 0;
    for (int m = 0; m < M_N; m++)
    {
        if (kMods[m].scope == SCOPE_KIT && !kits) continue;
        if (g_filter >= 0 && kMods[m].cat != g_filter) continue;
        float cx0 = x0 + 28 + (shown % cols) * (gw + gap), cy0 = gy0 + (shown / cols) * (gh + gap) - g_gridScroll, cx1 = cx0 + gw, cy1 = cy0 + gh;
        shown++;
        if (cy0 < gridTop - 1 || cy1 > gridBottom) continue;
        int copies = g_copies[m], rank = RankOf(copies), have = copies > 0, over = In(in, cx0, cy0, cx1, cy1);
        Loadout* l = kMods[m].scope == SCOPE_HD ? hd : kl;
        int fittedAt = -1;
        for (int s = 0; l && s < SLOTS; s++) if (l->slot[s] == m) fittedAt = s;
        HfColour rc = u.rar[kMods[m].rarity];
        d->rect(cx0, cy0, cx1, cy1, HF_RGBA(24, 26, 28, A), over && have ? u.white : fittedAt >= 0 ? u.yellow : have ? rc : u.dim, fittedAt >= 0 ? 3 : 2);
        d->rect(cx0, cy0, cx1, cy0 + 6, have ? rc : u.dim, 0, 0);
        char tag[40], e[64], p[64];
        snprintf(tag, sizeof tag, "%s  %s", kRarity[kMods[m].rarity], kMods[m].scope == SCOPE_KIT ? "KIT" : kCatName[kMods[m].cat]);
        d->text(cx0 + 14, cy0 + 26, tag, 15, HF_FACE_TITLE, HF_ALIGN_LEFT, have ? rc : u.grey);
        if (fittedAt >= 0) d->text(cx1 - 14, cy0 + 26, "FITTED", 15, HF_FACE_TITLE, HF_ALIGN_RIGHT, u.yellow);
        d->text(cx0 + 14, cy0 + 52, kMods[m].name, strlen(kMods[m].name) > 20 ? 19.0f : 22.0f, HF_FACE_TITLE, HF_ALIGN_LEFT, have ? u.white : u.grey);
        snprintf(e, sizeof e, kMods[m].what, (double)Shown(m, rank < 0 ? 0 : rank));
        d->text(cx0 + 14, cy0 + 78, e, 17, HF_FACE_BODY, HF_ALIGN_LEFT, have ? u.white : u.grey);
        if (g_pending[m]) snprintf(p, sizeof p, "+%d carried: extract to keep", g_pending[m]);
        else if (!have) snprintf(p, sizeof p, Given(m) ? "beat Hina to get it" : "not found yet");
        else if (Given(m)) snprintf(p, sizeof p, "no ranks  |  cost %d", Cost(m, rank));
        else if (rank < RANK_MAX) snprintf(p, sizeof p, "%d / %d copies  |  cost %d", copies, CopiesFor(rank + 1), Cost(m, rank));
        else snprintf(p, sizeof p, "%d copies  |  cost %d", copies, Cost(m, rank));
        if (have && Inactive(m)) snprintf(p, sizeof p, "not in loadout  |  cost %d", Cost(m, rank));
        if (have) Pips(d, cx0 + 14, cy0 + 104, rank, rc, Given(m) ? 0 : u.dim);
        d->text(cx0 + (have ? 104 : 14), cy0 + 104, p, 15, HF_FACE_BODY, HF_ALIGN_LEFT, g_pending[m] ? u.yellow : u.grey);
        /* the BUY row: two clicks, so a slip buys nothing */
        if (Sold(m))
        {
            const float by0 = cy0 + 124, by1 = cy0 + 154;
            const int most_ = rank >= RANK_MAX, can = shop && !most_ && buying < 0, overBuy = In(in, cx0 + 14, by0, cx1 - 14, by1);
            const int poor = shop && (atomic_load(&g_haveReq) < Left(m, 0) || atomic_load(&g_haveCommon) < Left(m, 1));
            char price[48], label[72];
            PriceText(m, price, sizeof price);
            if (most_) snprintf(label, sizeof label, "MAX RANK");
            else if (buying == m) snprintf(label, sizeof label, "BUYING...");
            else if (!shop) snprintf(label, sizeof label, "BUY ON YOUR SHIP");
            else if (g_confirm == m) snprintf(label, sizeof label, "CLICK AGAIN TO BUY");
            else snprintf(label, sizeof label, "%s %s", g_paid[m][0] || g_paid[m][1] ? "FINISH:" : "BUY:", price);
            const int hot = can && !poor;
            d->rect(cx0 + 14, by0, cx1 - 14, by1, g_confirm == m && hot ? u.yellow : HF_RGBA(34, 37, 40, A), hot ? (overBuy ? u.white : u.yellow) : u.dim, 2);
            d->text((cx0 + cx1) / 2, (by0 + by1) / 2, label, 15, HF_FACE_TITLE, HF_ALIGN_CENTRE, g_confirm == m && hot ? u.ink : hot ? u.white : poor && can ? u.red : u.grey);
            if (overBuy)
            {
                u.tip = most_ ? "All its copies found: nothing left to buy." : !shop ? "The shop is open on your ship only."
                      : poor ? "Not enough requisition or common samples for it."
                             : "Buys one copy with your own requisition and common samples. Click twice.";
                if (u.click && hot)
                {
                    if (g_confirm == m) { g_confirm = -1; atomic_store(&g_buyAsk, m + 1); }
                    else { g_confirm = m; g_confirmUntil = g_clock + 4; }
                }
                continue;
            }
        }
        if (!over) continue;
        u.tip = !have && Given(m) ? "Hina leaves it when you beat her. It has no ranks and is not sold."
              : !have ? (kMods[m].rarity == R_RARE ? "A rare drop from kills (heavies drop more): kept as soon as it drops."
                                                   : "A drop from kills (heavies drop more): carried until the mission ends, kept if it ends well.")
              : fittedAt >= 0 && Given(m) ? "Fitted. Click: take it out."
              : fittedAt >= 0 ? "Fitted. Click: take it out. A copy found again ranks it up."
              : kMods[m].scope == SCOPE_KIT && !kit[0] ? "A kit mod: pick a character in the column first."
                                                        : "Click: fit it (the slot chosen above, else the first empty one).";
        if (!(u.click || u.rclick) || !have) continue;
        int section = kMods[m].scope == SCOPE_HD ? 0 : 1;
        if (section == 1 && !kit[0]) continue;
        if (section == 1 && !l) { l = kl = KitOf(kit, 1); if (!l) { Say("No room left for another kit's loadout."); continue; } }
        if (fittedAt >= 0) { l->slot[fittedAt] = -1; changed = 1; continue; }
        if (u.rclick) continue;
        int s = g_sel >= 0 && g_sel / SLOTS == section ? g_sel % SLOTS : -1;
        for (int t = 0; s < 0 && t < SLOTS; t++) if (l->slot[t] < 0) s = t;
        if (s < 0) { Say("All four slots are full: choose one above to swap, or right click one to empty it."); continue; }
        int old = l->slot[s];
        l->slot[s] = (int8_t)m;
        if (Used(l) > (section ? s_kitCapacity : s_capacity)) { l->slot[s] = (int8_t)old; Say("Not enough capacity for it."); continue; }
        g_sel = -1;
        changed = 1;
    }
    if (changed) { Publish(); atomic_store(&g_dirty, 1); }
    ReleaseSRWLockExclusive(&g_lock);

    /* the footer */
    const char* tip = g_msgUntil > g_clock ? g_msg : u.tip;
    d->rect(x0 + 2, y1 - 66, x1 - 2, y1 - 64, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    if (tip) d->text(x0 + 28, y1 - 42, tip, 19, HF_FACE_BODY, HF_ALIGN_LEFT, g_msgUntil > g_clock ? u.yellow : u.white);
    d->text(x0 + 28, y1 - 18, "Applies from the next mission  |  Click a mod to fit or take it out  |  Esc: close and save", 17, HF_FACE_BODY, HF_ALIGN_LEFT, u.grey);
}

/* ---- given mods ----------------------------------------------------------------------------------------------------
 * Another mod gives one by a line with its key in shared-mods-grants.txt, beside the save. Looked for each second and
 * taken away once read, so it does not matter which of the two mods is installed first. */
static void Grants(void)
{
    static double next;
    if (g_now < next || !g_save[0]) return;
    next = g_now + 1;
    char path[MAX_PATH * 2], line[128];
    wchar_t w[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s", g_save);
    char* cut = strrchr(path, '\\');
    if (!cut) return;
    snprintf(cut, sizeof path - (size_t)(cut - path), "\\shared-mods-grants.txt");
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, MAX_PATH * 2) || GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES) return;
    FILE* f = OpenUtf8(path, L"r");
    if (!f) return;
    int got = -1;
    while (fgets(line, sizeof line, f))
    {
        int m = ModByKey(Trim(line));
        if (m < 0 || !Given(m)) continue;
        AcquireSRWLockExclusive(&g_lock);
        int had = g_copies[m] > 0;
        g_copies[m] = 1;
        ReleaseSRWLockExclusive(&g_lock);
        Log("given: %s%s", kMods[m].name, had ? " (owned already)" : "");
        if (!had) got = m;
    }
    fclose(f);
    if (got >= 0)
    {
        char title[64];
        Save();
        snprintf(title, sizeof title, "NEW HELLDIVER MOD: %s", kMods[got].name);
        Notice(R_RARE, title, "Yours for good. Fit it on the Shared Mods tab.");
    }
    if (!DeleteFileW(w)) { Log("shared-mods-grants.txt could not be taken away"); next = g_now + 600; }
}

/* ---- the frame ----------------------------------------------------------------------------------------------------- */
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    KbOptionsTick();                   /* the screen's pick and kits.ini, as the host */
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission) { MyItems(); SeeLoadout(); LlFrame(g_heldGun); }
    Grants();
    if (game) ShopTick();
    if (inMission != g_inMission)
    {
        g_inMission = inMission;
        if (inMission) MissionStart();
        else
        {
            g_endWait = 600;   /* the exit hook may come a little after the state changed */
            if (g_seenCats) { g_lastCats = g_seenCats; atomic_store(&g_dirty, 1); }
            Log("reinforcement log: %u picks, %u dispatches this mission", g_picks, g_dispatches);
            Log("this mission: %u common, %u uncommon, %u rare dropped; %u kept, %u lost so far this session", g_found[0], g_found[1], g_found[2], g_kept, g_lost);
        }
    }
    /* the exit hook settles; without it (or a mission it missed) carried mods are kept, and the log says so */
    if (g_endWait > 0 && (g_settled || --g_endWait == 0))
    {
        g_endWait = 0;
        if (!g_settled) Settle(1, "left the mission; the game's result was not seen, so kept");
    }
    KbExtras* x = kb_extras;
    if (x && x->closes != g_seenCloses) { if (g_seenCloses >= 0) atomic_store(&g_dirty, 1); g_seenCloses = x->closes; }
    if (atomic_exchange(&g_dirty, 0)) Save();
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0;
    uintptr_t g = hf->module_base("game.dll", &gameSize);
    if (!g || gameSize != 74727424u) { Log("REFUSED: game.dll is not build " BUILD "'s: no drops this session (fitting still works)"); return; }
    game = g;
    static int logged;
    if (!logged) { logged = 1; ReinforceLogInit(); }
    exe = hf->module_base("helldivers2.exe", NULL);
    const uintptr_t at = game + 0xACDF50;
    if (hf->code_matches(at, "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 18 FF FF FF") &&
        !hf->hook(self, at, (void*)OnExitHook, (void**)&OnExitReal))
        Log("the mission's end is read from the game's own exit (StateGame on_exit)");
    else Log("the mission's end can't be read (StateGame on_exit is not the reviewed code): carried mods are kept at every end");
    if (KbWalletInit()) Log("the shop is open on the ship: a copy costs %d requisition (common), %d (uncommon), %d and %d common samples (rare)", s_price[0][0], s_price[1][0], s_price[2][0], s_price[2][1]);
    else Log("the shop is closed: the game's purchase code is not the reviewed one");
    kb_hit_before = HitBefore;
    if (!HitsInstall("Armor Piercing")) Log("the hit hook is not in: the Piercing mods do nothing this session");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (api->version < 17 || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show)
    {
        api->log(mod, "Shared Mods needs HellForge's screens (SDK 17): off");
        return 1;
    }
    g_rng ^= (uint64_t)GetTickCount64() * 0x2545F4914F6CDD1Dull;
    char path[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\shared-mods.ini", api->mod_folder(mod));
    ReadIni(path);
    BuildMods();
    const char* local = getenv("LOCALAPPDATA");
    if (local) snprintf(g_save, sizeof g_save, "%s\\HellForgeMods\\shared-mods.ini", local);
    Load();
    AcquireSRWLockExclusive(&g_lock);
    Publish();
    ReleaseSRWLockExclusive(&g_lock);
    /* the kits' options screen: hosted here (this mod's id, yui.aaa-shared-mods, sorts before every kit's, so it starts
     * first and every kit joins it: a kit of any kitbase, since the screen draws each kit's own rows), with this tab */
    if (KbOptionsHost(api, mod))
        api->log(mod, "the options screen: key %d opens it (120 is F9; options_key in HellForgeMods\\kits.ini), hosted here for every character kit, with the SHARED MODS tab%s%s",
                 g_opKey, g_opPickSaved[0] ? "; picked last time: " : "", g_opPickSaved);
    else api->log(mod, "the options screen is another mod's (or this HellForge has no screens): the SHARED MODS tab shows only if its host draws tabs");
    if (!KbExtraAdd("shared-mods", "SHARED MODS", TabBody)) api->log(mod, "the options screen's tabs are unavailable");
    if (Extras()) g_seenCloses = kb_extras->closes;
    HfScreen notice = {sizeof notice, "Shared Mods: a drop", 0, 0, NULL, NoticeDraw, NULL, NULL};
    g_notice = api->add_screen(mod, &notice);
    if (!g_notice) api->log(mod, "the drop notice can't be shown (modloader.log says why); drops are still logged");
    api->log(mod, "Shared Mods %s: drops %.1f%% a kill, %.1f%% a heavy (%.0f health and up); capacity %d (kits %d); save %s", VERSION, (double)(s_dropChance * 100),
             (double)(s_heavyChance * 100), (double)s_heavyHealth, s_capacity, s_kitCapacity, g_save);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) api->log(mod, "no game-loaded event: no drops");
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeaponSm, NULL, 0) &&
             api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, -10) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: no drops");
    return 0;
}
