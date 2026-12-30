/* Void Step: three jumps in a row on key_jump. The Helldiver has jump animations and no jump: the body is lifted the way
 * the game's own launch does it (JumpTest and Launch Probe, this project): SetVelocity (game+0x4A7550), then the airborne flag
 * (game+0x5A3D80; without it the walk wipes the speed the next frame). The game clears that flag for its own launches
 * only, so it is cleared here when she touches down. The jump clips let go late on a short hop, so the landing is followed by
 * what ends Lappland's dash: stand, then the idle, walk, jog or sprint by how fast she goes.
 * The first two are free; the third takes the charge, which fills again in jump_recharge s.
 * Her own machine moves her Helldiver, and the game tells the others where she is, as for a jump pack. */
#define EV_JUMP_STAND 0xA8FBD3CDu   /* jump_generic */
#define EV_JUMP_RUN 0xAF687FD6u     /* jump_loco */
#define EV_LAND 0x4206CCA6u
#define EV_JUMP_DONE 0xAD3636B0u   /* layer 1: the jump's clip lets go */
#define EV_DONE 0x1E84C4C3u        /* layer 8: back to its default */
#define EV_STAND 0xF2F926ABu
#define EV_IDLE 0xFF6F5373u
#define EV_WALK 0xF8B62730u
#define EV_JOG 0x6337D460u
#define EV_SPRINT 0x2113EA75u
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
typedef void (*AirborneFn)(void* unused, uint32_t entity, uint8_t on);
static AnimEventFn g_anim;
static AirborneFn g_airborne;
static struct { int n, rose, fell, held, again; uint32_t me, event; double at, jumpedAt, standAt, againAt, spareUntil; float from[3], v[3]; } g_air;
static double g_charge = 1;
static float g_was[3], g_vel[3];
static int g_wasOk;
static unsigned g_jumps[3], g_lands;

static void SendAnim(uint32_t entity, uint32_t event)
{
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (g_anim && mgr && entity) g_anim(mgr, entity, event, 0, 1);
}
static void JumpInstall(void)
{
    if (hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) g_anim = (AnimEventFn)(game + 0x808810);
    if (hf->code_matches(game + 0x5A3D80, "41 56 3B 15 98 FE ED 02 45 0F B6 F0 4C 8B 1D C5")) g_airborne = (AirborneFn)(game + 0x5A3D80);
    Log("Void Step: %s (animation events %s, airborne flag %s, velocity %s)", g_anim && g_airborne && g_setVelocity ? "ready" : "OFF",
        g_anim ? "found" : "not the reviewed code", g_airborne ? "found" : "not the reviewed code (another mod hooks it?)", g_setVelocity ? "found" : "not found");
}
/* Only her lower body jumps. The jump events reach two layers of the Helldiver's machine: layer 1 plays the jump's clip on every bone, layer 8 holds
 * the chest, the right arm and the head in a pose of its own, which only the game's own landings let go of (0.2.0: she looked down until
 * she next aimed). While someone of this kit is in the air layer 1's six jump states have the mask of legs, hips and spine (16), and layer 8's one that
 * moves no bone (51); the game's go back after. Every Helldiver of this machine shares it: one who jumps then does it the same way. */
#define SM_TYPE UINT64_C(0xA486D4045106165C)
#define SM_NAME UINT64_C(0x4D1C334D294DFA97)
#define MASK_LOWER 16   /* legs, hips and spine. The legs alone (68, 0.2.3) hang on the rifle stance's hips, turned 35 degrees to the right */
#define MASK_NOTHING 51
static const struct { uint32_t at; int32_t game, ours; } kJumpMask[] = {   /* the mask words' places in its file */
    {0x342D4, -1, MASK_LOWER}, {0x3478C, -1, MASK_LOWER}, {0x34C44, -1, MASK_LOWER}, {0x285F4, -1, MASK_LOWER}, {0x28A64, -1, MASK_LOWER}, {0x28ED4, -1, MASK_LOWER},
    {0x221F74, 76, MASK_NOTHING},
    /* the word the clips send at their end, which lets go of them: none, or she falls the last of a long jump standing. The landing sends it */
    {0x342B0, (int32_t)EV_JUMP_DONE, 0}, {0x34768, (int32_t)EV_JUMP_DONE, 0}, {0x34C20, (int32_t)EV_JUMP_DONE, 0},
    {0x285D0, (int32_t)EV_JUMP_DONE, 0}, {0x28A40, (int32_t)EV_JUMP_DONE, 0}, {0x28EB0, (int32_t)EV_JUMP_DONE, 0}};
typedef void* (*SmGetFn)(void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved);
static uintptr_t g_sm;
static int g_smState, g_maskOn;   /* g_smState: 0 not looked for, 1 found, -1 not to be had */
static double g_maskUntil;
static int MaskFind(void)
{
    if (g_smState) return g_smState > 0;
    uintptr_t core = Pointer(exe + 0x1A10208), manager = core ? Pointer(core + 0x3F8) : 0;
    if (!s_canGet || !manager || !(s_canGet(SM_TYPE, SM_NAME) & 1)) return 0;   /* not loaded yet: asked again */
    g_smState = -1;
    if (!hf->code_matches(exe + 0x5F2290, "4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 44 8B 99 C0 02 00 00 33 F6"))
    { Log("Void Step: her whole body jumps, not only her legs (the engine's lookup is not the reviewed code)"); return 0; }
    uint64_t type = SM_TYPE, name = SM_NAME, resolved = 0;
    uintptr_t sm = (uintptr_t)((SmGetFn)(exe + 0x5F2290))((void*)manager, &type, &name, &resolved);
    for (int i = 0; sm && i < (int)(sizeof kJumpMask / sizeof kJumpMask[0]); i++)
    {
        int32_t v = 0;
        if (!ReadAt(sm + kJumpMask[i].at, &v, 4) || (v != kJumpMask[i].game && v != kJumpMask[i].ours)) sm = 0;
    }
    if (!sm) { Log("Void Step: her whole body jumps, not only her legs (the Helldiver's state machine is not as the game ships it: another mod's?)"); return 0; }
    g_sm = sm;
    g_smState = 1;
    Log("Void Step: the Helldiver's state machine found: only her legs jump");
    return 1;
}
static void MaskSet(int on)
{
    if (on == g_maskOn || (on && !MaskFind()) || !g_sm) return;
    int bad = 0;
    for (int i = 0; i < (int)(sizeof kJumpMask / sizeof kJumpMask[0]); i++)
    {
        int32_t v = on ? kJumpMask[i].ours : kJumpMask[i].game, got = 0;
        if (hf->write(g_sm + kJumpMask[i].at, &v, 4) || !ReadAt(g_sm + kJumpMask[i].at, &got, 4) || got != v) bad++;
    }
    g_maskOn = on;
    if (bad) Log("Void Step: %d of the jump's masks could not be %s", bad, on ? "set" : "put back");
}
/* she, or another Nora, is in the air: for so long from now */
static void MaskFor(double seconds) { if (g_now + seconds > g_maskUntil) g_maskUntil = g_now + seconds; MaskSet(1); }
static void MaskFrame(void) { if (g_maskOn && g_now >= g_maskUntil) MaskSet(0); }
/* how far under her feet the ground is (30: farther, or the ray is off) */
static float GroundUnder(uint32_t unit, const float root[3])
{
    static const float down[3] = {0, 0, -1};
    float from[3] = {root[0], root[1], root[2] + 0.6f}, d;
    g_rayBodies = 1;
    d = g_raycast ? RayWith(unit, from, down, 30, 0, 0x80000009u, NULL) : -1;
    g_rayBodies = 0;
    return d < 0 || d > 30 ? 30 : d - 0.6f;
}
/* the way the movement keys point, by her view; 0 with none held */
static int KeysWay(float out[2])
{
    float cam[3], fwd[3], x = 0, y = 0;
    if (!Focused() || !View(cam, fwd, NULL)) return 0;
    float n = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1]);
    if (!(n > 0.01f)) return 0;
    float fx = fwd[0] / n, fy = fwd[1] / n;
    if (GetAsyncKeyState('W') & 0x8000) { x += fx; y += fy; }
    if (GetAsyncKeyState('S') & 0x8000) { x -= fx; y -= fy; }
    if (GetAsyncKeyState('D') & 0x8000) { x += fy; y -= fx; }
    if (GetAsyncKeyState('A') & 0x8000) { x -= fy; y += fx; }
    n = sqrtf(x * x + y * y);
    if (!(n > 0.1f)) return 0;
    out[0] = x / n; out[1] = y / n;
    return 1;
}
static void AirEnd(const char* how, float v)
{
    uint32_t me = atomic_load(&g_avatar);
    if (g_air.me == me && UnitOf(me)) { g_airborne(NULL, me, 0); SendAnim(me, EV_LAND); SendAnim(me, EV_DONE); SendAnim(me, EV_JUMP_DONE); g_air.standAt = g_now + 0.05; }
    if (g_lands++ < 30) Log("Void Step: %s after %.2f s and %d jump%s, going %.1f m/s", how, g_now - g_air.at, g_air.n, g_air.n == 1 ? "" : "s", (double)v);
    g_air.n = 0;
    g_air.spareUntil = g_now + 0.6;
}
static void Jump(void)
{
    uint32_t me = atomic_load(&g_avatar), unit = UnitOf(me);
    float p[3], head[3], way[2], up, cur = sqrtf(g_vel[0] * g_vel[0] + g_vel[1] * g_vel[1]);
    static unsigned told;
    const char* no = NULL;
    if (!g_anim || !g_airborne || !g_setVelocity || !g_wasOk) no = "it is off, see the start of the log";
    else if (!unit || !UnitNode(unit, 0, p) || !UnitNode(unit, NODE_HEAD, head)) no = "her body was not found";
    else if (KbPartParentUnit(unit)) no = "she is riding something";
    else if (!g_air.n)
    {
        if (head[2] - p[2] < 1.15f) no = "she is prone, diving or down";
        else if (GroundUnder(unit, p) > 0.6f || fabsf(g_vel[2]) > 4) no = "she is not on the ground";
        else
        {
            /* a ledge right ahead is the game's own vault, on the same key */
            float cam[3], fwd[3], dir[3] = {0, 0, 0}, low[3] = {p[0], p[1], p[2] + 0.7f};
            if (s_leaveVault && s_keys[3].vk == VK_SPACE && View(cam, fwd, NULL))
            {
                float n = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1]);
                if (KeysWay(way)) { dir[0] = way[0]; dir[1] = way[1]; }
                else if (n > 0.01f) { dir[0] = fwd[0] / n; dir[1] = fwd[1] / n; }
                g_rayBodies = 1;
                float d = RayWith(unit, low, dir, 1.4f, 0, 0x80000009u, NULL);
                g_rayBodies = 0;
                if (d >= 0 && d <= 1.4f) no = "a ledge is in front of her: left to the game's vault";
            }
        }
    }
    else if (g_air.n >= 3 || (g_air.n == 2 && g_charge < 1)) no = g_air.n >= 3 ? "that was the third" : "no charge for a third";
    if (no) { if (told++ < 20) Log("Void Step: no jump, %s", no); return; }
    int first = !g_air.n, run = cur > 1.5f;
    up = sqrtf(2 * 9.81f * (first ? s_jumpHeight : g_air.n == 1 ? s_jumpHeight2 : s_jumpHeight3));
    float v[3] = {g_vel[0], g_vel[1], up};
    if (first && !run && !KeysWay(way)) v[0] = v[1] = 0;
    if (!first && KeysWay(way)) { float sp = fmaxf(cur, s_airSpeed); v[0] = way[0] * sp; v[1] = way[1] * sp; }   /* turned in the air */
    float h = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (h > 9) { v[0] *= 9 / h; v[1] *= 9 / h; }
    if (g_air.n == 2) g_charge = 0;
    g_air.event = run || !first ? EV_JUMP_RUN : EV_JUMP_STAND;
    MaskFor(1);
    if (KbInCoop()) { MsgBurst m = {4, {p[0], p[1], p[2]}, 1, {0, 0, 0}}; KbSend(HF_TO_ALL, MSG_BURST, &m, sizeof m); }
    SendAnim(me, g_air.event);
    g_setVelocity(NULL, me, v);
    g_airborne(NULL, me, 1);
    if (first) { g_air.at = g_now; g_air.me = me; g_air.standAt = 0; }
    memcpy(g_air.from, p, 12);
    memcpy(g_air.v, v, 12);
    g_air.jumpedAt = g_now;
    g_air.againAt = g_now + 0.03;   /* the event a second time lets the arms go back to the weapon (JumpTest) */
    g_air.again = 0;
    g_air.rose = g_air.fell = g_air.held = 0;
    g_jumps[g_air.n]++;
    g_air.n++;
    if (g_jumps[0] + g_jumps[1] + g_jumps[2] <= 40) Log("Void Step: jump %d, %.1f m/s up, %.1f along", g_air.n, (double)up, (double)sqrtf(v[0] * v[0] + v[1] * v[1]));
    WispPuff(p);
}
static struct { int checks, walk; double next; unsigned told; } g_legs;
static void LegsGo(uint32_t me, float v, int walk)
{
    g_legs.walk = walk;
    SendAnim(me, walk ? EV_WALK : EV_IDLE);
    if (walk) SendAnim(me, EV_JOG);
    if (walk && v > 4.6f) SendAnim(me, EV_SPRINT);
}
static void JumpFrame(float dt)
{
    uint32_t me = atomic_load(&g_avatar), unit = UnitOf(me);
    float p[3];
    if (g_charge < 1 && s_jumpRecharge > 0) { g_charge += dt / s_jumpRecharge; if (g_charge > 1) g_charge = 1; }
    if (s_jumpRecharge <= 0) g_charge = 1;
    if (!unit || !UnitNode(unit, 0, p)) { g_wasOk = 0; g_air.n = 0; return; }
    if (g_air.n && g_air.me != me) g_air.n = 0;   /* another Helldiver now: nothing of the old one is touched */
    float lastZ = g_vel[2];
    if (g_wasOk && dt > 1e-4f)
    {
        float k = g_air.n ? 1 : fminf(1, dt / 0.08f);
        for (int i = 0; i < 3; i++) g_vel[i] += k * ((p[i] - g_was[i]) / dt - g_vel[i]);
        if (Dist2(p, g_was) > 25) memset(g_vel, 0, sizeof g_vel);   /* moved, not walked */
    }
    memcpy(g_was, p, 12);
    g_wasOk = 1;
    if (g_air.standAt && g_now >= g_air.standAt && !g_air.n)
    {
        /* by the keys, not her speed alone: with none held she only slides to a stop, and the game, which sent its idle while she was in the
         * air, does not send it again (0.2.1: she walked on the spot) */
        float v = sqrtf(g_vel[0] * g_vel[0] + g_vel[1] * g_vel[1]), way[2];
        g_air.standAt = 0;
        SendAnim(me, EV_STAND);
        LegsGo(me, v, v > 1 && KeysWay(way));
        g_legs.checks = 8;
        g_legs.next = g_now + 0.15;
    }
    /* for a second after: legs that do not fit how she moves are put right (a key let go as she lands, a gamepad) */
    if (g_legs.checks && !g_air.n && g_now >= g_legs.next)
    {
        float v = sqrtf(g_vel[0] * g_vel[0] + g_vel[1] * g_vel[1]);
        g_legs.checks--;
        g_legs.next = g_now + 0.15;
        if (g_legs.walk ? v < 0.3f : v > 1.5f) { LegsGo(me, v, !g_legs.walk); if (g_legs.told++ < 12) Log("Void Step: her legs put right after landing: %s at %.1f m/s", g_legs.walk ? "walking" : "standing", (double)v); }
    }
    if (!g_air.n) return;
    MaskFor(0.5);   /* (past the landing: the layers fade back) */
    if (!g_air.again && g_now >= g_air.againAt) { g_air.again = 1; SendAnim(me, g_air.event); SendAnim(me, EV_IDLE); }   /* idle: the run on layer 0 stops too */
    float t = (float)(g_now - g_air.jumpedAt), vz = g_vel[2], under = GroundUnder(unit, p), flat = sqrtf(g_vel[0] * g_vel[0] + g_vel[1] * g_vel[1]);
    if (p[2] - g_air.from[2] > 0.15f) g_air.rose = 1;
    if (g_air.rose && vz < -0.5f) g_air.fell = 1;
    /* held up by something: she no longer falls faster each frame, and hardly moves up or down */
    if (t > 0.12f && dt > 1e-4f && (vz - lastZ) / dt > -3 && fabsf(vz) < 1) g_air.held++; else g_air.held = 0;
    if (g_air.fell && t > 0.2f && under < 0.08f - vz * 0.05f) AirEnd("landed", flat);
    else if (g_air.held >= 3) AirEnd("caught by the ground", flat);
    else if (g_now - g_air.at > 8) AirEnd("8 s in the air: let go", flat);
}
/* a hit on her that is her own landing: her jumps do not hurt her */
static int JumpSpares(const HfDamageEvent* d) { return (g_air.n || g_now < g_air.spareUntil) && GuardLanding(d); }
static void JumpForget(void) { MaskSet(0); g_maskUntil = 0; memset(&g_air, 0, sizeof g_air); g_wasOk = 0; memset(g_vel, 0, sizeof g_vel); g_charge = 1; }
