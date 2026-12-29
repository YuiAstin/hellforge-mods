/* Her own planet: a world of its own on the galactic map, where she comes down once the main objectives are done.
 *
 * The game's planet data holds placeholders it never shows. When the war's status arrives, one of them gets a place on the
 * map, an owner and a campaign, so the game itself makes its missions. The save keeps only where the ship is
 * parked; the game starts there without the planet too. Everyone in a lobby needs
 * the mod to see the planet; the host's machine brings her in. */
#define PLANET_PARSE 0x1071A10     /* game.dll: (json, status, error) reads a war status; 1 when it is whole */
#define PLANET_BOARD 0x11E3C10     /* game.dll: GenerateCampaignPlanetMissions (board, war, random) */
#define PLANET_WAR 0x347CEE8       /* game.dll: the war's state */
#define PLANET_CHOSEN 0x17A298     /* war: two planet indices, the ship's and the operation's */
#define PLANET_OBJECTIVES 0x3326DA0 /* game.dll: ObjectiveManager; +0x24 count, +0x60 instances of 0x1078 */
#define PLANET_INFO 0x118          /* size of a planet's info row */
#define PLANET_ROWS 512
typedef struct { uint32_t index, owner, health; float regen; int64_t players; float x, y; } PlanetStatus;
typedef struct { uint32_t id; uint16_t planet, pad; uint32_t type, count, race; uint8_t hasRace, end[3]; } PlanetCampaign;
_Static_assert(sizeof(PlanetStatus) == 0x20 && sizeof(PlanetCampaign) == 0x18, "the game's row sizes");
/* its name is the title of an entity that nothing spawns (a sentry, as the trooper has no name record): HellForge gives that a text id the game can show */
static HfEntity g_planetEntity = {.size = sizeof(HfEntity), .base = HF_ENTITY_AMG43_MACHINE_GUN_SENTRY, .name = "yui/hina-boss/planet", .title = c_planetName};
static uint64_t g_planetRes;
static struct { int here, done, tries, told; double check, doneAt; } g_planet;

typedef uint8_t (*PlanetParseFn)(void* json, uint8_t* status, void* error);
static PlanetParseFn s_planetParse;
static PlanetStatus g_planetStatus[PLANET_ROWS];
static PlanetCampaign g_planetCampaigns[PLANET_ROWS];
static uint8_t PlanetParse(void* json, uint8_t* out, void* error)
{
    uint8_t ok = s_planetParse(json, out, error);
    if (!ok || !out) return ok;
    PlanetStatus** rows = (PlanetStatus**)(out + 0x18);
    PlanetCampaign** camps = (PlanetCampaign**)(out + 0x38);
    uint32_t *n = (uint32_t*)(out + 0x20), *m = (uint32_t*)(out + 0x40), kept = 0;
    if (!*rows || !*n || *n >= PLANET_ROWS || !*camps || *m >= PLANET_ROWS) return ok;
    for (uint32_t i = 0; i < *m; i++)
        if ((*camps)[i].planet == c_planetIndex) return ok;   /* the war uses it now */
    for (uint32_t i = 0; i < *n; i++)
        if ((*rows)[i].index != (uint32_t)c_planetIndex) g_planetStatus[kept++] = (*rows)[i];
    g_planetStatus[kept++] = (PlanetStatus){(uint32_t)c_planetIndex, (uint32_t)c_planetOwner, 2000000, 4.1666665f, 0, c_planetX, c_planetY};
    memcpy(g_planetCampaigns, *camps, *m * sizeof **camps);
    g_planetCampaigns[*m] = (PlanetCampaign){.id = 90000u + (uint32_t)c_planetIndex, .planet = (uint16_t)c_planetIndex, .count = 10,
                                             .race = (uint32_t)c_planetOwner, .hasRace = 1};
    *rows = g_planetStatus;
    *n = kept;
    *camps = g_planetCampaigns;
    *m += 1;
    static int told;
    if (!told++) Log("planet: %d put on the map (%u planets, %u campaigns)", c_planetIndex, *n, *m);
    return ok;
}
static _Atomic uint32_t g_planetText;
/* The game's own lookup reads its entity data without a check: only once that is there */
static void PlanetReady(HfMod* mod, HfEvent event, void* user)
{
    HfFn_EncyclopediaRecord record = hf_fn_EncyclopediaRecord(self);
    uint8_t* r = record && g_planetRes ? record(g_planetRes) : NULL;
    uint32_t text = 0;
    if (r && ReadAt((uintptr_t)r, &text, 4)) atomic_store(&g_planetText, text);
    Log("planet: \"%s\" is text %08X", c_planetName, text);
}
/* The planet's info rows, in the war state's four copies, get her name */
static void PlanetName(void)
{
    static const uint32_t kCopies[4] = {0x18, 0x78F00, 0x101450, 0x17A338};
    uintptr_t war = Pointer(game + PLANET_WAR);
    uint32_t text = atomic_load(&g_planetText), index = 0, was = 0;
    if (!text || !war) return;
    for (int i = 0; i < 4; i++)
    {
        uintptr_t row = war + kCopies[i] - 0x10 + (uintptr_t)c_planetIndex * PLANET_INFO;
        if (!ReadAt(row + 0xC, &index, 4) || index != (uint32_t)c_planetIndex || !ReadAt(row + 0x24, &was, 4) || was == text) continue;
        hf->write(row + 0x24, &text, 4);
        hf->write(row + 0xCC, &text, 4);
        hf->write(row + 0xD0, &text, 4);
    }
}
/* The missions on offer are drawn from one random state, made of the war's time and the planet: with a state of our own she
 * always has the same missions on the same maps, for everyone. planet_seed picks the set; 0 lets the war choose. */
static HfFn_GenerateCampaignPlanetMissions s_planetBoard;
static void PlanetBoard(void* board, void* war, void* random)
{
    uint32_t planet = 0;
    uint64_t was = 0, seed = (uint32_t)c_planetSeed * UINT64_C(0x9E3779B97F4A7C15);
    if (c_planetSeed && random && ReadAt((uintptr_t)board + 0x2788, &planet, 4) && planet == (uint32_t)c_planetIndex)
    {
        memcpy(&was, random, 8);
        memcpy(random, &seed, 8);
        Log("planet: its missions are drawn from %d (the war's was %llX)", c_planetSeed, (unsigned long long)was);
    }
    s_planetBoard(board, war, random);
}
/* Main objectives (class 0) of the mission: how many there are, and how many are completed (state 2) */
static int PlanetObjectives(int* done)
{
    uintptr_t om = Pointer(game + PLANET_OBJECTIVES), at = om ? Pointer(om + 0x60) : 0;
    uint32_t n = 0, state = 0, kind = 0;
    int main = 0;
    *done = 0;
    if (!at || !ReadAt(om + 0x24, &n, 4) || n > 64) return 0;
    for (uint32_t i = 0; i < n; i++)
    {
        if (!ReadAt(at + i * 0x1078 + 0x1018, &state, 4) || !ReadAt(at + i * 0x1078 + 0x1038, &kind, 4) || kind) continue;
        main++;
        *done += state == 2;
    }
    return main;
}
/* The Gehenna Dungeon's mission is hers in another way: there she does not come after the objectives */
static int PlanetDungeon(void)
{
    static int (*here)(void);
    HMODULE m = here ? NULL : GetModuleHandleA("gehenna_dungeon.dll");
    if (m) here = (int (*)(void))(void*)GetProcAddress(m, "gehenna_dungeon_here");
    return here && here();
}
static int g_planetSkip;   /* a test key: the main objectives count as done */
static void PlanetFrame(void)
{
    if (!s_planetParse || g_now < g_planet.check) return;
    g_planet.check = g_now + 0.5;
    if (!g_inMission)
    {
        memset(&g_planet, 0, sizeof g_planet);
        g_planetSkip = 0;
        PlanetName();
        return;
    }
    uintptr_t war = Pointer(game + PLANET_WAR);
    uint32_t at[2] = {0};
    if (!war || !ReadAt(war + PLANET_CHOSEN, at, 8)) return;
    if (at[1] != (uint32_t)c_planetIndex) return;
    /* what every machine needs of her is loaded well before she comes */
    KbLoadFor(g_res);
    KbLoadFor(HF_ENTITY_MG43_MACHINE_GUN);
    KbLoadFor(HF_ENTITY_G3_SMOKE);
    if (!g_lead) return;
    if (!g_planet.here) { g_planet.here = 1; Log("planet: a mission on her planet%s", PlanetDungeon() ? ": the dungeon, where she does not come by herself" : ""); }
    if (PlanetDungeon()) return;
    int done = 0, main = PlanetObjectives(&done);
    if (g_planetSkip) done = main;
    if (main * 100 + done != g_planet.told) { g_planet.told = main * 100 + done; Log("planet: %d of %d main objectives done", done, main); }
    if (g_boss.entity) { g_planet.done = 1; return; }
    if (g_planet.done || g_come.due || !main || done < main) { if (done < main) g_planet.doneAt = 0; return; }
    if (!g_planet.doneAt) { g_planet.doneAt = g_now; return; }
    if (g_now - g_planet.doneAt < c_planetWait) return;
    if (g_planet.tries++ >= 5) { g_planet.done = 1; Log("planet: she could not be brought in"); return; }
    g_planet.check = g_now + 8;
    Come();
}
static void PlanetInit(const HfApi* api, HfMod* mod)
{
    if (!c_planet) return;
    g_planetRes = api->add_entity(mod, &g_planetEntity);
    api->on(mod, HF_EVENT_ENTITIES_READY, PlanetReady, NULL);
}
static void PlanetInstall(void)
{
    if (!c_planet) return;
    if (!hf->code_matches(game + PLANET_BOARD, "40 55 53 41 54 41 55 41 56 41 57 48 8D 6C 24 E8 48 81 EC 18 01 00 00 48 8B 05 E2 83 45 01 48 33 C4 48 89 45") ||
        hf->hook(self, game + PLANET_BOARD, (void*)PlanetBoard, (void**)&s_planetBoard)) Log("planet: its missions could not be fixed: they change with the war");
    if (!hf->code_matches(game + PLANET_PARSE, "48 89 5c 24 18 48 89 74 24 20 48 89 4c 24 08 55 57 41 55 41 56 41 57 48 8b ec 48 83 ec 50 41 8b 98 04 05 00 00") ||
        hf->hook(self, game + PLANET_PARSE, (void*)PlanetParse, (void**)&s_planetParse)) { s_planetParse = NULL; Log("planet: OFF (the war status could not be hooked)"); }
}
