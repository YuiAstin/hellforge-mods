/* Smoke Probe (research): what a white phosphorus smoke doctrine (Veterancy) and a smoke minefield (Smoke Mines) need.
 *
 *   Smoke clouds. Every explosion of a smoke type (the G-3 Smoke and G-89 Smokescreen detonations, the Eagle Smoke
 *   Strike's payload, the SEAF gun's smoke shell, and any other the game names smoke) is logged: where, from what entity
 *   (its resource), and who owns it. So are the smoke stratagems' beacons, and rpc_create_smoke_effect when it comes
 *   (co-op only, likely): its five arguments, to learn whether it carries a cloud's place and size.
 *   Mines. The mine stratagems' beacons open a 30 s window in which every spawn is logged by resource (the deployer,
 *   then its mines). Every explosion of a mine type is logged with its source's resource and that resource's
 *   ExplosiveComponentData: its explosion payload (+0x24) and impact explosion (+0x28), the fields a smoke mine would set
 *   to a smoke grenade's. At the game's entities-ready, the mine stratagems' payload entities' own Explosive records.
 *   Other explosions: each type the first time it is seen this session, with its source, so the cloud's real type is
 *   found even if it is not one of those named.
 *
 *   WP fragments (0.2.0, F6). A copy of the PLAS-1 Scorcher's plasma round (ProjectileSettings 142, which the
 *   free Helldivers Mobilize warbond's Scorcher fires) made slow: launched at frag_speed (its starting speed too, so
 *   the game's rule that ends a shot slower than a tenth of its starting speed has a low bar), light gravity, drag, a
 *   long life, and a small fire where it lands (the enemy conscript's incendiary grenade, 318). Each press drops a
 *   fan of them in front of her, and tries one change to the round's look: its effect parameters (row +0x50 ..
 *   +0x6F, unnamed) are read as floats, and each press scales the next one that looks like a size (0.01 .. 100) by
 *   frag_scale, the one before put back. The log says which offset and value each press used; the first press
 *   changes nothing. Each live fragment is also marked exempt from the slow-shot rule (the pool's flag 4).
 *
 * Changes nothing but its own fragments. Solo or host (explosions and spawned rounds are this machine's simulation). */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"
#include "hellforge_rpcs.h"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define VERSION "0.2.4"

typedef struct Named { uint32_t id; const char* name; } Named;
static const Named kSmoke[] = {
    {HF_EXPLOSION_G3_SMOKE_DETONATION, "G-3 Smoke"},
    {HF_EXPLOSION_G89_SMOKESCREEN_DETONATION, "G-89 Smokescreen"},
    {HF_EXPLOSION_EAGLE_SMOKE_STRIKE_PAYLOAD_IMPACT, "Eagle Smoke Strike (game name OrbitalSmoke)"},
    {HF_EXPLOSION_SEAF_GUN_SMOKE_SHELL_IMPACT, "SEAF gun smoke shell"},
    {HF_EXPLOSION_TD110_MAELSTROM_SLOT_2_ABILITY, "TD-110 Maelstrom smoke"},
};
static const Named kMine[] = {
    {HF_EXPLOSION_MD8_GAS_MINES_MINE, "MD-8 Gas Mines"},
    {HF_EXPLOSION_MDI4_INCENDIARY_MINES_MINE, "MD-I4 Incendiary Mines"},
    {HF_EXPLOSION_MD17_ANTITANK_MINES_MINE, "MD-17 Anti-Tank Mines"},
};
static const Named kStrat[] = {
    {HF_STRATAGEM_EAGLE_SMOKE_STRIKE, "Eagle Smoke Strike"},
    {HF_STRATAGEM_ORBITAL_SMOKE_STRIKE, "Orbital Smoke Strike"},
    {HF_STRATAGEM_ORBITAL_WALKING_BARRAGE_SMOKE, "Orbital Walking Barrage Smoke"},
    {HF_STRATAGEM_MD8_GAS_MINES, "MD-8 Gas Mines (mines)"},
    {HF_STRATAGEM_MDI4_INCENDIARY_MINES, "MD-I4 Incendiary Mines (mines)"},
    {HF_STRATAGEM_MD6_ANTIPERSONNEL_MINEFIELD, "MD-6 Anti-Personnel Minefield (mines)"},
    {HF_STRATAGEM_MD17_ANTITANK_MINES, "MD-17 Anti-Tank Mines (mines)"},
};
static const char* NameOf(const Named* t, int n, uint32_t id)
{
    for (int i = 0; i < n; i++) if (t[i].id == id) return t[i].name;
    return NULL;
}
#define N(a) ((int)(sizeof a / sizeof a[0]))

static double g_now, g_mineUntil;
static int g_inMission;

/* the resource of an entity (0: unknown) */
static uint64_t ResourceOf(uint32_t e)
{
    uint8_t d[24];
    return e && e != 0xFFFFFFFFu && Descriptor(e, d) ? Quad(d) : 0;
}

/* a resource's Explosive record: its payload and impact explosions */
static void ExplosiveOf(uint64_t res, const char* what)
{
    uint32_t stride = 0;
    uintptr_t r = res ? hf->component_record("ExplosiveComponentData", res, &stride) : 0;
    uint8_t b[0x30];
    if (!r || !ReadAt(r, b, sizeof b)) { Log("%s %016llx: no ExplosiveComponentData record", what, (unsigned long long)res); return; }
    uint32_t ex, imp;
    float arm, fuse;
    memcpy(&arm, b + 8, 4); memcpy(&fuse, b + 12, 4); memcpy(&ex, b + 0x24, 4); memcpy(&imp, b + 0x28, 4);
    Log("%s %016llx: Explosive record at %p (stride %u): explosion %u, impact explosion %u, arming %.2f s, fuse %.2f s", what, (unsigned long long)res,
        (void*)r, stride, ex, imp, (double)arm, (double)fuse);
}

/* each mine resource's record, once */
static uint64_t g_mineSeen[16];
static void MineResource(uint64_t res)
{
    for (int i = 0; i < 16; i++) { if (g_mineSeen[i] == res) return; if (!g_mineSeen[i]) { g_mineSeen[i] = res; break; } }
    ExplosiveOf(res, "a mine's resource");
}

static uint8_t g_typeSeen[1024];
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    const char* smoke = NameOf(kSmoke, N(kSmoke), e->type);
    const char* mine = NameOf(kMine, N(kMine), e->type);
    uint64_t res = ResourceOf(e->source);
    if (smoke || mine)
    {
        Log("explosion %u (%s, %s) at %.1f %.1f %.1f: source entity %u (resource %016llx), owner %u, creditor %016llx", e->type, smoke ? "SMOKE" : "MINE",
            smoke ? smoke : mine, (double)e->position[0], (double)e->position[1], (double)e->position[2], e->source, (unsigned long long)res, e->owner,
            (unsigned long long)e->creditor);
        if (mine && res) MineResource(res);
        return;
    }
    if (e->type < sizeof g_typeSeen && !g_typeSeen[e->type])
    {
        g_typeSeen[e->type] = 1;
        Log("first explosion %u this session at %.1f %.1f %.1f: source entity %u (resource %016llx)", e->type, (double)e->position[0], (double)e->position[1],
            (double)e->position[2], e->source, (unsigned long long)res);
    }
}

static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    const char* name = NameOf(kStrat, N(kStrat), s->type);
    if (!name) return;
    Log("beacon: %s (type %u) at %.1f %.1f %.1f, thrower %u", name, s->type, (double)s->position[0], (double)s->position[1], (double)s->position[2], s->thrower);
    if (strstr(name, "(mines)")) { g_mineUntil = g_now + 30; Log("  the next 30 s of spawns are logged (its deployer and mines)"); }
}

static uint64_t g_spawnSeen[64];
static int g_nSpawnSeen;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (g_now > g_mineUntil) return;
    int known = 0;
    for (int i = 0; i < g_nSpawnSeen; i++) if (g_spawnSeen[i] == s->resource) known = 1;
    if (known) return;
    if (g_nSpawnSeen < 64) g_spawnSeen[g_nSpawnSeen++] = s->resource;
    Log("  spawned in the mine window: entity %u, resource %016llx, network %u, authority %u", s->entity, (unsigned long long)s->resource, s->network, s->authority);
    ExplosiveOf(s->resource, "  its");
}

static int OnSmokeRpc(HfMod* mod, const HfRpcEvent* e, void* user)
{
    HfRpc_create_smoke_effect r;
    if (hf_rpc_create_smoke_effect_read(e, &r)) { Log("rpc_create_smoke_effect from %016llx: %u arguments, not the declared ones", (unsigned long long)e->sender, e->count); return HF_RPC_KEEP; }
    Log("rpc_create_smoke_effect from %016llx: entity %d (resource %016llx), value %d, a %.1f %.1f %.1f, b %.2f %.2f %.2f, c %.2f %.2f %.2f", (unsigned long long)e->sender,
        r.entity, (unsigned long long)ResourceOf((uint32_t)r.entity), r.unsigned_value, (double)r.vector3[0], (double)r.vector3[1], (double)r.vector3[2],
        (double)r.vector3_2[0], (double)r.vector3_2[1], (double)r.vector3_2[2], (double)r.vector3_3[0], (double)r.vector3_3[1], (double)r.vector3_3[2]);
    return HF_RPC_KEEP;
}

/* ---- WP fragments ------------------------------------------------------------------------------------------------- */
#define SCORCHER 142u                  /* ProjectileSettings of the PLAS-1 Scorcher (shared with an AA turret) */
#define FRAG_IMPACT HF_EXPLOSION_CONSCRIPT_GRENADE_INCENDIARY_DETONATION
static const float s_fragSpeed = 4, s_fragGravity = 0.25f, s_fragDrag = 0.02f, s_fragLife = 12, s_fragScale = 0.3f;
static uint32_t g_frag;                /* its type */
static uintptr_t g_fragRow;
static uint8_t g_fragLook[0x28];       /* row +0x48 .. +0x6F as made */
static int g_variant = -1, g_variantOff = -1;
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    g_fragRow = g_frag ? hf->projectile_row(g_frag) : 0;
    uintptr_t base = hf->projectile_row ? hf->projectile_row(SCORCHER) : 0;   /* 0 for a vanilla type: only mods' rows */
    HfProjectileSettings r;
    if (!g_fragRow || !ReadAt(g_fragRow, &r, sizeof r)) { Log("fragment: no row for type %u", g_frag); return; }
    Log("fragment (type %u, a copy of %u): as copied, velocity %.1f, mass %.2f, drag %.4f, gravity %.3f, lifetime %.2f, impact %u, expiry %u, spawn effect %016llx, flight "
        "effect %016llx (vanilla row %s)", g_frag, SCORCHER, (double)r.velocity, (double)r.mass, (double)r.drag, (double)r.gravity, (double)r.lifetime, r.impact_explosion,
        r.expiry_explosion, (unsigned long long)r.spawn_effect, (unsigned long long)r.flight_effect, base ? "readable" : "not given");
    memcpy(g_fragLook, (uint8_t*)&r + 0x48, sizeof g_fragLook);
    char hex[0x28 * 3 + 1] = "";
    for (int i = 0; i < 0x28; i++) snprintf(hex + 3 * i, 4, "%02x ", g_fragLook[i]);
    Log("fragment: its look, row +0x48 .. +0x6F: %s", hex);
    for (int o = 0x50; o < 0x70; o += 4)
    {
        float f;
        memcpy(&f, (uint8_t*)&r + o, 4);
        Log("  +0x%02X as a float: %g%s", o, (double)f, f >= 0.01f && f <= 100 ? " (could be a size)" : "");
    }
    r.velocity = s_fragSpeed;
    r.gravity = s_fragGravity;
    r.drag = s_fragDrag;
    r.lifetime = s_fragLife;
    r.lifetime_variance = 0.2f;
    hf->write(g_fragRow + offsetof(HfProjectileSettings, velocity), &r.velocity, 4);
    hf->write(g_fragRow + offsetof(HfProjectileSettings, gravity), &r.gravity, 4);
    hf->write(g_fragRow + offsetof(HfProjectileSettings, drag), &r.drag, 4);
    hf->write(g_fragRow + offsetof(HfProjectileSettings, lifetime), &r.lifetime, 8);
    Log("fragment: set to velocity %.1f m/s, gravity %.2f, drag %.3f, lifetime %.0f s (+-20%%), impact %u", (double)s_fragSpeed, (double)s_fragGravity,
        (double)s_fragDrag, (double)s_fragLife, (unsigned)FRAG_IMPACT);
}
/* the next press's look: put the last change back, scale the next float that could be a size */
static void NextVariant(void)
{
    if (!g_fragRow) return;
    if (g_variantOff >= 0) hf->write(g_fragRow + g_variantOff, g_fragLook + (g_variantOff - 0x48), 4);
    g_variantOff = -1;
    g_variant++;
    if (g_variant == 0) { Log("press 1: the copied look, unchanged"); return; }
    int n = 0;
    for (int o = 0x50; o < 0x70; o += 4)
    {
        float f;
        memcpy(&f, g_fragLook + (o - 0x48), 4);
        if (!(f >= 0.01f && f <= 100)) continue;
        if (++n < g_variant) continue;
        float g = f * s_fragScale;
        hf->write(g_fragRow + o, &g, 4);
        g_variantOff = o;
        Log("press %d: +0x%02X %g -> %g (x%.1f)", g_variant + 1, o, (double)f, (double)g, (double)s_fragScale);
        return;
    }
    Log("press %d: no more candidates, back to the copied look (the presses start over)", g_variant + 1);
    g_variant = -1;
}
static void DropFragments(void)
{
    float pos[3], aim[3];
    if (!g_frag || !PlayerPose(pos, aim))
    {
        /* 0.2.0 logged only this (2026-11-30): which step fails */
        uint32_t me = atomic_load(&g_avatar);
        uint8_t d[24] = {0};
        int desc = me && Descriptor(me, d);
        float p[3];
        Log("fragments: no pose: fragment type %u, avatar entity %u, descriptor %s (resource %016llx, avatar %s, unit %u), root node %s", g_frag, me,
            desc ? "read" : "unread", (unsigned long long)Quad(d), Quad(d) == AVATAR ? "yes" : "no", Word(d + 12), desc && UnitNode(Word(d + 12), 0, p) ? "read" : "unread");
        return;
    }
    NextVariant();
    /* 0.2.4: Yui saw 0.2.2's fan fly stiffly ("if they can only be straight, spawn them in the smoke falling down"):
     * now a rain inside a would-be cloud, 6 m ahead: 12 fragments at random points within 4 m, 5 to 8 m up, falling
     * straight down. (0.2.2 counted the spawns wrong: 0 is a refusal; done, requested and queued are spawns.) */
    float flat = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (!(flat > 0.1f)) { aim[0] = 1; aim[1] = 0; flat = 1; }
    float cx = pos[0] + aim[0] / flat * 6, cy = pos[1] + aim[1] / flat * 6;
    static uint32_t rng = 0x2545F491u;
    int sent = 0, waiting = 0, refused = 0;
    for (int i = 0; i < 12; i++)
    {
        rng = rng * 1664525u + 1013904223u;
        float ang = (float)(rng >> 8) / 16777216.0f * 6.2831853f;
        rng = rng * 1664525u + 1013904223u;
        float rad = 4 * sqrtf((float)(rng >> 8) / 16777216.0f);
        rng = rng * 1664525u + 1013904223u;
        float up = 5 + 3 * (float)(rng >> 8) / 16777216.0f;
        float from[3] = {cx + cosf(ang) * rad, cy + sinf(ang) * rad, pos[2] + up}, down[3] = {0, 0, -1};
        int r = hf->spawn_projectile(self, g_frag, from, down);
        sent += r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED;
        waiting += r == HF_ACT_WAITING;
        refused += r == 0;
    }
    Log("fragments: %d of 12 raining down in 4 m around %.1f %.1f, 5 to 8 m up%s%s", sent, (double)cx, (double)cy, waiting ? " (packages still loading: press again)" : "",
        refused ? " (some refused: the mod log's last lines say why)" : "");
}
/* every live fragment exempt from the slow-shot rule (the pool's flag 4) */
static unsigned g_exempted;
static void Exempt(void)
{
    uintptr_t p = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    if (!g_frag || !p || !ReadAt(p + 0x28, &running, 1) || running != 1) return;
    static uint32_t types[2048];
    static uint16_t flags[2048];
    if (!ReadAt(p + 0xE5040, types, sizeof types) || !ReadAt(p + 0x203C, flags, sizeof flags)) return;
    for (int s = 0; s < 2048; s++)
        if (types[s] == g_frag && (flags[s] & 2) && !(flags[s] & 1) && !(flags[s] & 4))
        {
            uint16_t f = (uint16_t)(flags[s] | 4);
            hf->write(p + 0x203C + 2u * s, &f, 2);
            if (++g_exempted <= 4) Log("fragment in slot %d marked exempt from the slow-shot rule", s);
        }
}

static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local || !p->entity) return;
    atomic_store(&g_avatar, p->entity);
    Log("her Helldiver: entity %u (player spawn)", p->entity);
}

static int g_keyWas;
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    int in = hf->game_state(self) == HF_STATE_MISSION;
    if (in != g_inMission) { g_inMission = in; Log(in ? "mission start" : "mission over"); }
    int key = Focused() && (GetAsyncKeyState(VK_F6) & 0x8000) && !(GetAsyncKeyState(VK_CONTROL) & 0x8000);   /* 0.2.2: F6 alone (Ctrl is the game's crouch) */
    if (key && !g_keyWas && in) DropFragments();
    g_keyWas = key;
    if (in) Exempt();
}

/* 0.2.1 found (2026-11-30): the MD-8's mines go off as explosion 270 with the stratagem's own payload entity as their
 * source (a9982969137f3d77, a Thrower: salvos +0x28, mines per salvo +0x2C), and it has no Explosive record. So its
 * Thrower record (752 bytes) is where the mine is described: every u32 in it that could be a type id is logged, and
 * those equal to its mine explosion marked. */
static void ThrowerOf(uint64_t res, uint32_t mineExplosion, const char* what)
{
    uint32_t stride = 0;
    uintptr_t r = hf->component_record("ThrowerComponentData", res, &stride);
    static uint8_t b[752];
    if (!r || !ReadAt(r, b, sizeof b)) { Log("%s: no ThrowerComponentData record", what); return; }
    Log("%s: Thrower record at %p (stride %u), salvos %u, mines per salvo %u", what, (void*)r, stride, Word(b + 0x28), Word(b + 0x2C));
    char line[600] = "";
    for (int o = 0; o < 752; o += 4)
    {
        uint32_t v = Word(b + o);
        float f;
        memcpy(&f, b + o, 4);
        size_t n = strlen(line);
        if (v == mineExplosion) snprintf(line + n, sizeof line - n, " +0x%X=%u(ITS MINE EXPLOSION)", o, v);
        else if (v && v < 1000) snprintf(line + n, sizeof line - n, " +0x%X=%u", o, v);
        else if (f > 0.001f && f < 100000 && isfinite(f)) snprintf(line + n, sizeof line - n, " +0x%X=%gf", o, (double)f);
        else if (v == 0) continue;
        else snprintf(line + n, sizeof line - n, " +0x%X=%08x", o, v);
        if (strlen(line) > 480) { Log("  %s", line); line[0] = 0; }
    }
    if (line[0]) Log("  %s", line);
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    ThrowerOf(HF_ENTITY_MD8_GAS_MINES, HF_EXPLOSION_MD8_GAS_MINES_MINE, "MD-8 Gas Mines");
    ThrowerOf(HF_ENTITY_MDI4_INCENDIARY_MINES, HF_EXPLOSION_MDI4_INCENDIARY_MINES_MINE, "MD-I4 Incendiary Mines");
    ThrowerOf(HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, 0xFFFFFFFFu, "MD-6 Anti-Personnel Minefield");
    /* 0.2.3 found the three Thrower records alike but for their first eight bytes (a resource each: the mine they
     * throw?) and +0x104 .. +0x10C: those resources' own records */
    static const struct { uint64_t res; const char* name; } kMineRes[3] = {
        {HF_ENTITY_MD8_GAS_MINES, "MD-8"}, {HF_ENTITY_MDI4_INCENDIARY_MINES, "MD-I4"}, {HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, "MD-6"}};
    for (int i = 0; i < 3; i++)
    {
        uint32_t st = 0;
        uintptr_t r = hf->component_record("ThrowerComponentData", kMineRes[i].res, &st);
        uint64_t thrown = 0;
        if (!r || !ReadAt(r, &thrown, 8)) continue;
        char what[64];
        snprintf(what, sizeof what, "%s throws %016llx", kMineRes[i].name, (unsigned long long)thrown);
        ExplosiveOf(thrown, what);
        uint32_t hs = 0;
        uintptr_t h = hf->component_record("HealthComponentData", thrown, &hs);
        int32_t hp = 0;
        Log("  %s: Health record %s (%d health), Unit record %s, Throwable record %s", what, h && ReadAt(h, &hp, 4) ? "yes" : "no", hp,
            hf->component_record("UnitComponentData", thrown, &hs) ? "yes" : "no", hf->component_record("ThrowableComponentData", thrown, &hs) ? "yes" : "no");
    }
    ExplosiveOf(HF_ENTITY_MD8_GAS_MINES, "MD-8 Gas Mines (payload entity)");
    ExplosiveOf(HF_ENTITY_MDI4_INCENDIARY_MINES, "MD-I4 Incendiary Mines (payload entity)");
    ExplosiveOf(HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, "MD-6 Anti-Personnel Minefield (payload entity)");
    ExplosiveOf(HF_ENTITY_G3_SMOKE, "G-3 Smoke (grenade entity)");
    ExplosiveOf(HF_ENTITY_G89_SMOKESCREEN, "G-89 Smokescreen (grenade entity)");
    ExplosiveOf(HF_ENTITY_SMOKE, "Smoke (entity)");
    uint32_t stride = 0, type = 0;
    uintptr_t w = hf->component_record("ProjectileWeaponComponentData", HF_ENTITY_PLAS1_SCORCHER, &stride);
    if (w && ReadAt(w, &type, 4)) Log("PLAS-1 Scorcher fires projectile type %u (the fragment copies %u)", type, SCORCHER);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    game = hf->module_base("game.dll", NULL);
    exe = hf->module_base("helldivers2.exe", NULL);
    Log("game.dll at %p: smoke and mine explosions, beacons and spawns are logged", (void*)game);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    api->log(mod, "Smoke Probe %s (research): changes nothing", VERSION);
    api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL);
    api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    HfProjectile frag = {sizeof frag};
    frag.base = SCORCHER;
    frag.name = "yui/smoke-probe/wp-fragment";
    frag.impact_explosion = FRAG_IMPACT;
    frag.expiry_explosion = FRAG_IMPACT;
    g_frag = api->add_projectile ? api->add_projectile(mod, &frag) : 0;
    if (!g_frag || api->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL)) api->log(mod, "the WP fragment could not be made: F6 does nothing");
    else api->log(mod, "WP fragment: type %u (a copy of the Scorcher's round); F6 in a mission drops a fan of them", g_frag);
    int ok = api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) &&   /* kb_player's: keeps her Helldiver current through respawns */
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events unavailable");
    if (api->version >= 17 && api->rpc_listen(mod, HF_RPC_CREATE_SMOKE_EFFECT, OnSmokeRpc, NULL, 0)) api->log(mod, "rpc_create_smoke_effect can't be listened to");
    return 0;
}
