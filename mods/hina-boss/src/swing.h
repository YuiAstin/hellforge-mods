/* Her hair and wings swing: strands of joints (swing_rest.h, written with her model by tools/hina_hair.py), each a rod from its place to the next, pulled to
 * rest by a spring, late when she moves and blown back by the way she goes. A strand hangs from her head or chest, its next joint from the one before. Hair
 * also keeps to the way it falls while she nods or leans, and off her back. The joints are the face's and the cape's of the SEAF's skeleton, which carry nothing
 * else of hers, so they are put in place each frame, swinging or not. Looks only: every machine swings its own. */
enum { SW_HAIR, SW_FRONT, SW_AHOGE, SW_WING, SW_KINDS };
typedef struct { float stiff, damp, drag, hang, cone, front, breeze; } SwingKind;   /* front: how far ahead of rest it may come */
/* one rod's tip, a step of h seconds: o its place, vo how fast that goes, r the way it rests, fwd her front, side her side */
static void SwingStep(const SwingKind* w, float tip[3], float vel[3], const float o[3], const float vo[3], const float r[3], const float fwd[3], const float push[3], float len, float h)
{
    float d[3], n = 0, along = 0, most = cosf(w->cone * 0.01745329f);
    for (int k = 0; k < 3; k++)
    {
        vel[k] += h * (w->stiff * (o[k] + len * r[k] - tip[k]) - w->damp * (vel[k] - vo[k]) - w->drag * vel[k] + push[k]);
        tip[k] += vel[k] * h;
        d[k] = tip[k] - o[k];
        n += d[k] * d[k];
    }
    n = sqrtf(n);
    if (n < 1e-5f) { memcpy(d, r, sizeof d); n = 1; }
    for (int k = 0; k < 3; k++) { d[k] /= n; along += d[k] * r[k]; }
    if (along < most)   /* past the cone: back onto its edge, and most of what carried it there is lost */
    {
        float side[3], sn = 0, s = sqrtf(fmaxf(0, 1 - most * most));
        for (int k = 0; k < 3; k++) { side[k] = d[k] - along * r[k]; sn += side[k] * side[k]; }
        sn = sqrtf(sn);
        for (int k = 0; k < 3; k++) { d[k] = most * r[k] + (sn > 1e-5f ? s * side[k] / sn : 0); vel[k] = vo[k] + 0.3f * (vel[k] - vo[k]); }
    }
    float over = -w->front;
    for (int k = 0; k < 3; k++) over += (d[k] - r[k]) * fwd[k];
    if (over > 0)   /* not into her back */
    {
        n = 0;
        for (int k = 0; k < 3; k++) { d[k] -= over * fwd[k]; n += d[k] * d[k]; }
        n = sqrtf(n);
        for (int k = 0; k < 3; k++) { d[k] /= n; vel[k] = vo[k] + 0.3f * (vel[k] - vo[k]); }
    }
    float out = 0;   /* the rod does not stretch */
    for (int k = 0; k < 3; k++) out += (vel[k] - vo[k]) * d[k];
    for (int k = 0; k < 3; k++) { tip[k] = o[k] + len * d[k]; vel[k] -= out * d[k]; }
}
#ifndef SWING_STEP_ONLY   /* (test/swing_test.c takes the step alone) */
typedef struct { const char *name, *root; int before; const char* parent; float at[3], next[3]; int kind; } SwingJoint;
#include "swing_rest.h"
#define SWINGS ((int)(sizeof kSwing / sizeof *kSwing))
static struct { uint32_t unit; int ok, live, node[SWINGS], parent[SWINGS]; float tip[SWINGS][3], vel[SWINGS][3], at[SWINGS][3], was[3]; } g_swing;
static int SwingReady(uint32_t unit)
{
    if (g_swing.unit == unit) return g_swing.ok;
    memset(&g_swing, 0, sizeof g_swing);
    g_swing.unit = unit;
    for (int i = 0; i < SWINGS; i++)
    {
        uint32_t name = KbOffName(kSwing[i].name);
        if (!(kb_offHas(unit, name) & 1)) { Log("her hair: her model has no joint %s, it stays still", kSwing[i].name); return 0; }
        g_swing.node[i] = (int)kb_offNode(unit, name);
        g_swing.parent[i] = -1;
        for (int k = 0; k < i; k++) if (!strcmp(kSwing[k].name, kSwing[i].parent)) g_swing.parent[i] = k;
    }
    Log("her hair and wings swing: %d joints", SWINGS);
    return g_swing.ok = 1;
}
static void SwingFrame(uint32_t unit, const Xf* head, const Xf* chest, float scale, float dt)
{
    const SwingKind kinds[SW_KINDS] = {
        {c_hairStiff, c_hairDamp, c_hairDrag, c_hairHang, c_hairCone, 0.12f, c_hairBreeze},
        {c_hairStiff * 1.3f, c_hairDamp, c_hairDrag * 0.5f, c_hairHang * 0.5f, c_hairCone * 0.5f, 2, c_hairBreeze},
        {c_hairStiff * 2, c_hairDamp, c_hairDrag, 0, c_hairCone * 0.6f, 2, c_hairBreeze * 1.5f},
        {c_wingStiff, c_wingDamp, c_wingDrag, 0, c_wingCone, 2, 0}};
    Xf now[SWINGS];
    if (!SwingReady(unit)) return;
    static const float kBack[3] = {0, 0, 1};
    float fwd[3], n;
    int steps = (int)ceilf(fminf(fmaxf(dt, 0), 0.1f) / 0.006f);
    QTurn(head->q, kBack, fwd);
    fwd[0] = -fwd[0]; fwd[1] = -fwd[1]; fwd[2] = 0;
    n = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1]);
    if (n < 0.05f) { fwd[0] = 0; fwd[1] = 1; n = 1; }
    fwd[0] /= n; fwd[1] /= n;
    if (g_swing.live && Dist2(chest->p, g_swing.was) > 9) g_swing.live = 0;   /* she was moved, not flown: all at rest */
    memcpy(g_swing.was, chest->p, sizeof g_swing.was);
    for (int i = 0; i < SWINGS; i++)
    {
        const SwingJoint* j = &kSwing[i];
        const SwingKind* w = &kinds[j->kind];
        const int wing = j->kind == SW_WING, on = wing ? c_wings : c_hair;
        const Xf *root = wing ? chest : head, *from = j->before < 0 ? root : &now[j->before];
        float off[3], way[3], r[3], o[3], vo[3] = {0}, d[3], arc[4], len = 0;
        for (int k = 0; k < 3; k++) { off[k] = j->at[k] - (j->before < 0 ? 0 : kSwing[j->before].at[k]); way[k] = j->next[k] - j->at[k]; len += way[k] * way[k]; }
        len = sqrtf(len);
        for (int k = 0; k < 3; k++) way[k] /= len;
        QTurn(from->q, off, o);
        for (int k = 0; k < 3; k++) o[k] = from->p[k] + scale * o[k];
        QTurn(from->q, way, r);
        memcpy(d, r, sizeof d);
        len *= scale;
        if (on)
        {
            /* the way it falls with her head upright: up, her left and her back are the head's three axes then */
            const float fall[3] = {way[1] * -fwd[1] - way[2] * fwd[0], way[1] * fwd[0] - way[2] * fwd[1], way[0]}, push[3] = {-fwd[1] * w->breeze * sinf((float)fmod(g_now * 1.7 + i * 0.9, 6.2831853)), fwd[0] * w->breeze * sinf((float)fmod(g_now * 1.7 + i * 0.9, 6.2831853)), 0};
            float rest[3];
            n = 0;
            for (int k = 0; k < 3; k++) { rest[k] = r[k] + w->hang * (fall[k] - r[k]); n += rest[k] * rest[k]; }
            n = sqrtf(n);
            if (n < 0.1f) { memcpy(rest, r, sizeof rest); n = 1; }
            for (int k = 0; k < 3; k++) rest[k] /= n;
            if (!g_swing.live) for (int k = 0; k < 3; k++) { g_swing.tip[i][k] = o[k] + len * rest[k]; g_swing.vel[i][k] = 0; g_swing.at[i][k] = o[k]; }
            if (dt > 1e-4f) for (int k = 0; k < 3; k++) vo[k] = (o[k] - g_swing.at[i][k]) / dt;
            for (int s = 1; s <= steps; s++)
            {
                float at[3];
                for (int k = 0; k < 3; k++) at[k] = g_swing.at[i][k] + (o[k] - g_swing.at[i][k]) * (float)s / (float)steps;
                SwingStep(w, g_swing.tip[i], g_swing.vel[i], at, vo, rest, fwd, push, len, fminf(dt, 0.1f) / (float)steps);
            }
            for (int k = 0; k < 3; k++) d[k] = (g_swing.tip[i][k] - o[k]) / len;
            memcpy(g_swing.at[i], o, sizeof o);
        }
        QArc(r, d, arc);
        QMul(arc, from->q, now[i].q);
        memcpy(now[i].p, o, sizeof o);
        /* as its parent in the skeleton sees it */
        const Xf* up = g_swing.parent[i] < 0 ? root : &now[g_swing.parent[i]];
        float inv[4], local[4], v[3], pose[16] = {0};
        QInv(up->q, inv);
        QMul(inv, now[i].q, local);
        QRows(local, pose);
        for (int k = 0; k < 3; k++) v[k] = (o[k] - up->p[k]) / scale;
        QTurn(inv, v, pose + 9);
        pose[12] = pose[13] = pose[14] = 1;
        kb_offSetPose(unit, g_swing.node[i], pose);
    }
    g_swing.live = 1;
}
static void SwingForget(void) { memset(&g_swing, 0, sizeof g_swing); }
#endif
