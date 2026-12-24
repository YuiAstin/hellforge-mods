/* Every Helldiver in the lobby, as this machine's game holds them. */
#define PLAYER_LIST 0x3326468   /* game.dll: +0x84 how many; a slot's peer at +0x2C8 (0x38 apart), its Helldiver's network id at +0x3A8 (0x20 apart) */
#define LOCAL_USER 0x347CEF0    /* game.dll: +0xB398 this machine's player's peer */
#define PLAYERS 4
typedef struct { uint64_t peer; uint32_t entity; int local; } Player;
static Player g_player[PLAYERS];
static int g_players;
static int AvatarEntity(uint32_t e) { uint8_t d[24]; return e && Descriptor(e, d) && Quad(d) == AVATAR; }
static uint32_t EntityOfNet(uint32_t net) { return NetOk(net) ? hf->entity_of_network(self, net) : 0; }
/* an entity's network id: the same on every machine */
static uint32_t NetOf(uint32_t e) { uint8_t d[24]; return e && Descriptor(e, d) ? Word(d + 16) : 0; }
static uint64_t MyPeer(void) { uint64_t peer = 0; uintptr_t user = Pointer(game + LOCAL_USER); return user && ReadAt(user + 0xB398, &peer, 8) ? peer : 0; }
static void PlayersFrame(void)
{
    uintptr_t list = Pointer(game + PLAYER_LIST);
    uint64_t mine = MyPeer();
    uint32_t n = 0, net = 0;
    g_players = 0;
    if (!list || !ReadAt(list + 0x84, &n, 4) || n > PLAYERS) return;
    for (uint32_t i = 0; i < n; i++)
    {
        Player* p = &g_player[g_players];
        if (!ReadAt(list + 0x2C8 + 0x38u * i, &p->peer, 8) || !p->peer || !ReadAt(list + 0x3A8 + 0x20u * i, &net, 4)) continue;
        p->entity = EntityOfNet(net);
        if (!AvatarEntity(p->entity)) continue;   /* not spawned, or waiting to be */
        p->local = p->peer == mine;
        if (p->local) { atomic_store(&g_avatar, p->entity); g_avatarNet = net; }
        g_players++;
    }
}
static const Player* PlayerOf(uint32_t e)
{
    for (int i = 0; i < g_players; i++) if (g_player[i].entity == e) return &g_player[i];
    return NULL;
}
static int PosOf(uint32_t e, float out[3]) { uint8_t d[24]; return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, out); }
/* one of the living, near `at`: any of them, or the nearest */
static uint32_t AnyPlayer(const float at[3], float reach, int nearest)
{
    uint32_t found[PLAYERS], best = 0;
    float p[3], bd = reach * reach;
    int n = 0;
    for (int i = 0; i < g_players; i++)
    {
        uint32_t e = g_player[i].entity;
        if (!Alive(e) || !PosOf(e, p)) continue;
        float d = Dist2(p, at);
        if (d > reach * reach) continue;
        found[n++] = e;
        if (d < bd) { bd = d; best = e; }
    }
    return nearest || !n ? best : found[rand() % n];
}
/* the way a Helldiver faces, flat: what this player aims at, or the way another's body is turned */
static int Facing(uint32_t e, float out[2])
{
    const Player* p = PlayerOf(e);
    float at[3], aim[3];
    uint32_t unit = UnitOf(e);
    if (!p || !(p->local ? PlayerPose(at, aim) : KbOffLive(unit))) return 0;
    if (!p->local) { const float* w = kb_offWorldPose(unit, 0); if (!w) return 0; aim[0] = w[4]; aim[1] = w[5]; }
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (!(n > 0.05f)) return 0;
    out[0] = aim[0] / n; out[1] = aim[1] / n;
    return 1;
}
/* lying down: the head low over the feet (a dive too) */
static int LyingDown(uint32_t e)
{
    float feet[3], head[3];
    uint32_t u = UnitOf(e);
    return u && UnitNode(u, 0, feet) && UnitNode(u, NODE_HEAD, head) && head[2] - feet[2] < c_prone;
}
/* where to aim at a body: its middle, a metre under where a round should go */
static int BodyCentre(uint32_t unit, float out[3])
{
    uintptr_t o = UnitObject(unit), nodes;
    uint32_t count = 0;
    static float m[128 * 16];
    if (!o || !ReadAt(o + 0x70, &count, 4) || !count || count > 4096 || !(nodes = Pointer(o + 0x88))) return 0;
    if (count > 128) count = 128;
    if (!ReadAt(nodes, m, (size_t)count * 64)) return 0;
    float sum[3] = {0, 0, 0};
    int used = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        const float* t = m + 16 * i + 12;
        if (!isfinite(t[0]) || !isfinite(t[1]) || !isfinite(t[2]) || fabsf(t[0] - m[12]) > 15 || fabsf(t[1] - m[13]) > 15 || fabsf(t[2] - m[14]) > 15) continue;
        for (int k = 0; k < 3; k++) sum[k] += t[k];
        used++;
    }
    if (!used) return 0;
    for (int k = 0; k < 3; k++) out[k] = sum[k] / used;
    out[2] -= 1.0f;
    return 1;
}
static int AimAt(uint32_t e, float out[3])
{
    uint8_t d[24];
    if (!e || !Descriptor(e, d)) return 0;
    if (Quad(d) == AVATAR) return UnitNode(Word(d + 12), 0, out);
    return BodyCentre(Word(d + 12), out) || UnitNode(Word(d + 12), 0, out);
}
