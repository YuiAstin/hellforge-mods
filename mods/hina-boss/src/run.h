/* Whenever she goes fast, her dodge and the rush of Skybound, she runs like a ninja: leaning in, arms and gun swept back.
 * The legs and the lean are a clip (`run` of animations/hina.json), started and stopped by an animation event; the arms are
 * kRun of arms.h. Every machine does it for itself, from how fast she goes. Floating from spot to spot (6 m/s) is no run. */
#define RUN_FROM 14.0f   /* m/s */
#define RUN_SKY 5.0f     /* the same in Skybound: its rush goes at sky_speed, 14 */
#define RUN_IN 14.0f     /* how fast the arms go there and back, parts a second */
#define RUN_OUT 6.0f
static struct { float part, at[3], since; int on, have; } g_run;
static int g_runs;
static int RunWanted(float v);   /* lobby.h */
/* her own unit's machine, on this machine only: the engine's trigger that guard.h found */
static void RunEvent(uint32_t unit, const char* name) { if (s_trig) s_trig(unit, Thin(name), 0, 0); }
static void RunFrame(uint32_t unit, float dt)
{
    float p[3];
    float v = 0;
    if (UnitNode(unit, 0, p) && dt > 0)
    {
        v = g_run.have ? sqrtf((p[0] - g_run.at[0]) * (p[0] - g_run.at[0]) + (p[1] - g_run.at[1]) * (p[1] - g_run.at[1])) / dt : 0;
        memcpy(g_run.at, p, sizeof p);
        g_run.have = 1;
    }
    int fast = RunWanted(v);
    g_run.since = fast ? 0 : g_run.since + dt;
    int on = fast || (g_run.on && g_run.since < 0.06f);   /* not let go of for one slow frame */
    if (on != g_run.on) { g_run.on = on; RunEvent(unit, on ? "yui_run" : "yui_stop"); if (on && !g_runs++) Log("her first run"); }
    g_run.part += (on ? RUN_IN : -RUN_OUT) * dt;
    g_run.part = g_run.part < 0 ? 0 : g_run.part > 1 ? 1 : g_run.part;
}
