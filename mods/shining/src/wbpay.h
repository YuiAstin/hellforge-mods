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
#endif
