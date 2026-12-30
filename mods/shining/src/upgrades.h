/* Shining's upgrades (0.9.0; Yui: "an upgrade system that uses in-game resources to buy Shining's stratagems and
 * upgrade her stats itself; look up her stats on the Arknights wiki"). Included by stratagems.h.
 *
 * Her numbers follow her Arknights sheet (arknights.wiki.gg/wiki/Shining): HP 854 / 1204 / 1451 / 1613, ATK 180 / 296 /
 * 424 / 530 and DEF 60 / 88 / 110 / 138 at level 1, at the base level cap, at Elite 1's and at Elite 2's, and trust's
 * +80 ATK and +20 DEF. Here: her health is the .ini's health times HP / 1613; a dart's heal the .ini's stim_heal times
 * ATK / 530; her armour rating her DEF (times the .ini's armor / 100). Her skills open as hers do: Creed from the
 * start, Auto Protect at Elite 1, Creed Field at Elite 2; each has a mastery of its own, 0 to 3, the .ini's number
 * being mastery 3's (Creed's +67% is her skill at mastery 3).
 *   Promotion      Level 1 -> Level 50 -> Elite 1 -> Elite 2
 *   Trust          her kills, up to 1,000: +80 ATK, +20 DEF at full trust, in proportion before (0.12.0; Yui: "trust
 *                  scaled with the number of kills she gets, and max trust is 1000 kills")
 *   Creed          mastery 0..3: 75 / 83 / 92 / 100% of creed_bonus
 *   Auto Protect   mastery 0..3: 70 / 80 / 90 / 100% of protect_pool
 *   Creed Field    mastery 0..3: 50 / 67 / 83 / 100% of field_armor, 62 / 75 / 88 / 100% of field_bonus
 * Her stratagems are bought one by one (Orbital Precision Strike and the Machine Gun Sentry are hers from the start;
 * Resupply and Reinforce are every Helldiver's).
 *
 * Prices (0.11.0; Yui: "use their own table of price too, like stratagems that are in warbonds cost medals and basic
 * ones cost their actual requisition costs. For Shining the same approach, translated from Arknights: yellow
 * materials = super samples, purple materials = rare samples etc., and LMD cost = REQ"):
 *   A stratagem      what the game itself charges (prices.h): the ship's requisition price, or its warbond page's
 *                    medals; free where the game gives it away. One the game sells nowhere keeps 0.9.0's price by kind.
 *   Level 50         26,719 LMD (Elite 0, level 1 to 50; arknights.wiki.gg/wiki/EXP_(Operator)), as 26,720
 *   Elite 1          30,000 LMD, 5 Medic Chips, 6 Polyketon, 5 Polyester: 16 common samples
 *   Elite 2          180,000 LMD, 4 Medic Dualchips and 4 Bipolar Nanoflake (yellow): 8 super; 5 Oriron Block (purple): 5 rare
 *   Trust            nothing: it is earned (0.12.0, below)
 *   Creed            M1 6 Skill Summary 3 + 4 RMA70-24 (purple), 5 Manganese Ore (blue): 10 rare, 5 common
 *                    M2 12 + 4 Polyester Lump + 10 Orirock Concentration: 26 rare
 *                    M3 15 + 4 Oriron Block: 19 rare; 6 Bipolar Nanoflake: 6 super
 *   Auto Protect     M1 6 + 4 Orirock Concentration, 7 Grindstone (blue): 10 rare, 7 common
 *                    M2 12 + 4 Oriron Block + 7 Sugar Lump: 23 rare
 *                    M3 15 + 5 Grindstone Pentahydrate: 20 rare; 6 Bipolar Nanoflake: 6 super
 *   Creed Field      M1 6 + 4 Sugar Lump, 5 RMA70-12 (blue): 10 rare, 5 common
 *                    M2 12 + 4 Keton Colloid + 7 Polyester Lump: 23 rare
 *                    M3 15 + 6 Grindstone Pentahydrate: 21 rare; 6 Polymerization Preparation: 6 super
 * (materials from her page; blue, green and grey ones are common samples, the levelling inside Elite 1 and Elite 2 and
 * skill levels 2 to 7 are not charged.) shining.ini lmd_rate scales the requisition of her own upgrades.
 *
 * Paying: the player's own currencies, on the ship. Requisition and tens of common samples go through the kits'
 * wallet (kb_wallet.h, as the Shared Mods' shop pays). Rare and super samples, medals and single common samples have
 * nothing in the game's shop to be paid with, so the mod brings a warbond of its own ("Shining's Ledger",
 * hellforge-warbonds.json): repeatable items of 1, 5, 10 or 50 of a currency, bought through the game's own warbond
 * purchase (wbpay.h). A price goes out in parts, each part paid is saved, and a part refused stops it with what was
 * paid kept towards that thing. Kept in %LOCALAPPDATA%\\HellForgeMods\\shining-upgrades.txt.
 * Co-op: she is the host's, so the host's upgrades are the ones that count; the numbers a joined machine needs (it
 * sizes the darts and the armour for its own Helldiver) are shared with the skill flags (share_set).
 * shining.ini upgrades = 0 turns all of it off: everything hers, at its full numbers. */
enum { UP_PROMO, UP_TRUST, UP_CREED, UP_PROTECT, UP_FIELD, UP_N };
static const int kUpMax[UP_N] = {3, 1, 3, 3, 3};
static const char* const kUpName[UP_N] = {"Promotion", "Trust", "Creed mastery", "Auto Protect mastery", "Creed Field mastery"};
static const char* const kPromoName[4] = {"Level 1", "Level 50", "Elite 1", "Elite 2"};
static const float kHp[4] = {854, 1204, 1451, 1613}, kAtk[4] = {180, 296, 424, 530}, kDef[4] = {60, 88, 110, 138};
static const float kCreedM[4] = {0.75f, 0.83f, 0.92f, 1}, kPoolM[4] = {0.7f, 0.8f, 0.9f, 1}, kFieldArmorM[4] = {0.5f, 0.67f, 0.83f, 1}, kFieldBonusM[4] = {0.625f, 0.75f, 0.875f, 1};
enum { CUR_REQ, CUR_COM, CUR_RARE, CUR_SUP, CUR_MEDAL, CUR_N };
static const uint32_t kCurMix[CUR_N] = {KB_REQUISITION, KB_COMMON, KB_RARE, KB_SUPER, KB_MEDALS};
static const char* const kCurName[CUR_N] = {"requisition", "common samples", "rare samples", "super samples", "medals"};
static const int kCurCap[CUR_N] = {50000, 500, 250, 100, 250};
#include "prices.h"
#include "wbpay.h"
#define ITEM_GUN 2000                  /* ITEM_GUN + i: loadout.h's primary i */
#define ITEM_STRAT 100                 /* a thing to buy: 0 .. UP_N - 1 an upgrade's next level, ITEM_STRAT + i stratagem i */

static uint8_t g_own[NSTRAT];
static atomic_int g_upLevel[UP_N];     /* for the screen */
static int g_payItem = -1, g_paid[CUR_N];  /* a purchase cut short: the thing, and what was paid towards it, by currency */
static char g_upFile[MAX_PATH];
static SRWLOCK g_upLock = SRWLOCK_INIT;
static char g_upSay[140];
static atomic_int g_upSaid, g_buyAsk, g_buying, g_shopOpen, g_grantAsk;
static atomic_llong g_have[CUR_N];
static int g_boughtNow;   /* a purchase went through: the screen's sound */
static int g_part, g_partAmount, g_partVia;   /* the part on its way: its currency, how much, and by the wallet (0) or the ledger (1) */
/* the .ini's numbers: her full ones */
static float i_stim, i_creed, i_pool, i_fieldArmor, i_fieldBonus, i_armor;
static int i_health;

static int UpOn(void) { return s_upgrades > 0.5f; }
/* Her trust: her kills out of 1,000 (kept in the upgrades file as "kills") */
#define TRUST_KILLS 1000
static int g_trustKills, g_trustDirty;
static atomic_int g_trustShown;
static float Trust(void) { return !UpOn() || g_trustKills >= TRUST_KILLS ? 1 : (float)g_trustKills / TRUST_KILLS; }
static int GunOwned(int i) { return i >= 0 && i < PRIMS && (kPrimary[i].premium ? atomic_load(&g_haveGun[i]) : !UpOn() || g_ownGun[i]); }
static int Owned(int i) { return i >= 0 && i < NSTRAT && (!UpOn() || g_own[i]); }
static const GamePrice* GamePriceOf(int type)
{
    for (size_t k = 0; k < sizeof kGamePrice / sizeof *kGamePrice; k++) if (kGamePrice[k].type == type) return &kGamePrice[k];
    return NULL;
}
/* Hers from the start: what the game gives away (Orbital Precision Strike among them) */
static int Starter(int type) { const GamePrice* g = GamePriceOf(type); return type == (int)HF_STRATAGEM_ORBITAL_PRECISION_STRIKE || (g && !g->amount); }
static int Lmd(int lmd) { float v = (float)lmd * s_lmdRate / 10; int r = (int)lroundf(v) * 10; return r < 0 ? 0 : r; }
/* What a thing costs, by currency (requisition a multiple of 10: the wallet's smallest payment). */
static void Price(int item, int p[CUR_N])
{
    memset(p, 0, sizeof(int) * CUR_N);
    if (item >= ITEM_GUN) { if (item < ITEM_GUN + PRIMS) p[CUR_MEDAL] = kPrimary[item - ITEM_GUN].medals; return; }
    if (item >= ITEM_STRAT)
    {
        int i = item - ITEM_STRAT;
        const GamePrice* g = i < NSTRAT ? GamePriceOf(kStrats[i].type) : NULL;
        if (g) { p[g->currency < CUR_N ? g->currency : 0] = g->amount; return; }
        uintptr_t row = i < NSTRAT ? StratRow(kStrats[i].type) : 0;
        uint32_t delivery = 1;
        if (row) ReadAt(row + 0x3C, &delivery, 4);
        p[CUR_REQ] = g_stGroup[i] == G_SUP ? 3000 : g_stGroup[i] == G_DEF ? 4000 : delivery == 5 ? 8000 : delivery == 0 ? 6000 : 5000;
        return;
    }
    int next = g_up[item] + 1;
    if (item == UP_PROMO)
    {
        if (next <= 1) p[CUR_REQ] = Lmd(26719);
        else if (next == 2) { p[CUR_REQ] = Lmd(30000); p[CUR_COM] = 16; }
        else { p[CUR_REQ] = Lmd(180000); p[CUR_RARE] = 5; p[CUR_SUP] = 8; }
    }
    else if (item == UP_TRUST) return;
    else
    {
        static const int rare[3][3] = {{10, 26, 19}, {10, 23, 20}, {10, 23, 21}}, com[3] = {5, 7, 5};
        int s = item - UP_CREED, m = next < 1 ? 1 : next > 3 ? 3 : next;
        p[CUR_RARE] = rare[s][m - 1];
        if (m == 1) p[CUR_COM] = com[s];
        if (m == 3) p[CUR_SUP] = 6;
    }
}
/* Why a thing cannot be bought now, or NULL. */
static const char* Barred(int item)
{
    if (item >= ITEM_GUN && kPrimary[item - ITEM_GUN].premium) return GunOwned(item - ITEM_GUN) ? "Hers already." : "Premium: she can carry it once you own it in the game.";
    if (item >= ITEM_GUN) return g_ownGun[item - ITEM_GUN] ? "Hers already." : NULL;
    if (item >= ITEM_STRAT) return g_own[item - ITEM_STRAT] ? "Hers already." : g_stGroup[item - ITEM_STRAT] == G_NONE ? "Not hers to call." : NULL;
    if (g_up[item] >= kUpMax[item]) return "At its highest.";
    if (item == UP_TRUST) return "Earned by her kills.";
    if (item == UP_PROTECT && g_up[UP_PROMO] < 2) return "Auto Protect opens at Elite 1.";
    if (item == UP_FIELD && g_up[UP_PROMO] < 3) return "Creed Field opens at Elite 2.";
    return NULL;
}
static const char* ItemName(int item) { return item >= ITEM_GUN ? kGuns[kPrimary[item - ITEM_GUN].gun].name : item >= ITEM_STRAT ? kStrats[item - ITEM_STRAT].name : kUpName[item]; }
static void UpSay(const char* fmt, ...)
{
    char b[140];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    Log("upgrades: %s", b);
    AcquireSRWLockExclusive(&g_upLock);
    memcpy(g_upSay, b, sizeof g_upSay);
    ReleaseSRWLockExclusive(&g_upLock);
    atomic_store(&g_upSaid, 1);
}
static void UpSave(void)
{
    FILE* f = g_upFile[0] ? fopen(g_upFile, "w") : NULL;
    if (!f) { Log("upgrades: could not be saved"); return; }
    fprintf(f, "kills %d\npromotion %d\ntrust %d\ncreed %d\nprotect %d\nfield %d\npaid %d %d %d %d %d %d\nown", g_trustKills, g_up[UP_PROMO], g_up[UP_TRUST], g_up[UP_CREED], g_up[UP_PROTECT], g_up[UP_FIELD],
            g_payItem < 0 ? -1 : g_payItem >= ITEM_GUN ? 5000 + kPrimary[g_payItem - ITEM_GUN].gun : g_payItem >= ITEM_STRAT ? 1000 + kStrats[g_payItem - ITEM_STRAT].type : g_payItem, g_paid[0], g_paid[1], g_paid[2], g_paid[3], g_paid[4]);
    for (int i = 0; i < NSTRAT; i++) if (g_own[i]) fprintf(f, " %d", kStrats[i].type);
    fprintf(f, "\nguns");
    for (int i = 0; i < PRIMS; i++) if (g_ownGun[i] && !kPrimary[i].premium) fprintf(f, " %d", kPrimary[i].gun);
    fprintf(f, "\n");
    fclose(f);
}
static void UpRead(void)
{
    for (int i = 0; i < NSTRAT; i++) g_own[i] = (uint8_t)Starter(kStrats[i].type);
    for (int i = 0; i < PRIMS; i++) g_ownGun[i] = !kPrimary[i].medals;
    FILE* f = g_upFile[0] ? fopen(g_upFile, "r") : NULL;
    char word[16];
    if (!f) return;
    while (fscanf(f, " %15s", word) == 1)
    {
        int v = 0;
        if (!strcmp(word, "own")) { while (fscanf(f, " %d", &v) == 1) { int at = StratIndex(v); if (at >= 0) g_own[at] = 1; } continue; }
        if (!strcmp(word, "guns")) { while (fscanf(f, " %d", &v) == 1) { int at = PrimIndex(v); if (at >= 0) g_ownGun[at] = 1; } continue; }
        if (!strcmp(word, "paying") || !strcmp(word, "paid"))   /* "paying": 0.9's, requisition and common samples only */
        {
            int n = !strcmp(word, "paid") ? CUR_N : 2, got[CUR_N] = {0};
            if (fscanf(f, " %d", &v) != 1) break;
            for (int k = 0; k < n; k++) if (fscanf(f, " %d", &got[k]) != 1) got[k] = 0;
            g_payItem = v >= 5000 ? (PrimIndex(v - 5000) >= 0 ? ITEM_GUN + PrimIndex(v - 5000) : -1) : v >= 1000 ? (StratIndex(v - 1000) >= 0 ? ITEM_STRAT + StratIndex(v - 1000) : -1) : v >= 0 && v < UP_N ? v : -1;
            for (int k = 0; k < CUR_N; k++) g_paid[k] = g_payItem >= 0 && got[k] > 0 && got[k] <= 1000000 ? got[k] : 0;
            continue;
        }
        if (fscanf(f, " %d", &v) != 1) break;
        if (!strcmp(word, "kills")) { g_trustKills = v < 0 ? 0 : v > 100000000 ? 100000000 : v; continue; }
        int which = !strcmp(word, "promotion") ? UP_PROMO : !strcmp(word, "trust") ? UP_TRUST : !strcmp(word, "creed") ? UP_CREED : !strcmp(word, "protect") ? UP_PROTECT : !strcmp(word, "field") ? UP_FIELD : -1;
        if (which >= 0) g_up[which] = v < 0 ? 0 : v > kUpMax[which] ? kUpMax[which] : v;
    }
    fclose(f);
}
/* Her numbers as her upgrades make them (the s_ settings the rest of the mod goes by), on the game thread. */
static void HerNumbers(HfMod* mod, HfEvent event, void* user);
static void UpApply(int rewriteHealth)
{
    for (int k = 0; k < UP_N; k++) atomic_store(&g_upLevel[k], UpOn() ? g_up[k] : kUpMax[k]);
    if (!UpOn()) return;
    int p = g_up[UP_PROMO];
    float atk = kAtk[p] + 80.0f * Trust(), def = kDef[p] + 20.0f * Trust();
    atomic_store(&g_trustShown, g_trustKills);
    s_health = (int)lroundf(i_health * kHp[p] / kHp[3]);
    s_stimHeal = i_stim * atk / kAtk[3];
    s_armor = def * i_armor / 100;
    s_creedBonus = i_creed * kCreedM[g_up[UP_CREED]];
    s_protectPool = i_pool * kPoolM[g_up[UP_PROTECT]];
    s_fieldArmor = i_fieldArmor * kFieldArmorM[g_up[UP_FIELD]];
    s_fieldBonus = i_fieldBonus * kFieldBonusM[g_up[UP_FIELD]];
    g_upShared = 0;
    Log("upgrades: %s%s, masteries %d %d %d: health %d, a dart %.0f, armour rating %.0f, Creed +%.0f%%, barrier %.0f, Creed Field +%.0f%% and +%.0f armour", kPromoName[p], g_trustKills >= TRUST_KILLS ? " with full trust" : "",
        g_up[UP_CREED], g_up[UP_PROTECT], g_up[UP_FIELD], s_health, (double)s_stimHeal, (double)s_armor, (double)s_creedBonus * 100, (double)s_protectPool, (double)s_fieldBonus * 100, (double)s_fieldArmor);
    if (rewriteHealth && g_ready) HerNumbers(self, 0, NULL);
}
/* ---- her kills ---------------------------------------------------------------------------------------------------
 * A kill is hers when its dealer is her or a thing of hers (FromHer), a sentry or emplacement she called, or when the
 * enemy dies where one of her offensive stratagems is falling: the game's kill names the shell, not who called it, so
 * the place and the time stand in (a Helldiver's kill inside her barrage counts as hers too). Counted on the machine
 * that walks her; a joined machine gets the numbers from the host. */
static int FromHer(uint32_t from);
typedef struct HerZone { float at[3], r2; double until; int things; } HerZone;
static HerZone g_zone[12];
static uint32_t g_herThing[24];
static int g_herThings;
static void TrustZone(const float at[3], float radius, double seconds, int things)
{
    int slot = 0;
    for (int i = 0; i < 12; i++) { if (g_zone[i].until < g_now) { slot = i; break; } if (g_zone[i].until < g_zone[slot].until) slot = i; }
    memcpy(g_zone[slot].at, at, 12);
    g_zone[slot].r2 = radius * radius;
    g_zone[slot].until = g_now + seconds;
    g_zone[slot].things = things;
}
/* Something that is not an enemy or a Helldiver spawned: hers, when it stands where she called a sentry */
static void TrustThing(uint32_t e)
{
    float p[3];
    if (!EntityPos(e, p)) return;
    for (int i = 0; i < 12; i++)
        if (g_zone[i].things && g_zone[i].until >= g_now && Dist2(p, g_zone[i].at) < g_zone[i].r2) { g_herThing[g_herThings++ % 24] = e; return; }
}
static void TrustClear(void) { memset(g_zone, 0, sizeof g_zone); memset(g_herThing, 0, sizeof g_herThing); g_herThings = 0; }
/* Before the victim leaves the foes: an enemy's death, hers or not */
static void TrustKill(const HfKillEvent* k)
{
    float p[3];
    int foe = 0, hers = 0;
    if (!UpOn() || !g_mine || !atomic_load(&g_she) || g_trustKills >= TRUST_KILLS) return;
    for (int i = 0; i < FOES && !foe; i++) foe = g_foe[i] == k->victim;
    if (!foe) return;
    if (k->dealer && k->dealer != UINT32_MAX)
    {
        hers = FromHer(k->dealer);
        for (int i = 0; i < 24 && !hers; i++) hers = g_herThing[i] == k->dealer;
    }
    if (!hers && EntityPos(k->victim, p))
        for (int i = 0; i < 12 && !hers; i++) hers = !g_zone[i].things && g_zone[i].until >= g_now && Dist2(p, g_zone[i].at) < g_zone[i].r2;
    if (!hers) return;
    g_trustKills++;
    g_trustDirty = 1;
    atomic_store(&g_trustShown, g_trustKills);
    int pr = g_up[UP_PROMO];
    s_stimHeal = i_stim * (kAtk[pr] + 80.0f * Trust()) / kAtk[3];
    s_armor = (kDef[pr] + 20.0f * Trust()) * i_armor / 100;
    if (g_trustKills % 25 == 0 || g_trustKills == TRUST_KILLS)
    {
        g_upShared = 0;   /* the joined machines' numbers again */
        Log("upgrades: her trust: %d of %d kills: a dart %.1f, armour rating %.1f", g_trustKills, TRUST_KILLS, (double)s_stimHeal, (double)s_armor);
    }
}
static void UpStart(void)
{
    i_health = s_health; i_stim = s_stimHeal; i_creed = s_creedBonus; i_pool = s_protectPool; i_fieldArmor = s_fieldArmor; i_fieldBonus = s_fieldBonus; i_armor = s_armor;
    UpRead();
    UpApply(0);
}
static void Grant(int item)
{
    if (item >= ITEM_GUN) g_ownGun[item - ITEM_GUN] = 1;
    else if (item >= ITEM_STRAT) g_own[item - ITEM_STRAT] = 1;
    else if (g_up[item] < kUpMax[item]) g_up[item]++;
    g_payItem = -1;
    memset(g_paid, 0, sizeof g_paid);
    UpSave();
    UpApply(1);
}
static int Left(int item, int currency) { int p[CUR_N]; Price(item, p); int l = p[currency] - (item == g_payItem ? g_paid[currency] : 0); return l > 0 ? l : 0; }
static int AnyPaid(void) { for (int k = 0; k < CUR_N; k++) if (g_paid[k]) return 1; return 0; }
/* What is left of a price in words: "26,720 requisition, 16 common samples" */
static const char* LeftWords(int item, char* out, size_t size)
{
    size_t at = 0;
    out[0] = 0;
    for (int k = 0; k < CUR_N; k++)
        if (Left(item, k) && at < size) at += (size_t)snprintf(out + at, size - at, "%s%d %s", at ? ", " : "", Left(item, k), kCurName[k]);
    if (!at) snprintf(out, size, "nothing");
    return out;
}
static void BuyNext(int item)
{
    /* the small things first, the requisition last: what is refused late has cost the least */
    static const int order[CUR_N] = {CUR_MEDAL, CUR_SUP, CUR_RARE, CUR_COM, CUR_REQ};
    int cur = -1;
    for (int k = 0; k < CUR_N && cur < 0; k++) if (Left(item, order[k])) cur = order[k];
    if (cur < 0)
    {
        Grant(item);
        atomic_store(&g_buying, 0);
        g_boughtNow = 1;
        if (item >= ITEM_GUN) UpSay("Bought: %s is hers to carry.", ItemName(item));
        else if (item >= ITEM_STRAT) UpSay("Bought: %s is hers%s.", ItemName(item), SupIndex(kStrats[item - ITEM_STRAT].type) >= 0 || PackIndex(kStrats[item - ITEM_STRAT].type) >= 0 ? " to call and to carry" : " to call");
        else if (item == UP_PROMO) UpSay("Bought: she is %s now.", kPromoName[g_up[UP_PROMO]]);
        else UpSay("Bought: %s %d.", ItemName(item), g_up[item]);
        return;
    }
    int left = Left(item, cur);
    if (cur == CUR_REQ)
    {
        /* a price above what the wallet holds now is paid over several visits */
        int64_t have = KbRequisition();
        char words[160];
        if (have < left && have / 10 * 10 < 10) { atomic_store(&g_buying, 0); UpSay("Your requisition is spent: %s still to pay for %s. What you paid stays towards it.", LeftWords(item, words, sizeof words), ItemName(item)); return; }
        if (have < left) left = (int)(have / 10 * 10);
    }
    g_part = cur;
    g_partVia = !(cur == CUR_REQ || (cur == CUR_COM && left >= 10));
    g_partAmount = g_partVia ? (int)WbPaySend(cur, (uint32_t)left) : (int)KbPaySend(kCurMix[cur], (uint32_t)left);
    if (g_partAmount) return;
    atomic_store(&g_buying, 0);
    UpSay("The payment could not be sent. Nothing more was taken.");
}
/* The premium primaries, from the player's own inventory. One that cannot be read counts as not owned. */
static void GunLook(void)
{
    static uint32_t at[PRIMS];
    static int told = -1;
    int mine = 0, all = 0;
    char names[200] = "";
    for (int i = 0; i < PRIMS; i++)
    {
        if (!kPrimary[i].premium) continue;
        int64_t n = KbBalance(kPrimary[i].premium, &at[i]);
        size_t len = strlen(names);
        atomic_store(&g_haveGun[i], n > 0);
        all++; mine += n > 0;
        snprintf(names + len, sizeof names - len, "%s%s %lld", len ? ", " : "", kPrimary[i].name, (long long)n);
    }
    if (mine != told) { told = mine; Log("her loadout: %d of %d premium primaries are yours (%s)", mine, all, names); }
}
/* Every tick: the balances for the screen, a payment's answer, and the screen's ask. */
static void UpTick(void)
{
    static double nextLook, savedAt;
    if (g_trustDirty && g_now >= savedAt + 3) { g_trustDirty = 0; savedAt = g_now; UpSave(); }
    int ship = kb_walletOn && hf->game_state && hf->game_state(self) == HF_STATE_SHIP;
    if (g_now >= nextLook || !ship)
    {
        static uint32_t at[CUR_N];
        int all = ship;
        nextLook = g_now + 0.25;
        if (ship) GunLook();
        for (int k = 0; k < CUR_N; k++) { int64_t v = ship ? KbBalance(kCurMix[k], &at[k]) : -1; atomic_store(&g_have[k], v); all &= v >= 0; }
        atomic_store(&g_shopOpen, all);
    }
    if (atomic_exchange(&g_grantAsk, 0))   /* the test file's "<number> grant": everything hers, for tests */
    {
        for (int i = 0; i < NSTRAT; i++) g_own[i] = 1;
        for (int i = 0; i < PRIMS; i++) g_ownGun[i] = 1;
        for (int k = 0; k < UP_N; k++) g_up[k] = kUpMax[k];
        g_payItem = -1;
        UpSave();
        UpApply(1);
        UpSay("Test: every upgrade and stratagem granted.");
    }
    int item = atomic_load(&g_buying) - 1, answer = item < 0 ? 0 : g_partVia ? WbPayAnswer() : KbPayAnswer();
    if (answer && item >= 0)
    {
        char words[160];
        if (answer > 0)
        {
            if (g_payItem != item) { g_payItem = item; memset(g_paid, 0, sizeof g_paid); }
            g_paid[g_part] += g_partAmount;
            Log("upgrades: %s: %d %s paid (%s), to go: %s", ItemName(item), g_partAmount, kCurName[g_part], g_partVia ? "her ledger" : "the wallet", LeftWords(item, words, sizeof words));
            UpSave();
            BuyNext(item);
        }
        else
        {
            atomic_store(&g_buying, 0);
            UpSay("The payment of %d %s was refused%s.", g_partAmount, kCurName[g_part], g_payItem == item && AnyPaid() ? ": what you paid stays towards it" : ": nothing was taken");
        }
    }
    int ask = atomic_exchange(&g_buyAsk, 0) - 1;
    if (ask < 0 || atomic_load(&g_buying) || !UpOn()) return;
    if (ask >= ITEM_GUN + PRIMS || (ask < ITEM_GUN && ask >= ITEM_STRAT + NSTRAT) || (ask >= UP_N && ask < ITEM_STRAT)) return;
    if (!ship) { UpSay("Buying is on your ship only."); return; }
    if (Barred(ask)) { UpSay("%s", Barred(ask)); return; }
    char words[160];
    if (g_payItem >= 0 && g_payItem != ask && AnyPaid()) { UpSay("Finish paying for %s first (%s still to pay).", ItemName(g_payItem), LeftWords(g_payItem, words, sizeof words)); return; }
    for (int k = 0; k < CUR_N; k++)
    {
        int left = Left(ask, k);
        if (!left) continue;
        if (k != CUR_REQ && !(k == CUR_COM && left % 10 == 0) && !WbPayReady()) { UpSay("Her ledger is not in this session (the warbond \"Shining's Ledger\"): %s cannot be paid.", kCurName[k]); return; }
        /* more requisition than a wallet holds is paid over several visits: each one pays what is there */
        if (KbBalance(kCurMix[k], &(uint32_t){0}) < (k == CUR_REQ && left > kCurCap[k] ? 10 : left)) { UpSay("Not enough %s: %d to pay.", kCurName[k], left); return; }
    }
    atomic_store(&g_buying, ask + 1);
    BuyNext(ask);
}
/* The numbers a joined machine needs, from the host (she is the host's). */
#define MAGIC_U 0x344E4853u  /* "SHN4": the host's upgraded numbers */
typedef struct ShareUp { uint32_t magic; float stim, creed, fieldBonus, fieldArmor, pool, armor; int32_t promo; } ShareUp;
static void UpShare(void)
{
    if (g_upShared || !hf->share_set || Role() != HF_SESSION_HOST) return;
    ShareUp u = {MAGIC_U, s_stimHeal, s_creedBonus, s_fieldBonus, s_fieldArmor, s_protectPool, s_armor, UpOn() ? g_up[UP_PROMO] : 3};
    hf->share_set(self, MAGIC_U, &u, sizeof u);
    g_upShared = 1;
}
static void UpShared(const HfShareEvent* s)
{
    ShareUp u;
    if (s->bytes != sizeof u || g_mine || Role() == HF_SESSION_HOST) return;
    memcpy(&u, s->value, sizeof u);
    if (u.magic != MAGIC_U || !isfinite(u.stim) || u.stim < 1 || u.stim > 1000 || !isfinite(u.pool) || !isfinite(u.fieldArmor)) return;
    s_stimHeal = u.stim; s_creedBonus = u.creed; s_fieldBonus = u.fieldBonus; s_fieldArmor = u.fieldArmor; s_protectPool = u.pool; s_armor = u.armor;
    g_hostPromo = u.promo;
    Log("upgrades: the host's numbers: a dart %.0f, Creed +%.0f%%, barrier %.0f, Creed Field +%.0f%% and +%.0f armour", (double)u.stim, (double)u.creed * 100, (double)u.pool, (double)u.fieldBonus * 100, (double)u.fieldArmor);
}
