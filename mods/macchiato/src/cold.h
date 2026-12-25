/* Her cold. Frozen: slowed (the flamer's slow), and her hits on it deal frozen_bonus more; more of her cold fills its chill.
 * Frigid: full, it stands almost still (hold.h) and shrugs off every hit but the one that shatters it: an explosion, or
 * her rifle on a weak spot, for shatter_mult times its damage; that thaws it.
 *
 * Co-op: each machine keeps the same list. The one whose player froze or shattered an enemy tells the others (MsgCold); the
 * statuses go through the host (kb_act.h). */
#define COLD 256
#define MSG_COLD 0x3143434Du   /* "MCC1" */
typedef struct { uint32_t net, state; float seconds; } MsgCold;   /* state 0 thawed, 1 Frozen, 2 Frigid */
typedef struct Cold
{
    uint32_t e;
    float chill;
    double frozenUntil, frigidUntil, at;
    /* a shell's direct hit and its blast are one shatter (either order, same owner, 0.25 s), as on Alva */
    int shrug; uint32_t shrugOwner, shatterOwner; double shrugAt, shatterAt;
} Cold;
static Cold g_cold[COLD];
static unsigned g_freezes, g_shatters, g_shrugged;
static Cold* ColdOf(uint32_t e, int make)
{
    Cold* free_ = NULL, *oldest = NULL;
    for (int i = 0; e && i < COLD; i++)
    {
        if (g_cold[i].e == e) return &g_cold[i];
        if (!g_cold[i].e) { if (!free_) free_ = &g_cold[i]; }
        else if (!oldest || g_cold[i].at < oldest->at) oldest = &g_cold[i];
    }
    if (!make || !e) return NULL;
    Cold* c = free_ ? free_ : oldest;
    memset(c, 0, sizeof *c);
    c->e = e;
    return c;
}
static int Frigid(uint32_t e) { Cold* c = ColdOf(e, 0); return c && c->frigidUntil > g_now; }
static int Frozen(uint32_t e) { Cold* c = ColdOf(e, 0); return c && c->frozenUntil > g_now; }
static int FrigidList(uint32_t* out, int max)
{
    int n = 0;
    for (int i = 0; i < COLD && n < max; i++) if (g_cold[i].e && g_cold[i].frigidUntil > g_now) out[n++] = g_cold[i].e;
    return n;
}
static int FoeIndex(uint32_t e) { for (int k = 0; k < FOES; k++) if (e && g_foe[k] == e) return k; return -1; }
static void ColdTell(uint32_t e, uint32_t state, float seconds)
{
    if (!KbInCoop()) return;
    MsgCold m = {NetOf(e), state, seconds};
    if (m.net) KbSend(HF_TO_ALL, MSG_COLD, &m, sizeof m);
}
static void ColdSet(uint32_t e, uint32_t state, float seconds)
{
    Cold* c = ColdOf(e, state != 0);
    if (!c) return;
    c->at = g_now;
    if (state == 1) c->frozenUntil = g_now + seconds;
    else if (state == 2) { c->frigidUntil = g_now + seconds; c->chill = 0; c->shrug = 0; }
    else c->frigidUntil = c->frozenUntil = 0, c->chill = 0;
}
static void ColdMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgCold m;
    (void)peer; (void)caster; (void)bytes;
    memcpy(&m, payload, sizeof m);
    uint32_t e = EntityOfNet(m.net);
    if (!e || FoeIndex(e) < 0 || m.state > 2 || !isfinite(m.seconds) || m.seconds < 0 || m.seconds > 60) return;
    ColdSet(e, m.state, m.seconds);
}
/* ---- the game thread: chilling -------------------------------------------------------------------------------- */
static void Status(uint32_t e, uint32_t status, float buildup, const char* what)
{
    if (buildup > 0 && hf->apply_status) Act(what, KbStatus(e, status, buildup > 1000 ? 1000 : buildup));
}
static void MakeFrigid(uint32_t e, const char* why)
{
    int32_t hp;
    if (FoeIndex(e) < 0 || Frigid(e) || !HealthOf(e, &hp, NULL) || hp <= 0) return;
    ColdSet(e, 2, s_frigidSeconds);
    ColdTell(e, 2, s_frigidSeconds);
    Status(e, HF_STATUS_STUN_LARGE, s_stunBuildup, "Frigid (stun)");
    g_freezes++;
    static unsigned told;
    if (told++ < 20) Log("Frigid: entity %u for %.1f s (%s)", e, (double)s_frigidSeconds, why);
}
/* cold on an enemy: Frozen (again), and amount of 100 toward Frigid when it already was */
static void Chill(uint32_t e, float amount, const char* why)
{
    int32_t hp;
    if (FoeIndex(e) < 0 || Frigid(e) || !HealthOf(e, &hp, NULL) || hp <= 0) return;
    int was = Frozen(e);
    Cold* c = ColdOf(e, 1);
    if (!was) c->chill = 0;
    else if ((c->chill += amount) >= 100) { MakeFrigid(e, why); return; }
    ColdSet(e, 1, s_frozenSeconds);
    if (!was) ColdTell(e, 1, s_frozenSeconds);
    Status(e, HF_STATUS_FLAMER_SLOWED, s_slowBuildup, "Frozen (slow)");
    static unsigned told;
    if (!was && told++ < 20) Log("Frozen: entity %u (%s)", e, why);
}
/* from the damage event's thread: done on the game thread */
enum { DO_CHILL, DO_FRIGID, DO_THAW, DO_ANSWER };
#define DOS 128
static struct { uint32_t e; int what; float amount; const char* why; } g_do[DOS];
static atomic_uint g_doIn;
static unsigned g_doOut;
static void Later(uint32_t e, int what, float amount, const char* why)
{
    unsigned i = atomic_load(&g_doIn);
    if (!e || i - g_doOut >= DOS) return;
    g_do[i % DOS].e = e; g_do[i % DOS].what = what; g_do[i % DOS].amount = amount; g_do[i % DOS].why = why;
    atomic_store(&g_doIn, i + 1);
}
/* ---- the damage event: Frigid enemies and the shatter ---------------------------------------------------------- */
#define SHATTER_RING 32
static float g_shRing[SHATTER_RING][5];   /* the HUD's numbers: x, y, z, damage, sequence */
static volatile unsigned g_shSeq;
static void ShatterNumber(const HfDamageEvent* d, const char* what)
{
    unsigned q = g_shSeq + 1;
    float* r = g_shRing[q % SHATTER_RING];
    memcpy(r, d->position, 12);
    r[3] = (float)d->amount; r[4] = (float)q;
    g_shSeq = q;
    g_shatters++;
    static unsigned told;
    if (told++ < 20) Log("SHATTER: entity %u by %s: %d damage", d->target, what, d->amount);
}
/* What the cold makes of a hit: 0 nothing, 1 shrugged off (cancelled), 2 it shattered (its damage raised) */
static int ColdHit(HfDamagePreEvent* e, HfDamageEvent* d, int weak)
{
    Cold* c = d->amount > 0 ? ColdOf(d->target, 0) : NULL;
    if (!c) return 0;
    if (c->frigidUntil > g_now)
    {
        if (d->kind == 4 || weak)
        {
            if (d->kind == 4 && c->shrug > 0 && g_now - c->shrugAt <= 0.25 && c->shrugOwner == d->owner) d->amount += c->shrug;
            ScaleDamage(d, s_shatterMult);
            c->shatterAt = g_now;
            c->shatterOwner = d->owner;
            c->shrug = 0;
            ColdSet(d->target, 0, 0);
            Later(d->target, DO_THAW, 0, NULL);
            return 2;
        }
        if (g_now - c->shrugAt > 0.25 || c->shrugOwner != d->owner) c->shrug = 0;
        c->shrug += d->amount;
        c->shrugAt = g_now;
        c->shrugOwner = d->owner;
        e->cancel = 1;
        g_shrugged++;
        return 1;
    }
    if (c->shatterAt > 0 && g_now - c->shatterAt <= 0.25 && d->owner == c->shatterOwner && d->kind != 4 && !weak)
    {
        /* the direct hit of the shell that just shattered it (its blast came first) */
        c->shatterAt = 0;
        ScaleDamage(d, s_shatterMult);
        return 2;
    }
    return 0;
}
