/* Grenade Probe (research, Yui 2026-11-30): what a black hole grenade needs to know. The grenade itself: a copy of the
 * G-16 Impact (add_weapon) with a model copied from the Impact's (a data spec, which needs the Impact's unit and its
 * archive), whose impact sets off an explosion of its own; the mod hears that explosion (HF_ON_EXPLOSION), pulls
 * everything near it for 3 s and sets off the Warp Pack's displacement blast there. Not a release.
 *
 * This first version adds nothing. It logs:
 * - on ENTITIES_READY: the G-16 Impact's (and the Frag's) records: its unit (UnitComponentData +0), and whether it has
 *   Throwable, Explosive, Projectile records (their explosion fields), to build the copy from;
 * - in a mission: every entity spawned within 4 m of your Helldiver that is not an enemy (a thrown grenade is one),
 *   with its resource and the same records, and every explosion with its type, source and the source's resource.
 * Throw an Impact and a Frag. Solo or host. Turn off when done.
 */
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
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

static void Records(const char* what, uint64_t res)
{
    uint32_t stride = 0;
    char line[600];
    int n = snprintf(line, sizeof line, "%s 0x%016llX:", what, (unsigned long long)res);
    uintptr_t u = hf->component_record("UnitComponentData", res, &stride);
    uint64_t unit = 0;
    if (u && ReadAt(u, &unit, 8)) n += snprintf(line + n, sizeof line - n, " unit 0x%016llX;", (unsigned long long)unit);
    else n += snprintf(line + n, sizeof line - n, " no unit record;");
    static const char* const kParts[] = {"ThrowableComponentData", "ExplosiveComponentData", "ProjectileComponentData",
        "LoadoutPackageComponentData", "GrenadeComponentData", "ThrownComponentData", NULL};
    for (int i = 0; kParts[i]; i++)
    {
        uintptr_t r = hf->component_record(kParts[i], res, &stride);
        if (!r) continue;
        n += snprintf(line + n, sizeof line - n, " %s (%u bytes)", kParts[i], stride);
        if (!strcmp(kParts[i], "ExplosiveComponentData"))
        {
            uint8_t b[0x30];
            if (ReadAt(r, b, sizeof b)) n += snprintf(line + n, sizeof line - n, " [arming %.2f, fuse %.2f, explosion %u, impact %u]", *(float*)(b + 8), *(float*)(b + 12), Word(b + 0x24), Word(b + 0x28));
        }
        if (!strcmp(kParts[i], "LoadoutPackageComponentData"))
        {
            uint64_t pkg = 0;
            if (ReadAt(r + 8, &pkg, 8)) n += snprintf(line + n, sizeof line - n, " [package 0x%016llX]", (unsigned long long)pkg);
        }
        if (!strcmp(kParts[i], "ThrowableComponentData"))
        {
            /* its unknown words that look like 64-bit resource ids (a thrown entity it makes, say) */
            uint8_t b[360];
            if (ReadAt(r, b, stride < sizeof b ? stride : sizeof b))
                for (unsigned o = 0; o + 8 <= 360 && o + 8 <= stride; o += 8)
                {
                    uint64_t q = Quad(b + o);
                    if (q > 0xFFFFFFFFull && q != ~0ull && (q >> 56) && n < (int)sizeof line - 40) n += snprintf(line + n, sizeof line - n, " +0x%X=0x%016llX", o, (unsigned long long)q);
                }
        }
        n += snprintf(line + n, sizeof line - n, ";");
    }
    Log("%s", line);
}
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    Records("G-16 Impact", HF_ENTITY_G16_IMPACT);
    Records("G-6 Frag", HF_ENTITY_G6_FRAG);
    Records("G-12 High Explosive", HF_ENTITY_G12_HIGH_EXPLOSIVE);
    Records("LIFT-182 Warp Pack", HF_ENTITY_LIFT182_WARP_PACK);
}
static unsigned g_spawnLogged, g_blastLogged;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource == AVATAR)
    {
        if (!s->authority) return;
        g_spawnEntity[g_spawnNext % 8] = s->entity;
        g_spawnNet[g_spawnNext % 8] = s->network;
        g_spawnNext++;
        LearnNet();
        return;
    }
    if (!g_inMission || FoeKind(s->resource) || g_spawnLogged > 200) return;
    float me[3], p[3];
    uint8_t d[24];
    if (!PlayerPose(me, NULL) || !Descriptor(s->entity, d) || !UnitNode(Word(d + 12), 0, p) || Dist2(p, me) > 16) return;
    g_spawnLogged++;
    char what[80];
    snprintf(what, sizeof what, "spawned near you: entity %u (network %u, authority %u), resource", s->entity, s->network, s->authority);
    Records(what, s->resource);
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    float me[3];
    if (g_blastLogged > 200 || !PlayerPose(me, NULL) || Dist2(e->position, me) > 60 * 60) return;
    g_blastLogged++;
    Log("explosion type %u at %.1f m from you: source entity %u (resource 0x%016llX), owner %u%s", e->type, sqrtf(Dist2(e->position, me)), e->source,
        (unsigned long long)ResOf(e->source), e->owner, e->owner && e->owner == atomic_load(&g_avatar) ? " (you)" : "");
}
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    Log("ready: throw an Impact and a Frag in a mission");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Grenade Probe " VERSION ": research for a black hole grenade");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
