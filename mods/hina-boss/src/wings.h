/* Her wings swing by themselves: two joints of her model, `support` and `support_mg`, that no animation moves and
 * nothing else writes. Each is a rod from the joint to a tip that is pulled to its rest place by a spring, falls a
 * little, and is slow to follow her, so the wings trail when she dashes and settle when she stops. The rod turns no
 * further than wing_cone from rest. It is looks only: every machine swings its own.
 * A wing is skinned to one of the two joints. Its rest pose is read from the model the first time she is seen. */
/* one wing's tip, a step of h seconds: o its joint, r its rest direction, len the rod */
static void WingStep(float tip[3], float vel[3], const float o[3], const float r[3], float len, float h)
{
    float d[3], n = 0, along = 0, most = cosf(c_wingCone * 0.01745329f);
    for (int k = 0; k < 3; k++)
    {
        float a = c_wingStiff * (o[k] + len * r[k] - tip[k]) - c_wingDamp * vel[k] - (k == 2 ? 9.81f * c_wingFall : 0);
        vel[k] += a * h;
        tip[k] += vel[k] * h;
    }
    for (int k = 0; k < 3; k++) { d[k] = tip[k] - o[k]; n += d[k] * d[k]; }
    n = sqrtf(n);
    if (n < 1e-5f) { memcpy(d, r, sizeof d); n = 1; }
    for (int k = 0; k < 3; k++) { d[k] /= n; along += d[k] * r[k]; }
    if (along < most)   /* past the cone: back onto its edge, and what carried it there is lost */
    {
        float side[3], sn = 0, s = sqrtf(fmaxf(0, 1 - most * most));
        for (int k = 0; k < 3; k++) { side[k] = d[k] - along * r[k]; sn += side[k] * side[k]; }
        sn = sqrtf(sn);
        for (int k = 0; k < 3; k++) { d[k] = most * r[k] + (sn > 1e-5f ? s * side[k] / sn : 0); vel[k] *= 0.3f; }
    }
    float out = vel[0] * d[0] + vel[1] * d[1] + vel[2] * d[2];   /* the rod does not stretch */
    for (int k = 0; k < 3; k++) { tip[k] = o[k] + len * d[k]; vel[k] -= out * d[k]; }
}
#ifndef WINGS_STEP_ONLY   /* (test/wings_test.c takes the step alone) */
#define WINGS 2
static const char* const kWing[WINGS] = {"support", "support_mg"};
static struct { uint32_t unit; int ok, chest, node[WINGS], live; float p0[WINGS][3], q0[WINGS][4], tip[WINGS][3], vel[WINGS][3], at[3]; } g_wings;

static int WingsXf(uint32_t unit, int node, Xf* out, float* scale)
{
    const float* w = kb_offWorldPose(unit, node);
    float m[9], s;
    if (!w) return 0;
    s = sqrtf(w[4] * w[4] + w[5] * w[5] + w[6] * w[6]);
    if (!(s > 0.1f && s < 10)) return 0;
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) m[3 * r + k] = w[4 * r + k] / s;
    QOfRows(m, out->q);
    memcpy(out->p, w + 12, sizeof out->p);
    if (scale) *scale = s;
    return 1;
}
static int WingsReady(uint32_t unit)
{
    Xf chest, wing;
    float scale, inv[4], d[3];
    if (g_wings.unit == unit) return g_wings.ok;
    memset(&g_wings, 0, sizeof g_wings);
    g_wings.unit = unit;
    uint32_t name = KbOffName("chest");
    if (!(kb_offHas(unit, name) & 1)) { Log("her wings: no joint chest"); return 0; }
    g_wings.chest = (int)kb_offNode(unit, name);
    if (!WingsXf(unit, g_wings.chest, &chest, &scale)) { g_wings.unit = 0; return 0; }   /* not placed yet: asked again */
    QInv(chest.q, inv);
    for (int i = 0; i < WINGS; i++)
    {
        name = KbOffName(kWing[i]);
        if (!(kb_offHas(unit, name) & 1)) { Log("her wings: her model has no joint %s, they stay still", kWing[i]); return 0; }
        g_wings.node[i] = (int)kb_offNode(unit, name);
        if (!WingsXf(unit, g_wings.node[i], &wing, NULL)) { g_wings.unit = 0; return 0; }
        for (int k = 0; k < 3; k++) d[k] = (wing.p[k] - chest.p[k]) / scale;
        QTurn(inv, d, g_wings.p0[i]);
        QMul(inv, wing.q, g_wings.q0[i]);
    }
    Log("her wings swing: %s at %.3f %.3f %.3f and %s at %.3f %.3f %.3f from her chest", kWing[0], (double)g_wings.p0[0][0], (double)g_wings.p0[0][1], (double)g_wings.p0[0][2],
        kWing[1], (double)g_wings.p0[1][0], (double)g_wings.p0[1][1], (double)g_wings.p0[1][2]);
    return g_wings.ok = 1;
}
static void WingsFrame(uint32_t unit, float dt)
{
    static const float kAxis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Xf chest;
    float scale, inv[4], axis[3];
    if (!c_wings || !WingsReady(unit) || !WingsXf(unit, g_wings.chest, &chest, &scale)) return;
    int a = abs(c_wingAxis), steps = (int)ceilf(fminf(fmaxf(dt, 0), 0.1f) / 0.008f);
    for (int k = 0; k < 3; k++) axis[k] = (c_wingAxis < 0 ? -1 : 1) * kAxis[a >= 1 && a <= 3 ? a - 1 : 0][k];
    if (g_wings.live && Dist2(chest.p, g_wings.at) > 16) g_wings.live = 0;   /* she was moved, not flown: they start at rest */
    memcpy(g_wings.at, chest.p, sizeof g_wings.at);
    QInv(chest.q, inv);
    for (int i = 0; i < WINGS; i++)
    {
        Xf rest;
        float r[3], d[3], arc[4], q[4], local[4], pose[16] = {0}, len = c_wingLength * scale;
        XfChild(&chest, g_wings.p0[i], g_wings.q0[i], scale, &rest);
        QTurn(rest.q, axis, r);
        if (!g_wings.live) for (int k = 0; k < 3; k++) { g_wings.tip[i][k] = rest.p[k] + len * r[k]; g_wings.vel[i][k] = 0; }
        for (int s = 0; s < steps; s++) WingStep(g_wings.tip[i], g_wings.vel[i], rest.p, r, len, dt / (float)(steps ? steps : 1));
        for (int k = 0; k < 3; k++) d[k] = g_wings.tip[i][k] - rest.p[k];
        QArc(r, d, arc);
        QMul(arc, rest.q, q);
        QMul(inv, q, local);
        QRows(local, pose);
        memcpy(pose + 9, g_wings.p0[i], sizeof g_wings.p0[i]);
        pose[12] = pose[13] = pose[14] = 1;
        kb_offSetPose(unit, g_wings.node[i], pose);
    }
    g_wings.live = 1;
}
static void WingsForget(void) { memset(&g_wings, 0, sizeof g_wings); }
#endif
