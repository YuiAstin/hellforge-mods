/* Paying in rare samples, super samples, medals and single common samples (0.11.0). The game's shop has nothing a
 * mod could buy with those (kb_wallet.h pays with a requisition item and a ten-samples item), so the mod brings a
 * warbond of its own, "Shining's Ledger" (hellforge-warbonds.json): repeatable items that each sell one of the
 * wallet's ten-requisition consumable for 1, 5, 10 or 50 of a currency. A part of a price is one of those bought
 * through the game's own warbond purchase, RequestWarbondPurchase (game.dll+0x13714F0: it posts SeasonPass/item/buy
 * with the item and its expected cost, and marks the progression's pending buy at +0x17799D8; the reply's handler
 * charges it). HellForge replaces that function's first bytes with a jump to its own (per-item currency), which is
 * the one wanted, so it is called by address and not matched. An item's id is HellForge's own, made from the mod's id
 * and the item's key: read from a session's mod-warbonds.json, the same every session.
 * Paid or not is read from the balance: the pending mark gone and the currency down by the part. Game thread only. */
#ifndef WBPAY_H
#define WBPAY_H
typedef struct WbItem { uint8_t currency; uint16_t cost; uint32_t id; } WbItem;
static const WbItem kWbItems[] = {   /* largest first within a currency */
    {CUR_COM, 5, 1208880158u}, {CUR_COM, 1, 710302048u},
    {CUR_RARE, 10, 574040570u}, {CUR_RARE, 5, 1115013536u}, {CUR_RARE, 1, 1003066081u},
    {CUR_SUP, 5, 2026031692u}, {CUR_SUP, 1, 678430746u},
    {CUR_MEDAL, 50, 1291222913u}, {CUR_MEDAL, 10, 1600967227u}, {CUR_MEDAL, 1, 362012473u},
};
#define WB_PENDING 0x17799D8u
#define WB_BOUGHT 0xD8A58u
static int g_wbSent, g_wbCur, g_wbCost;
static int64_t g_wbHeld;
static double g_wbUntil;
/* The ledger is in this session: HellForge's jump stands where the purchase starts (it does only while mods' warbond
 * items are installed), and the wallet reads. */
static int WbPayReady(void)
{
    uint8_t first = 0;
    return kb_walletOn && ReadAt(game + 0x13714F0, &first, 1) && (first == 0xE9 || first == 0xFF || first == 0x48);
}
/* Sends one payment of at most `amount` of a currency; returns what it asks for, 0 when nothing could be sent. */
static uint32_t WbPaySend(int currency, uint32_t amount)
{
    const WbItem* it = NULL;
    uintptr_t progression = Pointer(game + 0x347CEF8);
    uint8_t pending = 1;
    for (size_t i = 0; i < sizeof kWbItems / sizeof *kWbItems && !it; i++)
        if (kWbItems[i].currency == currency && kWbItems[i].id && amount >= kWbItems[i].cost) it = &kWbItems[i];
    if (!it || g_wbSent || !WbPayReady() || !progression || !ReadAt(progression + WB_PENDING, &pending, 1) || pending) return 0;
    uint32_t at = 0;
    g_wbHeld = KbBalance(kCurMix[currency], &at);
    if (g_wbHeld < it->cost) return 0;
    if (!((uint64_t (*)(uint64_t, uint32_t, int32_t, uint32_t))(game + 0x13714F0))(0, it->id, it->cost, kCurMix[currency])) return 0;
    g_wbSent = 1;
    g_wbCur = currency;
    g_wbCost = it->cost;
    g_wbUntil = g_now + 12;
    return it->cost;
}
/* The payment's answer: 0 none yet, 1 paid, -1 refused (nothing taken). */
static int WbPayAnswer(void)
{
    static double clearAt;
    uintptr_t progression = Pointer(game + 0x347CEF8);
    uint8_t pending = 1;
    uint32_t at = 0;
    if (!g_wbSent) return 0;
    int64_t now = KbBalance(kCurMix[g_wbCur], &at);
    if (now >= 0 && now <= g_wbHeld - g_wbCost) { g_wbSent = 0; clearAt = 0; return 1; }
    if (!progression || !ReadAt(progression + WB_PENDING, &pending, 1)) pending = 0;
    if (pending) clearAt = 0; else if (!clearAt) clearAt = g_now;
    /* the reply's handler takes the mark away and charges in one go; a second for the balance to show it */
    if (g_now < g_wbUntil && (pending || g_now < clearAt + 1)) return 0;
    g_wbSent = 0;
    clearAt = 0;
    return -1;
}
/* 0.27.3 (Yui: "can we just hide the ledger in the warbond then"). The ledger stays in the session, so its purchases
 * work, and is taken out of the Acquisition Center's own list: the screen's state holds how many warbonds it shows
 * (+0x320, with the current one at +0x324: the pair the pager reads) and a pointer to each (8 bytes each, at the
 * place BuildWarbondList's own code names at its +0x46: the game's +0x488, which HellForge moves to make room;
 * the warbond's id at the pointed record's +4, as BuildWarbondList reads them). The ledger's entry is closed up when
 * the screen builds a card (BuildWarbondList, game.dll+0x1963860) or its pager (BuildWarbondPager, +0x19430B0).
 * shining.ini ledger_hidden = 0 shows it again. */
#define WB_LEDGER_ID 1112503528u   /* HellForge's id for yui.shining's "ledger": a session's mod-warbonds.json */
static HfFn_BuildWarbondList s_wbList;
static uint32_t s_wbListAt;   /* where the pointers are in the state: the game's +0x488, moved by HellForge (0x12AC00 in 0.5.0), so it is read from the code that uses it */
static HfFn_BuildWarbondPager s_wbPager;
static int WbHide(uintptr_t state)
{
    int32_t pair[2] = {0, 0};
    uintptr_t list[128];
    uint32_t id = 0;
    static int told;
    /* read each time: HellForge moves the list after the mods have loaded (at load the code still said +0x488) */
    if (!ReadAt(game + 0x1963860 + 0x46, &s_wbListAt, 4) || s_wbListAt < 0x328 || s_wbListAt > 0x4000000) return 0;
    if (s_ledgerHidden < 0.5f || !s_wbListAt || !state || !ReadAt(state + 0x320, pair, 8) || pair[0] < 1 || pair[0] > 128 || pair[1] < 0 || pair[1] >= pair[0]) return 0;
    if (!ReadAt(state + s_wbListAt, list, 8ull * (size_t)pair[0])) return 0;
    for (int i = 0; i < pair[0]; i++) if (!list[i] || !ReadAt(list[i] + 4, &id, 4) || !id) return 0;   /* not the warbonds' screen */
    for (int i = 0; i < pair[0]; i++)
    {
        if (!ReadAt(list[i] + 4, &id, 4) || id != WB_LEDGER_ID) continue;
        for (int k = i; k + 1 < pair[0]; k++) list[k] = list[k + 1];
        list[pair[0] - 1] = 0;
        if (pair[1] > i || pair[1] >= pair[0] - 1) pair[1] = pair[1] > 0 ? pair[1] - 1 : 0;
        memcpy((void*)(state + s_wbListAt), list, 8ull * (size_t)pair[0]);
        pair[0]--;
        memcpy((void*)(state + 0x320), pair, 8);
        if (!told) { told = 1; Log("her ledger is hidden from the Acquisition Center: it was warbond %d of %d there", i + 1, pair[0] + 1); }
        return 1;
    }
    return 0;
}
static void WbListDetour(int32_t index, uint8_t* state, uint8_t* out)
{
    int32_t n = 0;
    if (WbHide((uintptr_t)state) && ReadAt((uintptr_t)state + 0x320, &n, 4) && index >= n) index = n > 0 ? n - 1 : 0;
    s_wbList(index, state, out);
}
static void WbPagerDetour(uint8_t* screen, uint32_t* pair, void* r8, uint32_t r9)
{
    if (pair) WbHide((uintptr_t)pair - 0x320);
    s_wbPager(screen, pair, r8, r9);
}
static void WbHideInstall(void)
{
    int list, pager;
    if (s_ledgerHidden < 0.5f) return;
    if (!hf->code_matches(game + 0x1963860 + 0x42, "4E 8B AC C2")) { Log("her ledger in the Acquisition Center: NOT hidden: the list is not read where it was"); return; }
    list = hf_hook_BuildWarbondList(self, WbListDetour, &s_wbList, 0);
    if (list && hf->code_matches(game + 0x1963860, "48 85 D2 0F 84 35 04 00 00 4C 8B DC 53 48 81 EC 80 00 00 00")) list = hf->hook(self, game + 0x1963860, (void*)WbListDetour, (void**)&s_wbList);
    pager = hf_hook_BuildWarbondPager(self, WbPagerDetour, &s_wbPager, 0);
    if (pager && hf->code_matches(game + 0x19430B0, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55")) pager = hf->hook(self, game + 0x19430B0, (void*)WbPagerDetour, (void**)&s_wbPager);
    Log("her ledger in the Acquisition Center: %s", !list ? (pager ? "hidden (the list is hooked, the pager is not)" : "hidden") : "NOT hidden: the list could not be hooked");
}
#endif
