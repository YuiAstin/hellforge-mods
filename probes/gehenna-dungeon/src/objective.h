/* "Defeat Hina": a main objective of the mission's own, through the game's own objective system (docs/research/seaf-and-objectives.md).
 *
 * The map's own objectives are left out with the rest of the map, so without this one the mission has none. The donor is
 * Objective_gen_collect_samples, which no mission row names. Its entity, spawned by the host once the walls stand, registers itself; an
 * objective that is not in the mission's row counts as a main one. Definition: +0x34 and +0x38 title, +0x3C briefing, +0x40 icon. */
#define OBJ_DEFS 0x32EF870u
#define OBJ_RECORD_OF 0x4FA880u
#define OBJ_NEXT 0x5D7CE0u
#define OBJ_MANAGER 0x3326DA0u
#define OBJ_NAMED 0xEF85D6CF58E31D70ull   /* an entity with a name record, which the texts are copies of */
#define OBJ_KILLS 0xA39C3D37075AD193ull   /* Objective_bug_kill_world: its step is copied */
typedef struct { uint32_t id; uint64_t entity; const char* icon; } ObjDonor;
static const ObjDonor kObj[] = {{0xDE15642Cu, 0xDE71A7A387F30EF5ull, "yui/gehenna-dungeon/icons/objective"}
};
static const char* const kObjText[3] = {"DEFEAT SORASAKI HINA", "The head of Gehenna's Prefect Team is waiting in the Great Hall. Defeat her and get out.", "Defeat Hina"};
static struct { uint64_t text[3]; uintptr_t def[1], record[1]; int ok, texts, spawned, ended; } g_obj;

static uint32_t ObjWord(uintptr_t a) { uint32_t v = 0; ReadAt(a, &v, 4); return v; }
static void ObjPut(uintptr_t a, const void* v, size_t n) { if (hf->write(a, v, n)) Log("the objective: a write was refused"); }
static void ObjPut4(uintptr_t a, uint32_t v) { ObjPut(a, &v, 4); }
static void ObjInit(void)
{
    for (int k = 0; k < 3; k++)
    {
        char name[64];
        snprintf(name, sizeof name, "yui/gehenna-dungeon/text%d", k);
        HfEntity e = {.size = sizeof(HfEntity), .base = OBJ_NAMED, .name = name, .title = kObjText[k]};
        g_obj.text[k] = hf->add_entity(self, &e);
    }
}
static void ObjReady(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    uintptr_t g = hf->module_base("game.dll", NULL), kills;
    uint8_t step[0x120];
    if (!g || !hf->code_matches(g + OBJ_RECORD_OF, "48 85 C9 74 71 48 8B 05 ?? ?? ?? ?? 44 8B C1 4C 8B 90 58 27 F1 00") ||
        !hf->code_matches(g + OBJ_NEXT, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20")) { Log("NO OBJECTIVE: the game's code is not the reviewed one"); return; }
    uintptr_t (*record)(uint64_t) = (uintptr_t (*)(uint64_t))(g + OBJ_RECORD_OF);
    kills = record(OBJ_KILLS);
    if (!kills || !ReadAt(kills + 0x50, step, sizeof step) || ObjWord(kills + 0x50) != 7) { Log("NO OBJECTIVE: no step to copy"); return; }
    const uint64_t nobody = 1;
    const float goal = 1;
    memset(step + 8, 0, 8 * 0x18);
    memcpy(step + 8, &nobody, 8);
    for (int d = 0; d < COUNT_OF(kObj); d++)
    {
        for (int i = 0; i < 153; i++) if (ObjWord(g + OBJ_DEFS + 0xA0u * i) == kObj[d].id) g_obj.def[d] = g + OBJ_DEFS + 0xA0u * i;
        g_obj.record[d] = record(kObj[d].entity);
        if (!g_obj.def[d] || !g_obj.record[d]) { Log("NO OBJECTIVE: donor %d was not found", d); return; }
        uint64_t icon = hf->resource_hash(kObj[d].icon);
        ObjPut(g_obj.record[d] + 0x50, step, sizeof step);
        for (int k = 0; k < 10; k++) ObjPut(g_obj.record[d] + 0xA88 + 4u * k, &goal, 4);
        ObjPut4(g_obj.def[d] + 0x10, 0);
        ObjPut4(g_obj.def[d] + 0x24, 1);
        ObjPut(g_obj.def[d] + 0x40, &icon, 8);
    }
    g_obj.ok = 1;
}
/* once the game can give texts, on the ship or on the way down from it (a quick start leaves the ship in seconds): ours */
static void ObjShip(void)
{
    HfFn_EngineText text = hf_fn_EngineText(self);
    HfFn_EncyclopediaRecord named = hf_fn_EncyclopediaRecord(self);
    uint32_t id[3] = {0};
    if (!g_obj.ok || g_obj.texts) return;
    if (!text || !named) { static int told; if (!told++) Log("the objective: the game's %s is not to be found", text ? "names" : "texts"); return; }
    g_obj.texts = 1;
    for (int k = 0; k < 3; k++) { uint8_t* r = g_obj.text[k] ? named(g_obj.text[k]) : NULL; id[k] = r ? ObjWord((uintptr_t)r) : 0; }
    const char* t = id[0] ? (const char*)text(id[0]) : NULL;
    if (!t || strcmp(t, kObjText[0])) { Log("the objective: our title does not read back; it keeps the donor's texts"); return; }
    for (int d = 0; d < COUNT_OF(kObj); d++)
    {
        ObjPut4(g_obj.def[d] + 0x34, id[0]);
        ObjPut4(g_obj.def[d] + 0x38, id[0]);
        ObjPut4(g_obj.def[d] + 0x3C, id[1]);
        ObjPut4(g_obj.record[d] + 0x50 + 0xC8, id[2]);
    }
    Log("the objective is ready: %s", t);
}
/* the host: puts it in the mission, once */
static void ObjSpawn(void)
{
    static const float at[3] = {0, 0, 0};
    for (; g_obj.ok && g_obj.spawned < COUNT_OF(kObj); g_obj.spawned++)
    {
        int d = g_obj.spawned, r = KbLoadFor(kObj[d].entity);
        if (r == HF_PACKAGE_LOADING) return;
        uint32_t e = r == HF_PACKAGE_RESIDENT ? KbSpawnEntity(kObj[d].entity, at, "the objective") : 0;
        Log("the objective %d: %s (entity %u)", d, e ? "in the mission" : "NOT in the mission", e);
    }
}
/* the host: Hina is beaten */
static void ObjDone(void)
{
    uintptr_t m = Pointer(game + OBJ_MANAGER), heads = m ? Pointer(m + 0x50) : 0, net = m ? Pointer(m + 0x68) : 0;
    uint32_t n = m ? ObjWord(m + 0x24) : 0;
    if (!heads || !net) return;
    for (uint32_t i = 0; i < n && i < 16; i++)
    {
        uintptr_t h = Pointer(heads + 8u * i);
        uint64_t res = 0;
        if (!h || !ReadAt(h, &res, 8)) continue;
        for (int d = 0; d < COUNT_OF(kObj); d++)
            if (res == kObj[d].entity && ObjWord(net + 100u * i + 0x20) == 0)
            {
                ((void (*)(uintptr_t, uint32_t))(game + OBJ_NEXT))(m, ObjWord(h + 8));
                Log("the objective is done (state %u)", ObjWord(net + 100u * i + 0x20));
            }
    }
}
