/* Coming back: a respawn always lands in one of the open yards, never on a roof, on a wall or between two of them.
 *
 *   the host      picks each respawn's place and sends it to everyone (game.dll+0xBE1920, rpc_from_host_respawn): made the yard on
 *                 the way to where it would have been
 *   each machine  keeps the player pods it flies over that yard however they are steered, lets supply and sentry pods through a
 *                 room's roof to the floor under it, and sets its own Helldiver back into a yard if it ever stands off the dungeon's
 *                 ground (blown over a wall, a kit's blink) */
#define RESPAWN_SEND 0xBE1920u
#define YARD_EDGE 5.0f      /* how far from the walls a pod comes down */
#define SLOT_AT 0x10Cu      /* the player list: where a slot's next pod goes, 0x70 a slot; the game empties it as the pod leaves */
#define PODS 0x3326D58u     /* the pods: +0x2C how many, +0x58 descriptors, +0x68 records of 0xA0 bytes: +0 state (1 falling, 2 down), +4 its place, +0x2C where it is meant
                               * to land, +0x44 its sideways speed; +0x70 what goes out to the others, 0x14 bytes each: +4 its place, the one that counts */
#define PLAYER_POD UINT64_C(0xEF9EB729A9D6D849)
#define ROOF_TOP 11.0f
typedef void (*RespawnFn)(uint64_t a, uint32_t who, const float* at, uint32_t entity, uint64_t b, uint64_t entity2, uint64_t c);
static RespawnFn s_respawn;
static struct { float off, fell; int told; } g_lost;

static int In(const float r[4], const float p[3], float edge) { return p[0] > r[0] + edge && p[1] > r[1] + edge && p[0] < r[2] - edge && p[1] < r[3] - edge; }
static int OnGround(const float p[3], float slack)
{
    for (int i = 0; i < COUNT_OF(kFree); i++) if (In(kFree[i], p, -slack)) return 1;
    return 0;
}
/* 0 Great Court, 1 Kitchen Court (the way in: cafeteria, training hall, saloon), 2 Stable Court (the way back: Great Hall, library) */
static int YardFor(const float p[3])
{
    if (p[0] < -30 || (p[1] > 44 && p[1] < 93 && p[0] < 30)) return 2;
    if (p[0] > 30 || p[1] >= 93) return 1;
    return 0;
}
/* into the yard, YARD_EDGE from its walls; a place that was in another room goes to its middle, a few metres apart from the last one */
static int IntoYard(float p[3])
{
    static int turn;
    int y = YardFor(p);
    const float* r = kFree[y];
    if (In(r, p, YARD_EDGE)) return y;
    if (!In(r, p, 0))
    {
        static const float apart[4][2] = {{-4, -4}, {4, 4}, {4, -4}, {-4, 4}};
        p[0] = (r[0] + r[2]) / 2 + apart[turn % 4][0];
        p[1] = (r[1] + r[3]) / 2 + apart[turn % 4][1] - (y == 0 ? 10.0f : 0);   /* the shuttle's place is north of the middle */
        turn++;
    }
    for (int i = 0; i < 2; i++) p[i] = fminf(fmaxf(p[i], r[i] + YARD_EDGE), r[i + 2] - YARD_EDGE);
    p[2] = 0;
    return y;
}
static struct { float was[3], made[3]; } g_sent[PLAYERS];
static unsigned g_sents;
/* the places kept for the next pods: the host's own copies are the game's, so they are put right here */
static void SlotsFrame(void)
{
    uintptr_t list = Pointer(game + PLAYER_LIST);
    for (uint32_t i = 0; list && i < PLAYERS; i++)
    {
        float q[3];
        uintptr_t at = list + SLOT_AT + 0x70u * i;
        if (!ReadAt(at, q, 12) || (q[0] == 0 && q[1] == 0 && q[2] == 0) || In(kFree[YardFor(q)], q, YARD_EDGE - .1f)) continue;
        int k = 0;
        while (k < PLAYERS && memcmp(g_sent[k].was, q, 12)) k++;
        if (k < PLAYERS) memcpy(q, g_sent[k].made, 12); else IntoYard(q);
        memcpy((void*)at, q, 12);
        Log("a pod's place put right: %.0f %.0f", (double)q[0], (double)q[1]);
    }
}
static void Respawn(uint64_t a, uint32_t who, const float* at, uint32_t entity, uint64_t b, uint64_t entity2, uint64_t c)
{
    float p[3];
    if (g_blank && g_walls.done && ReadAt((uintptr_t)at, p, 12))
    {
        float was[3];
        memcpy(was, p, 12);
        int y = IntoYard(p);
        Log("a respawn at %.0f %.0f, made %.0f %.0f (%s Court)", (double)was[0], (double)was[1], (double)p[0], (double)p[1], y == 0 ? "Great" : y == 1 ? "Kitchen" : "Stable");
        memcpy(g_sent[g_sents % PLAYERS].was, was, 12);
        memcpy(g_sent[g_sents++ % PLAYERS].made, p, 12);
        s_respawn(a, who, p, entity, b, entity2, c);
        return;
    }
    s_respawn(a, who, at, entity, b, entity2, c);
}
/* the pods this machine flies */
static void PodsFrame(void)
{
    static uint32_t told[4], turn;
    uintptr_t m = Pointer(game + PODS), all = m ? Pointer(m + 0x58) : 0, records = m ? Pointer(m + 0x68) : 0, sent = m ? Pointer(m + 0x70) : 0;
    uint32_t n = 0;
    if (!all || !records || !sent || !ReadAt(m + 0x2C, &n, 4) || n > 128) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uint8_t d[24];
        uint32_t state = 0;
        float p[3], to[3];
        uintptr_t dp = Pointer(all + 8u * i), r = records + 0xA0u * i, net = sent + 0x14u * i;
        if (!dp || !ReadAt(dp, d, 24) || !(Word(d + 20) & 1) || !ReadAt(r, &state, 4) || state != 1 || !ReadAt(net + 4, p, 12) || !ReadAt(r + 0x2C, to, 12)) continue;
        uint32_t e = Word(d + 8);
        int known = 0;
        for (int k = 0; k < 4; k++) if (told[k] == e) known = 1;
        if (Quad(d) == PLAYER_POD)
        {
            const float* y = kFree[YardFor(to)];
            float q[2] = {fminf(fmaxf(p[0], y[0] + YARD_EDGE), y[2] - YARD_EDGE), fminf(fmaxf(p[1], y[1] + YARD_EDGE), y[3] - YARD_EDGE)};
            if (q[0] == p[0] && q[1] == p[1]) continue;
            float push[2];
            ReadAt(r + 0x44, push, 8);
            for (int k = 0; k < 2; k++) if (q[k] != p[k]) push[k] = 0;
            memcpy((void*)(r + 0x44), push, 8);
            memcpy((void*)(net + 4), q, 8);
            memcpy((void*)(r + 4), q, 8);
            if (!known) { told[turn++ % 4] = e; Log("a pod steered to %.0f %.0f, %.0f m up: kept over the yard", (double)p[0], (double)p[1], (double)p[2]); }
        }
        else if (p[2] < ROOF_TOP + 14 && p[2] > ROOF_TOP - 2 && OnGround(p, 0) && !In(kFree[0], p, 0) && !In(kFree[1], p, 0) && !In(kFree[2], p, 0))
        {
            float under = 7;
            memcpy((void*)(net + 12), &under, 4);
            memcpy((void*)(r + 12), &under, 4);
            if (!known) { told[turn++ % 4] = e; Log("a pod over a room at %.0f %.0f: through its roof", (double)p[0], (double)p[1]); }
        }
    }
}
/* this machine's own Helldiver: standing off the ground, or up on a roof, for a second, and it is put into the nearest yard */
static void LostFrame(float dt)
{
    uint32_t me = atomic_load(&g_avatar);
    float p[3], still[3] = {0};
    if (!me || !g_setPosition || !Alive(me) || !PosOf(me, p)) { g_lost.off = 0; return; }
    if ((OnGround(p, .4f) && p[2] < 9.3f) || p[2] > 40) { g_lost.off = 0; return; }   /* (higher: still coming down) */
    if ((g_lost.off += dt) < 1.5f) return;
    float to[3] = {p[0], p[1], 0};
    IntoYard(to);
    to[2] = .3f;
    g_setPosition(NULL, me, to);
    g_setVelocity(NULL, me, still);
    g_lost.off = 0;
    Log("this Helldiver stood at %.1f %.1f %.1f, off the dungeon's ground: put at %.0f %.0f", (double)p[0], (double)p[1], (double)p[2], (double)to[0], (double)to[1]);
}
