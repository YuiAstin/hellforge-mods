/* Payments: this machine's player's requisition and common samples, spent so that they stay spent.
 *
 * The session's backend keeps the balances; the game's copy follows its replies. It sells any unpaid catalogue item at
 * its own price through POST /Progression/buy/v2, any number of times, 1 to 100 at once. So a leftover consumable bought
 * n at a time is a payment of n times its price (Currency Probe 0.1.2). HellForge's own spend call replaces this once a
 * release has one (pull request 527).
 *
 * The request is built as the game builds it (game.dll+0x12C1DE0: no caller, a fixed amount of 1) and goes through the
 * game's own sender (0x12CCD20). Game thread only. Include after kb_core.h. */
#ifndef PAY_H
#define PAY_H

#define PAY_REQUISITION 0xD7150EECu
#define PAY_COMMON 0xEDF6EAF5u
#define PAY_REMOVE 0x136F5E0u           /* RemoveItemAmount(progression, mixId, amount) */
#define PAY_SEND 0x12CCD20u

typedef struct PayItem { uint32_t mix, currency, price; } PayItem;
static const PayItem kPayItems[] = {
    {0xD54E01C8u, PAY_REQUISITION, 50},
    {0xA27489FBu, PAY_REQUISITION, 10},
    {0x7D15960Bu, PAY_COMMON, 10},      /* a package of 100 requisition: the game opens it, the backend does not (PayAnswer) */
};

/* What the reply's handler reads of a purchase (0x12C50D0, the buy/v2 case): the item, its state (1 sent, 2 bought,
 * another: refused), the progression and the price list. Static: the reply comes some frames later. */
typedef struct PayRequest
{
    uint32_t mix, amount, state, _0C;
    void* progression;
    uint32_t _18, _1C, _20;
    struct { uint32_t mix, amount; } cost[4];
    uint32_t costs;
    uint8_t _48[0x40];
} PayRequest;
_Static_assert(offsetof(PayRequest, progression) == 0x10 && offsetof(PayRequest, cost) == 0x24 && offsetof(PayRequest, costs) == 0x44, "the game's layout");
static PayRequest g_pay;
static int g_paySent;                   /* a payment waits for its answer */
static int64_t g_payRequisition;        /* before it */
static int g_payOn;
static uint32_t g_payCount, g_payIndex, g_payRecords;   /* the catalogue's places from the progression */

/* The places as RemoveItemAmount's own code has them now: HellForge moves the catalogue and rewrites them. */
static int PayInit(void)
{
    uintptr_t f = game + PAY_REMOVE;
    g_payOn = hf->code_matches(game + PAY_SEND, "48 89 5c 24 08 57 48 83 ec 30 c7 02 ff ff ff ff 48 8b da 83 b9 70 1c 03 00 00") &&
              hf->code_matches(f, "85 d2 0f 84 91 00 00 00 53 48 83 ec 20 44 8b 91") &&
              ReadAt(f + 0x10, &g_payCount, 4) && ReadAt(f + 0x25, &g_payIndex, 4) && ReadAt(f + 0x59, &g_payRecords, 4);
    return g_payOn;
}
/* How much of an item the player holds, -1 when it can't be read; *at remembers its place in the index */
static int64_t PayBalance(uint32_t mix, uint32_t* at)
{
    uintptr_t p = g_payOn ? Pointer(game + 0x347CEF8) : 0;
    uint32_t n = 0, e[2];
    int32_t amount;
    if (!p || !ReadAt(p + g_payCount, &n, 4) || n > 65536) return -1;
    if (*at >= n || !ReadAt(p + g_payIndex + *at * 24ull, e, 8) || e[1] != mix)
        for (*at = 0; ; ++*at)
        {
            if (*at >= n || !ReadAt(p + g_payIndex + *at * 24ull, e, 8)) return -1;
            if (e[1] == mix) break;
        }
    return ReadAt(p + g_payRecords + e[0] * 0xB8ull + 0xB0, &amount, 4) ? amount : -1;
}
static int64_t PayRequisition(void) { static uint32_t at; return PayBalance(PAY_REQUISITION, &at); }
static int64_t PayCommon(void) { static uint32_t at; return PayBalance(PAY_COMMON, &at); }

/* Sends one payment of at most `amount` of a currency; returns what it asks for, 0 when nothing could be sent. */
static uint32_t PaySend(uint32_t currency, uint32_t amount)
{
    static uint8_t request[0xC60];
    const PayItem* it = NULL;
    for (size_t i = 0; i < sizeof kPayItems / sizeof *kPayItems && !it; i++)
        if (kPayItems[i].currency == currency && amount >= kPayItems[i].price) it = &kPayItems[i];
    if (!it || !g_payOn || g_paySent) return 0;
    uint32_t count = amount / it->price > 100 ? 100 : amount / it->price, cost = count * it->price;
    uintptr_t api = Pointer(game + 0x3326308), json = api ? Pointer(api + 0x128) : 0;
    uintptr_t client = Pointer(game + 0x347CEE0), account = Pointer(game + 0x347CEE8), progression = Pointer(game + 0x347CEF8);
    if (!json || !client || !account || !progression) return 0;
    void* (*object)(void*, void*) = (void* (*)(void*, void*))Pointer(json + 0x140);
    void (*number)(void*, const char*, uint32_t) = (void (*)(void*, const char*, uint32_t))Pointer(json + 0xF8);
    void* (*list)(void*, const char*) = (void* (*)(void*, const char*))Pointer(json + 0x150);
    void* (*entry)(void*, uint32_t) = (void* (*)(void*, uint32_t))Pointer(json + 0x158);
    if (!object || !number || !list || !entry) return 0;
    uint8_t other = 0;
    uint32_t war = 0;
    ReadAt(account + 0x1F8011, &other, 1);
    ReadAt(account + (other ? 0x147458 : 0x46020), &war, 4);

    memset(&g_pay, 0, sizeof g_pay);
    g_pay.mix = it->mix;
    g_pay.amount = count;
    g_pay.state = 1;
    g_pay.progression = (void*)progression;
    g_pay._1C = 5;
    g_pay._20 = 1;
    g_pay.cost[0].mix = currency;
    g_pay.cost[0].amount = cost;
    g_pay.costs = 1;

    void* body = object(NULL, NULL);
    number(body, "mixId", it->mix);
    number(body, "amount", count);
    number(body, "warId", war);
    void* price = entry(list(body, "expectedCost"), 0);
    number(price, "mixId", currency);
    number(price, "amount", cost);

    memset(request, 0, sizeof request);
    *(uint32_t*)(request + 4) = 0xB04E1BEBu;
    *(uint32_t*)(request + 8) = 1;
    snprintf((char*)request + 0xC, 0xC00, "%s/Progression/buy/v2", (const char*)(client + 0x44));
    *(void**)(request + 0xC10) = body;
    *(uint32_t*)(request + 0xC18) = 0x1E;
    *(void**)(request + 0xC20) = &g_pay;
    g_payRequisition = PayRequisition();
    g_paySent = 1;
    if (!((uint8_t (*)(uintptr_t, void*))(game + PAY_SEND))(client, request)) { g_paySent = 0; return 0; }
    return cost;
}

/* The payment's answer: 0 none yet, 1 paid, -1 refused (nothing taken). */
static int PayAnswer(void)
{
    if (!g_paySent || g_pay.state == 1) return 0;
    g_paySent = 0;
    /* the requisition the game took out of a samples item: the saved balance never had it. By address: the SDK's
     * hf_fn_RemoveItemAmount answers NULL once HellForge has moved the catalogue in its code. */
    int64_t extra = g_pay.cost[0].mix == PAY_COMMON ? PayRequisition() - g_payRequisition : 0;
    if (extra > 0 && extra <= 100)
        ((void (*)(void*, uint32_t, uint32_t))(game + PAY_REMOVE))((void*)Pointer(game + 0x347CEF8), PAY_REQUISITION, (uint32_t)extra);
    return g_pay.state == 2 ? 1 : -1;
}
#endif
