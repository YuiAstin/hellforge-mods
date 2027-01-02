/* Hina Troops (yui.hina-troops): the Sukeban Hina rounded up, who fight on her side. Two kinds: one with the SMG-37 Defender, one with the MG-43,
 * each gun in a skin of its own.
 *
 * Each is the SEAF trooper, part by part, on her own model: his AI, his motions, his way of shooting. His clips hold every joint's whole place on its
 * parent, and his bones are longer than hers, so each frame her joints are put back to her own lengths and only the turns are kept (Pose). Every
 * machine does that for itself; the host alone brings them in. Models: the Hina Troops model packs, and the Hina Boss mod's files. */
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "hellforge_net.h"

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_spawn.h"
#include "kitbase/kb_offhand.h"
#include "rest.h"

#define TROOPER UINT64_C(0x75F7E96AF7DCD303)   /* cha_battlefront_seaf */
#define HER_SIDE 8u                            /* Hina's (hina_boss.c) */
#define TROOPS 48                              /* kept track of at once */
#define RESTS ((int)(sizeof kRest / sizeof *kRest))
enum { SMG, HMG, KINDS };
/* part by part and with no base: the character kits take a copy of a SEAF for a friend (as for Hina) */
#define P(n) {"#" #n, TROOPER}
static const HfEntityPart kParts[] = {
    P(3), P(12), P(23), P(50), P(52), P(59), P(77), P(88), P(89), P(90),
    P(104), P(107), P(121), P(122), P(129), P(137), P(146), P(152), P(158), P(159),
    P(181), P(189), P(191), P(192), P(198), P(207), P(218), P(220), P(224), P(230),
    P(234), P(235), P(241), P(244), P(257), P(262), P(263), P(273), P(275), P(280),
    P(282), P(284), P(287), P(290), P(302), P(303), P(307), P(310), P(311), P(318), P(322),
    {"#125", HF_ENTITY_WAR_STRIDER}, {0}};
#undef P
static const HfSet kHealth[KINDS][2] = {{{HF_FIELD(Health, health), HF_I32(300)}, {0}}, {{HF_FIELD(Health, health), HF_I32(700)}, {0}}};
static HfSet g_gunSet[4];   /* nothing of the game's drawn on the skins: no magazine, muzzle or sight of its own */
static struct { const char *what, *unit; HfEntityDef gun, girl; HfRef gunRes, res; } g_kind[KINDS] = {
    {"an SMG Sukeban", "yui/hina-troops/sukeban_smg",
     {.size = sizeof(HfEntityDef), .name = "yui/hina-troops/smg", .base = HF_ENTITY_SMG37_DEFENDER, .unit = "yui/hina-troops/gun_smg", .set = g_gunSet, .own_all = 1},
     {.size = sizeof(HfEntityDef), .name = "yui/hina-troops/smg_girl", .unit = "yui/hina-troops/sukeban_smg", .parts = kParts, .set = kHealth[SMG], .own_all = 1}},
    {"an HMG Sukeban", "yui/hina-troops/sukeban_hmg",
     {.size = sizeof(HfEntityDef), .name = "yui/hina-troops/hmg", .base = HF_ENTITY_MG43_MACHINE_GUN, .unit = "yui/hina-troops/gun_hmg", .set = g_gunSet, .own_all = 1},
     {.size = sizeof(HfEntityDef), .name = "yui/hina-troops/hmg_girl", .unit = "yui/hina-troops/sukeban_hmg", .parts = kParts, .set = kHealth[HMG], .own_all = 1}}};
typedef struct { uint32_t entity, unit; int kind, told; float hips[3]; } Troop;   /* hips: as last written */
static Troop g_troop[TROOPS];
static struct { int kind; float at[3]; double until; } g_due[16];
static int g_ndue, g_armed;
static double g_sideAt;

/* ---- her side (as hina_boss.c's) ---- */
typedef void (*SetMaskFn)(void* unused, uint32_t entity, uint32_t mask);
typedef void (*SyncFn)(void* unused, uint32_t entity);
static SetMaskFn g_setMask;
static SyncFn g_syncPerceiver;
static int MaskOf(uint32_t e, uint32_t* mask)
{
    uintptr_t fm = Pointer(game + 0x3326CB8), masks = fm ? Pointer(fm + 0x12078) : 0;
    uint32_t i;
    return masks && Lookup(fm + 0x12050, e, 1u << 20, &i) && i <= 1u << 20 && ReadAt(masks + 4u * i, mask, 4);
}
static void SetSide(uint32_t e, uint32_t mask)
{
    uintptr_t pm = Pointer(game + 0x3326548);
    uint32_t was, i;
    if (!g_setMask || !MaskOf(e, &was) || was == mask) return;
    g_setMask(NULL, e, mask);
    if (g_syncPerceiver && pm && Lookup(pm + 0x30, e, 1u << 16, &i)) g_syncPerceiver(NULL, e);
}

/* ---- her own lengths ---- */
static void Pose(Troop* t)
{
    static uint32_t names[RESTS], boss;
    if (!boss) { for (int i = 0; i < RESTS; i++) names[i] = KbOffName(kRest[i].name); boss = KbOffName("boss"); }
    const float k = kBossIs[2] / kBossWas[2];
    float pose[16];
    /* a unit's local poses: 9 turn, 3 place, 3 scale each */
    int node = (kb_offHas(t->unit, boss) & 1) ? (int)kb_offNode(t->unit, boss) : -1;
    const float* now = node >= 0 ? kb_offLocalPose(t->unit, node) : NULL;
    if (!now || !ReadAt((uintptr_t)now, pose, sizeof pose)) return;
    if (memcmp(pose + 9, t->hips, sizeof t->hips))   /* the same as written: nothing has moved her since */
    {
        for (int i = 0; i < 3; i++) t->hips[i] = pose[9 + i] = kBossIs[i] + (pose[9 + i] - kBossWas[i]) * k;
        kb_offSetPose(t->unit, node, pose);
    }
    for (int i = 0; i < RESTS; i++)
    {
        if (!(kb_offHas(t->unit, names[i]) & 1)) continue;
        node = (int)kb_offNode(t->unit, names[i]);
        now = kb_offLocalPose(t->unit, node);
        if (!now || !ReadAt((uintptr_t)now, pose, sizeof pose) || !memcmp(pose + 9, kRest[i].at, 12)) continue;
        memcpy(pose + 9, kRest[i].at, 12);
        kb_offSetPose(t->unit, node, pose);
    }
}

/* ---- who is here ---- */
static int KindOf(uint64_t res) { for (int k = 0; k < KINDS; k++) if (res && res == g_kind[k].res) return k; return -1; }
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    int k = KindOf(s->resource);
    (void)mod; (void)user;
    for (int i = 0; k >= 0 && i < TROOPS; i++) if (g_troop[i].entity == s->entity) return;
    for (int i = 0; k >= 0 && i < TROOPS; i++) if (!g_troop[i].entity) { g_troop[i] = (Troop){.entity = s->entity, .kind = k}; return; }
}
static void TroopsFrame(void)
{
    uint8_t d[24];
    int side = g_now >= g_sideAt;
    if (side) g_sideAt = g_now + 0.5;
    for (int i = 0; i < TROOPS; i++)
    {
        Troop* t = &g_troop[i];
        if (!t->entity) continue;
        if (!Descriptor(t->entity, d) || KindOf(Quad(d)) != t->kind) { Log("%s is gone (entity %u)", g_kind[t->kind].what, t->entity); memset(t, 0, sizeof *t); continue; }
        t->unit = Word(d + 12);
        if (!KbOffLive(t->unit)) continue;
        if (side || !t->told)
        {
            uint32_t m = 0;
            SetSide(t->entity, HER_SIDE);
            if (!t->told) { t->told = 1; Log("%s: entity %u, side %u", g_kind[t->kind].what, t->entity, MaskOf(t->entity, &m) ? m : 99); }
        }
        if (kb_offCopyReady) Pose(t);
    }
}

/* ---- they come (the host) ---- */
static int Lead(void) { HfSession s = {0}; hf->session(self, &s); return s.role != HF_SESSION_JOINER; }
/* kind 0 the SMG, 1 the HMG; 1: on her way */
HF_MOD_EXPORT int hina_troops_spawn(int kind, const float* at)
{
    if (kind < 0 || kind >= KINDS || !at || !game || !g_inMission || !g_armed || !Lead() || g_ndue >= 16) return 0;
    if (!KbUnitLoaded(hf->resource_hash(g_kind[kind].unit))) { Log("%s cannot come: her model is not loaded (is its pack on?)", g_kind[kind].what); return 0; }
    g_due[g_ndue].kind = kind;
    memcpy(g_due[g_ndue].at, at, 12);
    g_due[g_ndue++].until = g_now + 8;
    return 1;
}
HF_MOD_EXPORT int hina_troops_clear(void)
{
    int n = 0;
    for (int i = 0; i < TROOPS; i++) if (g_troop[i].entity && Lead()) n += KbRemoveEntity(g_troop[i].entity, g_kind[g_troop[i].kind].res);
    return n;
}
static void DueFrame(void)
{
    for (int i = 0; i < g_ndue; i++)
    {
        int k = g_due[i].kind, a = KbLoadFor(g_kind[k].res), b = KbLoadFor(k == SMG ? HF_ENTITY_SMG37_DEFENDER : HF_ENTITY_MG43_MACHINE_GUN);
        if ((a == HF_PACKAGE_LOADING || b == HF_PACKAGE_LOADING) && g_now < g_due[i].until) continue;
        if (a == HF_PACKAGE_RESIDENT && b == HF_PACKAGE_RESIDENT) KbSpawnEntity(g_kind[k].res, g_due[i].at, g_kind[k].what);
        else Log("%s cannot come: packages %d %d", g_kind[k].what, a, b);
        g_due[i--] = g_due[--g_ndue];
    }
}
/* the gun each is given: the first 8 bytes of her own inventory record */
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    g_armed = 1;
    for (int k = 0; k < KINDS; k++)
    {
        uint32_t n = 0, m = 0;
        uintptr_t r = hf->component_record("InventoryComponentData", g_kind[k].res, &n), his = hf->component_record("InventoryComponentData", TROOPER, &m);
        if (!r || n != 144 || r == his || hf->write(r, &g_kind[k].gunRes, 8)) { g_armed = 0; Log("%s has no inventory of her own (%u bytes): they stay away", g_kind[k].what, n); }
    }
    if (g_armed) Log("armed: the Defender and the MG-43, in their skins");
}

/* ---- events ---- */
/* Test keys, in a mission: Ctrl+Alt+J an SMG girl 10 m ahead, Ctrl+Alt+K an HMG one, Ctrl+Alt+L takes them all away */
static void Keys(void)
{
    static int was[3];
    static const int kKey[3] = {'J', 'K', 'L'};
    int mods = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
    for (int i = 0; i < 3; i++)
    {
        int down = mods && (GetAsyncKeyState(kKey[i]) & 0x8000);
        if (down && !was[i])
        {
            float p[3], aim[3];
            if (i == 2) Log("%d taken away", hina_troops_clear());
            else if (!PlayerPose(p, aim)) Log("the Helldiver is not readable yet: fire a shot first");
            else
            {
                float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
                if (n > 0.01f) { p[0] += aim[0] / n * 10; p[1] += aim[1] / n * 10; }
                p[2] += 0.5f;
                hina_troops_spawn(i, p);
            }
        }
        was[i] = down;
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    uint8_t running = 0;
    int was = g_inMission;
    (void)mod; (void)user;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { if (was) { memset(g_troop, 0, sizeof g_troop); g_ndue = 0; } return; }
    Keys();
    DueFrame();
    TroopsFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    (void)mod; (void)event; (void)user;
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("OFF: not build " BUILD); return; }
    game = g;
    exe = x;
    KbOffInstall();
    KbSpawnInstall();
    if (hf->code_matches(game + 0x8D61C0, "41 56 48 83 ec 20 3b 15 ?? ?? ?? ?? 45 8b f0 4c 8b 15 e2 0a a5 02")) g_setMask = (SetMaskFn)(game + 0x8D61C0);
    if (hf->code_matches(game + 0x886070, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 56 41 57 44 8b 05 ?? ?? ?? ?? 45 33 d2 48 8b 1d af 04 aa 02")) g_syncPerceiver = (SyncFn)(game + 0x886070);
    Log("ready: sides %s, their lengths %s", g_setMask ? "on" : "OFF", kb_offCopyReady ? "on" : "OFF");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, rpc_send) || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hina Troops " VERSION);
    uint64_t none = api->resource_hash("yui/hina-troops/none");
    g_gunSet[0] = (HfSet){HF_FIELD(WeaponCustomization, magazine_unit), HF_U64(none)};
    g_gunSet[1] = (HfSet){HF_FIELD(WeaponCustomization, muzzle_unit), HF_U64(none)};
    g_gunSet[2] = (HfSet){HF_FIELD(WeaponCustomization, optics_unit), HF_U64(none)};
    for (int k = 0; k < KINDS; k++)
    {
        g_kind[k].gunRes = api->register_entity(mod, &g_kind[k].gun);
        g_kind[k].res = g_kind[k].gunRes ? api->register_entity(mod, &g_kind[k].girl) : 0;
        if (!g_kind[k].res) Log("%s was refused (her gun: %016llx)", g_kind[k].what, (unsigned long long)g_kind[k].gunRes);
    }
    if (!g_kind[SMG].res || !g_kind[HMG].res) return 0;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL) || !api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) ||
        !api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
