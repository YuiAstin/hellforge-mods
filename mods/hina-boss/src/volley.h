/* Her gun: one description of a volley, played by every machine (net.h). The same seed gives every copy the same spread. */
enum { V_SWEEP, V_BURST, V_ISH, V_SURE };
typedef struct { uint8_t shape, each; uint16_t volleys, passes, delay; float width, gap, buff; uint32_t seed, target; } Volley;   /* delay: ms; target: a network id */
static struct { Volley v; int left, n; double next, hurtsUntil, headUntil; float at[3]; uint32_t rng, target; unsigned fired, refused, lost; } g_volley;
static uint32_t g_round, g_roundHurt;
static int g_roundRow, g_roundIn;
static void RoundInit(const HfApi* api, HfMod* mod)
{
    HfDamage hurt = {sizeof hurt};
    hurt.base = HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_RIGHT_GUN_AND_1_OTHER;   /* the MG-43's, as her playable kit's */
    hurt.name = "yui/hina-boss/gun_damage";
    g_roundHurt = api->add_damage(mod, &hurt);
    HfProjectile p = {sizeof p};
    p.base = HF_PROJECTILE_MG43_MACHINE_GUN;
    p.name = "yui/hina-boss/gun_round";
    p.damage = g_roundHurt;
    g_round = api->add_projectile(mod, &p);
}
static void RoundRows(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_roundHurt ? (HfDamageInfo*)hf->damage_row(g_roundHurt) : NULL;
    HfProjectileSettings* r = g_round ? (HfProjectileSettings*)hf->projectile_row(g_round) : NULL;
    if (d)
    {
        d->standard_damage = c_damage;
        d->durable_damage = c_durable;
        for (int a = 0; a < 4; a++) d->armor_penetration[a] = (uint32_t)c_ap;
    }
    if (r) { r->velocity = c_speed; r->drag = r->gravity = 0; }
    g_roundRow = d && r;
    if (!g_roundRow) Log("her gun's round was NOT found: she cannot fire");
}
static void RoundFrame(void)
{
    if (!g_roundIn && g_roundRow && g_boss.entity && KbLoadFor(HF_ENTITY_MG43_MACHINE_GUN) == HF_PACKAGE_RESIDENT) g_roundIn = 1;
}
static int RoundFire(const float at[3], const float dir[3])
{
    uintptr_t shots = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    HfFn_FireProjectile fire = hf_fn_FireProjectile(self);
    float n = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!g_roundIn || !fire || !shots || !(n > 1e-4f) || !ReadAt(shots + 0x28, &running, 1) || running != 1) { g_volley.refused++; return 0; }
    float d[3] = {dir[0] / n, dir[1] / n, dir[2] / n};
    fire((void*)shots, g_round, at, d, g_boss.entity, 0, 0);
    g_volley.fired++;
    return 1;
}
#include "gun.h"
static float Roll(void) { g_volley.rng = g_volley.rng * 1664525u + 1013904223u; return (float)(g_volley.rng >> 8) / 16777216.0f; }
static void VolleyPlay(const Volley* v, uint32_t target)
{
    g_volley.v = *v;
    g_volley.left = v->volleys;
    g_volley.n = 0;
    g_volley.next = g_now + v->delay / 1000.0;
    g_volley.rng = v->seed;
    g_volley.target = target;
    g_volley.lost = 0;
}
/* the host: a volley here and on every other machine */
static int VolleyStart(int shape, int volleys, float width, int passes, float gap)
{
    if (g_volley.left > 0) return 0;
    Volley v = {(uint8_t)shape, shape == V_ISH ? 6 : 1, (uint16_t)volleys, (uint16_t)passes, 400, width, gap, g_now < g_fight.llUntil ? c_llBuff : 0,
                (uint32_t)rand() * 32768u + (uint32_t)rand(), NetOf(g_target)};
    VolleyPlay(&v, g_target);
    Tell(HF_TO_ALL, M_VOLLEY, &v, sizeof v);
    return 1;
}
/* degrees off the line to the target: right and up */
static void VolleyDir(const Volley* p, int n, int k, const float from[3], const float to[3], float out[3])
{
    float f[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, flat = sqrtf(f[0] * f[0] + f[1] * f[1]), x = 0, y = 0;
    if (flat < 0.1f) { f[0] = 0; f[1] = 0.1f; flat = 0.1f; }
    if (p->shape == V_SWEEP)
    {
        float w = fmodf((p->volleys > 1 ? (float)n / (float)(p->volleys - 1) : 0) * p->passes, 2);
        x = p->width * ((w > 1 ? 2 - w : w) - 0.5f);
    }
    else if (p->shape == V_ISH) { x = p->width * (((float)(k / 2) + Roll()) * 2 / 3 - 1); y = (Roll() - 0.5f) * 3; }   /* 2 rounds in each third of the fan */
    else if (p->shape == V_BURST) { x = (Roll() * 2 - 1) * p->width; y = (Roll() * 2 - 1) * p->width; }
    float yaw = -x * 0.01745329f, pitch = atan2f(f[2], flat) + y * 0.01745329f, c = cosf(yaw), s = sinf(yaw);
    out[0] = (f[0] * c - f[1] * s) / flat * cosf(pitch);
    out[1] = (f[0] * s + f[1] * c) / flat * cosf(pitch);
    out[2] = sinf(pitch);
}
static void VolleyFrame(void)
{
    const Volley* p = &g_volley.v;
    for (int turn = 0; turn < 4 && g_volley.left > 0 && g_now >= g_volley.next; turn++)
    {
        float from[3], to[3];
        if (!PosOf(g_boss.entity, from) || !AimAt(g_volley.target, to)) { g_volley.left = 0; return; }
        g_volley.next += p->gap;
        g_volley.hurtsUntil = g_now + 0.6;
        from[2] += 1.0f;   /* her hands: she stands 1.42 m */
        to[2] += 1.0f;
        if (p->shape == V_SWEEP && g_volley.n) memcpy(to, g_volley.at, sizeof to);
        else if (p->shape == V_ISH && g_volley.n)
        {
            /* her aim follows slower than a Helldiver runs */
            float off[3] = {to[0] - g_volley.at[0], to[1] - g_volley.at[1], to[2] - g_volley.at[2]}, n = sqrtf(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]), most = c_ishFollow * p->gap;
            for (int i = 0; i < 3; i++) to[i] = g_volley.at[i] += n > most ? off[i] / n * most : off[i];
        }
        else if (p->shape == V_SURE && g_volley.n && LyingDown(g_volley.target)) { memcpy(to, g_volley.at, sizeof to); g_volley.lost++; }   /* lying down shakes her off */
        else memcpy(g_volley.at, to, sizeof to);
        int held = GunFrom(to, from);
        for (int k = 0; k < p->each; k++)
        {
            float v[3];
            VolleyDir(p, g_volley.n, k, from, to, v);
            float ahead = held ? 0 : 0.6f, at[3] = {from[0] + ahead * v[0], from[1] + ahead * v[1], from[2] + ahead * v[2]};
            if (!RoundFire(at, v) || k) continue;   /* one flash a volley */
            float aim[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
            GunFired(at, p->shape == V_ISH ? aim : v);   /* the fan leaves a gun held at its middle */
        }
        g_volley.n++;
        g_volley.left--;
    }
}
/* one round at a thrown Helldiver's head */
static void HeadShot(uint32_t target)
{
    float p[3], head[3];
    if (!PosOf(g_boss.entity, p) || !UnitNode(UnitOf(target), NODE_HEAD, head)) return;
    float hand[3] = {p[0], p[1], p[2] + 1}, way[3] = {head[0] - hand[0], head[1] - hand[1], head[2] - hand[2]}, n = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    for (int i = 0; i < 3 && n > 0.1f; i++) hand[i] += 0.6f * way[i] / n;
    g_volley.headUntil = g_now + 0.3;
    if (RoundFire(hand, way)) GunFired(hand, way);
}
/* a Helldiver's full health, with what the kits do to it (125 when it cannot be read) */
static float FullHealth(void)
{
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    return hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 1e6 ? (float)v.now.number : 125;
}
/* what a round of hers takes: a share of a Helldiver's full health for Ishbosheth and the shots at the head */
static float RoundHurts(uint32_t target, float amount)
{
    if (amount <= 0) return amount;
    if (g_now <= g_volley.headUntil && AvatarEntity(target)) return ceilf(fmaxf(FullHealth() * c_skyHealth / 100, c_skyLeast));
    if (g_now > g_volley.hurtsUntil) return amount;
    if (g_volley.v.shape == V_ISH) return AvatarEntity(target) ? ceilf(FullHealth() * c_ishHealth / 100) : (float)c_ishDamage;
    return amount * (1 + g_volley.v.buff);
}
