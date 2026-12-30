/* Her loadout's picks (0.34.0; Yui: "give it a loadout of primary, backpack and support weapon", "present its
 * configuration like the stratagems", "at the game's own prices"). Included by stratagems.h ahead of upgrades.h.
 * A primary is bought for what its warbond page asks (medals: HellForge's copy of the game's catalogue, build 25480438).
 * Six are not sold for medals: Super Credits, or an edition (Sweeper, Double Freedom, Sai, Constitution, Knight, Hyena).
 * Those are hers for nothing when the player owns them, and not to be had when he does not (Yui: "just give them if the
 * premium checks found they owned it"), with upgrades = 0 too: read from the game's own inventory on the ship (GunLook).
 * A support weapon or backpack is the
 * stratagem that brings it: bought once, it is hers to call and hers to wear, for the ship's price.
 * Support weapons fed from a backpack or thrown away after a shot are left out: she would have one magazine. So are the
 * ones fired by holding a charge: the Railgun stayed in her hands for most of a minute at Hulks without a shot (in the
 * game), and the Epoch works the same way. */
#ifndef LOADOUT_H
#define LOADOUT_H
typedef struct LoGun { int gun, medals; const char* model; const char* name; uint32_t premium; } LoGun;   /* premium: its catalogue item (mixId), 0 none */
static const LoGun kPrimary[] = {   /* gun: its place in guns.h */
    {12, 0, "AR-23", "Liberator", 0}, {31, 40, "AR-23P", "Liberator Penetrator", 0}, {32, 20, "AR-23C", "Liberator Concussive", 0}, {38, 20, "AR-23A", "Liberator Carbine", 0},
    {39, 20, "AR-61", "Tenderizer", 0}, {45, 20, "BR-14", "Adjudicator", 0}, {36, 35, "AR-2", "Coyote", 0}, {35, 35, "AR-32", "Pacifier", 0}, {40, 35, "AR-11", "Arbitrator", 0},
    {41, 50, "AR-59", "Suppressor", 0}, {33, 35, "AR/GL-21", "One-Two", 0}, {34, 35, "StA-52", "Assault Rifle", 0}, {37, 35, "MA5C", "Assault Rifle", 0},
    {60, 8, "R-63", "Diligence", 0}, {61, 40, "R-63CS", "Diligence Counter Sniper", 0}, {2, 35, "R-2", "Amendment", 0}, {46, 0, "R-2124", "Constitution", 0xF80523DDu}, {56, 35, "R-6", "Deadeye", 0},
    {57, 0, "R-4", "Hyena", 0x850C35D4u}, {58, 35, "R-72", "Censor", 0}, {59, 35, "R/40-K", "Hot-shot Marksman Rifle", 0},
    {22, 0, "MP-98", "Knight", 0x80DD6F30u}, {62, 15, "SMG-37", "Defender", 0}, {63, 60, "SMG-72", "Pummeler", 0}, {26, 40, "SMG-32", "Reprimand", 0}, {27, 35, "SMG-203", "Gallant", 0},
    {23, 35, "SMG/FLAM-34", "Stoker", 0}, {24, 65, "StA-11", "SMG", 0}, {25, 50, "M7S", "SMG", 0},
    {14, 4, "SG-8", "Punisher", 0}, {1, 60, "SG-8S", "Slugger", 0}, {18, 60, "SG-8P", "Punisher Plasma", 0}, {16, 20, "SG-20", "Halt", 0}, {17, 20, "SG-451", "Cookout", 0}, {42, 20, "SG-225", "Breaker", 0},
    {43, 60, "SG-225SP", "Breaker Spray&Pray", 0}, {44, 60, "SG-225IE", "Breaker Incendiary", 0}, {19, 0, "SG-97", "Sweeper", 0x37879A69u}, {20, 0, "DBS-2", "Double Freedom", 0xCBAE1DBDu}, {21, 65, "M90A", "Shotgun", 0},
    {3, 20, "LAS-16", "Sickle", 0}, {51, 30, "LAS-5", "Scythe", 0}, {53, 35, "LAS-17", "Double-Edge Sickle", 0}, {54, 35, "LAS-13", "Trident", 0}, {55, 0, "LAS-12", "Sai", 0xF47A207Au},
    {64, 75, "PLAS-1", "Scorcher", 0}, {65, 80, "PLAS-101", "Purifier", 0}, {28, 50, "PLAS-39", "Accelerator Rifle", 0}, {29, 35, "VG-70", "Variable", 0},
    {47, 80, "CB-9", "Exploding Crossbow", 0}, {50, 60, "R-36", "Eruptor", 0}, {49, 80, "JAR-5", "Dominator", 0}, {48, 40, "FLAM-66", "Torcher", 0}, {13, 65, "GL-15", "Evictor", 0},
};
#define PRIMS ((int)(sizeof kPrimary / sizeof kPrimary[0]))
/* A support weapon: its stratagem, and its place in guns.h */
static const struct { int type, gun; } kSupport[] = {
    {HF_STRATAGEM_APW1_ANTIMATERIEL_RIFLE, 10}, {HF_STRATAGEM_LAS98_LASER_CANNON, 11}, {HF_STRATAGEM_MG43_MACHINE_GUN, 9},
    {HF_STRATAGEM_M105_STALWART, 8}, {HF_STRATAGEM_MG206_HEAVY_MACHINE_GUN, 6}, {HF_STRATAGEM_MGX42_BULLET_STORM, 78}, {HF_STRATAGEM_GL21_GRENADE_LAUNCHER, 83},
    {HF_STRATAGEM_GL52_DEESCALATOR, 84}, {HF_STRATAGEM_FLAM40_FLAMETHROWER, 5}, {HF_STRATAGEM_TX41_STERILIZER, 76}, {HF_STRATAGEM_40K_MELTAGUN, 77},
    {HF_STRATAGEM_ARC3_ARC_THROWER, 73}, {HF_STRATAGEM_S11_SPEARGUN, 85},
};
#define SUPS ((int)(sizeof kSupport / sizeof kSupport[0]))
/* A backpack: its stratagem, and its place in arsenal.h's kArPacks */
static const struct { int type, pack; } kPack[] = {
    {HF_STRATAGEM_SH32_SHIELD_GENERATOR_PACK, PACK_SHIELD}, {HF_STRATAGEM_B1_SUPPLY_PACK, PACK_SUPPLY}, {HF_STRATAGEM_AXAR23_GUARD_DOG, PACK_DOG}, {HF_STRATAGEM_AXLAS5_ROVER, PACK_ROVER},
    {HF_STRATAGEM_AXARC3_K9, PACK_K9}, {HF_STRATAGEM_AXFLAM75_HOT_DOG, PACK_HOTDOG}, {HF_STRATAGEM_AXTX13_DOG_BREATH, PACK_BREATH},
};
#define PACKS ((int)(sizeof kPack / sizeof kPack[0]))
static atomic_int g_loGun = -1, g_loSup, g_loPack;   /* her picks: a gun's place in guns.h (-1 her own SMG), and two stratagem types (0 none, her own) */
static uint8_t g_ownGun[PRIMS];
static atomic_int g_haveGun[PRIMS];     /* a premium one: 1 the player owns it, 0 not (or not read yet) */
static int PrimIndex(int gun) { for (int i = 0; i < PRIMS; i++) if (kPrimary[i].gun == gun) return i; return -1; }
static int SupIndex(int type) { for (int i = 0; i < SUPS; i++) if (kSupport[i].type == type) return i; return -1; }
static int PackIndex(int type) { for (int i = 0; i < PACKS; i++) if (kPack[i].type == type) return i; return -1; }
#endif
