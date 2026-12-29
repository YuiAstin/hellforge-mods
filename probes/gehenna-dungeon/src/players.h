/* Every Helldiver in the lobby, as this machine's game holds them. */
#define PLAYER_LIST 0x3326468   /* game.dll: +0x84 how many; a slot's peer at +0x2C8 (0x38 apart), its Helldiver's network id at +0x3A8 (0x20 apart) */
#define LOCAL_USER 0x347CEF0    /* game.dll: +0xB398 this machine's player's peer */
#define PLAYERS 4
typedef struct { uint64_t peer; uint32_t entity; int local; } Player;
static Player g_player[PLAYERS];
static int g_players;
static int AvatarEntity(uint32_t e) { uint8_t d[24]; return e && Descriptor(e, d) && Quad(d) == AVATAR; }
static uint32_t EntityOfNet(uint32_t net) { return NetOk(net) ? hf->entity_of_network(self, net) : 0; }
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
static int PosOf(uint32_t e, float out[3]) { uint8_t d[24]; return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, out); }
