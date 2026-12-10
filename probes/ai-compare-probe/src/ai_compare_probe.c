/* AI Compare Probe (yui.ai-compare-probe): is the SEAF trooper's AI the enemies' AI with other tags? Research for the
 * boss (docs/research/enemies.md, ai-modding.md). It changes nothing.
 *
 * 1. Data, at each mission start: for the SEAF trooper and each enemy type the research lists, the records HellForge
 *    maps: its behaviour id (BehaviorComponentData +0), task cooldown and user; its tags (TagComponentData, the list
 *    the game ORs into its live mask); its sight (SensorEyeComponentData); and which AI components it has (AiEnemy,
 *    MeleeAttack, Targeting, Locomotion, Turret). Types whose data is not loaded in this mission say so.
 * 2. Live, on Ctrl+Shift+Q: for the first spawned unit of each type seen this mission (SEAF and enemies alike), its
 *    behaviour record (the first 16 bytes, where its behaviour id should be; its target; whether it perceives through
 *    its squad) and its perceiver (faction mask +0x13E8, gather flags +0x13EC, sensor count). Solo or host. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

static double g_now;
static int g_inMission;

static const struct { uint64_t res; const char* name; } kTypes[] = {
    {0x75F7E96AF7DCD303ULL, "SEAF trooper"},
    {0x8FF0A839830A7692ULL, "Scavenger"},
    {0xAAB438596F5E8FD9ULL, "Pouncer"},
    {0x72A83E49CED6DB3DULL, "Bile Spitter"},
    {0xD9511E9F6BD62E3FULL, "Hunter"},
    {0x5CA832447445C0BAULL, "Hunter tier 2 / Spore Burst Hunter"},
    {0x883401AF2A98A5F6ULL, "Predator Hunter"},
    {0xEACEE39FA017B495ULL, "Warrior"},
    {0x32541FC4EC7C9CDCULL, "Warrior tier 2, guard; Spore Burst Warrior; Bile Warrior"},
    {0xA35207C6F2150806ULL, "Rupture Warrior"},
    {0xA1F37BF2A40FBDE4ULL, "Hive Guard"},
    {0xD522FD4748D443A5ULL, "Brood Commander"},
    {0xF79CD8BB654397DFULL, "Alpha Commander"},
    {0xF540CA9D9D4A422EULL, "Stalker"},
    {0x64090088502435DDULL, "Shrieker"},
    {0x36AA99CCE5E60146ULL, "Bile Spewer"},
    {0xA381A11C07D3EB94ULL, "Rupture Spewer"},
    {0x1A7FCDFF98C664B0ULL, "Charger"},
    {0x0AB7B92B131C228CULL, "Rupture Charger"},
    {0x3AFF5FD7D5450B99ULL, "Charger Behemoth"},
    {0xDCF8E74212FBEE3BULL, "Impaler"},
    {0x9E2E17F2CCCCAFDDULL, "Bile Titan"},
    {0xEF04CB84D097A497ULL, "Spore Burst Bile Titan"},
    {0x960B48A421A3FAAAULL, "Dragonroach"},
    {0xD465D9C7F77A07CBULL, "Hive Lord"},
    {0x7ECE5304F868F6B3ULL, "Trooper"},
    {0x0002BA767DF856F3ULL, "Marauder"},
    {0xA71AAFD82C6EBC92ULL, "Commissar"},
    {0x82A87AD8D595B2BAULL, "Pyro Trooper, Brawler, Assault/Scout Raider"},
    {0xA6A68D8AF177F3A1ULL, "Berserker"},
    {0xAE63E525853D7044ULL, "Devastator"},
    {0xB92435FBF60F0748ULL, "Heavy Devastator"},
    {0x9647B00CC3A9D36FULL, "Rocket Devastator"},
    {0x9D8827FED763650EULL, "Agitator / Radical"},
    {0xF8131632AA867107ULL, "Scout Strider"},
    {0x96BA14C9EBB49CE1ULL, "Hulk"},
    {0x31BAE74D2F064D8DULL, "Annihilator / Shredder / Barrager tank"},
    {0x282EB766C1FFA6A1ULL, "Gunship"},
    {0xDB90077E76FAA025ULL, "Dropship"},
    {0xD37E8D120D2836E3ULL, "Factory Strider"},
    {0xEF570293245A17C2ULL, "War Strider"},
    {0xBC242702FB46B7E7ULL, "Vox Engine"},
    {0xAEAEF7A1851E6C9DULL, "Emplacements"},
    {0x78E1497571012C47ULL, "Voteless"},
    {0xDA40BB347C7447F2ULL, "Overseer"},
    {0x08E6FFC2474287BDULL, "Xenobite Ardent"},
    {0xAC60E78435098C9DULL, "Watcher"},
    {0xCC188F0C80505C6CULL, "Wretch"},
    {0x905809A4C28D8A45ULL, "Crusher"},
    {0x67DC32DCA4F02D33ULL, "Fleshmob"},
    {0x965EAE5A51ACDD4AULL, "Harvester"},
    {0x453FE22C634EB30FULL, "Gatekeeper"},
    {0x20B9C7734DAEAD65ULL, "Veracitor"},
    {0x19E18B46EC55D94AULL, "Stingray"},
    {0x74E2285C01DA4F71ULL, "Warp Ship"},
    {0xF22D027B37BEF107ULL, "Leviathan"},
};
#define NTYPES (int)(sizeof kTypes / sizeof kTypes[0])

static void DataOne(int t)
{
    uint64_t r = kTypes[t].res;
    uint32_t stride = 0;
    uintptr_t beh = hf->component_record("BehaviorComponentData", r, &stride);
    uintptr_t tag = hf->component_record("TagComponentData", r, &stride);
    uintptr_t eye = hf->component_record("SensorEyeComponentData", r, &stride);
    const char* parts[] = {"AiEnemyComponentData", "MeleeAttackComponentData", "TargetingComponentData", "LocomotionComponentData", "TurretComponentData", "AbilityWeaponComponentData"};
    const char* shortName[] = {"AiEnemy", "MeleeAttack", "Targeting", "Locomotion", "Turret", "AbilityWeapon"};
    char has[160] = "";
    for (int i = 0; i < 6; i++)
        if (hf->component_record(parts[i], r, &stride)) { strncat(has, " ", sizeof has - strlen(has) - 1); strncat(has, shortName[i], sizeof has - strlen(has) - 1); }
    if (!beh && !tag && !eye && !has[0]) { Log("%-28s %016llx: not loaded in this mission", kTypes[t].name, (unsigned long long)r); return; }
    uint32_t b[3] = {0, 0, 0};
    if (beh) ReadAt(beh, b, sizeof b);
    float e[3] = {0, 0, 0};
    if (eye) ReadAt(eye, e, sizeof e);
    char tags[400] = "";
    if (tag)
        for (int i = 0; i < 64; i++)
        {
            uint64_t v = 0;
            if (!ReadAt(tag + 8u * i, &v, 8) || !v) break;
            char one[24];
            snprintf(one, sizeof one, " %llx", (unsigned long long)v);
            if (strlen(tags) + strlen(one) < sizeof tags) strcat(tags, one);
        }
    Log("%-28s %016llx: behaviour %u (cooldown %u, user %u); sight %.0f/%.0f/%.0f m; has%s; tags%s", kTypes[t].name, (unsigned long long)r,
        b[0], b[1], b[2], (double)e[0], (double)e[1], (double)e[2], has[0] ? has : " none of those", tags[0] ? tags : " none");
}

/* ---- live ---- */
static struct { uint64_t res; uint32_t entity; } g_seen[128];
static atomic_int g_nSeen;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)(const void*)info;
    int known = 0;
    for (int t = 0; t < NTYPES; t++) if (kTypes[t].res == s->resource) { known = 1; break; }
    if (!known) return;
    int n = atomic_load(&g_nSeen);
    for (int i = 0; i < n; i++) if (g_seen[i].res == s->resource) return;
    if (n >= 128) return;
    g_seen[n].res = s->resource;
    g_seen[n].entity = s->entity;
    atomic_store(&g_nSeen, n + 1);
}
static const char* Name(uint64_t r)
{
    for (int t = 0; t < NTYPES; t++) if (kTypes[t].res == r) return kTypes[t].name;
    return "?";
}
static void Live(void)
{
    uintptr_t bm = Pointer(game + 0x3326740), pm = Pointer(game + 0x3326548);
    int n = atomic_load(&g_nSeen);
    Log("live: %d types seen this mission", n);
    for (int i = 0; i < n; i++)
    {
        uint32_t e = g_seen[i].entity, bi, pi, count = 0;
        uint8_t d[24];
        if (!Descriptor(e, d) || Quad(d) != g_seen[i].res) { Log("  %-28s entity %u: gone", Name(g_seen[i].res), e); continue; }
        uintptr_t recs = bm ? Pointer(bm + 0x60) : 0;
        if (!bm || !Lookup(bm + 0x40, e, 16384, &bi) || !ReadAt(bm + 0x20, &count, 4) || bi >= count || !recs) { Log("  %-28s entity %u: no behaviour record", Name(g_seen[i].res), e); continue; }
        uintptr_t r = recs + 0x1F8ull * bi;
        uint32_t head[4] = {0}, target = 0, key = 0;
        uint8_t has = 0;
        ReadAt(r, head, sizeof head);
        ReadAt(r + 0x18, &target, 4);
        ReadAt(r + 0x68, &key, 4);
        ReadAt(r + 0x78, &has, 1);
        uint32_t mask = 0, flags = 0, sensors = 0;
        uintptr_t precs = pm ? Pointer(pm + 0x50) : 0;
        int perc = pm && precs && Lookup(pm + 0x30, key, 16384, &pi);
        if (perc) { uintptr_t p = precs + 0x13F8ull * pi; ReadAt(p + 0x13E8, &mask, 4); ReadAt(p + 0x13EC, &flags, 4); ReadAt(p, &sensors, 4); }
        Log("  %-28s entity %u: behaviour record %08x %08x %08x %08x; target %u (has %u); perceives through %s %u: %s mask %08x, gather %08x, %u sensors",
            Name(g_seen[i].res), e, head[0], head[1], head[2], head[3], target, has, key == e ? "itself" : "its squad", key,
            perc ? "faction" : "no perceiver,", mask, flags, sensors);
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prev;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    static double dataAt;
    if (g_inMission && !was) { atomic_store(&g_nSeen, 0); dataAt = g_now + 5; }
    if (!g_inMission) return;
    if (dataAt && g_now >= dataAt)
    {
        dataAt = 0;
        Log("data (this mission's loaded types):");
        for (int t = 0; t < NTYPES; t++) DataOne(t);
    }
    int q = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState('Q') & 0x8000);
    if (q && !prev) Live();
    prev = q;
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    Log("ready: the data is logged 5 s into each mission; Ctrl+Shift+Q logs the live AI of each type seen");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("AI Compare Probe " VERSION ": the SEAF's AI beside the enemies' (research)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
