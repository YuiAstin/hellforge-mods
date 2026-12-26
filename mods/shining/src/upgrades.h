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
 *   Trust          once she is Elite 2: +80 ATK, +20 DEF
 *   Creed          mastery 0..3: 75 / 83 / 92 / 100% of creed_bonus
 *   Auto Protect   mastery 0..3: 70 / 80 / 90 / 100% of protect_pool
 *   Creed Field    mastery 0..3: 50 / 67 / 83 / 100% of field_armor, 62 / 75 / 88 / 100% of field_bonus
 * Her stratagems are bought one by one (Orbital Precision Strike and the Machine Gun Sentry are hers from the start;
 * Resupply and Reinforce are every Helldiver's).
 *
 * Paying: the player's own requisition and common samples, on the ship, through the kits' wallet (kb_wallet.h, as the
 * Shared Mods' shop pays): a price goes out in parts, each part paid is saved, and a part refused stops it with what
 * was paid kept towards that thing. Kept in %LOCALAPPDATA%\HellForgeMods\shining-upgrades.txt.
 * Co-op: she is the host's, so the host's upgrades are the ones that count; the numbers a joined machine needs (it
 * sizes the darts and the armour for its own Helldiver) are shared with the skill flags (share_set).
 * shining.ini upgrades = 0 turns all of it off: everything hers, at its full numbers. */
enum { UP_PROMO, UP_TRUST, UP_CREED, UP_PROTECT, UP_FIELD, UP_N };
static const int kUpMax[UP_N] = {3, 1, 3, 3, 3};
static const char* const kUpName[UP_N] = {"Promotion", "Trust", "Creed mastery", "Auto Protect mastery", "Creed Field mastery"};
static const char* const kPromoName[4] = {"Level 1", "Level 50", "Elite 1", "Elite 2"};
static const float kHp[4] = {854, 1204, 1451, 1613}, kAtk[4] = {180, 296, 424, 530}, kDef[4] = {60, 88, 110, 138};
static const float kCreedM[4] = {0.75f, 0.83f, 0.92f, 1}, kPoolM[4] = {0.7f, 0.8f, 0.9f, 1}, kFieldArmorM[4] = {0.5f, 0.67f, 0.83f, 1}, kFieldBonusM[4] = {0.625f, 0.75f, 0.875f, 1};
#define ITEM_STRAT 100                 /* a thing to buy: 0 .. UP_N - 1 an upgrade's next level, ITEM_STRAT + i stratagem i */

static uint8_t g_own[NSTRAT];
static atomic_int g_upLevel[UP_N];     /* for the screen */
static int g_payItem = -1, g_paid[2];  /* a purchase cut short: the thing, and what was paid towards it (requisition, samples) */
static char g_upFile[MAX_PATH];
static SRWLOCK g_upLock = SRWLOCK_INIT;
static char g_upSay[140];
static atomic_int g_upSaid, g_buyAsk, g_buying, g_shopOpen, g_grantAsk;
static atomic_llong g_haveReq, g_haveCom;
static int g_part, g_partAmount;
/* the .ini's numbers: her full ones */
static float i_stim, i_creed, i_pool, i_fieldArmor, i_fieldBonus, i_armor;
static int i_health;

static int UpOn(void) { return s_upgrades > 0.5f; }
static int Owned(int i) { return i >= 0 && i < NSTRAT && (!UpOn() || g_own[i]); }
static int Starter(int type) { return type == (int)HF_STRATAGEM_ORBITAL_PRECISION_STRIKE || type == (int)HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY; }
/* What a thing costs, in requisition and common samples (each a multiple of 10: the wallet's smallest payment). */
static void Price(int item, int* req, int* com)
{
    *req = *com = 0;
    if (item >= ITEM_STRAT)
    {
        int i = item - ITEM_STRAT;
        uintptr_t row = i < NSTRAT ? StratRow(kStrats[i].type) : 0;
        uint32_t delivery = 1;
        if (row) ReadAt(row + 0x3C, &delivery, 4);
        *req = g_stGroup[i] == G_SUP ? 3000 : g_stGroup[i] == G_DEF ? 4000 : delivery == 5 ? 8000 : delivery == 0 ? 6000 : 5000;
        return;
    }
    int next = g_up[item] + 1;
    if (item == UP_PROMO) { static const int r[4] = {0, 5000, 15000, 30000}, c[4] = {0, 20, 60, 120}; *req = r[next > 3 ? 3 : next]; *com = c[next > 3 ? 3 : next]; }
    else if (item == UP_TRUST) { *req = 20000; *com = 100; }
    else { *req = 6000 * next; *com = 30 * next; }
}
/* Why a thing cannot be bought now, or NULL. */
static const char* Barred(int item)
{
    if (item >= ITEM_STRAT) return g_own[item - ITEM_STRAT] ? "Hers already." : g_stGroup[item - ITEM_STRAT] == G_NONE ? "Not hers to call." : NULL;
    if (g_up[item] >= kUpMax[item]) return "At its highest.";
    if (item == UP_TRUST && g_up[UP_PROMO] < 3) return "Needs Elite 2.";
    if (item == UP_PROTECT && g_up[UP_PROMO] < 2) return "Auto Protect opens at Elite 1.";
    if (item == UP_FIELD && g_up[UP_PROMO] < 3) return "Creed Field opens at Elite 2.";
    return NULL;
}
static const char* ItemName(int item) { return item >= ITEM_STRAT ? kStrats[item - ITEM_STRAT].name : kUpName[item]; }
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
    fprintf(f, "promotion %d\ntrust %d\ncreed %d\nprotect %d\nfield %d\npaying %d %d %d\nown", g_up[UP_PROMO], g_up[UP_TRUST], g_up[UP_CREED], g_up[UP_PROTECT], g_up[UP_FIELD],
            g_payItem < 0 ? -1 : g_payItem >= ITEM_STRAT ? 1000 + kStrats[g_payItem - ITEM_STRAT].type : g_payItem, g_paid[0], g_paid[1]);
    for (int i = 0; i < NSTRAT; i++) if (g_own[i]) fprintf(f, " %d", kStrats[i].type);
    fprintf(f, "\n");
    fclose(f);
}
static void UpRead(void)
{
    for (int i = 0; i < NSTRAT; i++) g_own[i] = (uint8_t)Starter(kStrats[i].type);
    FILE* f = g_upFile[0] ? fopen(g_upFile, "r") : NULL;
    char word[16];
    if (!f) return;
    while (fscanf(f, " %15s", word) == 1)
    {
        int v = 0, a = 0, b = 0;
        if (!strcmp(word, "own")) { while (fscanf(f, " %d", &v) == 1) { int at = StratIndex(v); if (at >= 0) g_own[at] = 1; } continue; }
        if (!strcmp(word, "paying"))
        {
            if (fscanf(f, " %d %d %d", &v, &a, &b) != 3) break;
            g_payItem = v >= 1000 ? (StratIndex(v - 1000) >= 0 ? ITEM_STRAT + StratIndex(v - 1000) : -1) : v >= 0 && v < UP_N ? v : -1;
            g_paid[0] = g_payItem >= 0 && a > 0 && a <= 50000 ? a : 0;
            g_paid[1] = g_payItem >= 0 && b > 0 && b <= 500 ? b : 0;
            continue;
        }
        if (fscanf(f, " %d", &v) != 1) break;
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
    float atk = kAtk[p] + 80.0f * g_up[UP_TRUST], def = kDef[p] + 20.0f * g_up[UP_TRUST];
    s_health = (int)lroundf(i_health * kHp[p] / kHp[3]);
    s_stimHeal = i_stim * atk / kAtk[3];
    s_armor = def * i_armor / 100;
    s_creedBonus = i_creed * kCreedM[g_up[UP_CREED]];
    s_protectPool = i_pool * kPoolM[g_up[UP_PROTECT]];
    s_fieldArmor = i_fieldArmor * kFieldArmorM[g_up[UP_FIELD]];
    s_fieldBonus = i_fieldBonus * kFieldBonusM[g_up[UP_FIELD]];
    g_upShared = 0;
    Log("upgrades: %s%s, masteries %d %d %d: health %d, a dart %.0f, armour rating %.0f, Creed +%.0f%%, barrier %.0f, Creed Field +%.0f%% and +%.0f armour", kPromoName[p], g_up[UP_TRUST] ? " with trust" : "",
        g_up[UP_CREED], g_up[UP_PROTECT], g_up[UP_FIELD], s_health, (double)s_stimHeal, (double)s_armor, (double)s_creedBonus * 100, (double)s_protectPool, (double)s_fieldBonus * 100, (double)s_fieldArmor);
    if (rewriteHealth && g_ready) HerNumbers(self, 0, NULL);
}
static void UpStart(void)
{
    i_health = s_health; i_stim = s_stimHeal; i_creed = s_creedBonus; i_pool = s_protectPool; i_fieldArmor = s_fieldArmor; i_fieldBonus = s_fieldBonus; i_armor = s_armor;
    UpRead();
    UpApply(0);
}
static void Grant(int item)
{
    if (item >= ITEM_STRAT) g_own[item - ITEM_STRAT] = 1;
    else if (g_up[item] < kUpMax[item]) g_up[item]++;
    g_payItem = -1;
    g_paid[0] = g_paid[1] = 0;
    UpSave();
    UpApply(1);
}
static int Left(int item, int currency) { int r, c; Price(item, &r, &c); int l = (currency ? c : r) - (item == g_payItem ? g_paid[currency] : 0); return l > 0 ? l : 0; }
static void BuyNext(int item)
{
    int samples = Left(item, 1), requisition = Left(item, 0);
    if (!samples && !requisition)
    {
        Grant(item);
        atomic_store(&g_buying, 0);
        if (item >= ITEM_STRAT) UpSay("Bought: %s is hers to call.", ItemName(item));
        else if (item == UP_PROMO) UpSay("Bought: she is %s now.", kPromoName[g_up[UP_PROMO]]);
        else UpSay("Bought: %s %d.", ItemName(item), g_up[item]);
        return;
    }
    g_part = samples ? 1 : 0;
    g_partAmount = (int)KbPaySend(g_part ? KB_COMMON : KB_REQUISITION, (uint32_t)(samples ? samples : requisition));
    if (g_partAmount) return;
    atomic_store(&g_buying, 0);
    UpSay("The payment could not be sent. Nothing more was taken.");
}
/* Every tick: the balances for the screen, a payment's answer, and the screen's ask. */
static void UpTick(void)
{
    static double nextLook;
    int ship = kb_walletOn && hf->game_state && hf->game_state(self) == HF_STATE_SHIP;
    if (g_now >= nextLook || !ship)
    {
        nextLook = g_now + 0.25;
        int64_t q = ship ? KbRequisition() : -1, c = ship ? KbCommon() : -1;
        atomic_store(&g_haveReq, q);
        atomic_store(&g_haveCom, c);
        atomic_store(&g_shopOpen, q >= 0 && c >= 0);
    }
    if (atomic_exchange(&g_grantAsk, 0))   /* the test file's "<number> grant": everything hers, for tests */
    {
        for (int i = 0; i < NSTRAT; i++) g_own[i] = 1;
        for (int k = 0; k < UP_N; k++) g_up[k] = kUpMax[k];
        g_payItem = -1;
        UpSave();
        UpApply(1);
        UpSay("Test: every upgrade and stratagem granted.");
    }
    int item = atomic_load(&g_buying) - 1, answer = KbPayAnswer();
    if (answer && item >= 0)
    {
        if (answer > 0)
        {
            if (g_payItem != item) { g_payItem = item; g_paid[0] = g_paid[1] = 0; }
            g_paid[g_part] += g_partAmount;
            Log("upgrades: %s: %d %s paid, %d requisition and %d common samples to go", ItemName(item), g_partAmount, g_part ? "common samples" : "requisition", Left(item, 0), Left(item, 1));
            UpSave();
            BuyNext(item);
        }
        else
        {
            atomic_store(&g_buying, 0);
            UpSay("The payment was refused%s.", g_payItem == item && (g_paid[0] || g_paid[1]) ? ": what you paid stays towards it" : ": nothing was taken");
        }
    }
    int ask = atomic_exchange(&g_buyAsk, 0) - 1;
    if (ask < 0 || atomic_load(&g_buying) || !UpOn()) return;
    if (ask >= ITEM_STRAT + NSTRAT || (ask >= UP_N && ask < ITEM_STRAT)) return;
    if (!ship) { UpSay("Buying is on your ship only."); return; }
    if (Barred(ask)) { UpSay("%s", Barred(ask)); return; }
    if (g_payItem >= 0 && g_payItem != ask && (g_paid[0] || g_paid[1])) { UpSay("Finish paying for %s first (%d requisition and %d samples are paid towards it).", ItemName(g_payItem), g_paid[0], g_paid[1]); return; }
    if (KbRequisition() < Left(ask, 0)) { UpSay("Not enough requisition: it costs %d.", Left(ask, 0)); return; }
    if (KbCommon() < Left(ask, 1)) { UpSay("Not enough common samples: it costs %d.", Left(ask, 1)); return; }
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
