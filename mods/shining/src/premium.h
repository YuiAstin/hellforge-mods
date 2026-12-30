/* Premium content (0.34.0; Yui: "yes put it on all of them"). HellForge's rule for mods (its modding/concepts.md, "Premium
 * content"): what Arrowhead sells is a player's only when he bought it in the normal game and synced it. So a stratagem or
 * primary from a premium warbond is not hers to have, bought, worn or called, unless the player owns that warbond (holds
 * one of its tokens, which is what the game's OwnsWarbond asks; that function itself is not to be had while HellForge has
 * its own code there) or holds the thing itself; six primaries are on no warbond's page (Super Credits, an edition)
 * and go by the thing alone. With upgrades = 0 too. Helldivers Mobilize is everyone's and not listed. What she had bought
 * already stays in her file and is hers again with the warbond. In co-op it is the host's ownership: she is the host's.
 * Generated from HellForge's copy of the game's catalogue, build 25480438 (seasonPassDetails; a stratagem's permit names
 * its unlock item by parentId). */
#ifndef PREMIUM_H
#define PREMIUM_H
static const struct { int gun, id; uint32_t warbond, item; } kPremium[] = {   /* gun 0: a stratagem type, 1: a place in guns.h */
    {0, 2, 896747512u, 2246925499u},   /* AX/ARC-3 K-9 */
    {0, 8, 1960598782u, 3721265441u},   /* A/FLAM-40 Flame Sentry */
    {0, 9, 1960598782u, 3559742963u},   /* E/AT-12 Anti-Tank Emplacement */
    {0, 14, 1452732551u, 2724618555u},   /* B/MD C4 Pack */
    {0, 16, 1193171589u, 4199748564u},   /* EAT-411 Leveller */
    {0, 23, 1518605421u, 133465871u},   /* A/LAS-98 Laser Sentry */
    {0, 24, 1518605421u, 3742175229u},   /* LIFT-182 Warp Pack */
    {0, 39, 1579552700u, 2107142664u},   /* EAT-700 Expendable Napalm */
    {0, 45, 1518605421u, 1598175737u},   /* PLAS-45 Epoch */
    {0, 51, 593507300u, 811549257u},   /* CQC-9 Defoliation Tool */
    {0, 52, 3978214801u, 3859732805u},   /* A/GM-17 Gas Mortar Sentry */
    {0, 55, 1941379384u, 2861095790u},   /* LIFT-860 Hover Pack */
    {0, 57, 593507300u, 1522042130u},   /* AX/FLAM-75 Hot Dog */
    {0, 61, 4150031036u, 2209326359u},   /* TX-41 Sterilizer */
    {0, 67, 1960598782u, 3878750210u},   /* SH-51 Directional Shield */
    {0, 81, 3224975204u, 2828810781u},   /* 40-K Meltagun */
    {0, 87, 3978214801u, 1256411515u},   /* B/FLAM-80 Cremator */
    {0, 88, 4228295283u, 4190666565u},   /* EXO-55 Breakthrough Exosuit */
    {0, 89, 1579552700u, 699439563u},   /* MS-11 Solo Silo */
    {0, 91, 4228295283u, 1868571870u},   /* EXO-51 Lumberer Exosuit */
    {0, 99, 4228295283u, 3510454279u},   /* MGX-42 Bullet Storm */
    {0, 100, 1193171589u, 3962328364u},   /* CQC-20 Breaching Hammer */
    {0, 110, 593507300u, 314892714u},   /* M-1000 Maxigun */
    {0, 113, 1579552700u, 1348724067u},   /* S-11 Speargun */
    {0, 114, 3301315302u, 240614143u},   /* CQC-1 One True Flag */
    {0, 127, 1193171589u, 4063863184u},   /* GL-28 Belt-Fed Grenade Launcher */
    {0, 131, 896747512u, 1467807537u},   /* GL-52 De-Escalator */
    {0, 142, 4150031036u, 3775923387u},   /* AX/TX-13 Dog Breath */
    {1, 32, 610512218u, 376039023u},   /* AR-23C Liberator Concussive */
    {1, 38, 1817825735u, 1160920394u},   /* AR-23A Liberator Carbine */
    {1, 39, 2771132378u, 1920374015u},   /* AR-61 Tenderizer */
    {1, 45, 3361652624u, 2640366401u},   /* BR-14 Adjudicator */
    {1, 36, 1579552700u, 400301984u},   /* AR-2 Coyote */
    {1, 35, 896747512u, 3623018063u},   /* AR-32 Pacifier */
    {1, 40, 3884062529u, 1474696864u},   /* AR-11 Arbitrator */
    {1, 41, 1452732551u, 2643754746u},   /* AR-59 Suppressor */
    {1, 33, 593507300u, 3428996225u},   /* AR/GL-21 One-Two */
    {1, 34, 2248848355u, 3344526787u},   /* StA-52 Assault Rifle */
    {1, 37, 1859364959u, 2564789309u},   /* MA5C Assault Rifle */
    {1, 2, 3301315302u, 3757606668u},   /* R-2 Amendment */
    {1, 46, 0u, 4161086429u},   /* R-2124 Constitution */
    {1, 56, 1941379384u, 2104346664u},   /* R-6 Deadeye */
    {1, 57, 0u, 2232169940u},   /* R-4 Hyena */
    {1, 58, 1452732551u, 838686177u},   /* R-72 Censor */
    {1, 59, 3224975204u, 4050324431u},   /* R/40-K Hot-shot Marksman Rifle */
    {1, 22, 0u, 2161995568u},   /* MP-98 Knight */
    {1, 63, 2771132378u, 942049262u},   /* SMG-72 Pummeler */
    {1, 26, 2597223066u, 725205791u},   /* SMG-32 Reprimand */
    {1, 27, 4228295283u, 539671360u},   /* SMG-203 Gallant */
    {1, 23, 3978214801u, 2011243293u},   /* SMG/FLAM-34 Stoker */
    {1, 24, 2248848355u, 1179533432u},   /* StA-11 SMG */
    {1, 25, 1859364959u, 1246313930u},   /* M7S SMG */
    {1, 18, 19991972u, 3955657629u},   /* SG-8P Punisher Plasma */
    {1, 16, 2597223066u, 122941246u},   /* SG-20 Halt */
    {1, 17, 1227305489u, 1321109120u},   /* SG-451 Cookout */
    {1, 44, 610512218u, 3068666625u},   /* SG-225IE Breaker Incendiary */
    {1, 19, 0u, 931633769u},   /* SG-97 Sweeper */
    {1, 20, 0u, 3417185725u},   /* DBS-2 Double Freedom */
    {1, 21, 1859364959u, 3414013062u},   /* M90A Shotgun */
    {1, 3, 19991972u, 1794436168u},   /* LAS-16 Sickle */
    {1, 53, 1183163392u, 309178703u},   /* LAS-17 Double-Edge Sickle */
    {1, 54, 1193171589u, 2870692210u},   /* LAS-13 Trident */
    {1, 55, 0u, 4101644410u},   /* LAS-12 Sai */
    {1, 65, 2771132378u, 2887941494u},   /* PLAS-101 Purifier */
    {1, 28, 2248848355u, 3478892931u},   /* PLAS-39 Accelerator Rifle */
    {1, 29, 1518605421u, 469340936u},   /* VG-70 Variable */
    {1, 47, 3361652624u, 1942567317u},   /* CB-9 Exploding Crossbow */
    {1, 50, 3361652624u, 339272294u},   /* R-36 Eruptor */
    {1, 49, 610512218u, 2121387072u},   /* JAR-5 Dominator */
    {1, 48, 1227305489u, 4108040377u},   /* FLAM-66 Torcher */
    {1, 13, 3884062529u, 2979303494u},   /* GL-15 Evictor */
};
#define PREMS ((int)(sizeof kPremium / sizeof kPremium[0]))
static const struct { uint32_t warbond, token[2]; } kBond[] = {
    {610512218u, {2021502022u, 1093811959u}},
    {19991972u, {3757336775u, 1862878975u}},
    {3361652624u, {2730511750u, 2417118373u}},
    {2771132378u, {4076697763u, 1252797739u}},
    {1817825735u, {1157246699u, 934193969u}},
    {1227305489u, {3159264367u, 4123456080u}},
    {4150031036u, {684418136u, 741173417u}},
    {2597223066u, {3294022076u, 917715141u}},
    {1960598782u, {926087156u, 2079479932u}},
    {1183163392u, {2129328462u, 810793842u}},
    {1941379384u, {3790145971u, 3471996196u}},
    {3301315302u, {3198940275u, 39167449u}},
    {896747512u, {3502486012u, 1119980037u}},
    {1518605421u, {2979044991u, 2737828285u}},
    {1859364959u, {2866303435u, 0u}},
    {1579552700u, {2818741242u, 3666450029u}},
    {593507300u, {2255845491u, 15374561u}},
    {2248848355u, {3377946761u, 0u}},
    {1452732551u, {3873029268u, 485947769u}},
    {1193171589u, {185624238u, 2324358662u}},
    {3978214801u, {311805898u, 2204709497u}},
    {4228295283u, {1379960997u, 3114740356u}},
    {3224975204u, {743335871u, 1266353164u}},
    {3884062529u, {2253810203u, 833806223u}},
};
#define BONDS ((int)(sizeof kBond / sizeof kBond[0]))
static atomic_int g_premHave[PREMS];     /* the player owns it; 0 also before it has been read */
static int PremAt(int gun, int id) { for (int i = 0; i < PREMS; i++) if (kPremium[i].gun == gun && kPremium[i].id == id) return i; return -1; }
/* 1: not premium, or the player owns it */
static int PremOk(int gun, int id) { int i = PremAt(gun, id); return i < 0 || atomic_load(&g_premHave[i]); }
/* On the ship, on the game thread: what the player owns. What cannot be read counts as not owned. */
static void PremLook(void)
{
    static uint32_t at[PREMS];
    static int told = -1;
    static double next;
    int mine = 0;
    if (g_now < next) return;
    next = g_now + 2;
    static uint32_t tokenAt[BONDS][2];
    int bond[BONDS], bonds = 0;
    for (int b = 0; b < BONDS; b++)
    {
        bond[b] = 0;
        for (int t = 0; t < 2; t++) if (kBond[b].token[t] && KbBalance(kBond[b].token[t], &tokenAt[b][t]) > 0) bond[b] = 1;
        bonds += bond[b];
    }
    for (int i = 0; i < PREMS; i++)
    {
        int have = KbBalance(kPremium[i].item, &at[i]) > 0;
        for (int b = 0; b < BONDS && !have; b++) have = kBond[b].warbond == kPremium[i].warbond && bond[b];
        atomic_store(&g_premHave[i], have);
        mine += have;
    }
    if (mine == told) return;
    told = mine;
    Log("premium: %d of %d premium stratagems and primaries are yours, %d of %d warbonds", mine, PREMS, bonds, BONDS);
    for (int i = 0; i < PREMS; i++) if (!atomic_load(&g_premHave[i])) Log("premium: not yours: %s %d (warbond %u, item %u)", kPremium[i].gun ? "gun" : "stratagem", kPremium[i].id, kPremium[i].warbond, kPremium[i].item);
}
#endif
