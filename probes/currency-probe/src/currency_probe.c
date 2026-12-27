/* Currency Probe (yui.currency-probe): research for a shop in Shared Mods. Can a mod spend the player's currency so that
 * it stays spent?
 *
 * The session's backend keeps the balances, and the game's copy only changes with its replies. The backend sells any
 * unpaid catalogue item at its own price through POST /Progression/buy/v2, any number of times, 1 to 100 at once. So a
 * leftover consumable of a known price, bought n at a time, is a spend of n times that price: the reply names the price
 * as a negative amount, and the game takes it from its copy.
 *
 * The request is built as the game builds it (game.dll+0x12C1DE0, which has no caller and a fixed amount of 1) and goes
 * through the game's own sender (0x12CCD20). The Superstore's purchase (0x136C3A0) is not touched.
 *
 * Driven by the last line of %LOCALAPPDATA%\HellForgeMods\bridge\currency.txt, once each time its number changes:
 *   <number> bal                 logs the balances
 *   <number> buy <item> <count>  buys count of kItems[item] */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.1.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define REQUISITION 0xD7150EECu
#define COMMON 0xEDF6EAF5u
typedef struct Item { uint32_t mix, currency, price; } Item;
static const Item kItems[] = {
    {0xD54E01C8u, REQUISITION, 50},   /* held up to 100 */
    {0xA27489FBu, REQUISITION, 10},   /* held up to 500 */
    {0x7D15960Bu, COMMON, 10},        /* a package of 100 requisition: the game opens it, the backend does not (Settle) */
};
#define NITEMS ((int)(sizeof kItems / sizeof *kItems))
static const struct { uint32_t mix; const char* name; } kShown[] = {
    {REQUISITION, "requisition"}, {1276729503u, "medals"}, {COMMON, "common"}, {0xB1ED1C41u, "rare"}, {0xDAC0E9DBu, "super"},
    {0xD54E01C8u, "item 0"}, {0xA27489FBu, "item 1"}, {0x7D15960Bu, "item 2"},
};
#define NSHOWN ((int)(sizeof kShown / sizeof *kShown))

static double g_now;

/* The catalogue's places as RemoveItemAmount's own code has them now: HellForge moves the catalogue and rewrites them. */
static uint32_t g_count, g_index, g_records;
static int Places(void)
{
    uintptr_t f = game + 0x136F5E0;
    return ReadAt(f + 0x10, &g_count, 4) && ReadAt(f + 0x25, &g_index, 4) && ReadAt(f + 0x59, &g_records, 4);
}
static int64_t Balance(uint32_t mix)
{
    uintptr_t p = Pointer(game + 0x347CEF8);
    uint32_t n = 0;
    if (!p || !ReadAt(p + g_count, &n, 4) || n > 65536) return -1;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t e[2];
        int32_t amount;
        if (!ReadAt(p + g_index + i * 24ull, e, 8)) return -1;
        if (e[1] == mix) return ReadAt(p + g_records + e[0] * 0xB8ull + 0xB0, &amount, 4) ? amount : -1;
    }
    return -1;
}
static void Balances(const char* why)
{
    char t[400];
    int len = 0;
    for (int i = 0; i < NSHOWN; i++) len += snprintf(t + len, sizeof t - (size_t)len, " %s %lld,", kShown[i].name, (long long)Balance(kShown[i].mix));
    hf->log(self, "%s:%s", why, t);
}

/* What the reply's handler reads of a purchase (0x12C50D0, the buy/v2 case): the item, its state (1 sent, 2 bought), the
 * progression, and the price list. Static: the reply comes some frames later. */
typedef struct Purchase
{
    uint32_t mix, amount, state, _0C;
    void* progression;
    uint32_t _18, _1C, _20;
    struct { uint32_t mix, amount; } cost[4];
    uint32_t costs;
    uint8_t _48[0x40];
} Purchase;
_Static_assert(offsetof(Purchase, progression) == 0x10 && offsetof(Purchase, cost) == 0x24 && offsetof(Purchase, costs) == 0x44, "the game's layout");
static Purchase g_buy;
static double g_sentAt = -1;
static int64_t g_requisition;   /* before the purchase */

static void Buy(int item, uint32_t count)
{
    static uint8_t request[0xC60];
    if (item < 0 || item >= NITEMS || count < 1 || count > 100) { hf->log(self, "refused: item 0-%d, count 1-100", NITEMS - 1); return; }
    if (g_sentAt >= 0) { hf->log(self, "refused: the last purchase has no answer yet"); return; }
    uint8_t running = 0;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    if (!pool || !ReadAt(pool + 0x28, &running, 1) || running) { hf->log(self, "refused: in a mission"); return; }
    const Item* it = &kItems[item];
    uintptr_t api = Pointer(game + 0x3326308), json = api ? Pointer(api + 0x128) : 0;
    uintptr_t client = Pointer(game + 0x347CEE0), account = Pointer(game + 0x347CEE8), progression = Pointer(game + 0x347CEF8);
    if (!json || !client || !account || !progression) { hf->log(self, "refused: not logged in"); return; }
    if (Balance(it->currency) < (int64_t)it->price * count) hf->log(self, "note: the balance does not cover it: the backend should refuse");
    void* (*object)(void*, void*) = (void* (*)(void*, void*))Pointer(json + 0x140);
    void (*number)(void*, const char*, uint32_t) = (void (*)(void*, const char*, uint32_t))Pointer(json + 0xF8);
    void* (*list)(void*, const char*) = (void* (*)(void*, const char*))Pointer(json + 0x150);
    void* (*entry)(void*, uint32_t) = (void* (*)(void*, uint32_t))Pointer(json + 0x158);
    if (!object || !number || !list || !entry) { hf->log(self, "refused: the game's JSON functions are not there"); return; }
    uint8_t other = 0;
    uint32_t war = 0;
    ReadAt(account + 0x1F8011, &other, 1);
    ReadAt(account + (other ? 0x147458 : 0x46020), &war, 4);

    memset(&g_buy, 0, sizeof g_buy);
    g_buy.mix = it->mix;
    g_buy.amount = count;
    g_buy.state = 1;
    g_buy.progression = (void*)progression;
    g_buy._1C = 5;
    g_buy._20 = 1;
    g_buy.cost[0].mix = it->currency;
    g_buy.cost[0].amount = it->price * count;
    g_buy.costs = 1;

    void* body = object(NULL, NULL);
    number(body, "mixId", it->mix);
    number(body, "amount", count);
    number(body, "warId", war);
    void* cost = entry(list(body, "expectedCost"), 0);
    number(cost, "mixId", it->currency);
    number(cost, "amount", it->price * count);

    memset(request, 0, sizeof request);
    *(uint32_t*)(request + 4) = 0xB04E1BEBu;
    *(uint32_t*)(request + 8) = 1;
    snprintf((char*)request + 0xC, 0xC00, "%s/Progression/buy/v2", (const char*)(client + 0x44));
    *(void**)(request + 0xC10) = body;
    *(uint32_t*)(request + 0xC18) = 0x1E;
    *(void**)(request + 0xC20) = &g_buy;
    Balances("before");
    g_requisition = Balance(REQUISITION);
    g_sentAt = g_now;
    uint8_t sent = ((uint8_t (*)(uintptr_t, void*))(game + 0x12CCD20))(client, request);
    hf->log(self, "asked for %u of item %d (%08X) for %u of %08X: %s", count, item, it->mix, it->price * count, it->currency, sent ? "sent" : "not sent");
    if (!sent) g_sentAt = -1;
}

/* The requisition the game added out of a samples purchase, taken back: the saved balance never had it. */
static void Settle(void)
{
    int64_t extra = Balance(REQUISITION) - g_requisition;
    /* by address: hf_fn_RemoveItemAmount answers NULL once HellForge has moved the catalogue in its code (checked in Loaded) */
    HfFn_RemoveItemAmount take = (HfFn_RemoveItemAmount)(game + 0x136F5E0);
    if (g_buy.cost[0].mix == REQUISITION || extra <= 0) return;
    take((void*)Pointer(game + 0x347CEF8), REQUISITION, (uint32_t)extra);
    hf->log(self, "took back %lld requisition the game added", (long long)extra);
}

static void PollFile(void)
{
    static double next;
    static long last = -1;
    char path[MAX_PATH], tail[256], *line = tail;
    if (g_now < next) return;
    next = g_now + 0.5;
    const char* local = getenv("LOCALAPPDATA");
    if (!local) return;
    snprintf(path, sizeof path, "%s\\HellForgeMods\\bridge\\currency.txt", local);
    FILE* f = fopen(path, "rb");
    if (!f) { if (last < 0) last = 0; return; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, size > 255 ? size - 255 : 0, SEEK_SET);
    tail[fread(tail, 1, 255, f)] = 0;
    fclose(f);
    size_t n = strlen(tail);
    while (n && (tail[n - 1] == '\n' || tail[n - 1] == '\r')) tail[--n] = 0;
    for (char* c = tail; *c; c++) if (*c == '\n') line = c + 1;
    char* end;
    long number = strtol(line, &end, 10);
    int first = last < 0;
    if (number == last) return;
    last = number;
    if (first) return;
    if (!strcmp(end, " bal")) { Balances("balances"); return; }
    int item;
    unsigned count;
    if (sscanf(end, " buy %d %u", &item, &count) == 2) Buy(item, count);
    else hf->log(self, "not understood: %s", line);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game) return;
    if (g_sentAt >= 0 && g_buy.state != 1)
    {
        hf->log(self, "answered after %.2f s: state %u (2 bought, else refused)", g_now - g_sentAt, g_buy.state);
        Settle();
        Balances("after");
        g_sentAt = -1;
    }
    else if (g_sentAt >= 0 && g_now - g_sentAt > 40)
    {
        hf->log(self, "no answer in 40 s (state %u)", g_buy.state);
        Balances("after");
        g_sentAt = -1;
    }
    PollFile();
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs);
    if (!g || gs != 74727424u) { hf->log(self, "REFUSED: not build " BUILD); return; }
    if (!hf->code_matches(g + 0x12CCD20, "48 89 5c 24 08 57 48 83 ec 30 c7 02 ff ff ff ff 48 8b da 83 b9 70 1c 03 00 00") ||
        !hf->code_matches(g + 0x136F5E0, "85 d2 0f 84 91 00 00 00 53 48 83 ec 20 44 8b 91"))
    { hf->log(self, "REFUSED: the game's sender or item code is not the reviewed one"); return; }
    game = g;
    if (!Places()) { game = 0; hf->log(self, "REFUSED: the catalogue's places could not be read"); return; }
    hf->log(self, "ready: count +0x%X, index +0x%X, records +0x%X", g_count, g_index, g_records);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    api->log(mod, "Currency Probe " VERSION);
    return api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || !api->on_game_thread(mod, Tick, NULL);
}
