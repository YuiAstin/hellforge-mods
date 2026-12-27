/* Thunderstorm Weather: the storm as the game's own weather. Build 25480438; docs/research/weather.md, "How a storm
 * comes". Included by thunderstorm_weather.c.
 *
 * Every machine, once: a storm entity (the sandstorm's kind) and a hazard that brings it (the blizzard's kind), each with
 * records of its own; the hazard on every planet's list, so the mission's loader loads its package and the host's
 * mission spawns it; the storm's sky added to a planet's skies as they are built.
 * The host, each mission: whether the storm comes. When it does on a planet with weather of its own, it takes that
 * weather's place: the game has room for one storm, and stops on a second. */
#define ENTITY_DATA 0x346BF98u        /* *(game + this): the entity data; the component tables' pointers in it: */
#define TAB_HAZARD 0xF124F0u          /* {entity, index} x 58, then the records: 0x38 bytes */
#define TAB_WEATHER 0xF126D0u         /* x 18, 0x28 bytes */
#define TAB_TAG 0xF129F0u             /* x 66, 12 bytes */
#define ALERTS 0x21C95A0u             /* the HUD's alert kinds, 0x18 bytes each: a text id first */
#define ALERT_KIND 1u                 /* a kind the game's entities do not use */
#define WEATHER_CONTROL 0x33267D8u    /* *(game + this): the storm running now */
#define HAZARDS 0x33265A8u            /* *(game + this): the hazards running now */
#define SKIES 0x100FD20u              /* builds a planet's list of skies */
#define GAME_CLOSE 0x4EE7F0u          /* the game's own closing down, on its main thread */
#define STORM_SKY 0x7D5A11E3u         /* the storm's sky, a name of our own */
#define SKY_DAY UINT64_C(0xBD4EB2B24E9080C6)     /* the game's "lightning overcast" weather, by day and by night */
#define SKY_NIGHT UINT64_C(0x64DC87D1659467D8)
#define SKY_PACKAGE UINT64_C(0x815C335A24F7AB0F) /* what that weather shows: lightning, clouds, leaves (2.7 MB) */
#define RAIN_SKY UINT64_C(0x696FE371ADEB71E7)    /* Super Earth's heavy rain: the lightning weather is a dry one */
#define RAIN_PACKAGE UINT64_C(0x5D908A550EA62C69) /* its particles (2.3 MB) */
#define RAIN_PARTICLES UINT64_C(0xD3F87A523B9DC055)
#define WEATHERS 0x78B1E50u           /* *(*(game + 0x3326340) + this): the weather settings: rows' pointers +0x820, count +0x84C */
#define ROW_BYTES 0x341u              /* a weather's row, before its lists: +0x1C8 its particles {pointer, count}, 0x50 each */
#define OUR_DAY UINT64_C(0x7D5A11E300000001)     /* the storm's own rows */
#define OUR_NIGHT UINT64_C(0x7D5A11E300000002)
#define SANDSTORM UINT64_C(0xD7B60E973B295882)
#define BLIZZARD_HAZARD UINT64_C(0xD65B304D05CF9820)
#define WEATHER_TOWER UINT64_C(0x4D6701191DD4EA6F)   /* the Illuminate weather tower: its mission's storms never end */

static uint64_t g_storm, g_hazard;
static uint64_t g_rainHazard;         /* a hazard that brings nothing: a mission loads one package a hazard, this one's the rain */
static uint8_t* g_hazardRec;          /* the hazard's own record */
static int g_recordsOk, g_rolled, g_rowsOk;

typedef struct SkyEntry { uint32_t name, pad; uint64_t day, night, from; float seconds, blend; uint32_t alone; float one; } SkyEntry;
_Static_assert(sizeof(SkyEntry) == 0x30, "a sky is 0x30 bytes");
typedef struct SkyList { uint32_t count, pad; SkyEntry sky[32]; } SkyList;
typedef void (*SkiesFn)(void* settings, uint32_t seed, SkyList* out, const void* from, float share);
static SkiesFn g_skies;
static void SkiesDetour(void* settings, uint32_t seed, SkyList* out, const void* from, float share)
{
    g_skies(settings, seed, out, from, share);
    if (!g_recordsOk || !out->count || out->count >= 32) return;
    out->sky[out->count++] = (SkyEntry){STORM_SKY, 0, g_rowsOk ? OUR_DAY : SKY_DAY, g_rowsOk ? OUR_NIGHT : SKY_NIGHT, 0, 10, 10, 1, 1};   /* alone: never in the day's turn */
}

static uintptr_t Table(uint32_t at) { uintptr_t e = Pointer(game + ENTITY_DATA); return e ? Pointer(e + at) : 0; }
/* the slot of an entity in a component table, 0 when it has none */
static uintptr_t TableSlot(uintptr_t table, uint32_t slots, uint64_t entity)
{
    for (uint32_t k = 0, i = (uint32_t)(entity % slots); table && k < slots; k++, i = (i + 1) % slots)
    {
        uint64_t key = 0;
        if (!ReadAt(table + 16ull * i, &key, 8) || !key) return 0;
        if (key == entity) return table + 16ull * i;
    }
    return 0;
}
/* These three tables are full, and nothing else makes room in them. An entity's row holds its record's number, which the
 * game multiplies out from the table's start: a record in memory of our own, further up, has a number too. */
static uint8_t* OwnRecord(uint32_t tableAt, uint32_t slots, uint32_t size, uint64_t entity)
{
    uintptr_t table = Table(tableAt), slot = TableSlot(table, slots, entity), records = table + 16ull * slots;
    uint32_t index = 0;
    if (!slot || !ReadAt(slot + 8, &index, 4)) return NULL;
    uint8_t* page = NULL;
    for (uint64_t up = 0x1000000; !page && up < (uint64_t)size << 31; up += 0x1000000)
        page = VirtualAlloc((void*)((records + up) & ~(uintptr_t)0xFFFF), 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!page || (uintptr_t)page <= records) return NULL;
    uint64_t number = ((uintptr_t)page - records + size - 1) / size;
    uint8_t* mine = (uint8_t*)(records + number * size);
    if (number > UINT32_MAX || !ReadAt(records + (uint64_t)index * size, mine, size)) return NULL;
    uint32_t to = (uint32_t)number;
    return hf->write(slot + 8, &to, 4) ? NULL : mine;
}

/* a mod entity's text id for its title, as HellForge makes it: the upper half of the hash of "<name>#text", xor 1 */
static uint64_t Murmur(const char* text)
{
    const uint64_t m = UINT64_C(0xC6A4A7935BD1E995);
    size_t n = strlen(text), i = 0;
    uint64_t h = n * m;
    for (; i + 8 <= n; i += 8) { uint64_t k; memcpy(&k, text + i, 8); k *= m; k ^= k >> 47; k *= m; h ^= k; h *= m; }
    if (n & 7) { uint64_t k = 0; memcpy(&k, text + i, n & 7); h ^= k; h *= m; }
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return h;
}
#define STORM_NAME "yui/thunderstorm-weather/storm"
static void StormInit(void)
{
    static const char* const own[] = {"LoadoutPackageComponentData", NULL};
    HfEntity storm = {sizeof storm};
    storm.base = SANDSTORM;
    storm.name = STORM_NAME;
    storm.title = g_banner;
    g_storm = hf->add_entity(self, &storm);
    HfEntity hazard = {sizeof hazard};
    hazard.base = BLIZZARD_HAZARD;
    hazard.name = "yui/thunderstorm-weather/hazard";
    hazard.own_components = own;
    g_hazard = hf->add_entity(self, &hazard);
    hazard.name = "yui/thunderstorm-weather/rain";
    if (g_rain) g_rainHazard = hf->add_entity(self, &hazard);
    if (!g_storm || !g_hazard) Log("the storm's entities were refused (%s): no storm", hf->last_log ? hf->last_log(self) : "");
}
static void StormRecords(HfMod* mod, HfEvent event, void* user)
{
    if (g_recordsOk || !g_storm || !g_hazard || !game || !TableSlot(Table(TAB_WEATHER), 18, g_storm)) return;   /* (the entity data may load after the game) */
    uint32_t stride = 0;
    HfLoadoutPackage* pack = (HfLoadoutPackage*)hf->component_record("LoadoutPackageComponentData", g_hazard, &stride);
    uint8_t* weather = OwnRecord(TAB_WEATHER, 18, 0x28, g_storm);
    uint8_t* tag = OwnRecord(TAB_TAG, 66, 12, g_storm);
    g_hazardRec = OwnRecord(TAB_HAZARD, 58, 0x38, g_hazard);
    if (!pack || !weather || !tag || !g_hazardRec) { Log("the storm's records are not there (%d %d %d %d): no storm", !!pack, !!weather, !!tag, !!g_hazardRec); return; }
    HfLoadoutPackage mine = *pack;
    mine.package = SKY_PACKAGE;
    mine.audio_resource = 0;
    hf->write((uintptr_t)pack, &mine, sizeof mine);
    uint8_t* rain = g_rainHazard ? OwnRecord(TAB_HAZARD, 58, 0x38, g_rainHazard) : NULL;
    HfLoadoutPackage* rainPack = rain ? (HfLoadoutPackage*)hf->component_record("LoadoutPackageComponentData", g_rainHazard, &stride) : NULL;
    if (rainPack && rainPack != pack)
    {
        const float never[4] = {1e9f, 1e9f, 1e9f, 1e9f};
        memcpy(rain, never, sizeof never);
        mine.package = RAIN_PACKAGE;
        hf->write((uintptr_t)rainPack, &mine, sizeof mine);
    }
    else g_rainHazard = 0;
    const float times[5] = {g_coming, g_building, g_full, g_clearing, 30};
    const uint32_t sky = STORM_SKY, kind = ALERT_KIND;
    memcpy(weather, times, sizeof times);
    memcpy(weather + 0x1C, &sky, 4);
    memcpy(tag, &kind, 4);
    memcpy(g_hazardRec + 0x10, &g_storm, 8);
    uint32_t text = (uint32_t)(Murmur(STORM_NAME "#text") >> 32) ^ 1u;
    hf->write(game + ALERTS + ALERT_KIND * 0x18, &text, 4);
    g_recordsOk = 1;
    Log("the storm is in the game's weather: entity %016llx, brought by %016llx", (unsigned long long)g_storm, (unsigned long long)g_hazard);
}
/* The game frees the lists of its weathers and planets as it closes: given back first, as freeing ours crashed it. */
static struct { uintptr_t set, rows; uint32_t n; } g_rowsWere;
static int g_closing;
static void PlanetsBack(void);
typedef void (*CloseFn)(void);
static CloseFn g_close;
static void CloseDetour(void)
{
    g_closing = 1;
    PlanetsBack();
    if (g_rowsWere.set)
    {
        hf->write(g_rowsWere.set + 0x820, &g_rowsWere.rows, 8);
        hf->write(g_rowsWere.set + 0x84C, &g_rowsWere.n, 4);
    }
    Log("the game is closing: its own weather lists are back");
    g_close();
}
static void StormLoaded(void)
{
    if (!hf->code_matches(game + GAME_CLOSE, "48 89 5C 24 18 55 48 83 EC 50 48 89 74 24 60 E8 8C 95 5C 00") ||
        hf->hook(self, game + GAME_CLOSE, (void*)CloseDetour, (void**)&g_close) || !g_close)
    { Log("the game's closing down is not the reviewed code: no storm"); return; }
    if (!hf->code_matches(game + SKIES, "48 89 5C 24 18 55 56 57 48 83 EC 20 41 8B 41 28 49 8B F8 F3 0F 10 44 24 60") ||
        hf->hook(self, game + SKIES, (void*)SkiesDetour, (void**)&g_skies) || !g_skies)
        Log("the planets' skies are not the reviewed code: the storm comes without its sky");
    StormRecords(self, HF_EVENT_ENTITIES_READY, NULL);
}

/* ---- the storm's sky with rain: two rows of our own, the lightning weather's with the rain's particles added ---------- */
static uint8_t* RowOf(uintptr_t rows, uint32_t n, uint64_t name)
{
    for (uint32_t i = 0; i < n; i++)
    {
        uintptr_t row = Pointer(rows + 8ull * i);
        uint64_t is = 0;
        if (row && ReadAt(row, &is, 8) && is == name) return (uint8_t*)row;
    }
    return NULL;
}
static void RainRows(void)
{
    if (!g_rain || g_rowsOk || !g_rainHazard) return;
    uintptr_t g = Pointer(game + 0x3326340), set = g ? Pointer(g + WEATHERS) : 0, rows = set ? Pointer(set + 0x820) : 0;
    uint32_t n = 0;
    if (!rows || !ReadAt(set + 0x84C, &n, 4) || !n || n > 4096) return;
    uint8_t *day = RowOf(rows, n, SKY_DAY), *night = RowOf(rows, n, SKY_NIGHT), *wet = RowOf(rows, n, RAIN_SKY);
    struct { uint64_t at, count; } dayList, nightList, wetList;
    uint64_t rain = 0;
    if (!day || !night || !wet || !ReadAt((uintptr_t)day + 0x1C8, &dayList, 16) || !ReadAt((uintptr_t)night + 0x1C8, &nightList, 16) ||
        !ReadAt((uintptr_t)wet + 0x1C8, &wetList, 16) || dayList.count > 12 || nightList.count > 12 || wetList.count > 12)
    { g_rain = 0; Log("the rain's weather is not the reviewed one: a dry storm"); return; }
    uint8_t drops[0x50];
    for (uint64_t i = 0; i < wetList.count && !rain; i++)
    {
        if (!ReadAt((uintptr_t)wetList.at + 0x50 * i, drops, 0x50)) break;
        for (int k = 0; k < 0x50; k += 4) { uint64_t v; if (k <= 0x48) { memcpy(&v, drops + k, 8); if (v == RAIN_PARTICLES) rain = v; } }
    }
    uint8_t* mem = calloc(1, 8ull * (n + 2) + 2 * (ROW_BYTES + 15 + 0x50 * 13));
    if (!rain || !mem) { g_rain = 0; Log("the rain's particles were not found: a dry storm"); return; }
    uint64_t* list = (uint64_t*)mem;
    uint8_t* at = mem + 8ull * (n + 2);
    if (!ReadAt(rows, list, 8ull * n)) return;
    for (int k = 0; k < 2; k++)
    {
        uint8_t* from = k ? night : day;
        uint64_t had = k ? nightList.count : dayList.count, name = k ? OUR_NIGHT : OUR_DAY;
        uint8_t* parts = at + ((ROW_BYTES + 15) & ~15u);
        memcpy(at, from, ROW_BYTES);
        memcpy(parts, (const void*)(uintptr_t)(k ? nightList.at : dayList.at), 0x50 * had);
        memcpy(parts + 0x50 * had, drops, 0x50);
        memcpy(at, &name, 8);
        struct { uint64_t at, count; } now = {(uint64_t)(uintptr_t)parts, had + 1};
        memcpy(at + 0x1C8, &now, 16);
        list[n + (uint32_t)k] = (uint64_t)(uintptr_t)at;
        at = parts + 0x50 * 13;
    }
    uint32_t more = n + 2;
    g_rowsWere.set = set;
    g_rowsWere.rows = rows;
    g_rowsWere.n = n;
    hf->write(set + 0x820, &list, 8);
    hf->write(set + 0x84C, &more, 4);
    g_rowsOk = 1;
    Log("the storm has a sky of its own: the game's lightning weather with rain (rows %u and %u)", n, n + 1);
}

/* ---- the planets' lists --------------------------------------------------------------------------------------------
 * planet record +0x2C0: its hazards' resources, +0x2C8 how many. Two lists of our own for each: the game's with ours
 * added, and the same without the hazards that bring weather. */
typedef struct Planet { uintptr_t record, was; uint32_t wasCount, both, ours; uint64_t list[2][12]; } Planet;
static Planet* g_planets;
static uint32_t g_planetCount;
/* whether a hazard brings weather: what it brings has a weather record */
static int BringsWeather(uint64_t hazard)
{
    uintptr_t table = Table(TAB_HAZARD), slot = TableSlot(table, 58, hazard);
    uint32_t index = 0;
    uint64_t what = 0;
    return slot && ReadAt(slot + 8, &index, 4) && ReadAt(table + 0x3A0 + 0x38ull * index + 0x10, &what, 8) && what && TableSlot(Table(TAB_WEATHER), 18, what);
}
static void PlanetsBack(void)
{
    for (uint32_t i = 0; i < g_planetCount; i++)
    {
        hf->write(g_planets[i].record + 0x2C0, &g_planets[i].was, 8);
        hf->write(g_planets[i].record + 0x2C8, &g_planets[i].wasCount, 4);
    }
}
static void PlanetsUse(int alone)
{
    if (g_closing) return;
    for (uint32_t i = 0; i < g_planetCount; i++)
    {
        Planet* p = &g_planets[i];
        uint64_t* list = p->list[alone ? 1 : 0];
        uint32_t n = alone ? p->ours : p->both;
        hf->write(p->record + 0x2C0, &list, 8);
        hf->write(p->record + 0x2C8, &n, 4);
    }
}
static void PlanetsFind(void)
{
    static double next;
    if (g_closing || g_planets || !g_recordsOk || g_clock < next) return;
    next = g_clock + 1;
    uintptr_t g = Pointer(game + 0x3326340), state = g ? Pointer(g + 0xAE288) : 0, all = state ? Pointer(state + 0x2D0) : 0, rows = all ? Pointer(all + 0x18) : 0;
    uint32_t n = 0, weather = 0;
    if (!rows || !ReadAt(all + 0xB0, &n, 4) || !n || n > 2048) return;
    Planet* made = calloc(n, sizeof *made);
    if (!made) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uintptr_t r = Pointer(rows + 8ull * i), list = r ? Pointer(r + 0x2C0) : 0;
        uint32_t count = 0;
        if (!r || !ReadAt(r + 0x2C8, &count, 4) || count > 9 || (count && !list)) continue;
        Planet* p = &made[g_planetCount++];
        p->record = r;
        p->was = list;
        p->wasCount = count;
        for (uint32_t k = 0; k < count; k++)
        {
            uint64_t h = 0;
            if (!ReadAt(list + 8ull * k, &h, 8)) continue;
            p->list[0][p->both++] = h;
            if (BringsWeather(h)) weather++;
            else p->list[1][p->ours++] = h;
        }
        p->list[0][p->both++] = g_hazard;
        p->list[1][p->ours++] = g_hazard;
        if (g_rainHazard) p->list[0][p->both++] = p->list[1][p->ours++] = g_rainHazard;
    }
    g_planets = made;
    RainRows();
    PlanetsUse(0);
    Log("the storm can come on %u planets, %u of them with weather of their own", g_planetCount, weather);
}

/* ---- each mission -------------------------------------------------------------------------------------------------- */
static uint32_t Role(void)
{
    HfSession s = {0};
    if (hf->session) hf->session(self, &s);
    return s.role;
}
/* a hazard waits a random time between these two for its first storm, and again after each has gone; the game keeps two
 * values of each (it reads the second) */
static void SetTimes(float soonest, float latest)
{
    float t[4] = {soonest, soonest, latest, latest};
    if (g_hazardRec) memcpy(g_hazardRec, t, sizeof t);
}
/* on the way to a mission, before its world is made (only the host's hazards count) */
static void StormRoll(void)
{
    PlanetsFind();
    g_rolled = g_recordsOk && g_planets && (g_force || Uniform() * 100 < g_chance);
    SetTimes(g_rolled ? g_soonest : 1e9f, g_rolled ? g_latest : 1e9f);
    if (g_planets) PlanetsUse(g_rolled);
    Log("the next mission: %s", g_rolled ? "a thunderstorm" : !g_planets ? "no storm (the planets' records were not found)" : "no storm this time");
}
/* the storm running now: 1 ours, 0 none, -1 another; its state and how far along it is */
static int StormNow(uint32_t* state, float* along, int* on)
{
    uintptr_t m = Pointer(game + WEATHER_CONTROL), d = m ? Pointer(m + 0x38) : 0;
    uint32_t count = 0, active = 0;
    uint64_t resource = 0;
    if (!m || !ReadAt(m + 8, &count, 4) || !count || !d || !ReadAt(d, &resource, 8)) return 0;
    ReadAt(m + 0x44, &active, 4);
    ReadAt(m + 0x48, along, 4);
    ReadAt(m + 0x50, state, 4);
    *on = active & 1;
    return resource == g_storm ? 1 : -1;
}
static int StormOn(void)
{
    uint32_t state = 0;
    float along = 0;
    int on = 0;
    return StormNow(&state, &along, &on) == 1 && on;
}
/* our hazard held back while another storm runs or the mission has the Illuminate's weather tower */
static void StormFrame(void)
{
    static uint32_t was = UINT32_MAX;
    static double next;
    if (!g_inMission) { PlanetsFind(); was = UINT32_MAX; return; }
    uint32_t state = 0;
    float along = 0;
    int on = 0, now = StormNow(&state, &along, &on);
    uint32_t key = (uint32_t)(now + 1) << 8 | state;
    if (key != was) { was = key; if (now) Log("weather: %s, part %u of 5", now == 1 ? "the thunderstorm" : "a storm of the game's", state); }
    if (!g_rolled || g_clock < next) return;
    next = g_clock + 0.5;
    uintptr_t h = Pointer(game + HAZARDS);
    uint32_t count = 0, ours = UINT32_MAX;
    int hold = now == -1;
    if (!h || !ReadAt(h + 0xC, &count, 4) || count > 16) return;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t d = Pointer(h + 0x128 + 8ull * i);
        uint64_t resource = 0;
        if (!d || !ReadAt(d, &resource, 8)) continue;
        if (resource == g_hazard) ours = i;
        if (resource == WEATHER_TOWER) hold = 1;
    }
    float left = 0;
    if (!hold || ours == UINT32_MAX || !ReadAt(h + 0x1A8 + 0x4Cull * ours, &left, 4) || left > 10) return;
    left = 15;
    hf->write(h + 0x1A8 + 0x4Cull * ours, &left, 4);
}
static void StormMission(int start)
{
    if (!start) { g_rolled = 0; SetTimes(1e9f, 1e9f); if (g_planets) PlanetsUse(0); }
}
