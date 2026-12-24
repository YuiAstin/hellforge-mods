/* What the lobby's copies of the mod tell each other.
 *
 * The host's game runs her: where she goes, what she does next, her health. Every game fires its own copy of her rounds
 * from one description of each volley, and only the copy on a player's own machine can hurt that player: that is how the
 * game treats every enemy's shots. The other way round, the shooter's machine decides a hit on her, so each game counts its
 * own player's and reports the sum. Her state is a row of the host's shared table, so a late joiner has it too. */
#define NET_MAGIC 0x32424E48u   /* "HNB2" */
enum { M_POSE = 1, M_VOLLEY, M_STOP, M_HEAD, M_THROW, M_THROWN, M_SMOKE, M_HIT };
typedef struct { uint32_t magic, fight, kind; } NetHead;
typedef struct { float at[3], yaw; uint32_t target; } NetPose;
typedef struct { uint32_t target; float up; } NetThrow;
typedef struct { float amount; uint32_t hits; } NetHit;
static uint32_t Role(void) { HfSession s = {0}; hf->session(self, &s); return s.role; }
static int g_lead = 1;     /* this machine runs her: solo or the host */
static int g_lobby;        /* there is somebody to tell */
static unsigned g_netSent, g_netLost;
static void Tell(uint64_t to, uint32_t kind, const void* body, uint32_t bytes)
{
    uint8_t m[sizeof(NetHead) + 64];
    NetHead h = {NET_MAGIC, g_boss.fight, kind};
    if (!g_lobby || bytes > 64) return;
    memcpy(m, &h, sizeof h);
    if (bytes) memcpy(m + sizeof h, body, bytes);
    if (hf->send(self, to, m, (uint32_t)sizeof h + bytes)) g_netLost++; else g_netSent++;
}
