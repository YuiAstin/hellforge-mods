/* Shining (yui.shining): Shining from Arknights as a companion, not a kit. Call her in with her stratagem and she
 * walks with the squad as another body in the fight, and keeps it alive.
 *
 * What she is: a copy of the SEAF trooper (cha_battlefront_seaf) with a health record of her own. The trooper's own AI
 * walks, aims and fires; the mod only tells her where to go and does her medic's work. Until a Shining model pack
 * exists she wears the trooper's body and carries the trooper's rifle (a player's weapon in a trooper's hands breaks
 * its arms; her tags are the trooper's: a Helldiver tag on a trooper crashed another mod on reinforce).
 *
 * Her kit, after the operator's:
 *   Faith                     every `heal_every` s she heals each living Helldiver within `range` m of her by
 *                             `heal` of their full health, and mends one injured limb
 *   Black Fiend's Protection  Helldivers within `range` m of her take `guard` less damage
 *   Auto Protect              a hit that would take a Helldiver in range under `protect_below` of their health raises
 *                             a barrier on them instead: no damage for `protect_time` s, once per `protect_cooldown` s
 *                             for each of them
 *   herself                   `health` health; `repair` of it back each second once `repair_after` s have passed
 *                             without a hit
 * She follows the nearest living Helldiver (a spot 1.5 m beside them, sent every 0.5 s while more than 5 m away), and
 * one more than 40 m behind for 3 s is put 3 m from them. One Shining at a time: called again while she lives, she is
 * brought to the new beacon.
 *
 * Co-op (built in, not played yet): the beacon is told on the thrower's machine; a joined machine sends it to the host
 * and the host spawns her and walks her. Every machine finds her by her entity resource as she spawns, heals its own
 * Helldiver, and applies her protection to the hits it applies itself.
 *
 * For tests without a throw: %LOCALAPPDATA%\HellForgeMods\shining.txt, one line "<number> call" (3 m in front of you)
 * or "<number> remove"; a line is done once, numbers rising. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define BUILD "25480438"
#define VERSION "0.1.0"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"

#define SEAF UINT64_C(0x75F7E96AF7DCD303)
#define MAGIC 0x314E4853u   /* "SHN1" */

/* settings (shining.ini beside the mod, read at game start) */
static float s_range = 15, s_heal = 0.12f, s_healEvery = 2, s_guard = 0.2f, s_protectBelow = 0.35f, s_protectTime = 4, s_protectCooldown = 45;
static float s_repair = 0.015f, s_repairAfter = 6, s_cooldown = 180;
static int s_health = 900, s_limbs = 1;

static uint64_t g_res;          /* her entity resource */
static uint32_t g_type;         /* her stratagem */
static atomic_uint g_she;       /* her entity on this machine (0: not out) */
static int g_mine;              /* this machine walks her (the host, or solo) */
static float g_shePos[3];
static atomic_int g_sheNear;    /* her position is known this frame */
static int32_t g_sheHp, g_sheMax;
static double g_sheHurtAt, g_sheSince;
static unsigned g_sent, g_warps, g_heals, g_mended, g_guarded, g_barriers, g_repairs;
static int g_ready;

/* the Helldivers this machine has seen spawn: where they are and their health, kept each frame for the damage hook */
typedef struct Diver { atomic_uint e; float pos[3]; int32_t hp; int inRange; double barrierUntil, barrierReady; } Diver;
static Diver g_divers[8];
static int32_t g_maxHp;

static uint32_t Role(void)
{
    HfSession s;
    memset(&s, 0, sizeof s);
    hf->session(self, &s);
    return s.role;
}
static int32_t MaxHealth(void)
{
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 100000) g_maxHp = (int32_t)v.now.number;
    return g_maxHp;
}
static int UnitPos(uint32_t e, float p[3]) { uint32_t u = UnitOf(e); return u && UnitNode(u, 0, p); }

/* ---- settings -------------------------------------------------------------------------------------------------- */
static void LoadSettings(void)
{
    char path[MAX_PATH * 2];
    wchar_t wide[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\shining.ini", hf->mod_folder(self));
    FILE* f = MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, (int)(sizeof wide / sizeof wide[0])) ? _wfopen(wide, L"r") : NULL;
    if (!f) { Log("no shining.ini: the defaults"); return; }
    char line[160], key[48];
    float v;
    static const struct { const char* key; float* f; int* i; float lo, hi; } rows[] = {
        {"range", &s_range, 0, 3, 60}, {"heal", &s_heal, 0, 0, 1}, {"heal_every", &s_healEvery, 0, 0.5f, 30}, {"guard", &s_guard, 0, 0, 0.9f},
        {"protect_below", &s_protectBelow, 0, 0, 0.9f}, {"protect_time", &s_protectTime, 0, 0, 30}, {"protect_cooldown", &s_protectCooldown, 0, 1, 600},
        {"repair", &s_repair, 0, 0, 1}, {"repair_after", &s_repairAfter, 0, 0, 120}, {"cooldown", &s_cooldown, 0, 5, 1200},
        {"health", 0, &s_health, 50, 20000}, {"heal_limbs", 0, &s_limbs, 0, 1}};
    while (fgets(line, sizeof line, f))
    {
        if (sscanf(line, " %47[a-z_] = %f", key, &v) != 2) continue;
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
            if (!strcmp(key, rows[i].key))
            {
                v = v < rows[i].lo ? rows[i].lo : v > rows[i].hi ? rows[i].hi : v;
                if (rows[i].f) *rows[i].f = v; else *rows[i].i = (int)v;
            }
    }
    fclose(f);
}

/* ---- her arrival ----------------------------------------------------------------------------------------------- */
static float g_callAt[3];
static int g_call;
static double g_callSince;
static void HostCall(const float at[3], const char* whose)
{
    memcpy(g_callAt, at, 12);
    g_call = 1;
    g_callSince = g_now;
    Log("%s beacon at %.1f %.1f %.1f", whose, (double)at[0], (double)at[1], (double)at[2]);
}
static void CallFrame(void)
{
    if (!g_call) return;
    uint32_t she = atomic_load(&g_she);
    float at[3] = {g_callAt[0], g_callAt[1], g_callAt[2] + 0.5f}, zero[3] = {0, 0, 0};
    if (she && Alive(she))
    {
        g_call = 0;
        if (g_setPosition) { g_setPosition(NULL, she, at); if (g_setVelocity) g_setVelocity(NULL, she, zero); }
        Log("she is out already (entity %u): brought to the beacon", she);
        return;
    }
    if (!g_res) { g_call = 0; return; }
    int r = KbLoadFor(SEAF);
    if (r != HF_PACKAGE_RESIDENT)
    {
        if (!r || g_now - g_callSince > 10) { Log("she cannot come: the trooper's package %s", r ? "did not load in 10 s" : "was refused"); g_call = 0; }
        return;
    }
    g_call = 0;
    uint32_t e = KbSpawnEntity(g_res, at, "Shining");
    if (!e) return;
    atomic_store(&g_she, e);
    g_mine = 1;
    g_sheSince = g_sheHurtAt = g_now;
    g_sheHp = g_sheMax = 0;
    Log("Shining is out: entity %u at %.1f %.1f %.1f", e, (double)at[0], (double)at[1], (double)at[2]);
}
typedef struct CallMsg { uint32_t magic; float at[3]; } CallMsg;
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (!g_ready || !g_type || e->type != g_type) return;
    if (Role() == HF_SESSION_JOINER)
    {
        CallMsg m = {MAGIC, {e->position[0], e->position[1], e->position[2]}};
        Log("her beacon: sent to the host (%s)", hf->send(self, HF_TO_HOST, &m, sizeof m) == 0 ? "ok" : "REFUSED");
    }
    else HostCall(e->position, "your");
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    CallMsg m;
    if (!g_ready || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (m.magic != MAGIC || !isfinite(m.at[0]) || !isfinite(m.at[1]) || !isfinite(m.at[2]) || Role() != HF_SESSION_HOST) return;
    HostCall(m.at, "a joined player's");
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource == AVATAR)
    {
        int at = -1;
        for (int i = 0; i < 8; i++)
        {
            uint32_t e = atomic_load(&g_divers[i].e);
            if (e == s->entity) return;
            if (!e && at < 0) at = i;
        }
        if (at >= 0) { memset(&g_divers[at], 0, sizeof g_divers[at]); atomic_store(&g_divers[at].e, s->entity); }
        return;
    }
    if (!g_res || s->resource != g_res) return;
    if (atomic_load(&g_she) != s->entity) { g_sheSince = g_sheHurtAt = g_now; g_sheHp = g_sheMax = 0; }
    atomic_store(&g_she, s->entity);
    if (s->authority) g_mine = 1;
    Log("Shining spawned here: entity %u, network %u, %s", s->entity, s->network, s->authority ? "this machine walks her" : "another machine walks her");
}
static void Gone(const char* why)
{
    uint32_t she = atomic_load(&g_she);
    if (!she) return;
    Log("Shining (entity %u) %s after %.0f s: sent to you %u times, put back %u; %u heals, %u limbs mended, %u hits softened, %u barriers, %u repairs", she, why, g_now - g_sheSince, g_sent, g_warps,
        g_heals, g_mended, g_guarded, g_barriers, g_repairs);
    atomic_store(&g_she, 0);
    atomic_store(&g_sheNear, 0);
    g_mine = 0;
    g_sent = g_warps = g_heals = g_mended = g_guarded = g_barriers = g_repairs = 0;
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (k->victim && k->victim == atomic_load(&g_she)) Gone("is down");
    for (int i = 0; i < 8; i++) if (atomic_load(&g_divers[i].e) == k->victim) atomic_store(&g_divers[i].e, 0);
}

/* ---- each frame ------------------------------------------------------------------------------------------------ */
/* the Helldivers: where they are, their health, whether she is near; the nearest living one to her (-1: none) */
static int DiversFrame(void)
{
    int best = -1;
    float bestD = 1e30f;
    int known = atomic_load(&g_sheNear);
    for (int i = 0; i < 8; i++)
    {
        Diver* d = &g_divers[i];
        uint32_t e = atomic_load(&d->e), life = 1;
        d->inRange = 0;
        if (!e) continue;
        if (ResOf(e) != AVATAR) { atomic_store(&d->e, 0); continue; }
        if (!HealthOf(e, &d->hp, &life) || d->hp <= 0 || life != 0 || !UnitPos(e, d->pos)) { d->hp = 0; continue; }
        if (!known) continue;
        float d2 = Dist2(d->pos, g_shePos);
        d->inRange = d2 <= s_range * s_range;
        if (d2 < bestD) { bestD = d2; best = i; }
    }
    return best;
}
static void FollowFrame(int lead)
{
    static double next, farSince;
    static float last[3];
    static int lastLead = -1;
    uint32_t she = atomic_load(&g_she);
    if (!g_mine || lead < 0 || g_now < next) return;
    next = g_now + 0.5;
    const float* me = g_divers[lead].pos;
    float dx = me[0] - last[0], dy = me[1] - last[1], m = sqrtf(dx * dx + dy * dy), d2 = Dist2(me, g_shePos), way[2] = {1, 0};
    if (lead == lastLead && m > 0.4f && m < 10) { way[0] = dx / m; way[1] = dy / m; }
    else { float tx = me[0] - g_shePos[0], ty = me[1] - g_shePos[1], t = sqrtf(tx * tx + ty * ty); if (t > 0.1f) { way[0] = tx / t; way[1] = ty / t; } }
    memcpy(last, me, sizeof last);
    lastLead = lead;
    if (d2 > 1600) { if (!farSince) farSince = g_now; } else farSince = 0;
    if (farSince && g_now - farSince > 3 && g_setPosition)
    {
        float d = sqrtf(d2), to[3] = {me[0] + (g_shePos[0] - me[0]) / d * 3, me[1] + (g_shePos[1] - me[1]) / d * 3, me[2] + 0.3f}, zero[3] = {0, 0, 0};
        g_setPosition(NULL, she, to);
        if (g_setVelocity) g_setVelocity(NULL, she, zero);
        farSince = 0;
        g_warps++;
        Log("she was %.0f m behind for 3 s: put 3 m from the Helldiver she follows", (double)d);
        return;
    }
    if (d2 < 25 || !g_setDest || !Walks(she)) return;
    float to[3] = {me[0] + way[0] * 0.5f - way[1] * 1.5f, me[1] + way[1] * 0.5f + way[0] * 1.5f, me[2]};
    g_setDest(NULL, she, to);
    g_sent++;
}
/* her own health: a hit restarts the wait; then `repair` of her full health a second, written to her live record */
static void RepairFrame(void)
{
    static double next;
    uint32_t she = atomic_load(&g_she), life = 1;
    int32_t hp = 0;
    if (!HealthOf(she, &hp, &life)) return;
    if (hp <= 0 || life != 0) { g_sheHp = 0; return; }
    if (hp > g_sheMax) g_sheMax = hp;
    if (hp < g_sheHp) g_sheHurtAt = g_now;
    g_sheHp = hp;
    if (!g_mine || g_now < next) return;
    next = g_now + 1.0;
    if (hp >= g_sheMax || s_repair <= 0 || g_now - g_sheHurtAt < s_repairAfter) return;
    int32_t to = hp + (int32_t)fmaxf(1, s_repair * (float)g_sheMax);
    if (to > g_sheMax) to = g_sheMax;
    uintptr_t rec = HealthRec(she);
    if (!rec || hf->write(rec + 20, &to, 4)) { static unsigned told; if (told++ < 3) Log("her repair: her health record could not be written"); return; }
    g_sheHp = to;
    g_repairs++;
}
/* Faith: this machine's own Helldiver */
static void HealFrame(void)
{
    static double next;
    if (g_now < next) return;
    next = g_now + s_healEvery;
    uint32_t me = atomic_load(&g_avatar), life = 1;
    int32_t hp = 0, max = MaxHealth();
    float pos[3];
    if (!me || max <= 0 || !hf->heal || !HealthOf(me, &hp, &life) || hp <= 0 || life != 0 || !UnitPos(me, pos)) return;
    if (Dist2(pos, g_shePos) > s_range * s_range) return;
    if (hp < max && s_heal > 0)
    {
        float amount = fminf(s_heal * (float)max, (float)(max - hp));   /* never past the maximum: a heal over it crashed the game once */
        if (amount >= 1 && Act("her heal", hf->heal(self, amount)))
        {
            g_heals++;
            static unsigned told;
            if (told++ < 20) Log("Faith: +%.0f (your health %d of %d)", (double)amount, hp, max);
        }
    }
    if (!s_limbs || !hf->heal_limb || !hf->limb_state) return;
    for (uint32_t l = HF_LIMB_HEAD; l <= HF_LIMB_RIGHT_LEG; l++)
    {
        HfLimbState st;
        memset(&st, 0, sizeof st);
        if (!hf->limb_state(self, me, l, &st) || !st.injured) continue;
        if (Act("her limb mend", hf->heal_limb(self, l))) { g_mended++; Log("Faith: an injured limb mended"); }
        break;
    }
}
/* Black Fiend's Protection and Auto Protect: the hits this machine applies to a Helldiver near her (any thread) */
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    HfDamageEvent* d = &e->damage;
    if (!atomic_load(&g_she) || !atomic_load(&g_sheNear) || d->amount <= 0 || e->cancel) return;
    for (int i = 0; i < 8; i++)
    {
        Diver* p = &g_divers[i];
        if (atomic_load(&p->e) != d->target || !d->target) continue;
        if (!p->inRange || p->hp <= 0) return;
        double now = g_now;
        if (now < p->barrierUntil) { e->cancel = 1; return; }
        int32_t max = g_maxHp > 0 ? g_maxHp : 138;
        int32_t softened = (int32_t)lroundf((float)d->amount * (1 - s_guard));
        if (s_protectTime > 0 && now >= p->barrierReady && (float)(p->hp - softened) < s_protectBelow * (float)max)
        {
            p->barrierUntil = now + s_protectTime;
            p->barrierReady = now + s_protectCooldown;
            e->cancel = 1;
            g_barriers++;
            Log("Auto Protect: a %d hit on Helldiver %u at %d health: barrier for %.0f s", d->amount, d->target, p->hp, (double)s_protectTime);
            return;
        }
        if (s_guard > 0 && softened < d->amount) { d->amount = softened < 1 ? 1 : softened; g_guarded++; }
        return;
    }
}

static char g_file[MAX_PATH];
static long long g_fileDone = -1;
static int FileAsk(void)   /* 1 call, 2 remove */
{
    static double at;
    if (!g_file[0] || g_now < at) return 0;
    at = g_now + 0.3;
    FILE* f = fopen(g_file, "rb");
    char word[16] = "";
    long long n = -1;
    if (!f) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    int got = fscanf(f, "%lld %15s", &n, word);
    fclose(f);
    if (got != 2 || n < 0) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    if (g_fileDone < 0) { g_fileDone = n; return 0; }
    if (n <= g_fileDone) return 0;
    g_fileDone = n;
    Log("file: %lld %s", n, word);
    return !strcmp(word, "call") ? 1 : !strcmp(word, "remove") ? 2 : 0;
}
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game || !g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    int ask = FileAsk();
    if (!g_inMission)
    {
        if (atomic_load(&g_she)) Gone("left with the mission");
        for (int i = 0; i < 8; i++) atomic_store(&g_divers[i].e, 0);
        g_call = 0;
        return;
    }
    /* this machine's own Helldiver is on the list even when its spawn was missed */
    uint32_t me = atomic_load(&g_avatar);
    if (me) { HfSpawnEvent s; memset(&s, 0, sizeof s); s.entity = me; s.resource = AVATAR; OnSpawn(mod, &s.info, NULL); }
    if (ask == 1 && Role() != HF_SESSION_JOINER)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            float at[3] = {p[0] + (n > 0.01f ? aim[0] / n : 1) * 3, p[1] + (n > 0.01f ? aim[1] / n : 0) * 3, p[2]};
            HostCall(at, "the test file's");
        }
    }
    uint32_t she = atomic_load(&g_she);
    if (ask == 2 && she && g_mine) { Log("taken away: %s", KbRemoveEntity(she, g_res) ? "yes" : "refused"); Gone("was taken away"); she = 0; }
    CallFrame();
    she = atomic_load(&g_she);
    if (she && (ResOf(she) != g_res || !UnitPos(she, g_shePos))) { Gone("is gone"); she = 0; }
    atomic_store(&g_sheNear, she != 0);
    int lead = DiversFrame();
    if (!she) return;
    RepairFrame();
    if (g_sheHp <= 0 && g_now - g_sheSince > 2) { Gone("is down"); return; }
    FollowFrame(lead);
    HealFrame();
    static double line;
    if (g_now >= line)
    {
        line = g_now + 5;
        Log("she: health %d of %d, %.1f m from the Helldiver she follows; sent %u, put back %u; %u heals, %u hits softened, %u barriers, %u repairs", g_sheHp, g_sheMax,
            lead >= 0 ? sqrt(Dist2(g_divers[lead].pos, g_shePos)) : -1.0, g_sent, g_warps, g_heals, g_guarded, g_barriers, g_repairs);
    }
}
static void HerNumbers(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0;
    uintptr_t h = g_res && hf->component_record ? hf->component_record("HealthComponentData", g_res, &stride) : 0;
    uintptr_t base = hf->component_record ? hf->component_record("HealthComponentData", SEAF, &stride) : 0;
    if (!h || h == base) { Log("her own health record is not there: the trooper's health"); return; }
    int32_t hp = 0, top = s_health;
    ReadAt(h, &hp, 4);
    hf->write(h, &top, 4);
    Log("her health: %d -> %d", hp, top);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    g_ready = 1;
    Log("ready: her stratagem is %u; she heals %.0f%% every %.1f s within %.0f m, guards %.0f%%, barrier under %.0f%% for %.0f s", g_type, (double)s_heal * 100, (double)s_healEvery,
        (double)s_range, (double)s_guard * 100, (double)s_protectBelow * 100, (double)s_protectTime);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Shining " VERSION);
    LoadSettings();
    static const char* const own[] = {"HealthComponentData", NULL};
    HfEntity she = {sizeof she};
    she.base = SEAF;
    she.name = "yui/shining/shining";
    she.own_components = own;
    g_res = api->add_entity(mod, &she);
    if (!g_res) { Log("her entity was refused: nothing to call"); return 1; }
    if (api->on(mod, HF_EVENT_ENTITIES_READY, HerNumbers, NULL)) Log("her health can't be set (no ENTITIES_READY)");
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_ORBITAL_SMOKE_STRIKE;   /* a pickable base: she arrives in its smoke */
    st.name = "yui/shining/call";
    st.title = "Shining";
    st.description = "Calls Shining to the beacon. She follows the squad, fights with a rifle, heals Helldivers near her, softens the hits they take and shields one about to fall. One at a time: called again, she comes to the new beacon.";
    st.code = "RULDR";
    st.cooldown = s_cooldown;
    st.uses = -1;
    st.category = HF_CATEGORY_SUPPLY;
    g_type = api->add_stratagem(mod, &st);
    Log(g_type ? "her stratagem is %u (Right Up Left Down Right)" : "her stratagem was not added (%u): the test file still calls her", g_type);
    char local[MAX_PATH - 64];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (len && len < sizeof local) snprintf(g_file, sizeof g_file, "%s\\HellForgeMods\\shining.txt", local);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) &&
             !hf_on_damage_pre(mod, OnDamagePre, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
