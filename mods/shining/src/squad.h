/* Shining in the game's own squad list (0.32.0; Yui: "make her a real squad slot is pretty much the idea", then, asked
 * which way: the squad HUD only).
 *
 * The HUD's squad widget (game+0x182D9E0) makes one row for each entry of the session's peer table (a pointer at
 * game+0x347CED8: 4 entries of 0xC0 bytes, +0 the peer id (0: free), +8 the player's name, +0x89 the tag: a letter and a number) other than the
 * local player's, and the row's own update (game+0x182F560: row, frame time, entry) finds that peer's player in the
 * PlayerManager for its health, stims, grenades and stratagems. She is no player: a slot in the PlayerManager would
 * make her one to every part of the game that reads it (about 1,200 places: mission failure, reinforcements, the
 * network, the end screen), so she is lent a free peer entry for the length of the widget's update only. The row's
 * update then takes its "no player yet" way (her name, everything else hidden), and the mod fills in the rest with the
 * row's own parts: the health bar (row+0xF38; the health fraction it follows at row+0x1C14), and the two counters
 * beside it shown full. Nothing else in the game sees the entry: it is put back before the update returns. */
#ifndef SQUAD_H
#define SQUAD_H
#define SQ_WIDGET 0x182D9E0
#define SQ_ROW 0x182F560
#define SQ_PEERS 0x347CED8
#define SQ_FAKE_PEER 0x5348494E494E4701ull
static void (*o_sqWidget)(uint32_t* widget, float dt, uintptr_t a3, uintptr_t a4);
static void (*o_sqRow)(uintptr_t row, float dt, uint64_t* peer);
static uint64_t* g_sqEntry;      /* the entry lent to her, only inside the widget's update */
static int g_sqOk;       /* hooked; the parts the row is filled with are the reviewed code */
static unsigned g_sqRows;
/* her tag: S and the number after the players' (S2 beside one player) */
static void SqTag(char tag[3], const uint64_t* lent)
{
    uintptr_t peers = Pointer(game + SQ_PEERS);
    int n = 1;
    for (int i = 0; peers && i < 4; i++) if ((const uint64_t*)(peers + 0xC0ull * i) != lent && *(uint64_t*)(peers + 0xC0ull * i)) n++;
    tag[0] = 'S'; tag[1] = (char)('0' + n); tag[2] = 0;
}
static void SqRowDetour(uintptr_t row, float dt, uint64_t* peer)
{
    o_sqRow(row, dt, peer);
    if (!peer || peer != g_sqEntry || !g_sqOk) return;
    {
        void (*alpha)(uintptr_t, float) = (void (*)(uintptr_t, float))(game + 0x1448AD0);
        void (*barShow)(uintptr_t) = (void (*)(uintptr_t))(game + 0x1816350);
        void (*barLow)(uintptr_t, uint64_t) = (void (*)(uintptr_t, uint64_t))(game + 0x1816150);
        void (*barStep)(uintptr_t, float) = (void (*)(uintptr_t, float))(game + 0x1815FA0);
        void (*count)(uintptr_t, float) = (void (*)(uintptr_t, float))(game + 0x1832BD0);
        void (*countStep)(uintptr_t) = (void (*)(uintptr_t))(game + 0x18327D0);
        float frac = g_sheMax > 0 ? (float)(g_sheHp < 0 ? 0 : g_sheHp) / (float)g_sheMax : 0;
        if (frac > 1) frac = 1;
        alpha(row + 0xE28, 1.0f);
        alpha(row + 0x7DE0, 1.0f);
        alpha(row + 0x9258, 0.0f);            /* the "joining" line */
        {
            /* her tag in her own colour (the game's comes from the player's slot, which she has none of); the voice icons off */
            /* 0.33.0: white, not gold (Yui: "white would make her seem special"): no player's colour is white */
            static const float white[3] = {0.93f, 0.93f, 0.93f};
            HfFn_SetElementColour colour = hf_fn_SetElementColour(self);
            if (colour) colour((void*)(row + 0x6F8), white);
            alpha(row + 0x6F8, 1.0f);
            alpha(row + 0xB78, 0.0f);
            alpha(row + 0xCD0, 0.0f);
        }
        if (*(float*)(row + 0x1C14) != frac) { *(float*)(row + 0x1C14) = frac; barShow(row + 0xF38); }
        barLow(row + 0xF38, frac < 0.25f);
        count(row + 0x1C20, 1.0f);
        count(row + 0x2298, 1.0f);
        barStep(row + 0xF38, dt);
        countStep(row + 0x1C20);
        countStep(row + 0x2298);
        if (!g_sqRows++) Log("her squad row: drawn by the game's squad list (health %.0f%%)", (double)frac * 100);
    }
}
static void SqWidgetDetour(uint32_t* widget, float dt, uintptr_t a3, uintptr_t a4)
{
    uintptr_t peers = Pointer(game + SQ_PEERS);
    uint32_t she = atomic_load(&g_she);
    uint8_t keep[0xC0];
    uint64_t* entry = NULL;
    if (i_hud && peers && she && g_inMission && g_sheMax > 0)
        for (int i = 0; i < 4 && !entry; i++) if (!*(uint64_t*)(peers + 0xC0ull * i)) entry = (uint64_t*)(peers + 0xC0ull * i);
    if (!entry) { o_sqWidget(widget, dt, a3, a4); return; }
    memcpy(keep, entry, sizeof keep);
    memset(entry, 0, sizeof keep);
    entry[0] = SQ_FAKE_PEER;
    strcpy((char*)entry + 8, "Shining");
    {
        /* 0.32.1 (Yui: "it just takes the first letter of the player's name and adds an incremental number"): the entry's
         * second text (+0x89) is that tag, not a name: the row draws it in its tag box. Hers: S and the next number. */
        SqTag((char*)entry + 0x89, entry);
    }
    g_sqEntry = entry;
    o_sqWidget(widget, dt, a3, a4);
    g_sqEntry = NULL;
    memcpy(entry, keep, sizeof keep);
}
/* Her tag on the map (0.33.0; Yui: "next is just replacing the green dot of her with the tag"). The map's player pass
 * (game+0x18AEBC0) has four markers, one for each Helldiver in the mission, and switches the rest off: +0x5B460 +
 * 0x110 k the marker (its place), +0x5B8A0 + 0x110 k its heading arrow, +0x5BCE0 + 0x158 k the tag, +0x5C240 + 0x158 k
 * the tag of a dead one, +0x5C7A0 + 0x480 k its dot. After that pass the last marker, when no Helldiver has it, is
 * given to her: placed where she is (the map's own scale and origin: +0x120, +0x130, +0x148), her tag in white. */
#define MAP_PLAYERS 0x18AEBC0
static void (*o_mapPlayers)(uintptr_t map);
static unsigned g_mapTags;
static void MapPlayersDetour(uintptr_t map)
{
    o_mapPlayers(map);
    uint32_t she = atomic_load(&g_she), avatars = 9;
    uintptr_t am = Pointer(game + 0x3326D20);
    float p[3];
    if (!i_mapIcon || !she || g_sheHp <= 0 || !g_inMission || !am || !ReadAt(am + 0x6C, &avatars, 4) || avatars > 3 || !UnitPos(she, p)) return;
    {
        static const float white[3] = {0.93f, 0.93f, 0.93f};
        void (*alpha)(uintptr_t, float) = (void (*)(uintptr_t, float))(game + 0x1448AD0);
        void (*place)(uintptr_t, uint64_t) = (void (*)(uintptr_t, uint64_t))(game + 0x14476A0);
        void (*text)(uintptr_t, const char*) = (void (*)(uintptr_t, const char*))(game + 0x143DD60);
        HfFn_SetElementColour colour = hf_fn_SetElementColour(self);
        const int k = 3;
        uintptr_t mark = map + 0x5B460 + 0x110ull * k, arrow = map + 0x5B8A0 + 0x110ull * k, dot = map + 0x5BCE0 + 0x158ull * k, dead = map + 0x5C240 + 0x158ull * k, tag = map + 0x5C7A0 + 0x480ull * k;
        float s = *(float*)(map + 0x148), xy[2];
        uint64_t packed;
        char t[3];
        p[0] += (float)g_somOffset;
        xy[0] = (p[0] - *(float*)(map + 0x120)) * s + s * *(float*)(map + 0x130);
        xy[1] = (p[1] - *(float*)(map + 0x124)) * s + s * *(float*)(map + 0x134);
        memcpy(&packed, xy, 8);
        SqTag(t, NULL);
        text(tag, t);
        if (colour) { colour((void*)tag, white); colour((void*)dot, white); }
        {
            HfFn_SetWidgetVisible show = hf_fn_SetWidgetVisible(self);
            if (!g_mapTags)
                for (int q = 0; q < 4; q += 3)
                    Log("map marker %d: mark %08X a%.2f, arrow %08X a%.2f, tag %08X a%.2f, dead %08X a%.2f, dot %08X a%.2f", q, *(uint32_t*)(map + 0x5B460 + 0x110ull * q), (double)*(float*)(map + 0x5B460 + 0x110ull * q + 0x44),
                        *(uint32_t*)(map + 0x5B8A0 + 0x110ull * q), (double)*(float*)(map + 0x5B8A0 + 0x110ull * q + 0x44), *(uint32_t*)(map + 0x5BCE0 + 0x158ull * q), (double)*(float*)(map + 0x5BCE0 + 0x158ull * q + 0x44),
                        *(uint32_t*)(map + 0x5C240 + 0x158ull * q), (double)*(float*)(map + 0x5C240 + 0x158ull * q + 0x44), *(uint32_t*)(map + 0x5C7A0 + 0x480ull * q), (double)*(float*)(map + 0x5C7A0 + 0x480ull * q + 0x44));
            if (show) { show((void*)mark, 1); show((void*)tag, 1); show((void*)dot, 1); }
        }
        alpha(mark, 1.0f); alpha(tag, 1.0f); alpha(dot, 1.0f); alpha(arrow, 0.0f); alpha(dead, 0.0f);
        place(mark, packed);
        if (!g_mapTags++) Log("her map tag: %s drawn at %.0f %.0f (the map's fourth player marker)", t, (double)p[0], (double)p[1]);
    }
}
static void MapTagInstall(void)
{
    if (!i_mapIcon) return;
    if (!hf->code_matches(game + MAP_PLAYERS, "4C 8B DC 55 53 56 57 41 54 49 8D AB B8 FE FF FF 48 81 EC 20") || !hf->code_matches(game + 0x14476A0, "48 89 5C 24 18 48 89 6C 24 20 48 89 54 24 10 56 57 41 57 48") ||
        !hf->code_matches(game + 0x143DD60, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 85 D2 48 8D") || !hf->code_matches(game + 0x1448AD0, "40 57 48 83 EC 20 F3 0F 10 41 44 48 8B F9 0F 2E C1"))
    { Log("her map tag: the map's code is not the reviewed one: the syringe marker instead"); return; }
    if (hf->hook(self, game + MAP_PLAYERS, (void*)MapPlayersDetour, (void**)&o_mapPlayers)) { Log("her map tag: the map's player pass could not be hooked: the syringe marker instead"); return; }
    g_mapTagOn = 1;
    Log("her map tag: on");
}
static void SquadInstall(void)
{
    if (!i_hud) return;
    if (!hf->code_matches(game + SQ_WIDGET, "4C 8B DC 41 55 48 81 EC 20 01 00 00 41 0F 29 7B B8") || !hf->code_matches(game + SQ_ROW, "40 55 41 56 41 57 48 8D AC 24 60 FF FF FF 48 81 EC A0 01 00"))
    { Log("her squad row: the squad list's code is not the reviewed one: her own panel is shown instead"); return; }
    g_sqOk = hf->code_matches(game + 0x1448AD0, "40 57 48 83 EC 20 F3 0F 10 41 44 48 8B F9 0F 2E C1") && hf->code_matches(game + 0x1816350, "48 8B C4 48 89 58 18 57 48 81 EC 80 00 00 00 0F 29 70 E8") &&
             hf->code_matches(game + 0x1816150, "48 89 5C 24 20 55 48 8B EC 48 83 EC 30 48 8B D9 38 91 E4 0C") && hf->code_matches(game + 0x1815FA0, "40 53 48 83 EC 20 F3 0F 10 81 DC 0C 00 00 48 8B D9") &&
             hf->code_matches(game + 0x1832BD0, "40 57 48 83 EC 60 F3 0F 10 81 6C 06 00 00 48 8B F9 0F 2E C1") && hf->code_matches(game + 0x18327D0, "48 89 5C 24 10 57 48 81 EC 80 00 00 00 48 8B D9");
    if (!g_sqOk) { Log("her squad row: the row's parts are not the reviewed code: her own panel is shown instead"); return; }
    if (hf->hook(self, game + SQ_ROW, (void*)SqRowDetour, (void**)&o_sqRow) || hf->hook(self, game + SQ_WIDGET, (void*)SqWidgetDetour, (void**)&o_sqWidget)) { Log("her squad row: the squad list could not be hooked: her own panel is shown instead"); return; }
    g_sqOn = 1;
    Log("her squad row: on (the game's own squad list)");
}
#endif
