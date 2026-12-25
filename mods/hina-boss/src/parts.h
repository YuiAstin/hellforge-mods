/* Her parts: what a hit on her is worth, by where it lands. The rules are the game's own for big enemies: a part has
 * health of its own, and passes on a share of what it takes, never more than it had left.
 *
 *   body     everything not named here, and every blast and burn: counts in full
 *   head     counts head_bonus more, on at most head_health of one hit
 *   limbs    two arms, two legs: limb_health each, of which limb_share reaches her; once broken they count as body
 *
 * One round through several parts counts once among the body, the head and broken limbs (the most of them), and once more in
 * each whole limb. The limbs' health is the host's; g_state.broken tells the others. */
#define LIMBS 4
enum { PART_BODY = -2, PART_HEAD = -1 };   /* 0..3: the limbs */
static const char *const kLimb[LIMBS] = {"left arm", "right arm", "left leg", "right leg"};
static int c_headHealth = 2000, c_limbHealth = 2000;
static float c_headBonus = 0.5f, c_limbShare = 0.5f;
/* what one machine's player did to her since the last word: what counts at once, and what each whole limb took */
typedef struct { float body, limb[LIMBS]; uint32_t hits; } NetHit;
static int HitAny(const NetHit* h) { float a = h->body; for (int i = 0; i < LIMBS; i++) a += h->limb[i]; return a > 0; }
static int HitSane(const NetHit* h)
{
    if (!isfinite(h->body) || h->body < 0 || h->body > 1e6f || h->hits > 1000) return 0;
    for (int i = 0; i < LIMBS; i++) if (!isfinite(h->limb[i]) || h->limb[i] < 0 || h->limb[i] > 1e6f) return 0;
    return HitAny(h);
}
static uint32_t Thin(const char* s);
/* the part by the name of the hit body's piece */
static int PartNamed(uint32_t name)
{
    static const struct { const char* piece; int part; } kPieces[] = {
        {"head", PART_HEAD}, {"neck", PART_HEAD}, {"l_clavicle", 0}, {"l_shoulder", 0}, {"l_elbow", 0}, {"l_hand", 0}, {"r_clavicle", 1}, {"r_shoulder", 1}, {"r_elbow", 1}, {"r_hand", 1},
        {"l_thigh", 2}, {"l_knee", 2}, {"l_foot", 2}, {"l_ball", 2}, {"r_thigh", 3}, {"r_knee", 3}, {"r_foot", 3}, {"r_ball", 3}};
    static uint32_t names[sizeof kPieces / sizeof kPieces[0]];
    for (size_t i = 0; name && i < sizeof kPieces / sizeof kPieces[0]; i++)
    {
        if (!names[i]) names[i] = Thin(kPieces[i].piece);
        if (names[i] == name) return kPieces[i].part;
    }
    return PART_BODY;
}
/* the piece a hit names, by the same two calls the game makes as it reads the hit (0x12A7D7C) */
static uint32_t PieceName(uint32_t piece)
{
    typedef int (*OkFn)(uint32_t);
    typedef uint32_t (*NameFn)(uint32_t);
    uintptr_t api = piece != UINT32_MAX ? Pointer(game + 0x3326338) : 0, ok = api ? Pointer(api + 0x18) : 0, name = api ? Pointer(api + 0x78) : 0;
    return ok && name && ((OkFn)ok)(piece) ? ((NameFn)name)(piece) : 0;
}
