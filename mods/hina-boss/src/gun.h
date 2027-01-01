/* Her gun: her own model's (srgm0215, CC BY 4.0; CREDITS), hung on her right hand and pointed where she shoots, with her
 * arms bent to hold it (arms.h). It turns up to GUN_SWING from the way her hold points it. The model is made at her size:
 * her joints' scale does not reach it. Its rounds, sounds and flash leave its muzzle. */
#include "kitbase/kb_offhand.h"
#include "kitbase/kb_gunfx.h"
#include "arms.h"
#include "swing.h"
#include "run.h"
#include "sound.h"

#define GUN_UNIT "yui/hina-boss/gun"
#define GUN_SWING 85.0f
static const float kGunHold[12] = {0.97972f, -0.18156f, 0.08475f, 0.19333f, 0.96769f, -0.16187f, -0.05262f, 0.17498f, 0.98317f, 0.02531f, -0.00772f, -0.04367f};
static const float kGunMuzzle[3] = {0, 1.148f, 0.115f};   /* from the grip: right, along the barrel, up */
static KbOff g_held;
static KbGunFx g_gunFx;
static struct { int on, shown; float dir[3], ahead[3], held[3], grip[3], joint[9], scale, kick; double aimedAt, heardAt; } g_hold;   /* dir: the way it points; ahead: as her hold has it; held: as it is in her hands, which her dodge turns behind her */

static void GunHide(void)
{
    uint32_t unit = g_held.unit;
    KbOffLoose(&g_held);
    if (g_hold.shown && KbOffLive(unit) && kb_offShow) kb_offShow(unit, 0, 1);
    g_hold.on = g_hold.shown = 0;
}
/* her gun's axes when it points along d: its right, the barrel, its up */
static void GunAxes(const float d[3], float a[9])
{
    float n = sqrtf(d[0] * d[0] + d[1] * d[1]);
    if (n < 1e-3f) n = 1e-3f;
    a[0] = d[1] / n; a[1] = -d[0] / n; a[2] = 0;
    memcpy(a + 3, d, 3 * sizeof *d);
    a[6] = a[1] * d[2]; a[7] = -a[0] * d[2]; a[8] = a[0] * d[1] - a[1] * d[0];
}
/* the muzzle when the gun points along d; 0: no gun in her hands */
static int GunMuzzle(const float d[3], float out[3])
{
    float a[9];
    if (!g_hold.on) return 0;
    GunAxes(d, a);
    for (int k = 0; k < 3; k++)
        out[k] = g_hold.grip[k] + g_hold.scale * (kGunMuzzle[0] * a[k] + kGunMuzzle[1] * a[3 + k] + kGunMuzzle[2] * a[6 + k]);
    return 1;
}
/* no further than GUN_SWING from the way her hold points it */
static void GunLimit(const float ahead[3], float d[3])
{
    float most = cosf(GUN_SWING * 0.01745329f), c = d[0] * ahead[0] + d[1] * ahead[1] + d[2] * ahead[2], side[3], n = 0;
    if (c >= most) return;
    for (int k = 0; k < 3; k++) { side[k] = d[k] - c * ahead[k]; n += side[k] * side[k]; }
    n = sqrtf(n);
    if (n < 1e-3f) { memcpy(d, ahead, 3 * sizeof *d); return; }
    for (int k = 0; k < 3; k++) d[k] = most * ahead[k] + sqrtf(1 - most * most) * side[k] / n;
}
/* Where a round toward `to` starts. 1: the muzzle, once the barrel's line meets `to`. 2: the target is closer than the barrel
 * is long, so along the barrel, from near her hand. 0: no gun. */
static int GunFrom(const float to[3], float out[3])
{
    float d[3];
    float off = Dist2(to, g_hold.grip);
    if (!g_hold.on || off < 0.5f) return 0;
    if (off <= 2.5f * 2.5f)
    {
        for (int k = 0; k < 3; k++) out[k] = g_hold.grip[k] + 0.5f * (to[k] - g_hold.grip[k]) / sqrtf(off);
        return 2;
    }
    memcpy(out, g_hold.grip, 3 * sizeof *out);
    for (int again = 0; again < 3; again++)
    {
        float n = sqrtf(Dist2(to, out));
        for (int k = 0; k < 3; k++) d[k] = (to[k] - out[k]) / n;
        GunMuzzle(d, out);
    }
    return 1;
}
/* the gun points along d from this frame on */
static void GunPoint(const float d[3])
{
    float n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!g_hold.on || n < 1e-4f) return;
    for (int k = 0; k < 3; k++) g_hold.dir[k] = d[k] / n;
    GunLimit(g_hold.ahead, g_hold.dir);
    g_hold.aimedAt = g_now;
}
/* a round of hers left along d: the gun is there at once, kicks, and is heard and seen, at most 20 times a second */
static void GunFired(const float at[3], const float d[3])
{
    if (!g_hold.on) return;
    GunPoint(d);
    int own = SndReady();
    if (own) { SndRound(at, g_volley.left <= 0 ? 2 : g_volley.v.shape == V_ISH ? 0 : g_volley.v.volleys >= 100 ? 1 : 2); g_gunFx.single = g_gunFx.start = 0; }
    if (g_now - g_hold.heardAt < 0.045) return;
    g_hold.heardAt = g_now;
    g_hold.kick = 1;
    KbGunFxShot(&g_gunFx, g_boss.entity, g_held.unit, at, g_hold.dir);
}
static int VolleyFirst(float out[3]);
/* the way she should point it between shots: where her next volley starts, at what she aims at, else as her hold has it */
static float GunWant(float out[3])   /* out; how fast she turns it there */
{
    float to[3];
    int close = 0;
    uint32_t e = g_volley.left > 0 ? g_volley.target : g_target;
    memcpy(out, g_hold.ahead, 3 * sizeof *out);
    if (!VolleyFirst(out))
    {
        int head = AvatarEntity(e) && UnitNode(UnitOf(e), NODE_HEAD, to);   /* a thrown Helldiver's feet stay behind */
        if (!head && !AimAt(e, to)) return 9;
        float n = sqrtf(Dist2(to, g_hold.grip));
        close = head && n < 9;   /* Skybound's reach: the shots to come are at the head */
        to[2] += close ? 0 : head ? -0.5f : 1.0f;
        n = sqrtf(Dist2(to, g_hold.grip));
        if (n < 1) return 9;
        for (int k = 0; k < 3; k++) out[k] = (to[k] - g_hold.grip[k]) / n;
    }
    GunLimit(g_hold.ahead, out);
    return close ? 25 : 9;
}
/* The trooper's headlamp, off: in her smoke it lit the whole screen. Slots 0x178 and 0x180 of a unit's table count its
 * lights and give one by its index (as Unit.light); a light's flag bit 1 is "off". */
static void LampsOff(uint32_t unit)
{
    static uint32_t told;
    static HfFn_LightSetEnabled enable;
    static int looked;
    size_t size = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &size), obj = (uintptr_t)kb_offObj(unit), table = Pointer(obj);
    uintptr_t count = table ? Pointer(table + 0x178) : 0, light = table ? Pointer(table + 0x180) : 0;
    if (!looked++)
    {
        if (x && hf->code_matches(x + 0x50BE10, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 83 61 60 FD 48 8B F9 0F B6 F2 8B C6 83 F0 01 03 C0")) enable = (HfFn_LightSetEnabled)(x + 0x50BE10);
        else Log("her lights stay on (not the reviewed code)");
    }
    if (!enable || count < x || count >= x + size || light < x || light >= x + size) return;
    uint32_t n = ((uint32_t (*)(void*))count)((void*)obj);
    for (uint32_t i = 0; i < n && i < 16; i++)
    {
        void* lamp = ((void* (*)(void*, uint32_t))light)((void*)obj, i);
        uint8_t flags;
        if (lamp && ReadAt((uintptr_t)lamp + 0x60, &flags, 1) && !(flags & 2)) enable(lamp, 0);
    }
    if (told != unit) Log("her lights off: %u", n);
    told = unit;
}
/* The weapon the trooper comes with, which the game hangs on her some time after she comes, out of sight */
static void HideOther(uint32_t unit)
{
    static uint32_t told;
    uint32_t kid[16];
    int at[16], n = kb_offShow ? KbOffKids(unit, kid, at, 16) : 0;
    for (int i = 0; i < n; i++)
    {
        if (kid[i] == g_held.unit) continue;
        if (told != kid[i])
        {
            Log("hidden: unit %016llx on her joint %d", (unsigned long long)kb_offRes(kid[i]), at[i]);
            told = kid[i];
        }
        kb_offShow(kid[i], 0, 1);
    }
}
/* the joint her gun hangs on, posed for the gun's direction: her arms are bent for it */
static int HeldArms(uint32_t unit, float dt, Xf* attach)
{
    Xf spine, h[JOINTS], g[JOINTS];
    float *ahead = g_hold.ahead, want[3], from[9], to[9], qf[4], qt[4], turn[4], push[3], n = 0;
    if (!ArmsReady(unit) || !ArmsSpine(unit, &spine, &g_hold.scale)) return 0;
    ArmsHold(&spine, g_hold.scale, h, attach);
    QTurn(attach->q, kGunHold + 3, ahead);
    if (!g_hold.shown) { memcpy(g_hold.dir, ahead, sizeof g_hold.dir); for (int k = 0; k < 3; k++) g_hold.grip[k] = attach->p[k]; }
    float rate = GunWant(want), s = g_now - g_hold.aimedAt < 0.12 ? 0 : 1 - expf(-rate * dt);   /* firing: it stays where the round left it */
    for (int k = 0; k < 3; k++) { g_hold.dir[k] += s * (want[k] - g_hold.dir[k]); n += g_hold.dir[k] * g_hold.dir[k]; }
    n = sqrtf(n);
    if (n < 1e-3f) { memcpy(g_hold.dir, ahead, sizeof g_hold.dir); n = 1; }
    for (int k = 0; k < 3; k++) g_hold.dir[k] /= n;
    GunLimit(ahead, g_hold.dir);
    g_hold.kick *= expf(-18 * dt);
    for (int k = 0; k < 3; k++) push[k] = -ARM_KICK * g_hold.kick * g_hold.dir[k];
    GunAxes(ahead, from); GunAxes(g_hold.dir, to);
    QOfRows(from, qf); QOfRows(to, qt); QInv(qf, qf);
    QMul(qt, qf, turn);
    ArmsSolve(&spine, g_hold.scale, turn, push, g, attach);
    memcpy(g_hold.held, g_hold.dir, sizeof g_hold.held);
    if (g_run.part > 0)
    {
        ArmsRun(&spine, g_hold.scale, g_run.part, g, attach);
        QTurn(attach->q, kGunHold + 3, g_hold.held);
    }
    ArmsWrite(unit, &spine, g);
    SwingFrame(unit, &g[J_HEAD], &g[J_CHEST], g_hold.scale, dt);
    return 1;
}
static void HeldFrame(float dt)
{
    static uint64_t model;
    uint8_t d[24];
    uint32_t unit = 0;
    Xf attach;
    float hold[12], a[9];
    if (g_boss.entity && Descriptor(g_boss.entity, d)) unit = Word(d + 12);
    KbGunFxFrame(&g_gunFx, g_boss.entity, 0.2f);
    SndFrame(g_hold.on ? g_hold.grip : NULL, g_volley.left > 0 && g_volley.n > 0);
    if (!kb_offReady || !unit || !KbOffLive(unit)) { g_hold.on = 0; if (g_hold.shown) GunHide(); return; }
    KbGunFxReady(&g_gunFx, HF_ENTITY_MG43_MACHINE_GUN);
    if (!model) model = hf->resource_hash(GUN_UNIT);
    RunFrame(unit, dt);
    if (!HeldArms(unit, dt, &attach)) { g_hold.on = 0; return; }
    g_hold.on = 0;
    memcpy(hold, kGunHold, sizeof hold);
    QRows(attach.q, g_hold.joint);
    for (int k = 0; k < 3; k++) g_hold.grip[k] = attach.p[k] + g_hold.scale * (kGunHold[9] * g_hold.joint[k] + kGunHold[10] * g_hold.joint[3 + k] + kGunHold[11] * g_hold.joint[6 + k]);
    GunAxes(g_hold.held, a);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++)
        hold[3 * r + k] = a[3 * r] * g_hold.joint[3 * k] + a[3 * r + 1] * g_hold.joint[3 * k + 1] + a[3 * r + 2] * g_hold.joint[3 * k + 2];
    HideOther(unit);
    LampsOff(unit);
    if (!KbOffPut(&g_held, model, unit, "attach_hand_r", hold)) return;
    g_hold.on = 1;
    if (!g_hold.shown) { g_hold.shown = 1; kb_offShow(g_held.unit, 1, 1); }
}
static void HeldForget(void)
{
    KbOffForget(&g_held, "her gun");
    memset(&g_hold, 0, sizeof g_hold);
    memset(&g_arms, 0, sizeof g_arms);
    memset(&g_run, 0, sizeof g_run);
    SwingForget();
    SndQuiet();
    g_gunFx.looping = g_gunFx.shots = g_gunFx.heard = g_gunFx.flashed = 0;
}
