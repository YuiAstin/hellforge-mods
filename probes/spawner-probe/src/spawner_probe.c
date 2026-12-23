/* Spawner (yui.spawner-probe): a test tool, no gameplay purpose. Spawns enemies on demand from a screen over the game
 * (End), so other mods can be tested against them without waiting for the director.
 *
 * Any listed enemy can be spawned in any mission. A mission loads two packages for its own faction (its shared
 * effects, sounds and materials) and up to two for each enemy it means to use. For an enemy the mission lacks the mod
 * asks the game's package system for the same ones: without the faction's two, the enemy comes but fires, smokes and
 * dies without its effects. Every spawn then asks the engine (CanGetResource) whether the unit can be had, and refuses
 * when not. A mission's end unloads the shared ones, and the next mission's first spawn asks for them again.
 *
 * "Pause director" is Boss Probe 0.9.1's hold: DirectorSpawnAllowed (game.dll+0x952EB0) is the gate every director
 * spawn asks, and it answers no while the pause is on. Enemies already out stay.
 *
 * No "idle" option: the only proven way (Custom AI Probe 0.5.0) mutes a SEAF trooper's AiEnemy update and sets its
 * behaviour to 22, and the idle behaviour ids of enemies are untested. Host or solo only. */
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.3.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

/* ---- the enemies ------------------------------------------------------------------------------------------------ */
/* HF_ENTITY_* where the SDK names the enemy; the rest are the resources of HellForge's mappings/entities.json, which
 * hellforge_content.h leaves out (no catalog name). Size: the room one needs, for spacing a group. */
enum { TERMINIDS, AUTOMATONS, ILLUMINATE, FACTIONS };
static const char* const kFaction[FACTIONS] = {"Terminids", "Automatons", "Illuminate"};
#define SZ_S 3.0f
#define SZ_M 4.5f
#define SZ_L 8.0f
#define SZ_XL 14.0f
#define SZ_XXL 24.0f
typedef struct Enemy { const char* name; uint64_t res; int faction; float size; } Enemy;
static const Enemy kEnemies[] = {
    {"Scavenger", 0x8FF0A839830A7692ull, TERMINIDS, SZ_S},
    {"Pouncer", HF_ENTITY_POUNCER, TERMINIDS, SZ_S},
    {"Bile Spitter", HF_ENTITY_BILE_SPITTER, TERMINIDS, SZ_S},
    {"Spore Burst Scavenger", HF_ENTITY_SPORE_BURST_SCAVENGER, TERMINIDS, SZ_S},
    {"Hunter", 0xD9511E9F6BD62E3Full, TERMINIDS, SZ_S},
    {"Hunter (tier 2)", 0x5CA832447445C0BAull, TERMINIDS, SZ_S},
    {"Predator Hunter", HF_ENTITY_PREDATOR_HUNTER, TERMINIDS, SZ_S},
    {"Spore Burst Hunter", HF_ENTITY_SPORE_BURST_HUNTER, TERMINIDS, SZ_S},
    {"Shrieker", 0x64090088502435DDull, TERMINIDS, SZ_S},
    {"Warrior", 0xEACEE39FA017B495ull, TERMINIDS, SZ_M},
    {"Warrior (tier 2)", 0x32541FC4EC7C9CDCull, TERMINIDS, SZ_M},
    {"Bile Warrior", HF_ENTITY_BILE_WARRIOR, TERMINIDS, SZ_M},
    {"Spore Burst Warrior", HF_ENTITY_SPORE_BURST_WARRIOR, TERMINIDS, SZ_M},
    {"Rupture Warrior", HF_ENTITY_RUPTURE_WARRIOR, TERMINIDS, SZ_M},
    {"Hive Guard", HF_ENTITY_HIVE_GUARD, TERMINIDS, SZ_M},
    {"Brood Commander", HF_ENTITY_BROOD_COMMANDER, TERMINIDS, SZ_M},
    {"Alpha Commander", HF_ENTITY_ALPHA_COMMANDER, TERMINIDS, SZ_M},
    {"Stalker", HF_ENTITY_STALKER, TERMINIDS, SZ_M},
    {"Predator Stalker", HF_ENTITY_PREDATOR_STALKER, TERMINIDS, SZ_M},
    {"Bile Spewer", 0x36AA99CCE5E60146ull, TERMINIDS, SZ_L},
    {"Nursing Spewer", 0xCC7022FDD172089Bull, TERMINIDS, SZ_L},
    {"Rupture Spewer", HF_ENTITY_RUPTURE_SPEWER, TERMINIDS, SZ_L},
    {"Charger", HF_ENTITY_CHARGER, TERMINIDS, SZ_L},
    {"Spore Charger", HF_ENTITY_SPORE_CHARGER, TERMINIDS, SZ_L},
    {"Rupture Charger", HF_ENTITY_RUPTURE_CHARGER, TERMINIDS, SZ_L},
    {"Charger Behemoth", 0x3AFF5FD7D5450B99ull, TERMINIDS, SZ_L},
    {"Impaler", 0xDCF8E74212FBEE3Bull, TERMINIDS, SZ_L},
    {"Bile Titan", 0x9E2E17F2CCCCAFDDull, TERMINIDS, SZ_XL},
    {"Spore Burst Bile Titan", 0xEF04CB84D097A497ull, TERMINIDS, SZ_XL},
    {"Dragonroach", HF_ENTITY_DRAGONROACH, TERMINIDS, SZ_XL},
    {"Hive Lord", HF_ENTITY_HIVE_LORD, TERMINIDS, SZ_XXL},

    {"Trooper", 0x7ECE5304F868F6B3ull, AUTOMATONS, SZ_S},
    {"Trooper (shotgun)", 0x257D805CAA7E10C0ull, AUTOMATONS, SZ_S},
    {"Trooper (jump pack)", 0xAF0F9B3A163787A5ull, AUTOMATONS, SZ_S},
    {"Raider", 0x64BA5F030B114EC1ull, AUTOMATONS, SZ_S},
    {"Marauder", HF_ENTITY_MARAUDER, AUTOMATONS, SZ_S},
    {"Scout Raider", HF_ENTITY_SCOUT_RAIDER, AUTOMATONS, SZ_S},
    {"Assault Raider", HF_ENTITY_ASSAULT_RAIDER, AUTOMATONS, SZ_S},
    {"Rocket Raider", HF_ENTITY_ROCKET_RAIDER, AUTOMATONS, SZ_S},
    {"Brawler", HF_ENTITY_BRAWLER, AUTOMATONS, SZ_S},
    {"Pyro Trooper", HF_ENTITY_PYRO_TROOPER, AUTOMATONS, SZ_S},
    {"Commissar", 0xA71AAFD82C6EBC92ull, AUTOMATONS, SZ_S},
    {"Berserker", 0xA6A68D8AF177F3A1ull, AUTOMATONS, SZ_M},
    {"Berserker (jump pack)", 0xD5792F6856B06BA4ull, AUTOMATONS, SZ_M},
    {"Devastator", 0xAE63E525853D7044ull, AUTOMATONS, SZ_M},
    {"Heavy Devastator", 0xB92435FBF60F0748ull, AUTOMATONS, SZ_M},
    {"Rocket Devastator", 0x9647B00CC3A9D36Full, AUTOMATONS, SZ_M},
    {"Conflagration Devastator", HF_ENTITY_CONFLAGRATION_DEVASTATOR, AUTOMATONS, SZ_M},
    {"Incendiary MG Devastator", HF_ENTITY_INCENDIARY_MG_DEVASTATOR, AUTOMATONS, SZ_M},
    {"Agitator", 0x9D8827FED763650Eull, AUTOMATONS, SZ_M},
    {"Radical", 0x746A7F3BEDA32699ull, AUTOMATONS, SZ_M},
    {"Scout Strider", HF_ENTITY_SCOUT_STRIDER, AUTOMATONS, SZ_L},
    {"Reinforced Scout Strider", HF_ENTITY_REINFORCED_SCOUT_STRIDER, AUTOMATONS, SZ_L},
    {"Hulk Bruiser", 0x137988CEA16458F7ull, AUTOMATONS, SZ_L},
    {"Hulk Scorcher", 0x3E0537D606438FEAull, AUTOMATONS, SZ_L},
    {"Hulk Obliterator", HF_ENTITY_HULK_OBLITERATOR, AUTOMATONS, SZ_L},
    {"Hulk Firebomber", HF_ENTITY_HULK_FIREBOMBER, AUTOMATONS, SZ_L},
    {"Gunship", HF_ENTITY_GUNSHIP, AUTOMATONS, SZ_L},
    {"Annihilator Tank", 0x53D8919D7B8ABD67ull, AUTOMATONS, SZ_XL},
    {"Shredder Tank", HF_ENTITY_SHREDDER_TANK, AUTOMATONS, SZ_XL},
    {"Barrager Tank", HF_ENTITY_BARRAGER_TANK, AUTOMATONS, SZ_XL},
    {"War Strider", HF_ENTITY_WAR_STRIDER, AUTOMATONS, SZ_XL},
    {"Factory Strider", 0xD37E8D120D2836E3ull, AUTOMATONS, SZ_XXL},
    {"Vox Engine", 0xBC242702FB46B7E7ull, AUTOMATONS, SZ_XXL},

    {"Voteless", 0x78E1497571012C47ull, ILLUMINATE, SZ_S},
    {"Voteless (v2)", 0x0ADC9F9173AD8E1Dull, ILLUMINATE, SZ_S},
    {"Voteless (v3)", 0x44458A2C52B002FBull, ILLUMINATE, SZ_S},
    {"Overseer", 0xDA40BB347C7447F2ull, ILLUMINATE, SZ_M},
    {"Elevated Overseer", HF_ENTITY_ELEVATED_OVERSEER, ILLUMINATE, SZ_M},
    {"Crescent Overseer", HF_ENTITY_CRESCENT_OVERSEER, ILLUMINATE, SZ_M},
    {"Xenobite Ardent", HF_ENTITY_XENOBITE_ARDENT, ILLUMINATE, SZ_M},
    {"Watcher", HF_ENTITY_WATCHER, ILLUMINATE, SZ_M},
    {"Wretch", HF_ENTITY_WRETCH, ILLUMINATE, SZ_M},
    {"Fleshmob", HF_ENTITY_FLESHMOB, ILLUMINATE, SZ_L},
    {"Crusher", HF_ENTITY_CRUSHER, ILLUMINATE, SZ_L},
    {"Gatekeeper", HF_ENTITY_GATEKEEPER, ILLUMINATE, SZ_L},
    {"Veracitor", HF_ENTITY_VERACITOR, ILLUMINATE, SZ_L},
    {"Stingray", HF_ENTITY_STINGRAY, ILLUMINATE, SZ_L},
    {"Harvester", 0x965EAE5A51ACDD4Aull, ILLUMINATE, SZ_XL},
    {"Harvester (tier 2)", 0xD63FCBFF0851B7AFull, ILLUMINATE, SZ_XL},
    {"Leviathan", HF_ENTITY_LEVIATHAN, ILLUMINATE, SZ_XXL},
};
#define NENEMIES ((int)(sizeof kEnemies / sizeof *kEnemies))

static int EnemyByName(const char* name)
{
    for (int i = 0; i < NENEMIES; i++) if (!strcmp(kEnemies[i].name, name)) return i;
    return -1;
}

typedef struct PresetPart { const char* name; int count; } PresetPart;
typedef struct Preset { const char* label; PresetPart parts[6]; } Preset;
static const Preset kPresets[] = {
    {"War Strider + 2 Factory Striders", {{"War Strider", 1}, {"Factory Strider", 2}}},
    {"Bile Titan", {{"Bile Titan", 1}}},
    {"Mixed bug group", {{"Hunter", 3}, {"Warrior", 3}, {"Bile Spewer", 1}, {"Charger", 1}}},
    {"Mixed bot group", {{"Trooper", 4}, {"Devastator", 2}, {"Heavy Devastator", 1}, {"Berserker", 2}, {"Hulk Bruiser", 1}}},
};
#define NPRESETS ((int)(sizeof kPresets / sizeof *kPresets))

/* ---- shared between the screen (render thread) and the game thread --------------------------------------------- */
enum { PLACE_CROSSHAIR, PLACE_10, PLACE_20, PLACE_40, PLACES };
static const char* const kPlace[PLACES] = {"Crosshair", "10 m", "20 m", "40 m"};
static const float kAhead[PLACES] = {0, 10, 20, 40};
static const int kCounts[4] = {1, 3, 5, 10};

#define REQ_PARTS 8
typedef struct Request { int n, place, spread; int enemy[REQ_PARTS], count[REQ_PARTS]; char label[64]; } Request;
static CRITICAL_SECTION g_lock;
static Request g_req;
static int g_reqPending;
static char g_msg[200] = "Pick an enemy, then Spawn.";
static atomic_int g_clearAsked, g_pause, g_tracked, g_busy;
static atomic_int g_seen;   /* the factions seen spawning this mission, bit per faction */
static int g_pauseHooked, g_ready;

static void Say(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void Say(const char* fmt, ...)
{
    char b[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    EnterCriticalSection(&g_lock);
    memcpy(g_msg, b, sizeof g_msg);
    LeaveCriticalSection(&g_lock);
    Log("%s", b);
}

/* ---- the director's spawns -------------------------------------------------------------------------------------- */
typedef uint8_t (*AllowFn)(uintptr_t ctx, uint32_t channel, uint8_t flag);
static AllowFn s_allow;
static volatile LONG g_held;
static uint8_t AllowDetour(uintptr_t ctx, uint32_t channel, uint8_t flag)
{
    if (atomic_load(&g_pause)) { InterlockedIncrement(&g_held); return 0; }
    return s_allow(ctx, channel, flag);
}

/* ---- where ------------------------------------------------------------------------------------------------------ */
static uint32_t MyUnit(void) { return UnitOf(atomic_load(&g_avatar)); }
/* The ground under (x, y), searched from 20 m over `z`; 0 when the ray finds none */
static int Ground(float x, float y, float z, float* out)
{
    float from[3] = {x, y, z + 20}, down[3] = {0, 0, -1};
    g_rayBodies = 1;
    float d = RayWith(MyUnit(), from, down, 60, 0, 0x80000009u, NULL);
    g_rayBodies = 0;
    if (d < 0 || d > 60) return 0;
    *out = from[2] - d;
    return 1;
}
/* The centre of the drop and the flat direction toward the player; 0 with the reason said */
static int Centre(int place, float at[3], float back[2])
{
    float cam[3], fwd[3], me[3];
    if (!View(cam, fwd, NULL)) { Say("Refused: no camera (%s). Fire a shot first.", g_viewWhy); return 0; }
    if (!PlayerPose(me, NULL)) { Say("Refused: your Helldiver is not readable. Fire a shot first."); return 0; }
    float h = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1]);
    float f[2] = {h > 0.05f ? fwd[0] / h : 1, h > 0.05f ? fwd[1] / h : 0};
    if (place == PLACE_CROSSHAIR)
    {
        /* through bodies, so aiming at an enemy puts them on the ground behind it */
        g_rayBodies = 1;
        float d = RayWith(MyUnit(), cam, fwd, 400, 0, 0x80000009u, NULL);
        g_rayBodies = 0;
        if (d < 0 || d > 400) { Say("Refused: the crosshair meets no ground within 400 m."); return 0; }
        for (int k = 0; k < 3; k++) at[k] = cam[k] + fwd[k] * d;
    }
    else
    {
        at[0] = me[0] + f[0] * kAhead[place];
        at[1] = me[1] + f[1] * kAhead[place];
        if (!Ground(at[0], at[1], me[2], &at[2])) at[2] = me[2];
    }
    float bx = me[0] - at[0], by = me[1] - at[1], bn = sqrtf(bx * bx + by * by);
    back[0] = bn > 0.1f ? bx / bn : -f[0];
    back[1] = bn > 0.1f ? by / bn : -f[1];
    return 1;
}

/* ---- the queue of spawns (game thread) --------------------------------------------------------------------------- */
#define JOBS 64
typedef struct Job { int enemy; float at[3]; float face[2]; } Job;
static Job g_job[JOBS];
static int g_jobHead, g_jobTail, g_jobOk, g_jobFailed, g_jobTotal;
static double g_jobAsked = -1;
static char g_jobLabel[64];

#define TRACK 512
static uint32_t g_trackE[TRACK];
static uint64_t g_trackRes[TRACK];

static uint32_t g_rng = 0x9E3779B9u;
static float Rand01(void) { g_rng = g_rng * 1664525u + 1013904223u; return (float)(g_rng >> 8) / 16777216.0f; }

static void Plan(const Request* q)
{
    float c[3], back[2];
    if (!Centre(q->place, c, back)) return;
    float space = 0;
    int total = 0;
    for (int i = 0; i < q->n; i++)
    {
        if (kEnemies[q->enemy[i]].size > space) space = kEnemies[q->enemy[i]].size;
        total += q->count[i];
    }
    if (total > JOBS) total = JOBS;
    g_jobHead = g_jobTail = g_jobOk = g_jobFailed = 0;
    g_jobAsked = -1;
    g_jobTotal = total;
    snprintf(g_jobLabel, sizeof g_jobLabel, "%s", q->label);
    int k = 0;
    for (int i = 0; i < q->n; i++)
        for (int j = 0; j < q->count[i] && k < total; j++, k++)
        {
            /* a sunflower spiral: a group packs them at their size, spread scatters them over some 15-30 m */
            float r, a = k * 2.39996f;
            if (q->spread) { r = 6 + space * 1.6f * sqrtf((float)k) + Rand01() * 4; a += Rand01() * 0.8f; }
            else r = k ? space * 0.9f * sqrtf((float)k) : 0;
            Job* jb = &g_job[g_jobTail++];
            jb->enemy = q->enemy[i];
            jb->at[0] = c[0] + cosf(a) * r;
            jb->at[1] = c[1] + sinf(a) * r;
            if (!Ground(jb->at[0], jb->at[1], c[2], &jb->at[2])) jb->at[2] = c[2];
            jb->at[2] += 0.5f;
            jb->face[0] = back[0];
            jb->face[1] = back[1];
        }
    float d = 0;
    float me[3];
    if (PlayerPose(me, NULL)) d = sqrtf(Dist2(me, c));
    Log("request \"%s\": %d to spawn at %.1f %.1f %.1f (%s, %.0f m from you), %s", q->label, total, (double)c[0], (double)c[1], (double)c[2],
        kPlace[q->place], (double)d, q->spread ? "spread out" : "one group");
    atomic_store(&g_busy, 1);
}

static uint64_t PackageOf(uint64_t res)
{
    uint32_t stride = 0;
    uint64_t pkg = 0;
    uintptr_t r = hf->component_record ? hf->component_record("LoadoutPackageComponentData", res, &stride) : 0;
    return r && ReadAt(r + 8, &pkg, 8) && pkg != ~0ull ? pkg : 0;
}
/* 1 when the entity's unit can be had now, 0 not, -1 unknown; *unit its unit resource */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
static int UnitReady(uint64_t res, uint64_t* unit)
{
    uint32_t stride = 0;
    uintptr_t r = hf->component_record ? hf->component_record("UnitComponentData", res, &stride) : 0;
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    *unit = 0;
    if (!r || !ReadAt(r, unit, 8) || !*unit || !can) return -1;
    return can(UNIT_TYPE, *unit) & 1;
}
static uint32_t SpawnAt(uint64_t res, const float at[3], const float face[2])
{
    static uint8_t context[0x8A0];
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    uint32_t out = 0;
    if (!spawn) return 0;
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    _Static_assert(sizeof info == 0x58, "the spawn record is 0x58 bytes");
    memset(&info, 0, sizeof info);
    memset(context, 0, sizeof context);
    info.one = 1;
    info.network = 0x7FFF;
    /* row 1 is the unit's forward (as the camera's): it faces the player */
    float m[16] = {face[1], -face[0], 0, 0, face[0], face[1], 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
    memcpy(info.pose, m, sizeof m);
    info.context = context;
    spawn(&out, res, &info);
    return out && out != UINT32_MAX ? out : 0;
}
static void Track(uint32_t e, uint64_t res)
{
    for (int i = 0; i < TRACK; i++)
        if (!g_trackE[i]) { g_trackE[i] = e; g_trackRes[i] = res; atomic_fetch_add(&g_tracked, 1); return; }
    Log("entity %u is not tracked: %d spawns are tracked already (Clear spawned frees them)", e, TRACK);
}
static void DropJobsOf(int enemy)
{
    int w = g_jobHead;
    for (int r = g_jobHead; r < g_jobTail; r++)
        if (g_job[r].enemy != enemy) g_job[w++] = g_job[r];
        else g_jobFailed++;
    g_jobTail = w;
}
static void Finish(void)
{
    if (g_jobFailed) Say("%s: %d of %d spawned, %d refused (the log says why).", g_jobLabel, g_jobOk, g_jobTotal, g_jobFailed);
    else Say("%s: %d spawned.", g_jobLabel, g_jobOk);
    g_jobHead = g_jobTail = 0;
    atomic_store(&g_busy, 0);
}
/* The two packages the mission's loader asks for an enemy (game.dll+0x4F8AF0's lookup, read here and not called: a
 * table of 316 slots {entity, index} at [[game+0x346BF98]+0xF126E0], its records 0x20 bytes from slot 0x9E on, the
 * packages at +8 and +0x10). 1 when the enemy has a record. */
static int EnemyPackages(uint64_t res, uint64_t pk[2])
{
    uintptr_t em = Pointer(game + 0x346BF98), tab = em ? Pointer(em + 0xF126E0) : 0;
    pk[0] = pk[1] = 0;
    if (!tab || !res) return 0;
    for (uint32_t k = 0, b = (uint32_t)(res % 316); k < 316; k++, b = (b + 1) % 316)
    {
        uint8_t slot[16];
        uint64_t key;
        if (!ReadAt(tab + 16ull * b, slot, 16)) return 0;
        memcpy(&key, slot, 8);
        if (!key) return 0;
        if (key != res) continue;
        uint32_t idx;
        memcpy(&idx, slot + 8, 4);
        if (idx > 4096) return 0;
        return ReadAt(tab + ((uintptr_t)idx + 0x9E) * 0x20 + 8, pk, 16) ? 1 : 0;
    }
    return 0;
}
/* What the engine has of a package: -2 no list to read, -1 not in its list, else its parts still loading (0: all here).
 * The list and the offsets are the ones HellForge's packages.c reads. */
static int PackageLeft(uint64_t id)
{
    uintptr_t engine = Pointer(exe + 0x1A10208), manager = engine ? Pointer(engine + 0x400) : 0, resources = manager ? Pointer(manager + 0x208) : 0;
    uintptr_t list = resources ? Pointer(resources + 0x88) : 0;
    uint32_t count = 0;
    if (!list || !ReadAt(resources + 0x80, &count, 4) || count > 8192) return -2;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t package = Pointer(list + i * 8u), parts = package ? Pointer(package + 0x20) : 0;
        uint64_t pid = 0;
        uint32_t n = 0;
        int left = 0;
        if (!package || !ReadAt(package + 0x10, &pid, 8) || pid != id) continue;
        if (!parts || !ReadAt(package + 0x18, &n, 4) || !n || n > 64) return 64;
        for (uint32_t p = 0; p < n; p++)
        {
            uintptr_t part = Pointer(parts + p * 8u);
            uint32_t state = 0;
            left += !part || !ReadAt(part + 0x1C, &state, 4) || state != 4;
        }
        return left;
    }
    return -1;
}
/* How often the package system counts a package as asked for (its map: entries {id, count} at +0, capacity +8, the
 * hash's factor +0x18). */
static uint64_t AskedCount(uintptr_t sys, uint64_t package)
{
    uintptr_t entries = Pointer(sys);
    uint32_t capacity = 0, factor = 0;
    if (!entries || !ReadAt(sys + 8, &capacity, 4) || !ReadAt(sys + 0x18, &factor, 4) || capacity < 16 || capacity > 65536) return 0;
    for (uint32_t i = 0; i < capacity; i++)
    {
        uint64_t e[2];
        if (!ReadAt(entries + ((i + (uint64_t)factor * package) & (capacity - 1)) * 16, e, 16)) return 0;
        if (e[0] == package) return e[1];
    }
    return 0;
}
/* The packages asked for this mission. */
static uint64_t g_asked[256];
static int g_nasked;
/* Asks the game's package system for a package once a mission. 1 when it was asked for just now. */
static int AskPackage(uint64_t package, const char* who)
{
    HfFn_RequestPackages request = hf_fn_RequestPackages(self);
    void* sys = hf_global_PackageSystem(self);
    if (!request || !sys || !package) return 0;
    for (int i = 0; i < g_nasked; i++) if (g_asked[i] == package) return 0;
    if (g_nasked >= (int)(sizeof g_asked / sizeof *g_asked)) { Log("%s: package %016llX not asked for: too many are held", who, (unsigned long long)package); return 0; }
    g_asked[g_nasked++] = package;
    /* A mission's end unloads every faction's shared packages past the package system, whose count stays: a package it
     * counts and the engine does not have loads again only once the count is back at 0. */
    HfFn_ReleasePackages release = hf_fn_ReleasePackages(self);
    if (release && PackageLeft(package) == -1)
        for (int i = 0; i < 16 && AskedCount((uintptr_t)sys, package); i++) release(sys, &package, 1);
    request(sys, &package, 1);
    Log("%s: package %016llX asked of the game's package system", who, (unsigned long long)package);
    return 1;
}
/* Asks for a package the engine does not have yet; 1 while it is still loading. */
static int Bring(uint64_t package, const char* who)
{
    if (!package || !PackageLeft(package)) return 0;
    AskPackage(package, who);
    return 1;
}
/* A faction's shared packages (packages/content/<faction> and effects_<faction>), as the mission's loader asks for
 * them by its enemy faction (game.dll+0xABCB30). */
static const uint64_t kShared[FACTIONS][2] = {
    {0x89DE9C3D26D2ADC1ull, 0x7BB9ECF8AC258C77ull},
    {0xFDF011DAECF24312ull, 0xC82197FE7045AD5Eull},
    {0x046D4441A6DAE0A9ull, 0x8801ED6613674D22ull},
};
/* 1 while any package the enemy needs is still loading */
static int BringPackages(const Enemy* en)
{
    uint64_t pk[2];
    int waiting = Bring(kShared[en->faction][0], kFaction[en->faction]) | Bring(kShared[en->faction][1], kFaction[en->faction]);
    if (EnemyPackages(en->res, pk)) waiting |= Bring(pk[0], en->name) | Bring(pk[1], en->name);
    return waiting;
}
/* every listed enemy's unit, once per mission, for the table above */
static void LogUnits(void)
{
    for (int f = 0; f < FACTIONS; f++)
        Log("shared packages of the %s: parts left %d and %d (0 loaded, -1 not asked for)", kFaction[f], PackageLeft(kShared[f][0]), PackageLeft(kShared[f][1]));
    for (int i = 0; i < NENEMIES; i++)
    {
        uint64_t unit = 0;
        int ready = UnitReady(kEnemies[i].res, &unit);
        uint64_t pk[2];
        int rec = EnemyPackages(kEnemies[i].res, pk);
        Log("unit of %s (%016llX): %016llX%s; the loader's packages for it: %016llX %016llX%s", kEnemies[i].name, (unsigned long long)kEnemies[i].res, (unsigned long long)unit,
            ready == 1 ? " (loaded)" : ready == 0 ? " (not loaded)" : " (unknown)", (unsigned long long)pk[0], (unsigned long long)pk[1], rec ? "" : " (no record)");
    }
}
/* One spawn a frame at most: a package that is still loading holds the queue */
static void JobFrame(void)
{
    if (g_jobHead >= g_jobTail) { if (atomic_load(&g_busy)) Finish(); return; }
    Job* jb = &g_job[g_jobHead];
    const Enemy* en = &kEnemies[jb->enemy];
    uint64_t pkg = PackageOf(en->res);
    int r = pkg ? hf->load_package(self, pkg) : HF_PACKAGE_RESIDENT;
    if (r == HF_PACKAGE_LOADING)
    {
        if (g_jobAsked < 0) { g_jobAsked = g_now; Say("Loading the %s's package (%016llX)...", en->name, (unsigned long long)pkg); }
        if (g_now - g_jobAsked < 30) return;
        Log("refused: %s: its package %016llX did not load in 30 s", en->name, (unsigned long long)pkg);
        DropJobsOf(jb->enemy);
        g_jobAsked = -1;
        return;
    }
    if (r != HF_PACKAGE_RESIDENT)
    {
        g_jobAsked = -1;
        Log("refused: %s: load_package refused its package %016llX (%s)", en->name, (unsigned long long)pkg, hf->last_log ? hf->last_log(self) : "");
        DropJobsOf(jb->enemy);
        return;
    }
    uint64_t unit = 0;
    int ready = UnitReady(en->res, &unit);
    /* The packages the mission's loader would ask for, asked of the game's own package system on this, the game thread;
     * hf->load_package refuses them, as no catalogue of HellForge's names them. An enemy's own are asked for whether
     * or not its unit reads as loaded: the three tanks share a hull, and each has a package of its own for its turrets. */
    if (unit)
    {
        int waiting = BringPackages(en);
        if (waiting && g_jobAsked < 0) { g_jobAsked = g_now; Say("Loading the %s...", en->name); }
        ready = UnitReady(en->res, &unit);
        if ((waiting || ready == 0) && g_jobAsked >= 0 && g_now - g_jobAsked < 30) return;
        if (waiting) Log("%s: its packages did not all load in 30 s: it may lack effects or parts", en->name);
        g_jobAsked = -1;
    }
    if (ready == 0)
        Say("Refused: %s is not in this mission and its packages could not be had.", en->name);
    if (ready != 1)
    {
        Log("refused: %s (%016llX): %s (package %s)", en->name, (unsigned long long)en->res,
            ready < 0 ? "its unit could not be checked (no Unit record or no CanGetResource)" : "its unit is not loaded: the mission does not have it",
            pkg ? "loaded" : "none named");
        if (unit) Log("  its unit resource: %016llX", (unsigned long long)unit);
        DropJobsOf(jb->enemy);
        return;
    }
    g_jobHead++;
    uint32_t e = SpawnAt(en->res, jb->at, jb->face);
    if (!e) { g_jobFailed++; Log("refused: %s at %.1f %.1f %.1f: no entity came back from RequestEntitySpawn", en->name, (double)jb->at[0], (double)jb->at[1], (double)jb->at[2]); return; }
    g_jobOk++;
    Track(e, en->res);
    Log("spawned %s (%016llX) at %.1f %.1f %.1f: entity %u", en->name, (unsigned long long)en->res, (double)jb->at[0], (double)jb->at[1], (double)jb->at[2], e);
}

static void ClearSpawned(void)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    int removed = 0, gone = 0;
    for (int i = 0; i < TRACK; i++)
    {
        uint32_t e = g_trackE[i];
        uint8_t d[24];
        if (!e) continue;
        /* an entity id is reused: only one that still reads as what was spawned is taken away */
        if (remove && em && Descriptor(e, d) && Quad(d) == g_trackRes[i]) { remove(em, e); removed++; }
        else gone++;
        g_trackE[i] = 0;
    }
    atomic_store(&g_tracked, 0);
    g_jobHead = g_jobTail = 0;
    atomic_store(&g_busy, 0);
    if (!remove || !em) Say("Clear spawned: RemoveEntity or the entity manager is missing; %d forgotten.", gone);
    else Say("Clear spawned: %d removed, %d already gone.", removed, gone);
}

static int Refuse(void)
{
    if (!g_ready) { Say("Refused: not game build " BUILD " (the log says so)."); return 1; }
    if (!g_inMission) { Say("Refused: not in a mission."); return 1; }
    if (hf->size >= offsetof(HfApi, session) + sizeof hf->session && hf->session)
    {
        HfSession s;
        memset(&s, 0, sizeof s);
        hf->session(self, &s);
        if (s.role == HF_SESSION_JOINER) { Say("Refused: host only (you joined %s's game).", s.host); return 1; }
    }
    if (!atomic_load(&g_avatar)) { Say("Refused: your Helldiver is not known yet. Fire a shot first."); return 1; }
    if (atomic_load(&g_busy)) { Say("Refused: still spawning the last request."); return 1; }
    return 0;
}

static void Ask(const Request* q);
/* For scripted tests: the last line of %LOCALAPPDATA%\\HellForgeMods\\bridge\\spawn.txt (the Game Bridge probe's
 * folder), "<number> <count> <place 0-3> <enemy>", is a request once each time its number changes; what the file holds
 * when the mod starts is not one. "<number> clear" is Clear spawned. */
static void PollFile(void)
{
    static double next;
    static long last = -1;
    char path[MAX_PATH], tail[256], *line = tail;
    if (g_now < next) return;
    next = g_now + 0.5;
    const char* local = getenv("LOCALAPPDATA");
    if (!local) return;
    snprintf(path, sizeof path, "%s\\HellForgeMods\\bridge\\spawn.txt", local);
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
    if (!strcmp(end, " clear")) { atomic_store(&g_clearAsked, 1); return; }
    long count = strtol(end, &end, 10), place = strtol(end, &end, 10);
    int e = *end == ' ' ? EnemyByName(end + 1) : -1;
    if (e < 0 || count < 1 || count > 20 || place < 0 || place >= PLACES) { Log("spawn.txt: not understood: %s", line); return; }
    Request q = {.n = 1, .place = (int)place};
    q.enemy[0] = e;
    q.count[0] = (int)count;
    snprintf(q.label, sizeof q.label, "%ld x %s", count, kEnemies[e].name);
    Ask(&q);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static int wasPaused;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    static double unitsAt = -1;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (g_inMission != was)
    {
        memset(g_trackE, 0, sizeof g_trackE);
        atomic_store(&g_tracked, 0);
        atomic_store(&g_seen, 0);
        g_jobHead = g_jobTail = 0;
        g_nasked = 0;
        atomic_store(&g_busy, 0);
        Log("%s", g_inMission ? "mission started" : "mission over: spawns forgotten");
        unitsAt = g_inMission ? g_now + 20 : -1;
    }
    if (unitsAt >= 0 && g_now >= unitsAt) { unitsAt = -1; LogUnits(); }
    int paused = atomic_load(&g_pause);
    if (paused != wasPaused)
    {
        wasPaused = paused;
        if (paused) Log("director paused: its spawns are refused");
        else Log("director resumed: %ld of its spawns were refused while paused", (long)InterlockedExchange(&g_held, 0));
    }
    PollFile();
    Request q;
    int have = 0;
    EnterCriticalSection(&g_lock);
    if (g_reqPending) { q = g_req; g_reqPending = 0; have = 1; }
    LeaveCriticalSection(&g_lock);
    if (atomic_exchange(&g_clearAsked, 0))
    {
        if (g_inMission) ClearSpawned();
        else Say("Clear spawned: not in a mission.");
    }
    if (have && !Refuse()) Plan(&q);
    if (g_inMission) JobFrame();
}

static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    for (int i = 0; i < NENEMIES; i++)
        if (kEnemies[i].res == s->resource) { atomic_fetch_or(&g_seen, 1 << kEnemies[i].faction); return; }
}

/* ---- the screen ------------------------------------------------------------------------------------------------- */
#define ROWS 14
#define ROW_H 36.0f
static struct
{
    int tab, selected, count, place, spread, scroll;
    char filter[24];
} ui = {AUTOMATONS, -1, 0, PLACE_CROSSHAIR, 0, 0, ""};

static const HfColour kText = HF_RGBA(235, 235, 235, 255), kDim = HF_RGBA(150, 150, 150, 255), kAccent = HF_RGBA(255, 220, 0, 255),
                      kPanel = HF_RGBA(16, 18, 22, 238), kButton = HF_RGBA(40, 44, 52, 255), kHover = HF_RGBA(62, 68, 80, 255),
                      kOn = HF_RGBA(255, 220, 0, 255), kOnText = HF_RGBA(20, 20, 20, 255), kWarn = HF_RGBA(255, 120, 90, 255);

static int Inside(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
static int Button(const HfDraw* d, const HfInput* in, float x0, float y0, float x1, float y1, const char* label, int on, int enabled)
{
    int over = enabled && Inside(in, x0, y0, x1, y1);
    HfColour fill = on ? kOn : over ? kHover : kButton;
    d->rect(x0, y0, x1, y1, fill, on ? kOn : HF_RGBA(80, 86, 98, 255), 1.5f);
    d->text((x0 + x1) / 2, (y0 + y1) / 2, label, 20, HF_FACE_BODY, HF_ALIGN_CENTRE, on ? kOnText : enabled ? kText : kDim);
    return over && (in->pressed & HF_MOUSE_LEFT);
}
static int Matches(const char* name, const char* filter)
{
    if (!*filter) return 1;
    size_t n = strlen(filter);
    for (const char* p = name; *p; p++)
    {
        size_t k = 0;
        while (k < n && p[k] && tolower((unsigned char)p[k]) == filter[k]) k++;
        if (k == n) return 1;
    }
    return 0;
}
static void Typing(const HfInput* in)
{
    size_t n = strlen(ui.filter);
    for (uint32_t i = 0; i < in->key_count && i < 16; i++)
    {
        uint32_t k = in->keys[i];
        char c = 0;
        if (k >= 'A' && k <= 'Z') c = (char)(k - 'A' + 'a');
        else if (k >= '0' && k <= '9') c = (char)k;
        else if (k == VK_SPACE) c = ' ';
        else if (k == VK_OEM_MINUS) c = '-';
        else if (k == VK_BACK && n) { ui.filter[--n] = 0; ui.scroll = 0; }
        else if (k == VK_DELETE) { ui.filter[0] = 0; n = 0; ui.scroll = 0; }
        if (c && n + 1 < sizeof ui.filter) { ui.filter[n++] = c; ui.filter[n] = 0; ui.scroll = 0; }
    }
}
static void Ask(const Request* q)
{
    EnterCriticalSection(&g_lock);
    g_req = *q;
    g_reqPending = 1;
    LeaveCriticalSection(&g_lock);
}

static int Draw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    Typing(in);
    float W = 1180, H = 800, x0 = (d->width - W) / 2, y0 = 140, x1 = x0 + W;
    d->backdrop(0.45f, 0.3f, 6);
    d->rect(x0, y0, x1, y0 + H, kPanel, kAccent, 2);
    d->text(x0 + 24, y0 + 36, "SPAWNER  (test tool)", 32, HF_FACE_TITLE, HF_ALIGN_LEFT, kAccent);

    char line[200];
    int seen = atomic_load(&g_seen), mission = -1;
    for (int f = 0; f < FACTIONS; f++) if (seen == 1 << f) mission = f;
    if (!g_inMission) snprintf(line, sizeof line, "Not in a mission");
    else if (!atomic_load(&g_avatar)) snprintf(line, sizeof line, "Fire a shot first (your Helldiver is not known yet)");
    else if (mission >= 0) snprintf(line, sizeof line, "This mission: %s", kFaction[mission]);
    else snprintf(line, sizeof line, seen ? "This mission: several factions seen" : "This mission: no enemies seen yet");
    d->text(x1 - 24, y0 + 36, line, 20, HF_FACE_BODY, HF_ALIGN_RIGHT, g_inMission && atomic_load(&g_avatar) ? kText : kWarn);

    /* left: tabs, filter, list */
    float lx0 = x0 + 24, lx1 = x0 + 560, ty = y0 + 72;
    for (int f = 0; f < FACTIONS; f++)
    {
        float bx0 = lx0 + f * ((lx1 - lx0) / 3), bx1 = bx0 + (lx1 - lx0) / 3 - 8;
        if (Button(d, in, bx0, ty, bx1, ty + 44, kFaction[f], ui.tab == f && !ui.filter[0], 1)) { ui.tab = f; ui.scroll = 0; ui.filter[0] = 0; }
    }
    float sy = ty + 56;
    d->rect(lx0, sy, lx1, sy + 40, HF_RGBA(28, 31, 37, 255), HF_RGBA(80, 86, 98, 255), 1.5f);
    if (ui.filter[0]) snprintf(line, sizeof line, "Filter: %s_   (Backspace, Delete clears)", ui.filter);
    else snprintf(line, sizeof line, "Type to filter all factions");
    d->text(lx0 + 12, sy + 20, line, 19, HF_FACE_BODY, HF_ALIGN_LEFT, ui.filter[0] ? kText : kDim);

    int shown[NENEMIES], ns = 0;
    for (int i = 0; i < NENEMIES; i++)
        if (ui.filter[0] ? Matches(kEnemies[i].name, ui.filter) : kEnemies[i].faction == ui.tab) shown[ns++] = i;
    float ly0 = sy + 52, ly1 = ly0 + ROWS * ROW_H;
    if (Inside(in, lx0, ly0, lx1, ly1) && in->wheel != 0) ui.scroll -= (int)(in->wheel * 3);
    if (ui.scroll > ns - ROWS) ui.scroll = ns - ROWS;
    if (ui.scroll < 0) ui.scroll = 0;
    d->rect(lx0, ly0, lx1, ly1, HF_RGBA(24, 27, 32, 255), HF_RGBA(60, 64, 74, 255), 1);
    d->clip_push(lx0, ly0, lx1, ly1);
    for (int r = 0; r < ROWS && ui.scroll + r < ns; r++)
    {
        int i = shown[ui.scroll + r];
        float ry0 = ly0 + r * ROW_H, ry1 = ry0 + ROW_H;
        int over = Inside(in, lx0, ry0, lx1 - 14, ry1), sel = ui.selected == i;
        if (sel || over) d->rect(lx0 + 2, ry0 + 2, lx1 - 16, ry1 - 2, sel ? HF_RGBA(255, 220, 0, 60) : HF_RGBA(255, 255, 255, 18), sel ? kAccent : 0, sel ? 1.5f : 0);
        d->text(lx0 + 14, (ry0 + ry1) / 2, kEnemies[i].name, 20, HF_FACE_BODY, HF_ALIGN_LEFT, sel ? kAccent : kText);
        const char* tag = ui.filter[0] ? kFaction[kEnemies[i].faction] : "";
        if (mission >= 0 && kEnemies[i].faction != mission) tag = "other faction";
        if (*tag) d->text(lx1 - 24, (ry0 + ry1) / 2, tag, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, kDim);
        if (over && (in->pressed & HF_MOUSE_LEFT)) ui.selected = i;
    }
    d->clip_pop();
    if (ns > ROWS)
    {
        float th = (ly1 - ly0) * ROWS / ns, tp = ly0 + (ly1 - ly0) * ui.scroll / ns;
        d->rect(lx1 - 10, tp, lx1 - 4, tp + th, HF_RGBA(120, 126, 138, 255), 0, 0);
    }
    if (!ns) d->text((lx0 + lx1) / 2, ly0 + 40, "No enemy matches", 20, HF_FACE_BODY, HF_ALIGN_CENTRE, kDim);

    /* right: what, how many, where, presets */
    float rx0 = x0 + 600, rx1 = x1 - 24, y = y0 + 90;
    snprintf(line, sizeof line, "Selected: %s", ui.selected >= 0 ? kEnemies[ui.selected].name : "none");
    d->text(rx0, y, line, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, ui.selected >= 0 ? kText : kDim);
    y += 40;
    d->text(rx0, y, "Count", 18, HF_FACE_BODY, HF_ALIGN_LEFT, kDim);
    for (int i = 0; i < 4; i++)
    {
        char b[8];
        snprintf(b, sizeof b, "%d", kCounts[i]);
        if (Button(d, in, rx0 + 110 + i * 84, y - 20, rx0 + 184 + i * 84, y + 20, b, ui.count == i, 1)) ui.count = i;
    }
    y += 52;
    d->text(rx0, y, "Where", 18, HF_FACE_BODY, HF_ALIGN_LEFT, kDim);
    float px = rx0 + 110;
    for (int i = 0; i < PLACES; i++)
    {
        float w = i == PLACE_CROSSHAIR ? 140 : 90;
        if (Button(d, in, px, y - 20, px + w, y + 20, kPlace[i], ui.place == i, 1)) ui.place = i;
        px += w + 8;
    }
    y += 52;
    d->text(rx0, y, "Formation", 18, HF_FACE_BODY, HF_ALIGN_LEFT, kDim);
    if (Button(d, in, rx0 + 110, y - 20, rx0 + 270, y + 20, "One group", !ui.spread, 1)) ui.spread = 0;
    if (Button(d, in, rx0 + 278, y - 20, rx0 + 438, y + 20, "Spread out", ui.spread, 1)) ui.spread = 1;
    y += 40;
    int busy = atomic_load(&g_busy);
    snprintf(line, sizeof line, busy ? "SPAWNING..." : "SPAWN");
    if (Button(d, in, rx0, y, rx1, y + 58, line, 0, ui.selected >= 0 && !busy))
    {
        Request q;
        memset(&q, 0, sizeof q);
        q.n = 1;
        q.enemy[0] = ui.selected;
        q.count[0] = kCounts[ui.count];
        q.place = ui.place;
        q.spread = ui.spread;
        snprintf(q.label, sizeof q.label, "%d x %s", q.count[0], kEnemies[ui.selected].name);
        Ask(&q);
    }
    y += 90;
    d->text(rx0, y, "Presets (use Where and Formation)", 18, HF_FACE_BODY, HF_ALIGN_LEFT, kDim);
    y += 18;
    float half = (rx1 - rx0 - 8) / 2;
    for (int p = 0; p < NPRESETS; p++)
    {
        float bx0 = rx0 + (p % 2) * (half + 8), by0 = y + (p / 2) * 50;
        if (Button(d, in, bx0, by0, bx0 + half, by0 + 42, kPresets[p].label, 0, !busy))
        {
            Request q;
            memset(&q, 0, sizeof q);
            for (int k = 0; k < 6 && kPresets[p].parts[k].name && q.n < REQ_PARTS; k++)
            {
                int e = EnemyByName(kPresets[p].parts[k].name);
                if (e < 0) continue;
                q.enemy[q.n] = e;
                q.count[q.n++] = kPresets[p].parts[k].count;
            }
            q.place = ui.place;
            q.spread = ui.spread;
            snprintf(q.label, sizeof q.label, "%s", kPresets[p].label);
            if (q.n) Ask(&q);
        }
    }
    y += 112;
    snprintf(line, sizeof line, "Clear spawned (%d)", atomic_load(&g_tracked));
    if (Button(d, in, rx0, y, rx0 + half, y + 44, line, 0, 1)) atomic_store(&g_clearAsked, 1);
    int paused = atomic_load(&g_pause);
    snprintf(line, sizeof line, g_pauseHooked ? (paused ? "Pause director: ON" : "Pause director: off") : "Pause director: unavailable");
    if (Button(d, in, rx0 + half + 8, y, rx1, y + 44, line, paused, g_pauseHooked)) atomic_store(&g_pause, !paused);

    char msg[200];
    EnterCriticalSection(&g_lock);
    memcpy(msg, g_msg, sizeof msg);
    LeaveCriticalSection(&g_lock);
    d->rect(x0 + 24, y0 + H - 92, x1 - 24, y0 + H - 50, HF_RGBA(28, 31, 37, 255), 0, 0);
    d->text(x0 + 36, y0 + H - 71, msg, 19, HF_FACE_BODY, HF_ALIGN_LEFT, !strncmp(msg, "Refused", 7) ? kWarn : kText);
    d->text(x0 + 24, y0 + H - 24, "End or Esc closes.  Host or solo only.  Only the mission's own faction can be spawned.", 17,
        HF_FACE_BODY, HF_ALIGN_LEFT, kDim);
    return 1;
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    if (hf->code_matches(game + 0x952EB0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 4c 8b 15 a2 35 9d 02 45 33") &&
        !hf->hook(self, game + 0x952EB0, (void*)AllowDetour, (void**)&s_allow))
    {
        g_pauseHooked = 1;
        Log("Pause director ready: DirectorSpawnAllowed hooked");
    }
    else Log("Pause director unavailable: DirectorSpawnAllowed is not the reviewed code or could not be hooked");
    g_ready = 1;
    g_rng ^= (uint32_t)GetTickCount();
    Log("ready: %d enemies listed; End opens the screen in a mission (fire a shot first)", NENEMIES);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show || !api->build_id() ||
        strcmp(api->build_id(), BUILD))
        return 1;
    InitializeCriticalSection(&g_lock);
    Log("Spawner " VERSION ": enemies on demand (End)");
    static HfScreen screen = {sizeof(HfScreen), "Spawner", VK_END, HF_SCREEN_MODAL, NULL, Draw, NULL, NULL};
    if (!api->add_screen(mod, &screen)) Log("the screen was refused (modloader.log says why): End does nothing");
    /* The Automaton tanks and the Vox Engine, each in a row of this mod's, so a bot mission loads them (the comment at
     * the top). Rows for all 81 listed enemies (0.2.0) and for 28 Automatons (0.2.2) crashed the game loading a bot
     * mission, 5 s after the mission's packages were asked for: helldivers2.exe+0x99D7CD, where a buffer is grown to
     * 0x800 bytes through the thread's allocator and the thread has none. Read as: the mission's list of packages
     * outgrew its room. So as few rows as the task needs. */
    static const char* const kHeld[] = {"Annihilator Tank", "Shredder Tank", "Barrager Tank", "Vox Engine"};
    if (api->size >= offsetof(HfApi, add_enemy) + sizeof api->add_enemy && api->add_enemy)
    {
        static char names[NENEMIES][40];
        static const uint32_t kRoster[FACTIONS] = {HF_ENEMY_TERMINIDS, HF_ENEMY_AUTOMATONS, HF_ENEMY_ILLUMINATE};
        int refused = 0;
        int asked = 0;
        for (int i = 0; i < NENEMIES; i++)
        {
            int held = 0;
            for (unsigned k = 0; k < sizeof kHeld / sizeof *kHeld; k++) held |= kEnemies[i].faction == AUTOMATONS && !strcmp(kEnemies[i].name, kHeld[k]);
            if (!held) continue;
            asked++;
            HfEnemy row = {sizeof row};
            snprintf(names[i], sizeof names[i], "yui/spawner/%d", i);
            row.name = names[i];
            row.unit = kEnemies[i].res;
            row.factions = kRoster[kEnemies[i].faction];
            row.group = "yui/spawner/held";   /* (no squad draws it: nothing spawns by itself) */
            for (int l = 0; l < HF_ENEMY_LEVELS; l++) row.weights[l] = 1.0f;
            row.cost = 100.0f;
            row.flags = HF_ENEMY_ALWAYS_LOADED;
            if (api->add_enemy(mod, &row)) { refused++; Log("roster row refused for %s (%s)", kEnemies[i].name, api->last_log ? api->last_log(mod) : ""); }
        }
        Log("roster rows asked for %d enemies (%d refused): a bot mission loads the tanks and the Vox Engine", asked, refused);
    }
    else Log("this HellForge has no add_enemy: only enemies the mission has can be spawned");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!(api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
          api->on_game_thread(mod, Tick, NULL)))
        Log("events or the game thread are unavailable: nothing can be spawned");
    return 0;
}
