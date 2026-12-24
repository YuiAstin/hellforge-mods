/* kitbase layer 2: the player's wallet: balances, payments that stay spent, and rewards that stay earned.
 *
 * The session's backend keeps the balances; the game's copy follows its replies. A change made only in the game is
 * gone at the next reply, so both ways go through requests the backend takes.
 *
 * Paying: the backend sells any unpaid catalogue item at its own price through POST /Progression/buy/v2, any number of
 * times, 1 to 100 at once. A leftover consumable bought n at a time is a payment of n times its price. HellForge's own
 * spend call replaces this once a release has one (pull request 527).
 * Rewards: the mission report's "lootedItems" lists are added to the profile, each currency up to its limit. A list
 * under the mod's own name holds the reward. Forge Credits and EXP are not loot: neither can be given this way.
 *
 * Include after kb_core.h. The two halves are separate: call KbWalletInit for one, KbRewardInit for the other. */
#ifndef KB_WALLET_H
#define KB_WALLET_H

#define KB_REQUISITION 0xD7150EECu
#define KB_COMMON 0xEDF6EAF5u
#define KB_RARE 0xB1ED1C41u
#define KB_SUPER 0xDAC0E9DBu
#define KB_MEDALS 0x4C19589Fu
#define KB_ENGINE_API 0x3326308u        /* +0x128: the engine's JSON writer */
#define KB_PAY_REMOVE 0x136F5E0u        /* RemoveItemAmount(progression, mixId, amount) */
#define KB_PAY_SEND 0x12CCD20u
#define KB_REWARD_REPORT 0x11E9680u     /* builds POST /Operation/Mission/end */

/* ---- paying (game thread only) ----
 * The request is built as the game builds it (game.dll+0x12C1DE0) and goes through the game's own sender. */
typedef struct KbPayItem { uint32_t mix, currency, price; } KbPayItem;
KB_VAR const KbPayItem kKbPayItems[] = {
    {0xD54E01C8u, KB_REQUISITION, 50},
    {0xA27489FBu, KB_REQUISITION, 10},
    {0x7D15960Bu, KB_COMMON, 10},      /* a package of 100 requisition: the game opens it, the backend does not (KbPayAnswer) */
};

/* What the reply's handler reads of a purchase (0x12C50D0, the buy/v2 case): the item, its state (1 sent, 2 bought,
 * another: refused), the progression and the price list. Static: the reply comes some frames later. */
typedef struct KbPayRequest
{
    uint32_t mix, amount, state, _0C;
    void* progression;
    uint32_t _18, _1C, _20;
    struct { uint32_t mix, amount; } cost[4];
    uint32_t costs;
    uint8_t _48[0x40];
} KbPayRequest;
_Static_assert(offsetof(KbPayRequest, progression) == 0x10 && offsetof(KbPayRequest, cost) == 0x24 && offsetof(KbPayRequest, costs) == 0x44, "the game's layout");
KB_VAR KbPayRequest kb_pay;
KB_VAR int kb_paySent;                  /* a payment waits for its answer */
KB_VAR int64_t kb_payHeld;              /* the requisition before it */
KB_VAR int kb_walletOn;
KB_VAR uint32_t kb_payCount, kb_payIndex, kb_payRecords;   /* the catalogue's places from the progression */

/* The places as RemoveItemAmount's own code has them now: HellForge moves the catalogue and rewrites them. */
KB_FN int KbWalletInit(void)
{
    uintptr_t f = game + KB_PAY_REMOVE;
    kb_walletOn = hf->code_matches(game + KB_PAY_SEND, "48 89 5c 24 08 57 48 83 ec 30 c7 02 ff ff ff ff 48 8b da 83 b9 70 1c 03 00 00") &&
              hf->code_matches(f, "85 d2 0f 84 91 00 00 00 53 48 83 ec 20 44 8b 91") &&
              ReadAt(f + 0x10, &kb_payCount, 4) && ReadAt(f + 0x25, &kb_payIndex, 4) && ReadAt(f + 0x59, &kb_payRecords, 4);
    return kb_walletOn;
}
/* How much of an item the player holds, -1 when it can't be read; *at remembers its place in the index */
KB_FN int64_t KbBalance(uint32_t mix, uint32_t* at)
{
    uintptr_t p = kb_walletOn ? Pointer(game + 0x347CEF8) : 0;
    uint32_t n = 0, e[2];
    int32_t amount;
    if (!p || !ReadAt(p + kb_payCount, &n, 4) || n > 65536) return -1;
    if (*at >= n || !ReadAt(p + kb_payIndex + *at * 24ull, e, 8) || e[1] != mix)
        for (*at = 0; ; ++*at)
        {
            if (*at >= n || !ReadAt(p + kb_payIndex + *at * 24ull, e, 8)) return -1;
            if (e[1] == mix) break;
        }
    return ReadAt(p + kb_payRecords + e[0] * 0xB8ull + 0xB0, &amount, 4) ? amount : -1;
}
KB_FN int64_t KbRequisition(void) { static uint32_t at; return KbBalance(KB_REQUISITION, &at); }
KB_FN int64_t KbCommon(void) { static uint32_t at; return KbBalance(KB_COMMON, &at); }

/* Sends one payment of at most `amount` of a currency; returns what it asks for, 0 when nothing could be sent. */
KB_FN uint32_t KbPaySend(uint32_t currency, uint32_t amount)
{
    static uint8_t request[0xC60];
    const KbPayItem* it = NULL;
    for (size_t i = 0; i < sizeof kKbPayItems / sizeof *kKbPayItems && !it; i++)
        if (kKbPayItems[i].currency == currency && amount >= kKbPayItems[i].price) it = &kKbPayItems[i];
    if (!it || !kb_walletOn || kb_paySent) return 0;
    uint32_t count = amount / it->price > 100 ? 100 : amount / it->price, cost = count * it->price;
    uintptr_t api = Pointer(game + KB_ENGINE_API), json = api ? Pointer(api + 0x128) : 0;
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

    memset(&kb_pay, 0, sizeof kb_pay);
    kb_pay.mix = it->mix;
    kb_pay.amount = count;
    kb_pay.state = 1;
    kb_pay.progression = (void*)progression;
    kb_pay._1C = 5;
    kb_pay._20 = 1;
    kb_pay.cost[0].mix = currency;
    kb_pay.cost[0].amount = cost;
    kb_pay.costs = 1;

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
    *(void**)(request + 0xC20) = &kb_pay;
    kb_payHeld = KbRequisition();
    kb_paySent = 1;
    if (!((uint8_t (*)(uintptr_t, void*))(game + KB_PAY_SEND))(client, request)) { kb_paySent = 0; return 0; }
    return cost;
}

/* The payment's answer: 0 none yet, 1 paid, -1 refused (nothing taken). */
KB_FN int KbPayAnswer(void)
{
    if (!kb_paySent || kb_pay.state == 1) return 0;
    kb_paySent = 0;
    /* the requisition the game took out of a samples item: the saved balance never had it. By address: the SDK's
     * hf_fn_RemoveItemAmount answers NULL once HellForge has moved the catalogue in its code. */
    int64_t extra = kb_pay.cost[0].mix == KB_COMMON ? KbRequisition() - kb_payHeld : 0;
    if (extra > 0 && extra <= 100)
        ((void (*)(void*, uint32_t, uint32_t))(game + KB_PAY_REMOVE))((void*)Pointer(game + 0x347CEF8), KB_REQUISITION, (uint32_t)extra);
    return kb_pay.state == 2 ? 1 : -1;
}

/* ---- rewards ----
 * What is owed waits for the next mission report this machine builds, and is paid with it. */
KB_VAR const uint32_t kKbRewardMix[5] = {KB_REQUISITION, KB_COMMON, KB_RARE, KB_SUPER, KB_MEDALS};
KB_VAR volatile LONG kb_rewardOwed[5];
KB_VAR char kb_rewardName[48];
typedef void (*KbReportFn)(void* json, const char* mission, void* record);
KB_VAR KbReportFn kb_rewardReport;

/* Owes the player an amount of one of the five currencies; any thread. 0 when it can't be paid. */
KB_FN int KbReward(uint32_t mix, int amount)
{
    if (!kb_rewardReport || amount < 1) return 0;
    for (int i = 0; i < 5; i++)
        if (kKbRewardMix[i] == mix) { InterlockedExchangeAdd(&kb_rewardOwed[i], amount); return 1; }
    return 0;
}
/* Forgets what is owed, for a reward that must not outlive its mission */
KB_FN void KbRewardClear(void) { for (int i = 0; i < 5; i++) InterlockedExchange(&kb_rewardOwed[i], 0); }
KB_FN void KbRewardDetour(void* json, const char* mission, void* record)
{
    kb_rewardReport(json, mission, record);
    uintptr_t api = Pointer(game + KB_ENGINE_API), w = api ? Pointer(api + 0x128) : 0;
    if (!w || !json) return;
    void* (*list)(void*, const char*) = (void* (*)(void*, const char*))Pointer(w + 0x150);
    void* (*entry)(void*, uint32_t) = (void* (*)(void*, uint32_t))Pointer(w + 0x158);
    void (*number)(void*, const char*, uint32_t) = (void (*)(void*, const char*, uint32_t))Pointer(w + 0xF8);
    if (!list || !entry || !number) return;
    void* loot = NULL;
    uint32_t at = 0;
    LONG paid[5] = {0};
    for (int i = 0; i < 5; i++)
    {
        LONG left = paid[i] = InterlockedExchange(&kb_rewardOwed[i], 0);
        for (; left > 0 && at < 60; left -= 10000)      /* the backend counts an entry up to 10,000 */
        {
            if (!loot) loot = list(entry(list(json, kb_rewardName), 0), "lootedItems");
            void* e = entry(loot, at++);
            number(e, "mixId", kKbRewardMix[i]);
            number(e, "amount", (uint32_t)(left > 10000 ? 10000 : left));
        }
    }
    if (at) Log("reward: in the mission's report: %ld requisition, %ld common, %ld rare, %ld super samples, %ld medals (%u entries)", paid[0], paid[1], paid[2], paid[3], paid[4], at);
}
/* `name`: letters only, the mod's own (its list in the report). 0 when the game's code is not the reviewed one. */
KB_FN int KbRewardInit(const char* name)
{
    snprintf(kb_rewardName, sizeof kb_rewardName, "%s", name);
    return hf->code_matches(game + KB_REWARD_REPORT, "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec 80 00 00 00 48 8b 05") &&
           !hf->hook(self, game + KB_REWARD_REPORT, (void*)KbRewardDetour, (void**)&kb_rewardReport);
}
#endif
