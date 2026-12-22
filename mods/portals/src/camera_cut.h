/* A clean camera cut for a teleport: without it the game's camera glides after the Helldiver, through everything between.
 *
 * The camera is a unit of the main world, and the game sets its pose before the engine's script render step. From the
 * teleport until the game's own camera has caught up, that unit is put, before each frame, where the camera would be
 * beside her: the place it had to her as she left, turned with the view, so looking around works throughout. Then it is
 * handed back over CUT_BACK seconds. Only the camera's place is written, never its rotation, and only while a cut runs.
 *
 * CameraCutInstall() once, after game and exe are set; CameraCutBegin(at) right before she is moved, with where she stands.
 * If anything is missing the cut stays off and the camera glides as before.
 *
 * Played: in a test mod on the super destroyer, 600 m each way; the game's camera caught up after 0.53 to 0.56 s.
 * That the camera can be moved at the render step was learned from HellForge's terminal camera (SkyeShade/HellForge,
 * native/mod-loader/terminal_camera.c, GPL-3.0; read for the method, none of its code is here).
 * Include after the kit base's kb_core.h and kb_player.h. */
#ifndef CAMERA_CUT_H
#define CAMERA_CUT_H

#define CUT_NEAR 1.0f       /* metres: the game's camera has caught up */
#define CUT_BACK 0.4f       /* seconds to hand it back */
#define CUT_LONGEST 6.0f    /* seconds: handed back whatever the game's camera does */
#define CUT_BESIDE 15.0f    /* metres: a camera further from her than this as she leaves is left alone */
#define CUT_SETTLE 0.3f     /* seconds: she is moved an update or two after the call, and the camera is beside her until then */
#define WORLD_UNIT_COUNT 0x2305B8u
#define WORLD_UNITS 0x2305C0u
#define WORLD_RENDER_POSE 0x230920u   /* the last render pose: rows right, forward, up, position */

typedef uint64_t (*CutStepFn)(void* app);
static CutStepFn s_cutStep;
static HfFn_MainWorld s_cutWorld;
static HfFn_UnitFromHandle s_cutUnit;
static HfFn_UnitSetLocalPose s_cutSetPose;
static HfFn_UpdateUnit s_cutUpdate;
static uintptr_t s_cutExeEnd;
static struct { int on; uint32_t camera; float local[3], time, back, farthest; ULONGLONG last; } g_cut;   /* on 1: held, 2: handed back */

/* a unit's own function from its table, only when it is the engine's code */
static uintptr_t CutMethod(uintptr_t unit, uint32_t entry)
{
    uintptr_t table = Pointer(unit), f = table ? Pointer(table + entry) : 0;
    return f >= exe && f < s_cutExeEnd ? f : 0;
}
/* where a unit's root pose is */
static uintptr_t CutPose(uintptr_t unit)
{
    uintptr_t f = CutMethod(unit, 0xE8), graph = f ? ((uintptr_t (*)(uintptr_t))f)(unit) : 0;
    return graph ? Pointer(graph + 0x20) : 0;
}
/* the unit with a camera nearest the last frame's view, within a metre (0: none) */
static uint32_t CutFindCamera(void)
{
    uintptr_t world = (uintptr_t)s_cutWorld(), units = world ? Pointer(world + WORLD_UNITS) : 0;
    uint32_t count, best = 0;
    float view[16], nearest = 1;
    if (!units || !ReadAt(world + WORLD_UNIT_COUNT, &count, 4) || count > 20000 || !ReadAt(world + WORLD_RENDER_POSE, view, sizeof view)) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t unit = Pointer(units + 8u * (uintptr_t)i), cameras = unit ? CutMethod(unit, 0x160) : 0;
        uint32_t handle;
        float pose[12];
        if (!cameras || !ReadAt(unit + 8, &handle, 4) || !handle || (uintptr_t)s_cutUnit(handle) != unit || ((int (*)(uintptr_t))cameras)(unit) <= 0) continue;
        uintptr_t at = CutPose(unit);
        if (!at || !ReadAt(at, pose, sizeof pose)) continue;
        float d = Dist2(pose + 9, view + 12);
        if (d < nearest) { nearest = d; best = handle; }
    }
    return best;
}
static void CameraCutBegin(const float at[3])
{
    float pose[12], local[3] = {0, 0, 0};
    if (!s_cutStep) return;
    if (g_cut.on)   /* gone again before the last cut was over: the game's camera is still far off, so the place is kept */
    {
        g_cut.on = 1;
        g_cut.time = g_cut.back = 0;
        return;
    }
    uint32_t camera = CutFindCamera();
    uintptr_t unit = camera ? (uintptr_t)s_cutUnit(camera) : 0, from = unit ? CutPose(unit) : 0;
    if (!from || !ReadAt(from, pose, sizeof pose) || !(Dist2(pose + 9, at) < CUT_BESIDE * CUT_BESIDE)) { Log("no camera beside her: no cut this time"); return; }
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 3; k++) local[i] += pose[3 * i + k] * (pose[9 + k] - at[k]);
    memset(&g_cut, 0, sizeof g_cut);
    memcpy(g_cut.local, local, sizeof local);
    g_cut.camera = camera;
    g_cut.last = GetTickCount64();
    g_cut.on = 1;
}
/* this frame's place for the camera, from the game's own pose and where she is (0: the cut is over) */
static int CutPlace(const float* pose, const float* me, float dt, float out[3])
{
    float want[3], share = 1;
    for (int k = 0; k < 3; k++)
    {
        want[k] = me[k];
        for (int i = 0; i < 3; i++) want[k] += pose[3 * i + k] * g_cut.local[i];
    }
    float behind = Dist2(want, pose + 9);
    g_cut.time += dt;
    if (behind > g_cut.farthest) g_cut.farthest = behind;
    if (g_cut.on == 1 && ((g_cut.time > CUT_SETTLE && behind < CUT_NEAR * CUT_NEAR) || g_cut.time > CUT_LONGEST))
    {
        static unsigned told;
        g_cut.on = 2;
        if (told++ < 40)
            Log("camera cut: the game's camera was up to %.0f m behind and %s after %.2f s", (double)sqrtf(g_cut.farthest),
                g_cut.time > CUT_LONGEST ? "had not caught up" : "caught up", (double)g_cut.time);
    }
    else if (g_cut.on == 2)
    {
        g_cut.back += dt;
        if (g_cut.back >= CUT_BACK) { g_cut.on = 0; return 0; }
        share = 1 - g_cut.back / CUT_BACK;
        share = share * share * (3 - 2 * share);
    }
    for (int k = 0; k < 3; k++) out[k] = pose[9 + k] + (want[k] - pose[9 + k]) * share;
    return 1;
}
static void CutFrame(void)
{
    static _Alignas(16) float pose[16];
    ULONGLONG now = GetTickCount64();
    float dt = (float)(now - g_cut.last) / 1000.0f, me[3], place[3];
    g_cut.last = now;
    void* unit = s_cutUnit(g_cut.camera);
    uintptr_t at = unit ? CutPose((uintptr_t)unit) : 0;
    if (!at || !PlayerPose(me, NULL) || !ReadAt(at, pose, sizeof pose)) { g_cut.on = 0; return; }
    if (!CutPlace(pose, me, dt, place)) return;
    memcpy(pose + 9, place, sizeof place);
    s_cutSetPose(g_cut.camera, 0, pose);
    s_cutUpdate(s_cutWorld(), unit);
}
static uint64_t CutStepDetour(void* app)
{
    if (g_cut.on) CutFrame();
    return s_cutStep(app);
}
static void CameraCutInstall(void)
{
    size_t size = 0;
    uintptr_t base = hf->module_base("helldivers2.exe", &size);
    uintptr_t step = (uintptr_t)hf_fn_EngineRenderStep(self);
    s_cutExeEnd = base + size;
    s_cutWorld = hf_fn_MainWorld(self);
    s_cutUnit = hf_fn_UnitFromHandle(self);
    s_cutSetPose = hf_fn_UnitSetLocalPose(self);
    s_cutUpdate = hf_fn_UpdateUnit(self);
    if (!base || !step || !s_cutWorld || !s_cutUnit || !s_cutSetPose || !s_cutUpdate || hf->hook_ex(self, step, (void*)CutStepDetour, (void**)&s_cutStep, 0)) s_cutStep = NULL;
    Log("camera cut: %s", s_cutStep ? "ready" : "off (the camera glides through a portal)");
}

#endif
