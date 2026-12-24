/* Her gun: her own model's (srgm0215, CC BY 4.0; CREDITS), hung on her right hand and pointed where she shoots, with her
 * arms bent to hold it (arms.h). It turns up to GUN_SWING from the way her hold points it. The model is made at her size:
 * her joints' scale does not reach it. Its rounds, sounds and flash leave its muzzle. */
#include "kitbase/kb_offhand.h"
#include "kitbase/kb_gunfx.h"
#include "arms.h"

#define GUN_UNIT "yui/hina-boss/gun"
#define GUN_SWING 70.0f
static const float kGunHold[12] = {0.97972f, -0.18156f, 0.08475f, 0.19333f, 0.96769f, -0.16187f, -0.05262f, 0.17498f, 0.98317f, 0.02531f, -0.00772f, -0.04367f};
static const float kGunMuzzle[3] = {0, 1.148f, 0.115f};   /* from the grip: right, along the barrel, up */
static KbOff g_held;
static KbGunFx g_gunFx;
static struct { int on, shown; float dir[3], shot[3], grip[3], joint[9], scale, kick; } g_hold;   /* dir: the way it points; shot: the last shot's */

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
/* Where a round toward `to` starts: the muzzle, unless the target is closer than the barrel is long. */
static int GunFrom(const float to[3], float out[3])
{
    return g_hold.on && Dist2(to, g_hold.grip) > 2.5f * 2.5f && GunMuzzle(g_hold.dir, out);
}
/* a round of hers left along d: the gun turns there, kicks, and is heard and seen */
static void GunFired(const float at[3], const float d[3])
{
    float n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!g_hold.on || n < 1e-4f) return;
    for (int k = 0; k < 3; k++) g_hold.shot[k] = d[k] / n;
    g_hold.kick = 1;
    KbGunFxShot(&g_gunFx, g_boss.entity, g_held.unit, at, g_hold.dir);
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
/* the way she should point it now: along her shots, at what she aims at, else as her hold has it */
static void GunWant(const float ahead[3], float out[3])
{
    float to[3];
    memcpy(out, ahead, 3 * sizeof *out);
    if (g_now - g_gunFx.shotAt < 0.2) memcpy(out, g_hold.shot, 3 * sizeof *out);
    else if (AimAt(g_target, to))
    {
        float d[3] = {to[0] - g_hold.grip[0], to[1] - g_hold.grip[1], to[2] + 1.0f - g_hold.grip[2]}, n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (n < 1) return;
        for (int k = 0; k < 3; k++) out[k] = d[k] / n;
    }
    GunLimit(ahead, out);
}
/* the joint her gun hangs on, posed for the gun's direction: her arms are bent for it */
static int HeldArms(uint32_t unit, float dt, Xf* attach)
{
    Xf spine, h[JOINTS], g[JOINTS];
    float ahead[3], want[3], from[9], to[9], qf[4], qt[4], turn[4], push[3], n = 0;
    if (!ArmsReady(unit) || !ArmsSpine(unit, &spine, &g_hold.scale)) return 0;
    ArmsHold(&spine, g_hold.scale, h, attach);
    QTurn(attach->q, kGunHold + 3, ahead);
    if (!g_hold.shown) { memcpy(g_hold.dir, ahead, sizeof ahead); for (int k = 0; k < 3; k++) g_hold.grip[k] = attach->p[k]; }
    GunWant(ahead, want);
    float s = 1 - expf((g_now - g_gunFx.shotAt < 0.2 ? -25 : -7) * dt);
    for (int k = 0; k < 3; k++) { g_hold.dir[k] += s * (want[k] - g_hold.dir[k]); n += g_hold.dir[k] * g_hold.dir[k]; }
    n = sqrtf(n);
    if (n < 1e-3f) { memcpy(g_hold.dir, ahead, sizeof ahead); n = 1; }
    for (int k = 0; k < 3; k++) g_hold.dir[k] /= n;
    GunLimit(ahead, g_hold.dir);
    g_hold.kick *= expf(-18 * dt);
    for (int k = 0; k < 3; k++) push[k] = -ARM_KICK * g_hold.kick * g_hold.dir[k];
    GunAxes(ahead, from); GunAxes(g_hold.dir, to);
    QOfRows(from, qf); QOfRows(to, qt); QInv(qf, qf);
    QMul(qt, qf, turn);
    ArmsSolve(&spine, g_hold.scale, turn, push, g, attach);
    ArmsWrite(unit, &spine, g);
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
    g_hold.on = 0;
    if (!kb_offReady || !unit || !KbOffLive(unit)) { if (g_hold.shown) GunHide(); return; }
    KbGunFxReady(&g_gunFx, HF_ENTITY_MG43_MACHINE_GUN);
    if (!model) model = hf->resource_hash(GUN_UNIT);
    if (!HeldArms(unit, dt, &attach)) return;
    memcpy(hold, kGunHold, sizeof hold);
    QRows(attach.q, g_hold.joint);
    for (int k = 0; k < 3; k++) g_hold.grip[k] = attach.p[k] + g_hold.scale * (kGunHold[9] * g_hold.joint[k] + kGunHold[10] * g_hold.joint[3 + k] + kGunHold[11] * g_hold.joint[6 + k]);
    GunAxes(g_hold.dir, a);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++)
        hold[3 * r + k] = a[3 * r] * g_hold.joint[3 * k] + a[3 * r + 1] * g_hold.joint[3 * k + 1] + a[3 * r + 2] * g_hold.joint[3 * k + 2];
    if (!KbOffPut(&g_held, model, unit, "attach_hand_r", hold)) return;
    g_hold.on = 1;
    if (!g_hold.shown) { g_hold.shown = 1; kb_offShow(g_held.unit, 1, 1); }
}
static void HeldForget(void)
{
    KbOffForget(&g_held, "her gun");
    memset(&g_hold, 0, sizeof g_hold);
    memset(&g_arms, 0, sizeof g_arms);
    g_gunFx.looping = g_gunFx.shots = g_gunFx.heard = g_gunFx.flashed = 0;
}
