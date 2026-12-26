/* Shining's own stratagems (0.7.0; Yui: "player can pick 4 stratagems the companion uses just like a normal player, and
 * it can call resupply or reinforcement too"). Included by shining.c.
 *
 * How she calls one: the game's own beacon activation with no beacon thrown (ActivateStratagemBeacon with element -1,
 * as the game does for the extraction beacon; game.dll+0x6A6600 in Yui's private code dump, offsets only). The Eagles
 * (delivery kind 0) read the thrown beacon itself and crash without one, so they are not offered.
 * What a stratagem needs loaded: the package in its settings row (+0xA8) and its payload entities' packages; a player's
 * own picks are loaded by the game at the mission's start, hers are asked for here (0.6.1: an unloaded sentry was a
 * purple question mark, the Orbital Laser had no beam).
 *
 * Her loadout: 4 picks, chosen on her screen (F6 by default; shining.ini menu_key), kept in
 * %LOCALAPPDATA%\HellForgeMods\shining-loadout.txt. The host's (or the solo player's) picks are the ones used.
 *   offensive (orbital strikes and barrages)  at the thickest group of enemies near the squad, clear of every Helldiver
 *   defensive (sentries, mines, emplacements) put down beside her (mines and arc towers further out) when enemies close in
 *   supply (support weapons, backpacks)       dropped beside the Helldiver she follows when she arrives, and again after
 *                                             a Helldiver is reinforced
 * and, like every player, Resupply and Reinforce: a Resupply after a Helldiver comes back and in a calm moment every
 * resupply_every s; a Reinforce when a Helldiver has been down for reinforce_after s and nobody else has called one.
 * Each has the game's own cooldown and uses per mission. */
#include "stratagem_names.h"
#define NSTRAT ((int)(sizeof kStrats / sizeof kStrats[0]))
#define SLOTS 4
#define SLOT_RESUPPLY 4
#define SLOT_REINFORCE 5
enum { G_OFF, G_DEF, G_SUP, G_NONE };
#define ROWS 0x37CB600u   /* game.dll: each stratagem type's settings row (HfStratagemSettings) */

static uint8_t g_stGroup[NSTRAT];
static volatile uint8_t g_stBlocked[NSTRAT];   /* found this session: HellForge cannot load it */
static atomic_int g_stKnown;
static atomic_int g_pick[SLOTS];
static atomic_int g_optResupply = 1, g_optReinforce = 1, g_loadoutDirty;
static atomic_int g_slotWait[SLOTS + 2];   /* seconds until ready, for the screen: -1 no such slot, -2 loading, -3 used up, -4 cannot be loaded */
static char g_loadoutFile[MAX_PATH];

typedef struct Slot { int type, group, out, uses, loaded, want, barrage, blocked; double readyAt, loadSince; float cooldown; } Slot;
static Slot g_slot[SLOTS + 2];
static unsigned g_calls;
static double g_offLock, g_defLock, g_supLock, g_lastResupply, g_stratAt;
static atomic_ullong g_downPeer[8];
static double g_downAt[8];
static atomic_int g_cameBack;   /* a Helldiver landed (dropped in or reinforced) since the supply slots last looked */

static uintptr_t StratRow(uint32_t type) { return type && type < 1200 ? Pointer(game + ROWS + (uintptr_t)type * 8) : 0; }
static const char* StratName(int type)
{
    if (type == HF_STRATAGEM_RESUPPLY) return "Resupply";
    if (type == HF_STRATAGEM_REINFORCEMENT_BEACON) return "Reinforce";
    for (int i = 0; i < NSTRAT; i++) if (kStrats[i].type == type) return kStrats[i].name;
    return "?";
}
static int StratIndex(int type) { for (int i = 0; i < NSTRAT; i++) if (kStrats[i].type == type) return i; return -1; }

/* Which of the game's stratagems she can use, from their settings rows (game thread, once the rows are there). */
static void StratLearn(void)
{
    int n[4] = {0, 0, 0, 0}, rows = 0;
    for (int i = 0; i < NSTRAT; i++)
    {
        uintptr_t row = StratRow(kStrats[i].type);
        uint32_t delivery = 99, hud = 99;
        g_stGroup[i] = G_NONE;
        if (!row || !ReadAt(row + 0x3C, &delivery, 4) || !ReadAt(row + 0xB8, &hud, 4)) continue;
        rows++;
        if ((delivery == 1 || delivery == 5) && hud == 0) g_stGroup[i] = G_OFF;
        else if (delivery == 2 && hud == 3) g_stGroup[i] = G_DEF;
        else if (delivery == 2 && hud == 2) g_stGroup[i] = G_SUP;
        n[g_stGroup[i]]++;
    }
    if (!rows) return;
    Log("her stratagems: of the game's %d, %d offensive, %d defensive and %d supply ones can be called without a beacon (%d cannot: Eagles, vehicles, mission ones)", rows, n[G_OFF], n[G_DEF], n[G_SUP], n[G_NONE]);
    for (int s = 0; s < SLOTS; s++)
    {
        int at = StratIndex(atomic_load(&g_pick[s]));
        if (atomic_load(&g_pick[s]) && (at < 0 || g_stGroup[at] == G_NONE)) { Log("her loadout: slot %d's stratagem %d cannot be called without a beacon: emptied", s + 1, atomic_load(&g_pick[s])); atomic_store(&g_pick[s], 0); }
    }
    atomic_store(&g_stKnown, 1);
}

static void LoadoutRead(void)
{
    static const int first[SLOTS] = {HF_STRATAGEM_ORBITAL_PRECISION_STRIKE, HF_STRATAGEM_ORBITAL_RAILCANNON_STRIKE, HF_STRATAGEM_AMLS4X_ROCKET_SENTRY, HF_STRATAGEM_AAC8_AUTOCANNON_SENTRY};
    for (int i = 0; i < SLOTS; i++) atomic_store(&g_pick[i], first[i]);
    FILE* f = g_loadoutFile[0] ? fopen(g_loadoutFile, "r") : NULL;
    if (!f) return;
    int p[SLOTS], rs = 1, rf = 1;
    if (fscanf(f, " slots %d %d %d %d resupply %d reinforce %d", &p[0], &p[1], &p[2], &p[3], &rs, &rf) >= 4)
    {
        for (int i = 0; i < SLOTS; i++) atomic_store(&g_pick[i], p[i] > 0 && StratIndex(p[i]) >= 0 ? p[i] : 0);
        atomic_store(&g_optResupply, rs != 0);
        atomic_store(&g_optReinforce, rf != 0);
    }
    fclose(f);
}
static void LoadoutWrite(void)
{
    FILE* f = g_loadoutFile[0] ? fopen(g_loadoutFile, "w") : NULL;
    if (!f) { Log("her loadout could not be saved"); return; }
    fprintf(f, "slots %d %d %d %d\nresupply %d\nreinforce %d\n", atomic_load(&g_pick[0]), atomic_load(&g_pick[1]), atomic_load(&g_pick[2]), atomic_load(&g_pick[3]), atomic_load(&g_optResupply),
            atomic_load(&g_optReinforce));
    fclose(f);
    Log("her loadout: %s, %s, %s, %s; Resupply %s, Reinforce %s (saved)", StratName(atomic_load(&g_pick[0])), StratName(atomic_load(&g_pick[1])), StratName(atomic_load(&g_pick[2])),
        StratName(atomic_load(&g_pick[3])), atomic_load(&g_optResupply) ? "on" : "off", atomic_load(&g_optReinforce) ? "on" : "off");
}

/* A slot's stratagem changed (or the mission is new): its row's numbers, and nothing loaded yet. */
static void SlotSet(int i, int type)
{
    Slot* s = &g_slot[i];
    uintptr_t row = StratRow((uint32_t)type);
    int at = StratIndex(type);
    uint32_t delivery = 0, uses = 0xFFFFFFFFu;
    memset(s, 0, sizeof *s);
    if (!type || !row) return;
    s->type = type;
    s->group = i == SLOT_RESUPPLY ? G_SUP : i == SLOT_REINFORCE ? G_NONE : at >= 0 ? g_stGroup[at] : G_NONE;
    s->out = at >= 0 ? kStrats[at].out : 0;
    s->cooldown = 60;
    ReadAt(row + 0x68, &s->cooldown, 4);
    ReadAt(row + 0x3C, &delivery, 4);
    ReadAt(row + 0x50, &uses, 4);
    if (!(s->cooldown >= 5 && s->cooldown < 3600)) s->cooldown = 60;
    s->barrage = delivery == 5;
    s->uses = i >= SLOTS || uses == 0xFFFFFFFFu || uses > 1000 ? -1 : (int)uses;
    s->readyAt = g_now + 4 + i * 2;
    s->loadSince = g_now;
    Log("slot %d: %s (type %d): delivery %u, cooldown %.0f s, uses %d", i + 1, StratName(type), type, delivery, (double)s->cooldown, s->uses);
    s->want = i != SLOT_RESUPPLY;   /* her equipment comes with her; a Resupply waits for its moment */
}
/* One package of a stratagem: 2 in, 1 coming, 0 cannot be had. HellForge's load_package takes only the packages its own
 * list names, and that list lacks some of the game's loadout packages (0.7.0's runs: gatling_turret and orbital_laser
 * were refused, rocket_turret was taken). A refused one is asked of the game's package system itself (RequestPackages,
 * as Yui's Spawner does for enemies of other factions): on the game thread, once a session, never with the reference
 * map over two thirds full (a full map writes to address 0), and held like HellForge's. Whether it has arrived cannot
 * be asked (CanGetResource answers yes for a package that is not loaded), so it is given 8 s. */
static struct { uint64_t pkg; double at; } g_asked[32];
static int PackageIn(uint64_t pkg)
{
    int free_ = -1;
    for (int i = 0; i < 32; i++)
    {
        if (g_asked[i].pkg == pkg) return g_now - g_asked[i].at >= 8 ? 2 : 1;
        if (!g_asked[i].pkg && free_ < 0) free_ = i;
    }
    int r = hf->load_package(self, pkg);
    if (r) return r == HF_PACKAGE_RESIDENT ? 2 : 1;
    HfFn_RequestPackages request = hf_fn_RequestPackages(self);
    HfPackageSystem* system = hf_global_PackageSystem(self);
    uintptr_t map = 0;
    uint32_t capacity = 0, used = 0;
    if (free_ < 0 || !request || !system || !ReadAt((uintptr_t)system, &map, 8) || !ReadAt((uintptr_t)system + 8, &capacity, 4) || !map || !capacity || capacity > 65536) return 0;
    for (uint32_t i = 0; i < capacity; i++)
    {
        uint64_t key = 0;
        if (!ReadAt(map + (uintptr_t)i * 16, &key, 8)) return 0;
        if (key) used++;
    }
    if (used * 3 > capacity * 2) { Log("package %016llx not asked for: the game's reference map is %u of %u full", (unsigned long long)pkg, used, capacity); return 0; }
    request(system, &pkg, 1);
    g_asked[free_].pkg = pkg;
    g_asked[free_].at = g_now;
    Log("package %016llx: not in HellForge's list, asked of the game's package system (its map %u of %u)", (unsigned long long)pkg, used + 1, capacity);
    return 1;
}
/* Its packages: the row's own and its payload entities'. 1 once all are in. A slot with one that cannot be had is
 * blocked and she does not call it: it would come without
 * its model or effects (0.6.1: a sentry as a purple question mark, the Orbital Laser without its beam). */
static int SlotLoad(Slot* s)
{
    if (s->loaded) return 1;
    if (s->blocked && g_now < s->loadSince) return 0;
    uintptr_t row = StratRow((uint32_t)s->type), list = 0;
    uint64_t pkg = 0, missing = 0;
    uint32_t count = 0;
    int all = 1;
    if (!row) return 0;
    if (ReadAt(row + 0xA8, &pkg, 8) && pkg && pkg != ~0ull)
    {
        int r = PackageIn(pkg);
        if (!r) missing = pkg; else if (r != 2) all = 0;
    }
    list = Pointer(row + 0x98);
    if (list && ReadAt(row + 0xA0, &count, 4) && count <= 8)
        for (uint32_t k = 0; k < count; k++)
        {
            uint64_t res = 0;
            if (!ReadAt(list + k * 8, &res, 8) || !res || !(pkg = KbPackageOf(res))) continue;
            int r = PackageIn(pkg);
            if (!r) missing = pkg; else if (r != 2) all = 0;
        }
    if (missing)
    {
        if (!s->blocked) Log("stratagem %s: its package %016llx cannot be had: she does not call it", StratName(s->type), (unsigned long long)missing);
        int at = StratIndex(s->type);
        if (at >= 0) g_stBlocked[at] = 1;
        s->blocked = 1;
        s->loadSince = g_now + 10;
        return 0;
    }
    if (!all) return 0;
    s->loaded = 1;
    s->blocked = 0;
    Log("stratagem %s: loaded", StratName(s->type));
    return 1;
}
/* The call itself. thrower: a living Helldiver (the game credits and scales it as that player's), or nobody. */
static int StratCall(Slot* s, const float at[3], const char* why)
{
    HfFn_ActivateStratagemBeacon activate = hf_fn_ActivateStratagemBeacon(self);
    uintptr_t list = Pointer(game + 0x3326E68), manager = 0, row = StratRow((uint32_t)s->type);
    uint32_t count = 0, thrower = 0;
    int32_t kind = 0;
    if (!activate || !list || !row || !ReadAt(list + 0x5B98, &count, 4) || count > 4096 || !ReadAt(row + 0x3C, &kind, 4) || kind == 0) return 0;
    for (uint32_t i = 0; i < count && !manager; i++)
    {
        int32_t id = 0;
        if (ReadAt(list + 0x5BA0 + i * 16 + 8, &id, 4) && id == 0x8F) manager = Pointer(list + 0x5BA0 + i * 16);
    }
    if (!manager) return 0;
    uint32_t me = atomic_load(&g_avatar);
    if (me && Alive(me)) thrower = me;
    for (int i = 0; i < 8 && !thrower; i++) if (g_divers[i].hp > 0) thrower = atomic_load(&g_divers[i].e);
    if (!thrower && !ReadAt(game + 0x3483C34, &thrower, 4)) return 0;   /* the game's "no entity" */
    static uint8_t record[0x1000];
    float place[4] = {at[0], at[1], at[2], 0};
    memset(record, 0, sizeof record);
    memcpy(record + 0x610, place, 12);
    activate((void*)manager, -1, thrower, place, record, (uint32_t)s->type, 0xFFFFFFFFu, 0, 0, 0);
    s->readyAt = g_now + s->cooldown;
    if (s->uses > 0) s->uses--;
    g_calls++;
    Log("stratagem: %s at %.0f %.0f %.0f (%s); the next in %.0f s%s", StratName(s->type), (double)at[0], (double)at[1], (double)at[2], why, (double)s->cooldown, s->uses == 0 ? ", her last" : "");
    return 1;
}
static void OnPlayerDown(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i]) == e->peer) return;
    for (int i = 0; i < 8; i++) if (!atomic_load(&g_downPeer[i])) { g_downAt[i] = g_now; atomic_store(&g_downPeer[i], e->peer ? e->peer : 1); return; }
}
static void OnPlayerSpawn(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i]) == (e->peer ? e->peer : 1)) atomic_store(&g_downPeer[i], 0);
    atomic_store(&g_cameBack, 1);
}
/* Where her last pods came down: the next one keeps 6 m from them for 3 minutes (0.7.0's first run put a sentry on the
 * support weapon's pod). */
static struct { float p[3]; double until; } g_spots[8];
static unsigned g_spotNext;
static void SpotKeep(const float at[3]) { memcpy(g_spots[g_spotNext % 8].p, at, 12); g_spots[g_spotNext++ % 8].until = g_now + 180; }
static void StratReset(void)   /* a new mission, or she has just arrived */
{
    for (int i = 0; i < SLOTS + 2; i++) g_slot[i].type = -1;
    g_offLock = g_defLock = g_supLock = 0;
    g_lastResupply = g_now;
    atomic_store(&g_cameBack, 0);
    memset(g_spots, 0, sizeof g_spots);
}
/* A spot `reach` m from `from` towards (or, away < 0, away from) `to`, moved out until it is 6 m clear of every Helldiver
 * and of her: a pod lands on what stands there. */
static void SpotNear(const float from[3], const float to[3], float reach, float out[3])
{
    float dx = to[0] - from[0], dy = to[1] - from[1], n = sqrtf(dx * dx + dy * dy);
    if (n < 0.5f) { dx = 1; dy = 0; n = 1; }
    for (int tries = 0; tries < 6; tries++, reach += 3)
    {
        int clear = 1;
        out[0] = from[0] + dx / n * reach; out[1] = from[1] + dy / n * reach; out[2] = from[2];
        for (int i = 0; i < 8 && clear; i++) if (g_divers[i].hp > 0 && Dist2(out, g_divers[i].pos) < 36) clear = 0;
        for (int i = 0; i < 8 && clear; i++) if (g_now < g_spots[i].until && Dist2(out, g_spots[i].p) < 36) clear = 0;
        if (clear && Dist2(out, g_shePos) >= 16) return;
    }
}
/* Once a second while she is out, on the machine that walks her. lead: the Helldiver she follows (g_divers index), -1 none. */
static void StratFrame(int lead)
{
    if (g_now < g_stratAt) return;
    g_stratAt = g_now + 1;
    if (!atomic_load(&g_stKnown)) { StratLearn(); if (!atomic_load(&g_stKnown)) return; }
    if (atomic_exchange(&g_loadoutDirty, 0)) LoadoutWrite();
    for (int i = 0; i < SLOTS + 2; i++)
    {
        int want = i < SLOTS ? atomic_load(&g_pick[i]) : i == SLOT_RESUPPLY ? (atomic_load(&g_optResupply) ? (int)HF_STRATAGEM_RESUPPLY : 0) : (atomic_load(&g_optReinforce) ? (int)HF_STRATAGEM_REINFORCEMENT_BEACON : 0);
        if (g_slot[i].type != want) SlotSet(i, want);
    }
    static float fp[256][3];
    static int32_t fh[256];
    int nf = 0, near_ = 0, combat = 0;
    float mid[3] = {0, 0, 0};
    const float* leadPos = lead >= 0 ? g_divers[lead].pos : g_shePos;
    for (int i = 0; i < FOES && nf < 256; i++)
    {
        uint32_t e = g_foe[i], life = 1;
        int32_t hp = 0;
        float p[3];
        if (!e) continue;
        if (!HealthOf(e, &hp, &life) || hp <= 0 || life != 0) continue;
        if (!EntityPos(e, p) || Dist2(p, leadPos) > 90.0f * 90.0f) continue;
        memcpy(fp[nf], p, 12);
        fh[nf++] = hp;
        if (Dist2(p, leadPos) < 50.0f * 50.0f) { near_++; mid[0] += p[0]; mid[1] += p[1]; mid[2] += p[2]; }
        if (Dist2(p, leadPos) < 45.0f * 45.0f || Dist2(p, g_shePos) < 45.0f * 45.0f) combat = 1;
    }
    if (near_) { mid[0] /= near_; mid[1] /= near_; mid[2] /= near_; }
    int back = atomic_exchange(&g_cameBack, 0), someoneDown = 0;
    double longest = 0;
    for (int i = 0; i < 8; i++) if (atomic_load(&g_downPeer[i])) { someoneDown = 1; if (g_now - g_downAt[i] > longest) longest = g_now - g_downAt[i]; }
    /* this machine's own Helldiver, seen dead here (a mission the Game Bridge started sent no "player down") */
    static double meDownAt;
    uint32_t me_ = atomic_load(&g_avatar), life_ = 0;
    int32_t hp_ = 0;
    if (me_ && HealthOf(me_, &hp_, &life_) && (hp_ <= 0 || life_ != 0))
    {
        if (!meDownAt) meDownAt = g_now;
        someoneDown = 1;
        if (g_now - meDownAt > longest) longest = g_now - meDownAt;
    }
    else meDownAt = 0;
    if (back) for (int i = 0; i < SLOTS + 2; i++) if (g_slot[i].group == G_SUP) g_slot[i].want = 1;
    if (g_now - g_lastResupply >= s_resupplyEvery && !combat) g_slot[SLOT_RESUPPLY].want = 1;
    for (int i = 0; i < SLOTS + 2; i++)
    {
        Slot* s = &g_slot[i];
        float at[3];
        char why[96];
        if (s->type <= 0) { atomic_store(&g_slotWait[i], -1); continue; }
        if (s->uses == 0) { atomic_store(&g_slotWait[i], -3); continue; }
        if (!SlotLoad(s)) { atomic_store(&g_slotWait[i], s->blocked ? -4 : -2); continue; }
        atomic_store(&g_slotWait[i], g_now >= s->readyAt ? 0 : (int)(s->readyAt - g_now) + 1);
        if (g_now < s->readyAt) continue;
        if (i == SLOT_REINFORCE)
        {
            if (!someoneDown || longest < s_reinforceAfter) continue;
            SpotNear(g_shePos, leadPos, 7, at);
            snprintf(why, sizeof why, "a Helldiver has been down for %.0f s", longest);
            if (StratCall(s, at, why)) s->readyAt = g_now + 20;   /* asked again while someone is still down */
            continue;
        }
        if (s->group == G_OFF)
        {
            float R = s->barrage ? 25 : 12, safe = s->barrage ? 70 : 24, best = 0;
            int bi = -1, bn = 0;
            if (!combat || g_now < g_offLock) continue;
            for (int a = 0; a < nf; a++)
            {
                int n = 0, clear = Dist2(fp[a], g_shePos) >= safe * safe;
                float score = 0;
                for (int d = 0; d < 8 && clear; d++) if (g_divers[d].hp > 0 && Dist2(fp[a], g_divers[d].pos) < safe * safe) clear = 0;
                if (!clear) continue;
                for (int b = 0; b < nf; b++) if (Dist2(fp[a], fp[b]) <= R * R) { n++; score += 1 + (fh[b] > 3000 ? 3000 : fh[b]) / 600.0f; }
                if (score > best) { best = score; bi = a; bn = n; }
            }
            if (bi < 0 || best < 4) continue;
            snprintf(why, sizeof why, "%d enemies there", bn);
            if (StratCall(s, fp[bi], why)) g_offLock = g_now + 8;
            continue;
        }
        if (s->group == G_DEF)
        {
            if (near_ < 3 || g_now < g_defLock) continue;
            SpotNear(g_shePos, mid, s->out ? s->out : 7, at);
            snprintf(why, sizeof why, "%d enemies within 50 m", near_);
            if (StratCall(s, at, why)) { g_defLock = g_now + 5; SpotKeep(at); }
            continue;
        }
        if (s->group == G_SUP)
        {
            float away[3] = {leadPos[0] * 2 - mid[0], leadPos[1] * 2 - mid[1], leadPos[2]};
            /* not while the Helldiver she follows is in the air (0.7.0's run: a Resupply called 900 m up, at a Helldiver still in the pod) */
            if (!s->want || g_now < g_supLock || lead < 0 || fabsf(leadPos[2] - g_shePos[2]) > 12) continue;
            SpotNear(leadPos, near_ ? away : g_shePos, 7, at);
            if (StratCall(s, at, i == SLOT_RESUPPLY ? "a Resupply for the squad" : "equipment for the Helldiver she follows"))
            {
                s->want = 0;
                g_supLock = g_now + 3;
                SpotKeep(at);
                if (i == SLOT_RESUPPLY) g_lastResupply = g_now;
            }
        }
    }
}

/* ---- her screen (the host's render thread: it reads and sets the atomics above, and never calls the game) ---------- */
#define C_PANEL HF_RGBA(14, 16, 26, 238)
#define C_GOLD HF_RGBA(255, 214, 120, 255)
#define C_TEXT HF_RGBA(236, 236, 240, 255)
#define C_DIM HF_RGBA(150, 152, 165, 255)
#define C_ROW HF_RGBA(34, 37, 54, 255)
#define C_HOT HF_RGBA(70, 62, 40, 255)
static int g_screen, g_menuSel;
static float g_menuScroll[3];
static int In(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
static int SlotOf(int type) { for (int s = 0; s < SLOTS; s++) if (atomic_load(&g_pick[s]) == type) return s; return -1; }
static int MenuDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    static const char* const heads[3] = {"OFFENSIVE", "DEFENSIVE", "SUPPLY"};
    static const char* const notes[3] = {"at the thickest group of enemies, clear of the squad", "put down beside her when enemies close in", "dropped beside you when she arrives and after a reinforcement"};
    if (in->closing) { atomic_store(&g_loadoutDirty, 1); return 0; }
    int click = (in->pressed & HF_MOUSE_LEFT) != 0, rclick = (in->pressed & HF_MOUSE_RIGHT) != 0, known = atomic_load(&g_stKnown);
    float x0 = d->width / 2 - 820, x1 = d->width / 2 + 820, y0 = 70, y1 = 1010;
    char line[160];
    d->backdrop(0.55f, 0.4f, 10);
    d->rect(x0, y0, x1, y1, C_PANEL, C_GOLD, 2);
    d->text(x0 + 36, y0 + 44, "SHINING'S STRATAGEMS", 34, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
    d->text(x1 - 36, y0 + 44, "click a slot, then a stratagem; right-click a slot to empty it; Esc closes and saves", 18, HF_FACE_BODY, HF_ALIGN_RIGHT, C_DIM);
    /* her four slots */
    float sw = (x1 - x0 - 72 - 3 * 16) / 4;
    for (int s = 0; s < SLOTS; s++)
    {
        float sx = x0 + 36 + s * (sw + 16), sy = y0 + 84;
        int type = atomic_load(&g_pick[s]), wait = atomic_load(&g_slotWait[s]), hot = In(in, sx, sy, sx + sw, sy + 84);
        if (hot && click) g_menuSel = s;
        if (hot && rclick) atomic_store(&g_pick[s], 0);
        d->rect(sx, sy, sx + sw, sy + 84, hot ? C_HOT : C_ROW, s == g_menuSel ? C_GOLD : HF_RGBA(80, 84, 104, 255), s == g_menuSel ? 3 : 1);
        snprintf(line, sizeof line, "%d", s + 1);
        d->text(sx + 14, sy + 24, line, 20, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        d->clip_push(sx + 8, sy, sx + sw - 8, sy + 84);
        d->text(sx + 40, sy + 26, type ? StratName(type) : "Empty", 22, HF_FACE_TITLE, HF_ALIGN_LEFT, type ? C_TEXT : C_DIM);
        if (type && wait == -2) snprintf(line, sizeof line, "loading");
        else if (type && wait == -3) snprintf(line, sizeof line, "used up this mission");
        else if (type && wait == -4) snprintf(line, sizeof line, "its package cannot be loaded");
        else if (type && wait > 0) snprintf(line, sizeof line, "ready in %d s", wait);
        else if (type && wait == 0) snprintf(line, sizeof line, "ready");
        else line[0] = 0;
        d->text(sx + 40, sy + 60, line, 17, HF_FACE_BODY, HF_ALIGN_LEFT, wait == -4 ? HF_RGBA(255, 120, 90, 255) : C_DIM);
        d->clip_pop();
    }
    /* the three lists */
    float ly0 = y0 + 250, ly1 = y1 - 110, cw = (x1 - x0 - 72 - 2 * 16) / 3, rh = 36;
    for (int g = 0; g < 3; g++)
    {
        float cx = x0 + 36 + g * (cw + 16), y = ly0 - g_menuScroll[g];
        int rows = 0;
        d->text(cx, ly0 - 50, heads[g], 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_GOLD);
        d->text(cx, ly0 - 22, notes[g], 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        d->clip_push(cx, ly0, cx + cw, ly1);
        for (int i = 0; i < NSTRAT; i++)
        {
            if (!known || g_stGroup[i] != g) continue;
            int at = SlotOf(kStrats[i].type), hot = In(in, cx, y, cx + cw, y + rh - 4) && In(in, cx, ly0, cx + cw, ly1);
            if (hot && click)
            {
                if (at >= 0 && at != g_menuSel) atomic_store(&g_pick[at], atomic_load(&g_pick[g_menuSel]));   /* picked already: the two slots swap */
                atomic_store(&g_pick[g_menuSel], kStrats[i].type);
                g_menuSel = (g_menuSel + 1) % SLOTS;
            }
            d->rect(cx, y, cx + cw, y + rh - 4, hot ? C_HOT : C_ROW, at >= 0 ? C_GOLD : 0, at >= 0 ? 2 : 0);
            d->text(cx + 14, y + (rh - 4) / 2, kStrats[i].name, 19, HF_FACE_BODY, HF_ALIGN_LEFT, g_stBlocked[i] ? HF_RGBA(255, 120, 90, 255) : C_TEXT);
            if (g_stBlocked[i] && at < 0) d->text(cx + cw - 14, y + (rh - 4) / 2, "cannot load", 15, HF_FACE_BODY, HF_ALIGN_RIGHT, HF_RGBA(255, 120, 90, 255));
            if (at >= 0) { snprintf(line, sizeof line, "slot %d", at + 1); d->text(cx + cw - 14, y + (rh - 4) / 2, line, 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, C_GOLD); }
            y += rh;
            rows++;
        }
        d->clip_pop();
        float most = rows * rh - (ly1 - ly0);
        if (In(in, cx, ly0, cx + cw, ly1)) g_menuScroll[g] -= in->wheel * rh * 3;
        if (g_menuScroll[g] > most) g_menuScroll[g] = most;
        if (g_menuScroll[g] < 0) g_menuScroll[g] = 0;
        if (most > 0)
        {
            float bar = (ly1 - ly0) * (ly1 - ly0) / (rows * rh), by = ly0 + (ly1 - ly0 - bar) * g_menuScroll[g] / most;
            d->rect(cx + cw + 4, by, cx + cw + 9, by + bar, C_GOLD, 0, 0);
        }
        if (!known && g == 0) d->text(cx, ly0 + 30, "the game's stratagems are not read yet: open this again in a moment", 19, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    }
    /* Resupply and Reinforce */
    static const char* const opts[2] = {"Calls a Resupply (after a Helldiver comes back, and in calm moments)", "Reinforces a Helldiver nobody has called back"};
    for (int o = 0; o < 2; o++)
    {
        atomic_int* v = o ? &g_optReinforce : &g_optResupply;
        float ox = x0 + 36 + o * ((x1 - x0 - 72) / 2), oy = y1 - 78;
        int on = atomic_load(v), hot = In(in, ox, oy, ox + (x1 - x0 - 72) / 2 - 16, oy + 40), wait = atomic_load(&g_slotWait[SLOTS + o]);
        if (hot && click) atomic_store(v, !on);
        d->rect(ox, oy + 6, ox + 28, oy + 34, on ? C_GOLD : C_ROW, C_GOLD, 2);
        d->text(ox + 42, oy + 20, opts[o], 19, HF_FACE_BODY, HF_ALIGN_LEFT, hot ? C_GOLD : C_TEXT);
        if (on && wait > 0) { snprintf(line, sizeof line, "%d s", wait); d->text(ox + (x1 - x0 - 72) / 2 - 30, oy + 20, line, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, C_DIM); }
    }
    d->text(x0 + 36, y1 - 18, "Eagles and vehicles need a thrown beacon and are not offered. In co-op the host's picks are the ones she uses.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    return 1;
}
static void MenuStart(void)
{
    if (hf->size < offsetof(HfApi, add_screen) + sizeof hf->add_screen || !hf->add_screen) { Log("her stratagem screen: this HellForge has no screens over the game; her loadout is the file's"); return; }
    HfScreen screen = {sizeof screen, "Shining's stratagems", (uint32_t)s_menuKey, HF_SCREEN_MODAL, NULL, MenuDraw, NULL, NULL};
    g_screen = hf->add_screen(self, &screen);
    if (g_screen) Log("her stratagem screen: key %u (F%d)", (unsigned)s_menuKey, (int)s_menuKey - VK_F1 + 1);
    else Log("her stratagem screen was refused (the key may be another screen's): her loadout is the file's");
}
