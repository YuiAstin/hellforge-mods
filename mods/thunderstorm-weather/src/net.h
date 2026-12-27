/* Thunderstorm Weather: the host's bolts on the other machines. Included by thunderstorm_weather.c. The game itself
 * sends the storm (an entity it replicates); a bolt's spot, warning and time are the host's word to the others, who
 * draw it. Its blast travels as the game's own explosions do (TellBlast). */
typedef struct BoltWord { uint32_t tag, size; float pos[3], delay, warn; } BoltWord;
#define BOLT_TAG 0x544C4F42u   /* "BOLT" */
static void TellBolt(const Bolt* b, double delay, double warn)
{
    static unsigned told;
    if (!hf->send || Role() != HF_SESSION_HOST) return;
    BoltWord w = {BOLT_TAG, (uint32_t)b->size, {b->pos[0], b->pos[1], b->pos[2]}, (float)delay, (float)warn};
    if (hf->send(self, HF_TO_ALL, &w, sizeof w) && told++ < 3) Log("co-op: a bolt was not sent (HellForge's log says why)");
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* m = (const HfMessageEvent*)info;
    BoltWord w;
    if (!g_inMission || Role() != HF_SESSION_JOINER || m->bytes != sizeof w) return;
    memcpy(&w, m->data, sizeof w);
    if (w.tag != BOLT_TAG || w.size >= SIZES || !isfinite(w.pos[0]) || !isfinite(w.pos[1]) || !isfinite(w.pos[2]) ||
        !(w.delay >= 0 && w.delay <= 30) || !(w.warn >= 0 && w.warn <= 30) || g_nbolts >= (int)(sizeof g_bolts / sizeof g_bolts[0])) return;
    Bolt* b = &g_bolts[g_nbolts++];
    *b = (Bolt){g_clock + (double)w.delay + (double)w.warn, (int)w.size, {w.pos[0], w.pos[1], w.pos[2]}, 0, 1, 1};
    if (w.warn > 0) AddWarn(b->pos, g_clock + (double)w.delay, b->at);
}
