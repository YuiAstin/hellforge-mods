/* What stands on the map, and pieces put on it: props, look, place, block, unplace, track.
 *
 * The enemies' paths come from a navmesh made while the map loads, which a piece put down later is not in: block cuts a
 * box out of it. What the cut's calls take is from HellForge's shield_block.c (SkyeShade); this code is our own. */
#define MAP_UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
#define MAP_CUT_MAKE 0x812CC0u
#define MAP_CUT_DROP 0x8127A0u
#define MAP_CUT_LOCKS 0x27C6350u
static uint32_t (*g_mapWorldId)(const void*);
static uint32_t (*g_mapRay)(uint32_t, const void*, const void*, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void*, uint32_t);
static int g_mapCutOk;
static uint32_t g_mapUnits[256], g_mapCuts[64];
static int g_mapNUnits, g_mapNCuts;
static struct { uint32_t e; double until, next; } g_track;

static void MapInstall(void)
{
    if (hf->code_matches(exe + 0x79F860, "33 c0 4c 8d 05 c7 b2 01 02 0f 1f 80 00 00 00 00 49 39 0c c0 74 0c ff c0 83 f8 04 75 f3") &&
        hf->code_matches(exe + 0x7F4590, "48 8b c4 f3 0f 11 58 20 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48"))
    {
        g_mapWorldId = (void*)(exe + 0x79F860);
        g_mapRay = (void*)(exe + 0x7F4590);
    }
    g_mapCutOk = hf->code_matches(exe + MAP_CUT_MAKE, "48 89 5C 24 18 55 56 57 41 54 41 55") && hf->code_matches(exe + MAP_CUT_DROP, "85 D2 0F 84 32 01 00 00 41 54 41 55");
}
static int MapWorld(uint32_t* id)
{
    uintptr_t world = Pointer(game + 0x346BFA0);
    if (!g_mapRay || !world || !g_inMission) return 0;
    *id = g_mapWorldId((const void*)world);
    return *id < 4;
}
/* The first thing a ray meets that is not you: its distance, and its unit (0: the ground) */
static float MapRay(const float from[3], const float dir[3], float len, uint32_t* unit)
{
    uint32_t id, me = MyUnit();
    uint8_t hits[32 * 44];
    float best = -1;
    if (!MapWorld(&id)) return -1;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_mapRay(id, from, dir, len, 2, 1, 0, 0x80000009u, me, hits, 32);
    for (uint32_t i = 0; i < n && i < 32; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t u = Word(hits + 44u * i + 28);
        if (!isfinite(d) || d < 0.02f || (u && u == me) || (best >= 0 && d >= best)) continue;
        best = d;
        if (unit) *unit = u;
    }
    return best;
}
/* What a unit is, read from its object as the game's own UnitResourceName does (that answered 0 when asked from here) */
static uint64_t MapName(uint32_t unit)
{
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects = registry ? Pointer(registry + 0x88) : 0, o = unit && objects ? Pointer(objects + 8u * (uintptr_t)(unit & 0x3FFFFF)) : 0;
    uintptr_t r = o ? Pointer(o + 0x30) : 0;
    uint32_t id = 0;
    uint64_t name = 0;
    return r && ReadAt(o + 8, &id, 4) && id == unit && ReadAt(r, &name, 8) ? name : 0;
}
/* Where you stand and look, flat; and the ground under a point ahead and right of you */
static int MapSpot(float ahead, float right, float at[3], float f[2])
{
    float cam[3], look[3], me[3], from[3], down[3] = {0, 0, -1};
    uint32_t unit = MyUnit();
    if (!g_inMission || !unit || !UnitNode(unit, 0, me) || !Camera(cam, look)) return 0;
    float l = sqrtf(look[0] * look[0] + look[1] * look[1]);
    if (!(l > 0.1f)) return 0;
    f[0] = look[0] / l; f[1] = look[1] / l;
    from[0] = at[0] = me[0] + f[0] * ahead + f[1] * right;
    from[1] = at[1] = me[1] + f[1] * ahead - f[0] * right;
    from[2] = me[2] + 30;
    float d = MapRay(from, down, 80, NULL);
    at[2] = d >= 0 ? from[2] - d : me[2];
    return 1;
}
/* props [radius]: every unit near you by its resource, how many and the nearest, to props.txt */
static void MapProps(unsigned long long n, float radius)
{
    static struct { uint64_t res; uint32_t unit; int count; float nearest, at[3]; } row[1024];
    float me[3], p[3];
    uint32_t unit = MyUnit(), count = 0, id;
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects = registry ? Pointer(registry + 0x88) : 0;
    int rows = 0, units = 0;
    if (!g_inMission || !objects || !UnitNode(unit, 0, me) || !ReadAt(registry + 0x98, &count, 4) || count > 0x400000) { Answer(n, 0, "not in a mission, or the units were not found"); return; }
    for (uint32_t s = 0; s < count; s++)
    {
        uintptr_t o = Pointer(objects + 8u * (uintptr_t)s);
        uint64_t res;
        if (!o || !ReadAt(o + 8, &id, 4) || (id & 0x3FFFFF) != s || !(res = MapName(id)) || !UnitNode(id, 0, p)) continue;
        float d = sqrtf((p[0] - me[0]) * (p[0] - me[0]) + (p[1] - me[1]) * (p[1] - me[1]) + (p[2] - me[2]) * (p[2] - me[2]));
        if (!(d <= radius)) continue;
        units++;
        int i = 0;
        while (i < rows && row[i].res != res) i++;
        if (i == rows) { if (rows == 1024) continue; rows++; row[i].res = res; row[i].count = 0; row[i].nearest = 1e9f; }
        row[i].count++;
        if (d < row[i].nearest) { row[i].nearest = d; row[i].unit = id; memcpy(row[i].at, p, 12); }
    }
    char path[MAX_PATH + 16];
    snprintf(path, sizeof path, "%s\\props.txt", g_dir);
    FILE* f = fopen(path, "wb");
    if (!f) { Answer(n, 0, "props.txt could not be written"); return; }
    for (int i = 0; i < rows; i++) fprintf(f, "%016llx\t%d\t%.1f\t%08x\t%.1f %.1f %.1f\r\n", (unsigned long long)row[i].res, row[i].count, (double)row[i].nearest, row[i].unit, (double)row[i].at[0], (double)row[i].at[1], (double)row[i].at[2]);
    fclose(f);
    Answer(n, 1, "%d units of %d kinds within %.0f m, in props.txt", units, rows, (double)radius);
}
static void MapLook(unsigned long long n)
{
    float cam[3], look[3];
    uint32_t unit = 0;
    int seen = g_inMission && Camera(cam, look);
    if (seen) for (int k = 0; k < 3; k++) cam[k] += look[k] * 3.5f;   /* past your own body */
    float d = seen ? MapRay(cam, look, 300, &unit) : -1;
    if (d < 0) Answer(n, 0, "nothing met");
    else
    {
        uintptr_t registry = Pointer(exe + 0x1A100F0), objects = registry ? Pointer(registry + 0x88) : 0, o = unit && objects ? Pointer(objects + 8u * (uintptr_t)(unit & 0x3FFFFF)) : 0;
        uint64_t q[10] = {0};
        float p[3] = {0};
        if (o) ReadAt(o, q, sizeof q);
        UnitNode(unit, 0, p);
        Answer(n, 1, "%.1f m: unit %08x %016llx at %.1f %.1f %.1f; its object %llx %llx %llx %llx %llx %llx %llx %llx", (double)d, unit, (unsigned long long)MapName(unit), (double)p[0], (double)p[1], (double)p[2],
               (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7]);
    }
}
/* place <resource> <ahead> <right> [up] [degrees]: a unit on the ground, turned from where you look */
static void MapPlace(unsigned long long n, const char* line)
{
    HfFn_WorldSpawnUnit spawn = hf_fn_WorldSpawnUnit(self);
    HfFn_MainWorld world = hf_fn_MainWorld(self);
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    uint64_t res = 0, none = 0;
    float ahead = 0, right = 0, up = 0, deg = 0, at[3], f[2];
    uint32_t handle = 0;
    if (sscanf(line, "%*s %llx %f %f %f %f", (unsigned long long*)&res, &ahead, &right, &up, &deg) < 3) { Answer(n, 0, "place <resource> <ahead> <right> [up] [degrees]"); return; }
    void* w = world ? world() : NULL;
    if (!spawn || !w || !MapSpot(ahead, right, at, f)) { Answer(n, 0, "not in a mission"); return; }
    if (!can || !(can(MAP_UNIT_TYPE, res) & 1)) { Answer(n, 0, "this mission has not loaded %016llx", (unsigned long long)res); return; }
    if (g_mapNUnits == 256) { Answer(n, 0, "256 are out"); return; }
    float a = deg * 0.01745329f, c = cosf(a), s = sinf(a), x = f[0] * c - f[1] * s, y = f[0] * s + f[1] * c;
    float pose[16] = {y, -x, 0, 0, x, y, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2] + up, 1};
    void* unit = spawn(w, &res, &none, pose, 0, 0, 1, 0);
    if (!unit || !ReadAt((uintptr_t)unit + 8, &handle, 4)) { Answer(n, 0, "no unit came back"); return; }
    g_mapUnits[g_mapNUnits++] = handle;
    Answer(n, 1, "unit %08x at %.1f %.1f %.1f", handle, (double)at[0], (double)at[1], (double)(at[2] + up));
}
/* block <ahead> <right> <wide> <deep> [degrees] [material]: a box no enemy path goes through. Another material is a
 * surface instead: 400003E6 a gate to break, 0 ordinary ground. */
static void MapBlock(unsigned long long n, const char* line)
{
    struct { uint32_t type, world, material, enable; const void* transform; uint64_t key; const void *points, *sizes; int32_t pointCount, sizeCount; uint32_t packed; } args;
    static float points[64][24];
    static uint32_t sizes[64];
    float ahead = 0, right = 0, wide = 0, deep = 0, deg = 0, at[3], f[2];
    uint32_t id, material = UINT32_MAX;   /* no surface at all, as the game cuts its own props */
    uint64_t lock = 0;
    if (sscanf(line, "%*s %f %f %f %f %f %x", &ahead, &right, &wide, &deep, &deg, &material) < 4) { Answer(n, 0, "block <ahead> <right> <wide> <deep> [degrees] [material hex]"); return; }
    if (!g_mapCutOk || g_mapNCuts == 64 || !MapWorld(&id) || !MapSpot(ahead, right, at, f) || !ReadAt(exe + MAP_CUT_LOCKS + 8u * id, &lock, 8) || !lock) { Answer(n, 0, "no cut can be made here"); return; }
    float a = deg * 0.01745329f, c = cosf(a), s = sinf(a), fx = f[0] * c - f[1] * s, fy = f[0] * s + f[1] * c;
    float* p = points[g_mapNCuts];
    for (int i = 0; i < 8; i++)
    {
        static const float kx[4] = {-0.5f, 0.5f, 0.5f, -0.5f}, ky[4] = {-0.5f, -0.5f, 0.5f, 0.5f};
        float r = kx[i % 4] * wide, d = ky[i % 4] * deep;
        *p++ = at[0] + fy * r + fx * d; *p++ = at[1] - fx * r + fy * d; *p++ = at[2] + (i < 4 ? -5.0f : 5.0f);
    }
    sizes[g_mapNCuts] = 8;
    memset(&args, 0, sizeof args);
    args.type = 2; args.world = id; args.material = material; args.enable = 1; args.points = points[g_mapNCuts]; args.sizes = &sizes[g_mapNCuts]; args.pointCount = 8; args.sizeCount = 1; args.packed = 1;
    uint32_t was = __builtin_ia32_stmxcsr();
    __builtin_ia32_ldmxcsr(was | 0x8000);   /* as the game does round these calls */
    uint32_t cut = ((uint32_t (*)(void*))(exe + MAP_CUT_MAKE))(&args);
    __builtin_ia32_ldmxcsr(was);
    if (!cut) { Answer(n, 0, "the cut was refused"); return; }
    g_mapCuts[g_mapNCuts++] = cut;
    Answer(n, 1, "cut %08x at %.1f %.1f %.1f, %.1f x %.1f m", cut, (double)at[0], (double)at[1], (double)at[2], (double)wide, (double)deep);
}
static void MapUnplace(unsigned long long n)
{
    HfFn_UnitSetUnitVisibility show = hf_fn_UnitSetUnitVisibility(self);
    uintptr_t api = Pointer(game + 0x3326308), table = api ? Pointer(api + 8) : 0, world = Pointer(game + 0x346BFA0);
    void (*destroy)(void*, uint32_t) = table ? (void*)Pointer(table + 0x60) : NULL;
    int sure = hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60"), units = g_mapNUnits, cuts = g_mapNCuts;
    uint32_t id;
    uint64_t lock = 0;
    for (int i = 0; i < units; i++)
    {
        if (!MapName(g_mapUnits[i])) continue;
        if (sure && destroy && world) destroy((void*)world, g_mapUnits[i]); else if (show) show(g_mapUnits[i], 0, 1);
    }
    if (cuts && MapWorld(&id) && ReadAt(exe + MAP_CUT_LOCKS + 8u * id, &lock, 8) && lock)
    {
        uint32_t was = __builtin_ia32_stmxcsr();
        __builtin_ia32_ldmxcsr(was | 0x8000);
        ((void (*)(uint32_t*, int))(exe + MAP_CUT_DROP))(g_mapCuts, cuts);
        __builtin_ia32_ldmxcsr(was);
    }
    g_mapNUnits = g_mapNCuts = 0;
    Answer(n, 1, "%d units and %d cuts taken away", units, cuts);
}
/* track <entity> <seconds>: where it is, twice a second, to track.txt */
static void MapFrame(void)
{
    uint8_t d[24];
    float p[3], me[3] = {0};
    char path[MAX_PATH + 16];
    if (!g_inMission) { g_mapNUnits = g_mapNCuts = 0; g_track.e = 0; return; }   /* they went with the map */
    if (!g_track.e || g_clock < g_track.next) return;
    g_track.next = g_clock + 0.5;
    if (g_clock > g_track.until || !(DescriptorAsk(g_track.e, d) || Descriptor(g_track.e, d)) || !UnitNode(Word(d + 12), 0, p)) { g_track.e = 0; return; }
    UnitNode(MyUnit(), 0, me);
    snprintf(path, sizeof path, "%s\\track.txt", g_dir);
    FILE* f = fopen(path, "ab");
    if (!f) return;
    fprintf(f, "%u\t%.1f\t%.2f\t%.2f\t%.2f\tyou\t%.2f\t%.2f\r\n", g_track.e, g_clock, (double)p[0], (double)p[1], (double)p[2], (double)me[0], (double)me[1]);
    fclose(f);
}
/* go <entity> <ahead> <right>: every destination its AI asks for becomes that spot, so its path there can be watched */
static struct { volatile LONG e; float at[3]; double until, next; } g_go;
typedef void (*MapDestFn)(void* unused, uint32_t entity, const float* at);
static MapDestFn s_mapDest;
static void MapDest(void* unused, uint32_t entity, const float* at) { s_mapDest(unused, entity, g_go.e && entity == (uint32_t)g_go.e ? g_go.at : at); }
static void MapGo(unsigned long long n, const char* line)
{
    unsigned e = 0;
    float ahead = 0, right = 0, f[2];
    if (sscanf(line, "%*s %u %f %f", &e, &ahead, &right) < 3 || !MapSpot(ahead, right, g_go.at, f)) { InterlockedExchange(&g_go.e, 0); Answer(n, 0, "go <entity> <m ahead> <m right>, in a mission"); return; }
    if (!s_mapDest && (!hf->code_matches(game + 0x5B36C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50") || hf->hook(self, game + 0x5B36C0, (void*)MapDest, (void**)&s_mapDest))) { Answer(n, 0, "the destination setter could not be hooked"); return; }
    InterlockedExchange(&g_go.e, (LONG)e);
    g_go.until = g_clock + 40;
    g_go.next = 0;
    Answer(n, 1, "entity %u sent to %.1f %.1f %.1f", e, (double)g_go.at[0], (double)g_go.at[1], (double)g_go.at[2]);
}
static void MapGoFrame(void)
{
    if (!g_go.e || !s_mapDest) return;
    int32_t health = 0;
    uint32_t life = 1;
    /* the setter does not check that the entity can still move: a dead one ends the game */
    if (!g_inMission || g_clock > g_go.until || !HealthOf((uint32_t)g_go.e, &health, &life) || life || health <= 0) { InterlockedExchange(&g_go.e, 0); return; }
    if (g_clock < g_go.next) return;
    g_go.next = g_clock + 3;   /* asked more often it never sets off */
    s_mapDest(NULL, (uint32_t)g_go.e, g_go.at);
}
static int MapDo(unsigned long long n, const char* cmd, const char* a1, const char* a2, const char* line)
{
    if (!strcmp(cmd, "props")) MapProps(n, atof(a1) > 0 ? (float)atof(a1) : 60);
    else if (!strcmp(cmd, "look")) MapLook(n);
    else if (!strcmp(cmd, "place")) MapPlace(n, line);
    else if (!strcmp(cmd, "block")) MapBlock(n, line);
    else if (!strcmp(cmd, "go")) MapGo(n, line);
    else if (!strcmp(cmd, "unplace")) MapUnplace(n);
    else if (!strcmp(cmd, "track"))
    {
        g_track.e = (uint32_t)strtoul(a1, NULL, 10);
        g_track.until = g_clock + (atof(a2) > 0 ? atof(a2) : 20);
        g_track.next = 0;
        Answer(n, 1, "following entity %u in track.txt", g_track.e);
    }
    else return 0;
    return 1;
}
