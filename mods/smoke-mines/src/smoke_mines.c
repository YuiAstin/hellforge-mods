/* Smoke Mines: MD-S8 Smoke Mines, a stratagem whose minefield pops smoke screens (call code DDUDU).
 *
 * Three copies (Smoke Probe 0.2.4, 2026-11-30, found how the MD-8 is made):
 *   the mine: the MD-8's thrown mine (693028644d27ffef, a throwable whose ExplosiveComponentData +0x24 is its gas, 270),
 *     with an Explosive record of its own set to the G-3 Smoke's detonation (28);
 *   the deployer: the MD-8's payload (a9982969137f3d77, a Thrower: +0x00 the resource it throws, +0x28 salvos, +0x2C
 *     mines a salvo), with a Thrower record of its own throwing the new mine;
 *   the stratagem: the MD-8's (46), dropping the new deployer, and loading the G-3 Smoke's package so its smoke is in
 *     memory whatever grenade the player carries.
 * The mines go off as the MD-8's do (the source of each explosion is the deployer); only what each makes changes.
 * Every player's game must run it (types and entities are numbered alike in every game that does). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"

#define VERSION "0.1.0"
#define GAS_MINE 0x693028644D27FFEFull      /* the mine the MD-8 throws (its Thrower record's +0x00) */

static const HfApi* hf;
static HfMod* self;
static uint64_t g_mine, g_deployer;
static uint32_t g_type;

static int Read(uintptr_t a, void* out, size_t n) { return a && hf->read(a, out, n) == 0; }

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0;
    uintptr_t ex = hf->component_record("ExplosiveComponentData", g_mine, &stride);
    uintptr_t base = hf->component_record("ExplosiveComponentData", GAS_MINE, &stride);
    uint32_t was = 0, smoke = HF_EXPLOSION_G3_SMOKE_DETONATION;
    if (!ex || ex == base || !Read(ex + 0x24, &was, 4) || was != HF_EXPLOSION_MD8_GAS_MINES_MINE)
    {
        hf->log(self, "the smoke mine's Explosive record is not the gas mine's copy (explosion %u): Smoke Mines throws gas mines this session", was);
        return;
    }
    hf->write(ex + 0x24, &smoke, 4);
    uintptr_t th = hf->component_record("ThrowerComponentData", g_deployer, &stride);
    uintptr_t thBase = hf->component_record("ThrowerComponentData", HF_ENTITY_MD8_GAS_MINES, &stride);
    uint64_t thrown = 0;
    if (!th || th == thBase || !Read(th, &thrown, 8) || thrown != GAS_MINE)
    {
        hf->log(self, "the deployer's Thrower record is not the MD-8's copy (it throws %016llx): Smoke Mines throws gas mines this session", (unsigned long long)thrown);
        return;
    }
    hf->write(th, &g_mine, 8);
    hf->log(self, "MD-S8 Smoke Mines ready: stratagem %u (DDUDU), deployer %016llx throws %016llx, whose mines go off as the G-3 Smoke's (explosion %u, was %u)", g_type,
            (unsigned long long)g_deployer, (unsigned long long)g_mine, smoke, was);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (api->size < offsetof(HfApi, add_stratagem) + sizeof api->add_stratagem || !api->add_entity || !api->add_stratagem)
    {
        api->log(mod, "Smoke Mines needs HellForge's new stratagems and entities: off");
        return 1;
    }
    static const char* const ownExplosive[] = {"ExplosiveComponentData", NULL};
    HfEntity mine = {sizeof mine};
    mine.base = GAS_MINE;
    mine.name = "yui/smoke-mines/mine";
    mine.own_components = ownExplosive;
    g_mine = api->add_entity(mod, &mine);
    static const char* const ownThrower[] = {"ThrowerComponentData", NULL};
    HfEntity dep = {sizeof dep};
    dep.base = HF_ENTITY_MD8_GAS_MINES;
    dep.name = "yui/smoke-mines/deployer";
    dep.own_components = ownThrower;
    dep.title = "Smoke Mines";
    dep.designation = "MD-S8";
    g_deployer = g_mine ? api->add_entity(mod, &dep) : 0;
    if (!g_mine || !g_deployer) { api->log(mod, "the smoke mine or its deployer could not be added (the log above says why): off"); return 1; }
    static uint64_t payload[1];
    payload[0] = g_deployer;
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_MD8_GAS_MINES;
    st.name = "yui/smoke-mines/smoke_mines";
    st.title = "Smoke Mines";
    st.description = "Deploys a minefield whose mines pop a smoke screen when an enemy sets one off. Officially smoke.";
    st.code = "DDUDU";
    st.payload = payload;
    st.payload_count = 1;
    st.loads_item = HF_ITEM_G3_SMOKE;   /* the smoke's look and sound, whatever grenade the player carries */
    g_type = api->add_stratagem(mod, &st);
    if (!g_type) { api->log(mod, "the stratagem could not be added (the log above says why): off"); return 1; }
    if (api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL)) api->log(mod, "no entities-ready event: the mines stay gas");
    api->log(mod, "Smoke Mines %s: stratagem %u (DDUDU), deployer %016llx, mine %016llx", VERSION, g_type, (unsigned long long)g_deployer, (unsigned long long)g_mine);
    return 0;
}
