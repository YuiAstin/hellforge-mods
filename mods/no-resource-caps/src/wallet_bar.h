/* The balances at the top of the pause menu, ship management and weapon customization, made to fit bigger numbers.
 *
 * The game lays the bar out from the right: the level, the samples, the medals, then requisition and credits. The medal
 * number sits in a box 45 wide with its icon beside it, so a fifth digit ran under the icon; the samples stand 54 apart
 * and stop at 999. After each of the bar's own updates (0x17A8F20) the samples get their real counts, the box and the
 * places grow to what the numbers measure, and the game's row layout runs again, which moves the rest along. A bar long
 * enough to reach the menus' tabs is drawn smaller, from its right end. Numbers of the game's own size keep its own
 * spacing. */
#ifndef WALLET_BAR_H
#define WALLET_BAR_H

#define BAR_UPDATE 0x17A8F20u
#define UI_MEASURE 0x144E1A0u   /* (text): its size, from what it says now */
#define UI_PLACE 0x14476A0u     /* (element, x and y in one) */
#define UI_SIZE 0x1447160u      /* (element, width and height in one) */
#define UI_SCALE 0x1447ED0u     /* (element, both ways in one) */
#define UI_ROW 0x18F5C70u       /* (row): lays its elements out again when one of them changed */
/* the bar's parts */
#define BAR_SAMPLES 0x110u      /* the samples' panel, 188 x 88 */
#define BAR_PLACE 0x15E8u       /* a sample's place in it, 0x110 each */
#define BAR_COUNT 0x1D20u       /* a sample's number, centred on its place, 0x2B8 each */
#define BAR_LINE 0x1490u        /* the line at the panel's right end */
#define BAR_MEDAL_BOX 0x2908u
#define BAR_MEDALS 0x2A18u
#define BAR_MEDALS_MOST 0x2CD0u
#define BAR_WALLET 0x36C0u      /* the requisition's number */
#define BAR_ROW 0x4150u
#define BAR_LONGEST 714.0f      /* from the requisition's number to the level: ship management's four tabs end there */
#define VALUE 0xAB2A7B35u       /* the number in such a text */

static void (*g_barUpdate)(uintptr_t bar);
static int64_t Held(int i);

static uint64_t Two(float a, float b)
{
    uint32_t v[2];
    memcpy(v, &a, 4);
    memcpy(v + 1, &b, 4);
    return (uint64_t)v[1] << 32 | v[0];
}
static float Width(uintptr_t text)
{
    float w = 0;
    ((void (*)(uintptr_t))(game + UI_MEASURE))(text);
    return hf->read(text + 0x24, &w, 4) == 0 && w > 0 && w < 2000 ? w : 0;
}
static float Most(float a, float b) { return a > b ? a : b; }
static void BarUpdate(uintptr_t bar)
{
    void (*place)(uintptr_t, uint64_t) = (void (*)(uintptr_t, uint64_t))(game + UI_PLACE);
    void (*size)(uintptr_t, uint64_t) = (void (*)(uintptr_t, uint64_t))(game + UI_SIZE);
    void (*number)(uintptr_t, uint32_t, uint32_t) = (void (*)(uintptr_t, uint32_t, uint32_t))(game + 0x143CAD0u);
    float w[3], x[3];
    g_barUpdate(bar);
    for (int i = 0; i < 3; i++)
    {
        uintptr_t text = bar + BAR_COUNT + (uintptr_t)i * 0x2B8;
        int64_t n = Held(i + 1);
        if (n > 999) number(text, VALUE, (uint32_t)n);
        w[i] = Width(text);
    }
    /* a place is 20 wide with its number centred on it; the game's own step, 54, leaves 12 between two of "999" */
    x[0] = Most(30, 9 + w[0] / 2);
    for (int i = 1; i < 3; i++) x[i] = x[i - 1] + (w[i - 1] + w[i] < 86 ? 54 : (w[i - 1] + w[i]) / 2 + 16);
    float panel = Most(x[2] + 50, x[2] + 29 + w[2] / 2);
    for (int i = 0; i < 3; i++) place(bar + BAR_PLACE + (uintptr_t)i * 0x110, Two(x[i], -19));
    place(bar + BAR_LINE, Two(panel, 0));
    size(bar + BAR_SAMPLES, Two(panel, 88));
    /* the most the player can hold stands under the medals, squeezed into their box: 78 keeps seven digits readable */
    float medals = Most(g_res[4].cap > 9999 ? 78 : 45, Width(bar + BAR_MEDALS) + 1);
    size(bar + BAR_MEDAL_BOX, Two(medals, 55));
    size(bar + BAR_MEDALS_MOST, Two(medals - 1, 55));
    float whole = panel + medals + Width(bar + BAR_WALLET) + 316, fit = whole > BAR_LONGEST ? BAR_LONGEST / whole : 1;
    ((void (*)(uintptr_t, uint64_t))(game + UI_SCALE))(bar, Two(fit, fit));
    ((void (*)(uintptr_t))(game + UI_ROW))(bar + BAR_ROW);

    static int told;
    if (!told && w[0] > 0) { told = 1; Log("the balances' bar: samples %.0f, %.0f and %.0f wide, medals %.0f, drawn at %.2f", (double)w[0], (double)w[1], (double)w[2], (double)medals, (double)fit); }
}
static void BarInstall(void)
{
    const struct { uint32_t at; const char* code; } own[] = {
        {BAR_UPDATE, "40 55 41 55 41 56 48 8d 6c 24 b9 48 81 ec a0 00 00 00"}, {UI_MEASURE, "40 53 48 83 ec 70 48 8b d9 8b 09 8b c1 c1 e8 12"},
        {UI_PLACE, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10 56 57 41 57"}, {UI_SIZE, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10 56 57 41 57"},
        {UI_SCALE, "48 89 5c 24 18 48 89 6c 24 20 48 89 54 24 10 56 57 41 57"}, {UI_ROW, "40 57 48 83 ec 70 48 83 79 08 00 48 8b f9"},
    };
    int ok = 1;
    for (int i = 0; i < (int)(sizeof own / sizeof *own); i++) ok = ok && hf->code_matches(game + own[i].at, own[i].code);
    ok = ok && !hf->hook(self, game + BAR_UPDATE, (void*)BarUpdate, (void**)&g_barUpdate);
    Log("the balances' bar %s", ok ? "fits bigger numbers" : "stays as the game has it (its code is not the reviewed one)");
}
#endif
