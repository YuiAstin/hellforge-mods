/* What each stratagem costs in the game itself (generated from HellForge's copy of the game's
 * catalogue, build 25480438: catalogue/item-catalog.json and progression-data.json). A stratagem's permit (category 10,
 * its itemId the stratagem's stable id) names its unlock item (category 11), whose buy price is the ship's requisition
 * price; an unlock item with no price that a warbond page sells costs that page's medals; one with neither is free.
 * Six stratagems whose stable ids the SDK does not list were matched to the six unlock items left over, by price:
 * Orbital Gatling Barrage 1,500, Airburst Strike and 120mm Barrage 4,000, 380mm Barrage 7,500, Patriot Exosuit 20,000,
 * Precision Strike free. Stratagems the game sells nowhere (mission and unreleased ones) are not listed. */
typedef struct GamePrice { short type; uint8_t currency; int amount; } GamePrice;   /* currency: 0 requisition, 4 medals */
static const GamePrice kGamePrice[] = {
    {1, 0, 35000},   /* TD-220 Bastion MK XVI */
    {2, 4, 110},   /* AX/ARC-3 K-9 */
    {3, 0, 10000},   /* Eagle 500kg Bomb */
    {4, 0, 1500},   /* Orbital Gatling Barrage */
    {6, 0, 8000},   /* MLS-4X Commando */
    {8, 4, 85},   /* A/FLAM-40 Flame Sentry */
    {9, 4, 110},   /* E/AT-12 Anti-Tank Emplacement */
    {10, 0, 20000},   /* EXO-49 Emancipator Exosuit */
    {12, 0, 7000},   /* MD-17 Anti-Tank Mines */
    {13, 0, 3500},   /* M-105 Stalwart */
    {14, 4, 110},   /* B/MD C4 Pack */
    {16, 4, 85},   /* EAT-411 Leveller */
    {18, 0, 4000},   /* Eagle Airstrike */
    {21, 0, 7500},   /* Orbital Walking Barrage */
    {22, 0, 9000},   /* FX-12 Shield Generator Relay */
    {23, 4, 85},   /* A/LAS-98 Laser Sentry */
    {24, 4, 110},   /* LIFT-182 Warp Pack */
    {25, 0, 7000},   /* AC-8 Autocannon */
    {26, 0, 25000},   /* M-103 Supply FRV */
    {27, 0, 20000},   /* EXO-45 Patriot Exosuit */
    {30, 0, 1500},   /* Eagle Strafing Run */
    {32, 0, 6000},   /* MG-206 Heavy Machine Gun */
    {34, 0, 6000},   /* Orbital EMS Strike */
    {38, 0, 4000},   /* Eagle Smoke Strike */
    {39, 4, 85},   /* EAT-700 Expendable Napalm */
    {41, 0, 4000},   /* Orbital Gas Strike */
    {43, 0, 10000},   /* SH-32 Shield Generator Pack */
    {44, 0, 8000},   /* A/M-23 EMS Mortar Sentry */
    {45, 4, 75},   /* PLAS-45 Epoch */
    {46, 0, 12000},   /* MD-8 Gas Mines */
    {50, 0, 0},   /* TD-110 Maelstrom */
    {51, 4, 85},   /* CQC-9 Defoliation Tool */
    {52, 4, 85},   /* A/GM-17 Gas Mortar Sentry */
    {53, 0, 7500},   /* A/MLS-4X Rocket Sentry */
    {54, 0, 8000},   /* RL-77 Airburst Rocket Launcher */
    {55, 4, 110},   /* LIFT-860 Hover Pack */
    {56, 0, 10000},   /* RS-422 Railgun */
    {57, 4, 75},   /* AX/FLAM-75 Hot Dog */
    {58, 0, 10000},   /* Orbital Railcannon Strike */
    {59, 0, 10000},   /* E/GL-21 Grenadier Battlement */
    {61, 4, 85},   /* TX-41 Sterilizer */
    {63, 0, 4000},   /* LAS-98 Laser Cannon */
    {65, 0, 4000},   /* Eagle Cluster Bomb */
    {66, 0, 4000},   /* A/G-16 Gatling Sentry */
    {67, 4, 75},   /* SH-51 Directional Shield */
    {68, 0, 7000},   /* ARC-3 Arc Thrower */
    {73, 0, 7500},   /* AX/AR-23 Guard Dog */
    {74, 0, 4000},   /* Orbital Smoke Strike */
    {75, 0, 9000},   /* FAF-14 Spear */
    {77, 0, 0},   /* Health Pack Rack */
    {80, 0, 6000},   /* GL-21 Grenade Launcher */
    {81, 4, 110},   /* 40-K Meltagun */
    {83, 0, 4000},   /* Orbital Airburst Strike */
    {87, 4, 110},   /* B/FLAM-80 Cremator */
    {88, 4, 50},   /* EXO-55 Breakthrough Exosuit */
    {89, 4, 110},   /* MS-11 Solo Silo */
    {91, 4, 50},   /* EXO-51 Lumberer Exosuit */
    {92, 0, 0},   /* MG-43 Machine Gun */
    {96, 0, 6000},   /* SH-20 Ballistic Shield Backpack */
    {97, 0, 12000},   /* StA-X3 W.A.S.P. Launcher */
    {99, 4, 75},   /* MGX-42 Bullet Storm */
    {100, 4, 75},   /* CQC-20 Breaching Hammer */
    {101, 0, 4000},   /* B-1 Supply Pack */
    {104, 0, 8000},   /* A/ARC-3 Tesla Tower */
    {105, 0, 25000},   /* M-102 Gunner FRV */
    {106, 0, 10000},   /* Orbital Napalm Barrage */
    {107, 0, 10000},   /* Orbital Laser */
    {110, 4, 110},   /* M-1000 Maxigun */
    {112, 0, 6000},   /* FLAM-40 Flamethrower */
    {113, 4, 85},   /* S-11 Speargun */
    {114, 4, 110},   /* CQC-1 One True Flag */
    {115, 0, 7500},   /* AX/LAS-5 Rover */
    {117, 0, 7000},   /* A/M-12 Mortar Sentry */
    {118, 0, 0},   /* Orbital Precision Strike */
    {119, 0, 1500},   /* MD-6 Anti-Personnel Minefield */
    {121, 0, 1500},   /* A/MG-43 Machine Gun Sentry */
    {125, 0, 7500},   /* Orbital 380mm HE Barrage */
    {126, 0, 5000},   /* Eagle Gas Airstrike */
    {127, 4, 110},   /* GL-28 Belt-Fed Grenade Launcher */
    {130, 0, 6000},   /* GR-8 Recoilless Rifle */
    {131, 4, 85},   /* GL-52 De-Escalator */
    {133, 0, 5000},   /* Eagle Napalm Airstrike */
    {134, 0, 6000},   /* LIFT-850 Jump Pack */
    {135, 0, 0},   /* M-104 Incinerator FRV */
    {136, 0, 4000},   /* Orbital 120mm HE Barrage */
    {137, 0, 6000},   /* A/AC-8 Autocannon Sentry */
    {139, 0, 4000},   /* MD-I4 Incendiary Mines */
    {140, 0, 7500},   /* Eagle 110mm Rocket Pods */
    {141, 0, 5000},   /* APW-1 Anti-Materiel Rifle */
    {142, 4, 110},   /* AX/TX-13 Dog Breath */
    {144, 0, 10000},   /* E/MG-101 HMG Emplacement */
    {146, 0, 0},   /* Eagle Missile */
    {147, 0, 3000},   /* EAT-17 Expendable Anti-Tank */
    {149, 0, 7500},   /* LAS-99 Quasar Cannon */
};
