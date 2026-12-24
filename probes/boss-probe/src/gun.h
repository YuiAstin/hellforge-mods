/* Her gun: her own model's (srgm0215, CC BY 4.0; CREDITS), hung on her right hand and pointed where she shoots. The
 * hold pose is in animations/hina.json. Her hands stay in it, so the gun turns about its grip and follows her aim only
 * within GUN_SWING of the way she faces. The model is made at her size: her joints' scale does not reach it. Its rounds,
 * sounds and flash leave its muzzle. */
#include "kitbase/kb_offhand.h"
#include "kitbase/kb_gunfx.h"

#define GUN_UNIT "yui/hina-boss/gun"
#define GUN_SWING 70.0f
static const float kGunHold[12] = {0.97972f, -0.18156f, 0.08475f, 0.19333f, 0.96769f, -0.16187f, -0.05262f, 0.17498f, 0.98317f, 0.02531f, -0.00772f, -0.04367f};
static const float kGunMuzzle[3] = {0, 1.148f, 0.115f};   /* from the grip: right, along the barrel, up */
static KbOff g_held;
static KbGunFx g_gunFx;
static struct { int on, shown, told; float dir[3], grip[3], joint[9], scale; } g_hold;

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
    float d[3] = {to[0] - g_hold.grip[0], to[1] - g_hold.grip[1], to[2] - g_hold.grip[2]}, n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!g_hold.on || n < 2.5f) return 0;
    for (int k = 0; k < 3; k++) d[k] /= n;
    return GunMuzzle(d, out);
}
/* a round of hers left along d: the gun points there, and is heard and seen */
static void GunFired(const float at[3], const float d[3])
{
    float n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!g_hold.on || n < 1e-4f) return;
    for (int k = 0; k < 3; k++) g_hold.dir[k] = d[k] / n;
    KbGunFxShot(&g_gunFx, g_boss.entity, g_held.unit, at, g_hold.dir);
}
/* the way she should point it now: at what she aims at, else ahead of her as her hands hold it */
static void GunWant(const float ahead[3], float out[3])
{
    float to[3], n, c;
    memcpy(out, ahead, 3 * sizeof *out);
    if (!AimAt(to)) return;
    float d[3] = {to[0] - g_hold.grip[0], to[1] - g_hold.grip[1], to[2] + 1.0f - g_hold.grip[2]};
    n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (n < 1) return;
    c = (d[0] * ahead[0] + d[1] * ahead[1] + d[2] * ahead[2]) / n;
    if (c < cosf(GUN_SWING * 0.01745329f)) return;
    for (int k = 0; k < 3; k++) out[k] = d[k] / n;
}
static void HeldFrame(float dt)
{
    static uint64_t model;
    uint8_t d[24];
    uint32_t unit = 0;
    if (g_boss.entity && Descriptor(g_boss.entity, d)) unit = Word(d + 12);
    KbGunFxFrame(&g_gunFx, g_boss.entity, 0.2f);
    if (!kb_offReady || !unit || g_bossRes == SEAF || !KbOffLive(unit)) { if (g_hold.shown) GunHide(); return; }
    KbGunFxReady(&g_gunFx, HF_ENTITY_MG43_MACHINE_GUN);
    if (!model) model = hf->resource_hash(GUN_UNIT);
    float hold[12], ahead[3], want[3], a[9];
    memcpy(hold, kGunHold, sizeof hold);
    const float* w = g_held.owner == unit ? kb_offWorldPose(unit, g_held.node) : NULL;
    g_hold.on = 0;
    if (w)
    {
        g_hold.scale = sqrtf(w[4] * w[4] + w[5] * w[5] + w[6] * w[6]);
        if (g_hold.scale < 0.1f || g_hold.scale > 10) return;
        for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) g_hold.joint[3 * r + k] = w[4 * r + k] / g_hold.scale;
        for (int k = 0; k < 3; k++)
        {
            ahead[k] = kGunHold[3] * g_hold.joint[k] + kGunHold[4] * g_hold.joint[3 + k] + kGunHold[5] * g_hold.joint[6 + k];
            g_hold.grip[k] = w[12 + k] + g_hold.scale * (kGunHold[9] * g_hold.joint[k] + kGunHold[10] * g_hold.joint[3 + k] + kGunHold[11] * g_hold.joint[6 + k]);
        }
        g_hold.on = 1;
        if (g_now - g_gunFx.shotAt < 0.2) memcpy(want, g_hold.dir, sizeof want);
        else
        {
            GunWant(ahead, want);
            float s = g_hold.shown ? 1 - expf(-6 * dt) : 1, n = 0;
            for (int k = 0; k < 3; k++) { g_hold.dir[k] += s * (want[k] - g_hold.dir[k]); n += g_hold.dir[k] * g_hold.dir[k]; }
            n = sqrtf(n);
            if (n < 1e-3f) { memcpy(g_hold.dir, ahead, sizeof ahead); n = 1; }
            for (int k = 0; k < 3; k++) want[k] = g_hold.dir[k] /= n;
        }
        GunAxes(want, a);
        for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++)
            hold[3 * r + k] = a[3 * r] * g_hold.joint[3 * k] + a[3 * r + 1] * g_hold.joint[3 * k + 1] + a[3 * r + 2] * g_hold.joint[3 * k + 2];
    }
    if (!KbOffPut(&g_held, model, unit, "attach_hand_r", hold)) { g_hold.on = 0; return; }
    if (!g_hold.shown) { g_hold.shown = 1; kb_offShow(g_held.unit, 1, 1); g_hold.told = 0; }
    if (g_hold.on && ++g_hold.told == 60)
    {
        uint32_t name = KbOffName("muzzle");
        const float* m = kb_offHas(g_held.unit, name) & 1 ? kb_offWorldPose(g_held.unit, (int32_t)kb_offNode(g_held.unit, name)) : NULL;
        float at[3];
        GunMuzzle(g_hold.dir, at);
        Log("her gun: in her hand (scale %.2f), grip at %.2f %.2f %.2f, muzzle reckoned at %.2f %.2f %.2f, the model's own at %.2f %.2f %.2f", (double)g_hold.scale, (double)g_hold.grip[0],
            (double)g_hold.grip[1], (double)g_hold.grip[2], (double)at[0], (double)at[1], (double)at[2], m ? (double)m[12] : 0.0, m ? (double)m[13] : 0.0, m ? (double)m[14] : 0.0);
    }
}
static void HeldForget(void)
{
    if (g_gunFx.shots) Log("her gun: %u shots shown this mission, %u sounds and %u flashes taken by the game", g_gunFx.shots, g_gunFx.heard, g_gunFx.flashed);
    KbOffForget(&g_held, "her gun");
    memset(&g_hold, 0, sizeof g_hold);
    g_gunFx.looping = g_gunFx.shots = g_gunFx.heard = g_gunFx.flashed = 0;
}
