/* EMS Mortar Test (yui.ems-test): research for Veterancy System's A/M-23 EMS Mortar Sentry. Not for release.
 *
 * Charged Ground (level 2): every EMS mortar shell that lands (HF_ON_EXPLOSION, explosion row 150; anyone's) charges a
 * circle of `radius` m for `field_seconds`. Every `arc_every` s each enemy inside takes one arc, made as Leva makes hers
 * (arc_mode 1): a carrier bullet (a Liberator copy whose own hit deals nothing) fired down from 3 m onto the enemy,
 * bursting as the GL-52 De-Escalator's shell does (its impact explosion; the vanilla GL-52 arc). At most `arc_rate`
 * arcs a second in all.
 * Heavy Stun (level 3): an enemy caught in a circle gets `stun_status` (39: Stun Large, 5 s) by apply_status, put on
 * again every `reapply` s for `stun_seconds` (refreshed while it stays in a circle). Statuses go only to the enemies
 * picked, never to a Helldiver.
 * Guard: Leva's own-arc guard for this machine's Helldiver: hooks on the game's hit calculation, explosion dispatch and
 * emission (game.dll+0x129DC30 / 0x129D180 / 0x129DD30, pinned) clear a hit on it from an explosion set off within 14 m
 * of an arc point in the last 1.2 s; and HF_ON_DAMAGE_PRE cancels electric damage on it near one. Teammates' Helldivers
 * are hit on their own machines and are not guarded by this.
 * Enemies: entities spawned whose kind runs a behaviour and is no turret or Helldiver (as Faelynn and Veterancy's
 * Last Stand), positions from the game's entity descriptors and scene graph (Helldiver Survival Rework's research,
 * MIT), build 25480438 only.
 * The log tells each circle, each arc tick, each stun, and every hit on your Helldiver near a circle (cancelled or not). */
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"

#define VERSION "0.1.1"
#define EMS_BLAST 150u
#define EMS_SHELL 154u      /* the EMS mortar shell */
#define GL52_SHELL 222u

static const HfApi* g_hf;
static HfMod* g_mod;
static int s_level = 3, s_status = 39, s_guard = 1;
static float s_radius = 6, s_fieldSeconds = 6, s_arcEvery = 1, s_arcRate = 10, s_stunSeconds = 8, s_reapply = 4.5f;

static double g_now;
static int g_inMission;
static atomic_uint g_avatar;
static uint32_t g_shellCopy, g_bolt, g_boltDamage, g_burst;
static uint32_t g_emsBlasts[4] = { EMS_BLAST };
static int g_nEmsBlasts = 1;
static int IsEmsBlast(uint32_t t) { for (int i = 0; i < g_nEmsBlasts; i++) if (g_emsBlasts[i] == t) return 1; return 0; }
static void AddEmsBlast(uint32_t t) { if (t && !IsEmsBlast(t) && g_nEmsBlasts < 4) g_emsBlasts[g_nEmsBlasts++] = t; }
static unsigned g_circles, g_arcs, g_stuns, g_stunRefused, g_cancelled, g_onYou;

/* ---- settings ----------------------------------------------------------------------------------------------------- */
static FILE* OpenUtf8(const char* path, const wchar_t* mode)
{
    wchar_t w[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, MAX_PATH * 2)) return NULL;
    return _wfopen(w, mode);
}
static void LoadSettings(void)
{
    char path[MAX_PATH * 2], line[256];
    snprintf(path, sizeof path, "%s\\ems-test.ini", g_hf->mod_folder(g_mod));
    FILE* f = OpenUtf8(path, L"r");
    if (!f) { g_hf->log(g_mod, "settings: no ems-test.ini, so the built-in ones"); return; }
    g_hf->log(g_mod, "settings: read %s", path);
    while (fgets(line, sizeof line, f))
    {
        char* eq = strchr(line, '=');
        if (line[0] == ';' || !eq) continue;
        *eq = 0;
        for (char* e = eq - 1; e >= line && (*e == ' ' || *e == '\t'); e--) *e = 0;
        double v = strtod(eq + 1, NULL);
        if (!isfinite(v)) continue;
        if (!strcmp(line, "level")) s_level = (int)v;
        else if (!strcmp(line, "radius")) s_radius = (float)(v < 1 ? 1 : v > 30 ? 30 : v);
        else if (!strcmp(line, "field_seconds")) s_fieldSeconds = (float)(v < 0.5 ? 0.5 : v > 60 ? 60 : v);
        else if (!strcmp(line, "arc_every")) s_arcEvery = (float)(v < 0.2 ? 0.2 : v > 10 ? 10 : v);
        else if (!strcmp(line, "arc_rate")) s_arcRate = (float)(v < 1 ? 1 : v > 50 ? 50 : v);
        else if (!strcmp(line, "stun_status")) s_status = (int)v;
        else if (!strcmp(line, "stun_seconds")) s_stunSeconds = (float)(v < 0 ? 0 : v > 60 ? 60 : v);
        else if (!strcmp(line, "reapply")) s_reapply = (float)(v < 0.5 ? 0.5 : v > 30 ? 30 : v);
        else if (!strcmp(line, "guard")) s_guard = v != 0;
    }
    fclose(f);
}

/* ---- memory helpers, the enemies (Helldiver Survival Rework's research, MIT; as Veterancy's Last Stand) ------------ */
static uintptr_t g_game, g_exe;
static int g_readsOk;
static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x800000000000) && n <= UINT64_C(0x800000000000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && g_hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }

#define FOES 512
static uint32_t g_foe[FOES];
static uint64_t g_foeRes[FOES];
static unsigned g_foeNext;
typedef struct Kind { uint64_t res; int foe; } Kind;
static Kind g_kinds[256];
static int FoeKind(uint64_t res)
{
    if (!res) return 0;
    unsigned h = (unsigned)(res ^ (res >> 29)) & 255;
    for (unsigned i = 0; i < 256; i++)
    {
        Kind* k = &g_kinds[(h + i) & 255];
        if (k->res == res) return k->foe;
        if (!k->res)
        {
            uint32_t stride;
            k->res = res;
            k->foe = g_hf->component_record("BehaviorComponentData", res, &stride) != 0 && !g_hf->component_record("TurretComponentData", res, &stride) &&
                     !g_hf->component_record("AvatarComponentData", res, &stride);
            return k->foe;
        }
    }
    return 0;
}
static void AddFoe(uint32_t entity, uint64_t res)
{
    int free_ = -1;
    for (int i = 0; i < FOES; i++)
    {
        if (g_foe[i] == entity) { g_foeRes[i] = res; return; }
        if (!g_foe[i] && free_ < 0) free_ = i;
    }
    unsigned slot = free_ >= 0 ? (unsigned)free_ : g_foeNext++ % FOES;
    g_foe[slot] = entity;
    g_foeRes[slot] = res;
}
static int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* index)
{
    uint8_t h[20], row[8];
    if (!ReadAt(at, h, sizeof h)) return 0;
    uintptr_t entries = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16);
    if (!AddressOk(entries, 8) || !n || n > limit || (n & (n - 1)) || key == empty) return 0;
    for (unsigned i = 0; i < n && i < 128; i++)
    {
        if (!ReadAt(entries + 8u * ((key * mult + i) & (n - 1)), row, 8)) return 0;
        if (Word(row) == key) { *index = Word(row + 4); return *index != UINT32_MAX; }
        if (Word(row) == empty) return 0;
    }
    return 0;
}
static int Descriptor(uint32_t entity, uint8_t out[24])
{
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    uintptr_t root = Pointer(g_game + 0x346BF98);
    uint32_t index;
    if (!root || !Lookup(root + 0xF1AEB0, entity, 1048576, &index) || index >= 262144) return 0;
    return ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity;
}
static int UnitRoot(uint32_t unit, float out[3])
{
    uintptr_t registry = Pointer(g_exe + 0x1A100F0), generations, objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    uint8_t generation;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || count > 0x400000 || slot >= count ||
        !(generations = Pointer(registry + 0xA0)) || !ReadAt(generations + slot, &generation, 1) || generation != (uint8_t)(unit >> 22) ||
        !(objects = Pointer(registry + 0x88)) || !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit ||
        !ReadAt(object + 0x70, &count, 4) || count == 0 || count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    if (!ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}
static int FoePos(int i, float p[3])
{
    uint8_t id[24];
    uint32_t e = g_foe[i];
    if (!e || !Descriptor(e, id) || Quad(id) != g_foeRes[i]) { if (e) g_foe[i] = 0; return 0; }
    return UnitRoot(Word(id + 12), p);
}

/* ---- arc points (for the guard) and the arcs ---------------------------------------------------------------------- */
#define OWN 64
static float g_ownPos[OWN][3];
static _Atomic unsigned long long g_ownMs[OWN];
static unsigned g_ownNext;
static void Own(const float p[3])
{
    unsigned i = g_ownNext++ % OWN;
    memcpy(g_ownPos[i], p, sizeof g_ownPos[i]);
    atomic_store(&g_ownMs[i], GetTickCount64());
}
static int NearOwn(const float p[3], float seconds, float metres)
{
    unsigned long long now = GetTickCount64();
    for (int i = 0; i < OWN; i++)
    {
        unsigned long long at = atomic_load(&g_ownMs[i]);
        if (!at || now - at > (unsigned long long)(seconds * 1000)) continue;
        float dx = p[0] - g_ownPos[i][0], dy = p[1] - g_ownPos[i][1], dz = p[2] - g_ownPos[i][2];
        if (dx * dx + dy * dy + dz * dz <= metres * metres) return 1;
    }
    return 0;
}
typedef struct ArcShot { double at; float p[3]; int tries; } ArcShot;
static ArcShot g_queue[128];
static int g_nqueue;
static double g_nextArcAt;
static void QueueArc(const float p[3])
{
    if (g_nqueue >= (int)(sizeof g_queue / sizeof g_queue[0])) return;
    double at = g_now > g_nextArcAt ? g_now : g_nextArcAt;
    g_nextArcAt = at + 1.0 / s_arcRate;
    ArcShot* a = &g_queue[g_nqueue++];
    a->at = at;
    memcpy(a->p, p, sizeof a->p);
    a->tries = 0;
}
static void RunArcs(void)
{
    static const float down[3] = {0, 0, -1};
    for (int i = 0; i < g_nqueue; )
    {
        ArcShot* a = &g_queue[i];
        if (a->at > g_now) { i++; continue; }
        float from[3] = {a->p[0], a->p[1], a->p[2] + 3.0f};
        Own(a->p);
        int r = g_bolt && g_burst ? g_hf->spawn_projectile(g_mod, g_bolt, from, down) : g_burst ? g_hf->spawn_explosion(g_mod, g_burst, a->p) : 0;
        if (r == HF_ACT_WAITING && ++a->tries < 30) { a->at = g_now + 0.1; i++; continue; }
        if (r && r != HF_ACT_WAITING) g_arcs++;
        else { static unsigned noted; if (noted++ < 5) g_hf->log(g_mod, "an arc was refused (%s)", g_hf->last_log ? g_hf->last_log(g_mod) : "waiting too long"); }
        *a = g_queue[--g_nqueue];
    }
}

/* ---- charged circles, stuns ------------------------------------------------------------------------------------- */
typedef struct Circle { float p[3]; double until, next; } Circle;
static Circle g_circles_[16];
typedef struct Stun { uint32_t entity; uint64_t res; double until, next; } Stun;
static Stun g_held[128];
static void Hold(uint32_t entity, uint64_t res)
{
    int slot = -1;
    for (int i = 0; i < 128; i++)
    {
        if (g_held[i].entity == entity) { slot = i; break; }
        if (slot < 0 && (!g_held[i].entity || g_held[i].until < g_now)) slot = i;
    }
    if (slot < 0) return;
    Stun* s = &g_held[slot];
    if (s->entity != entity) { s->entity = entity; s->res = res; s->next = 0; }
    s->until = g_now + s_stunSeconds;
}
static void RunStuns(void)
{
    for (int i = 0; i < 128; i++)
    {
        Stun* s = &g_held[i];
        if (!s->entity || g_now >= s->until || g_now < s->next) continue;
        int r = g_hf->apply_status(g_mod, s->entity, (uint32_t)s_status, 1000.0f);
        s->next = g_now + s_reapply;
        if (r) { g_stuns++; static unsigned noted; if (noted++ < 12) g_hf->log(g_mod, "stun %d on entity %u (%016llX), held %.1f s more", s_status, s->entity, (unsigned long long)s->res, s->until - g_now); }
        else if (g_stunRefused++ < 5) g_hf->log(g_mod, "stun on entity %u refused (%s)", s->entity, g_hf->last_log ? g_hf->last_log(g_mod) : "");
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!g_inMission || s_level < 2) return;
    for (int c = 0; c < 16; c++)
    {
        Circle* k = &g_circles_[c];
        if (k->until <= g_now || g_now < k->next) continue;
        k->next = g_now + s_arcEvery;
        if (!g_readsOk) continue;
        int found = 0;
        float r2 = s_radius * s_radius;
        for (int i = 0; i < FOES; i++)
        {
            float p[3];
            if (!g_foe[i] || !FoePos(i, p)) continue;
            float dx = p[0] - k->p[0], dy = p[1] - k->p[1], dz = p[2] - k->p[2];
            if (dx * dx + dy * dy + dz * dz > r2) continue;
            /* an enemy in two circles takes one arc a tick: skip it when a newer live circle also holds it */
            int dup = 0;
            for (int o = c + 1; o < 16 && !dup; o++)
            {
                Circle* q = &g_circles_[o];
                if (q->until <= g_now) continue;
                float ex = p[0] - q->p[0], ey = p[1] - q->p[1], ez = p[2] - q->p[2];
                dup = ex * ex + ey * ey + ez * ez <= r2;
            }
            if (dup) continue;
            found++;
            QueueArc(p);
            if (s_level >= 3 && s_stunSeconds > 0) Hold(g_foe[i], g_foeRes[i]);
        }
        static unsigned noted;
        if (found && noted++ < 30) g_hf->log(g_mod, "circle %d at (%.0f, %.0f, %.0f): %d enem%s inside, %.1f s left", c, (double)k->p[0], (double)k->p[1], (double)k->p[2],
            found, found == 1 ? "y" : "ies", k->until - g_now);
    }
    if (g_nqueue) RunArcs();
    if (s_level >= 3) RunStuns();
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    if (!g_inMission) return;
    {   /* which explosions a mission has: the first 40 kinds, to find the EMS shell's if it is not the one read */
        static uint32_t seen[40]; static int nseen;
        int known = 0;
        for (int i = 0; i < nseen; i++) known |= seen[i] == e->type;
        if (!known && nseen < 40) { seen[nseen++] = e->type; g_hf->log(g_mod, "explosion kind %u seen (from entity %u, owner %u)%s", e->type, e->source, e->owner, IsEmsBlast(e->type) ? " - EMS" : ""); }
    }
    if (s_level < 2 || !IsEmsBlast(e->type)) return;
    int slot = 0;
    for (int i = 0; i < 16; i++)
    {
        Circle* k = &g_circles_[i];
        float dx = k->p[0] - e->position[0], dy = k->p[1] - e->position[1], dz = k->p[2] - e->position[2];
        if (k->until > g_now && dx * dx + dy * dy + dz * dz < 4.0f) { slot = i; break; }   /* the same spot: extend */
        if (k->until < g_circles_[slot].until) slot = i;
    }
    Circle* k = &g_circles_[slot];
    int fresh = k->until <= g_now;
    memcpy(k->p, e->position, sizeof k->p);
    k->until = g_now + s_fieldSeconds;
    if (fresh) k->next = g_now + 0.2;   /* the first arcs just after the shell's own stun */
    g_circles++;
    static unsigned noted;
    if (noted++ < 20) g_hf->log(g_mod, "EMS shell at (%.0f, %.0f, %.0f) (from entity %u): circle %d charged for %.0f s, %.0f m", (double)e->position[0],
        (double)e->position[1], (double)e->position[2], e->source, slot, (double)s_fieldSeconds, (double)s_radius);
}

/* ---- guard (Leva's own-arc guard, for this machine's Helldiver) --------------------------------------------------- */
#define HIT_SIZE 0x118u
#define RESULT_SIZE 0x24u
static atomic_int g_hooked;
static _Atomic unsigned g_guardStops;
static void Spare(const void* hit, void* result)
{
    if (!s_guard || !atomic_load(&g_hooked) || !hit || !result) return;
    uint8_t h[HIT_SIZE];
    uint32_t me = atomic_load(&g_avatar);
    if (!me || !ReadAt((uintptr_t)hit, h, sizeof h) || Word(h + 0x20) != me || Word(h) != 4) return;
    float origin[3];
    memcpy(origin, h + 0x40, sizeof origin);
    if (!NearOwn(origin, 1.2f, 14.0f)) return;
    memset(result, 0, RESULT_SIZE);
    atomic_fetch_add(&g_guardStops, 1);
}
typedef uintptr_t (*CalculateFn)(uintptr_t, void*, const void*);
typedef void (*BlastFn)(uintptr_t, void*, const void*);
typedef uintptr_t (*EmitFn)(uintptr_t, void*, const void*, uint32_t);
static CalculateFn original_calculate;
static BlastFn original_blast;
static EmitFn original_emit;
static uintptr_t Calculate(uintptr_t a, void* out, const void* hit) { uintptr_t r = original_calculate(a, out, hit); Spare(hit, out); return r; }
static void Blast(uintptr_t a, void* out, const void* hit) { original_blast(a, out, hit); Spare(hit, out); }
static uintptr_t Emit(uintptr_t a, void* result, const void* hit, uint32_t mode) { Spare(hit, result); return original_emit(a, result, hit, mode); }
static const struct { uint32_t rva; const char* hex; } kPins[] = {
    {0x129DC30u, "48 89 5c 24 08 57 48 83 ec 30 33 c0 0f 57 c0 0f 11 02 49 8b f8 48 8b da 0f 11 42 10 89 42 20 41"},
    {0x129D180u, "48 89 4c 24 08 53 55 56 57 41 55 48 83 ec 60 41 8b 40 20 33 f6 3b 05 85 6a 1e 02 49 8b f8 44 0f"},
    {0x129DD30u, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 81 ec a0 00 00 00 44"},
};
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)(void*)info;
    HfDamageEvent* d = &e->damage;
    uint32_t me = atomic_load(&g_avatar);
    if (!g_inMission || !me || d->target != me || e->cancel) return;
    int electric = d->element == 3 || d->element == 2;
    if (!electric || !NearOwn(d->position, 1.5f, 35.0f)) return;
    g_onYou++;
    if (s_guard) { e->cancel = 1; g_cancelled++; }
    static unsigned noted;
    if (noted++ < 15) g_hf->log(g_mod, "an electric hit on your Helldiver near an arc: kind %u, element %u, %d damage%s", d->kind, d->element, d->amount,
        s_guard ? " (cancelled)" : " (guard off: it landed)");
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0, exeSize = 0;
    g_game = g_hf->module_base("game.dll", &gameSize);
    g_exe = g_hf->module_base("helldivers2.exe", &exeSize);
    const char* build = g_hf->build_id ? g_hf->build_id() : NULL;
    g_readsOk = g_game && g_exe && build && !strcmp(build, "25480438");
    g_hf->log(g_mod, g_readsOk ? "enemy positions readable (build 25480438)" : "enemy positions off: not build 25480438 (no arcs or stuns)");
    if (!g_readsOk || !s_guard) return;
    for (unsigned i = 0; i < sizeof kPins / sizeof kPins[0]; i++)
        if (!g_hf->code_matches(g_game + kPins[i].rva, kPins[i].hex)) { g_hf->log(g_mod, "guard hooks off: game.dll+0x%X is not the reviewed code", kPins[i].rva); return; }
    if (g_hf->hook(g_mod, g_game + 0x129DC30, (void*)Calculate, (void**)&original_calculate) ||
        g_hf->hook(g_mod, g_game + 0x129D180, (void*)Blast, (void**)&original_blast) ||
        g_hf->hook(g_mod, g_game + 0x129DD30, (void*)Emit, (void**)&original_emit))
    { g_hf->log(g_mod, "guard hooks off: a hook could not be placed"); return; }
    atomic_store(&g_hooked, 1);
    g_hf->log(g_mod, "guard ready (hit calculation, explosion dispatch and emission hooked)");
}
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    HfProjectileSettings* shell = g_shellCopy ? (HfProjectileSettings*)g_hf->projectile_row(g_shellCopy) : NULL;
    HfProjectileSettings* bolt = g_bolt ? (HfProjectileSettings*)g_hf->projectile_row(g_bolt) : NULL;
    {   /* the EMS shell's own impact explosion (Veterancy's faster copy keeps it) */
        uint32_t types[1] = { EMS_SHELL };
        for (int i = 0; i < 1; i++)
        {
            HfProjectileSettings* r = (HfProjectileSettings*)g_hf->projectile_row(types[i]);
            if (!r || r->type != types[i]) continue;
            AddEmsBlast(r->impact_explosion);
            AddEmsBlast(r->expiry_explosion);
        }
        g_hf->log(g_mod, "EMS explosions watched: %u %u %u %u", g_emsBlasts[0], g_nEmsBlasts > 1 ? g_emsBlasts[1] : 0, g_nEmsBlasts > 2 ? g_emsBlasts[2] : 0, g_nEmsBlasts > 3 ? g_emsBlasts[3] : 0);
    }
    if (!shell) { g_hf->log(g_mod, "arcs: the GL-52 shell's row cannot be read: no arcs"); return; }
    g_burst = shell->impact_explosion ? shell->impact_explosion : shell->expiry_explosion;
    if (bolt && g_burst) bolt->impact_explosion = g_burst;
    HfDamageInfo* dmg = g_boltDamage ? (HfDamageInfo*)g_hf->damage_row(g_boltDamage) : NULL;
    if (dmg) { dmg->standard_damage = 0; dmg->durable_damage = 0; dmg->demolition = 0; dmg->stagger = 0; dmg->push_force = 0; }
    if (!bolt) g_bolt = 0;
    g_hf->log(g_mod, "arcs: the GL-52 shell bursts as explosion %u; the arc bullet %u carries it (its own hit %s)", g_burst, g_bolt,
        dmg ? "deals nothing" : "keeps the Liberator's damage");
}

/* ---- events ------------------------------------------------------------------------------------------------------- */
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity && info->kind == HF_ON_PLAYER_SPAWN) atomic_store(&g_avatar, p->entity);
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (e->resource && FoeKind(e->resource)) AddFoe(e->entity, e->resource);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    for (int i = 0; i < FOES; i++) if (g_foe[i] == k->victim) g_foe[i] = 0;
    for (int i = 0; i < 128; i++) if (g_held[i].entity == k->victim) g_held[i].entity = 0;
}
static void OnMission(HfMod* mod, const HfEventInfo* info, void* user)
{
    if (!(g_inMission = info->kind == HF_ON_MISSION_START))
    {
        g_hf->log(g_mod, "mission end: %u EMS circles, %u arcs, %u stuns (%u refused); on your Helldiver: %u electric hits near an arc (%u cancelled), %u hits cleared by the guard",
            g_circles, g_arcs, g_stuns, g_stunRefused, g_onYou, g_cancelled, (unsigned)atomic_load(&g_guardStops));
        return;
    }
    memset(g_circles_, 0, sizeof g_circles_);
    memset(g_held, 0, sizeof g_held);
    memset(g_foe, 0, sizeof g_foe);
    g_nqueue = 0;
    g_circles = g_arcs = g_stuns = g_stunRefused = g_onYou = g_cancelled = 0;
    atomic_store(&g_guardStops, 0);
    g_hf->log(g_mod, "mission start: level %d", s_level);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 13 || hf->size < offsetof(HfApi, code_matches) + sizeof hf->code_matches) return 1;
    g_hf = hf;
    g_mod = mod;
    LoadSettings();
    HfProjectile shell = {sizeof shell}, bolt = {sizeof bolt};
    shell.base = GL52_SHELL;   /* only read, for its burst */
    shell.name = "yui/ems_test/gl52_shell_copy";
    bolt.base = HF_PROJECTILE_AR23_LIBERATOR;
    bolt.name = "yui/ems_test/arc_bullet";
    HfDamage nothing = {sizeof nothing};
    nothing.base = 108;
    nothing.name = "yui/ems_test/arc_bullet_damage";
    nothing.scale = 1;
    g_boltDamage = hf->add_damage(mod, &nothing);
    bolt.damage = g_boltDamage;
    g_shellCopy = hf->add_projectile(mod, &shell);
    g_bolt = hf->add_projectile(mod, &bolt);
    if (!g_shellCopy || !g_bolt) hf->log(mod, "arcs: a projectile could not be added (shell %u, bullet %u)", g_shellCopy, g_bolt);
    if (hf->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL)) return 1;
    int ok = hf->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && hf->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             hf->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && hf->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             hf->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && hf->subscribe(mod, HF_ON_MISSION_START, OnMission, NULL, 0) &&
             hf->subscribe(mod, HF_ON_MISSION_END, OnMission, NULL, 0) && hf->on_game_thread(mod, Tick, NULL);
    if (!ok) { hf->log(mod, "EMS Mortar Test: events or the game thread unavailable"); return 1; }
    g_inMission = hf->game_state(mod) == HF_STATE_MISSION;
    hf->log(mod, "EMS Mortar Test %s: level %d; circles %.0f m for %.0f s, an arc every %.1f s (at most %.0f a second); stun %d held %.0f s; guard %s",
        VERSION, s_level, (double)s_radius, (double)s_fieldSeconds, (double)s_arcEvery, (double)s_arcRate, s_status, (double)s_stunSeconds, s_guard ? "on" : "off");
    return 0;
}
