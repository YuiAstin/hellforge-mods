/* Weak spots: the parts of an enemy that pass on more than the damage they take to its main health (a Charger's rear,
 * a tank's vent), and those whose loss kills it and that are the softest way in: less armoured than its toughest part,
 * or, where all are alike, the one with the least health (a trooper's head). From the game's own health records,
 * read once a kind on the game thread. The hit hook gives each hit's part by name; the damage event names none, so the
 * two are matched by target and place. */
#define WEAK_KINDS 256
#define WEAK_PARTS 16
typedef struct { uint64_t res; int n; uint32_t part[WEAK_PARTS]; } WeakKind;
static WeakKind g_weak[WEAK_KINDS];
static _Atomic int g_nweak;
static const WeakKind* WeakOf(uint64_t res)
{
    int n = atomic_load(&g_nweak);
    for (int i = 0; i < n; i++) if (g_weak[i].res == res) return &g_weak[i];
    return NULL;
}
static void WeakLearn(uint64_t res)
{
    int at = atomic_load(&g_nweak);
    if (!res || at >= WEAK_KINDS || WeakOf(res)) return;
    WeakKind* k = &g_weak[at];
    uint32_t stride = 0;
    uintptr_t rec = hf->component_record("HealthComponentData", res, &stride);
    memset(k, 0, sizeof *k);
    k->res = res;
    struct { uint32_t name, armour; int32_t hp; int fatal; float share; } z[38];
    int nz = 0, more = 0;
    uint32_t top = 0;
    int32_t least = INT32_MAX;
    for (int i = 0; rec && stride >= 0x208 + 38 * 0x228 && i < 38; i++)
    {
        uint8_t r[0x228];
        if (!ReadAt(rec + 0x208 + 0x228u * (unsigned)i, r, sizeof r) || !Word(r + 0x1C8)) break;   /* no pieces: the last one */
        z[nz].name = Word(r + 0x60); z[nz].armour = Word(r + 0xD8); z[nz].hp = (int32_t)Word(r + 0xE8);
        z[nz].fatal = r[0xF1] || r[0xF2] || r[0xF3] || r[0xF4];
        memcpy(&z[nz].share, r + 0xF8, 4);   /* how much of its damage reaches the main health */
        if (!isfinite(z[nz].share)) z[nz].share = 0;
        if (z[nz].armour > top) top = z[nz].armour;
        if (z[nz].fatal && z[nz].hp > 0 && z[nz].hp < least) least = z[nz].hp;
        nz++;
    }
    for (int i = 0; i < nz && k->n < WEAK_PARTS; i++)
    {
        int over = z[i].share > 1.001f;
        more += over;
        if (over || (z[i].fatal && (z[i].armour < top || z[i].hp == least))) k->part[k->n++] = z[i].name;
    }
    /* no softer way in (a Gunship: one part kills it, as armoured as the rest): any part whose loss kills it */
    for (int i = 0; i < nz && !k->n; i++)
        if (z[i].fatal) for (int j = i; j < nz && k->n < WEAK_PARTS; j++) if (z[j].fatal) k->part[k->n++] = z[j].name;
    atomic_store(&g_nweak, at + 1);
    static unsigned told;
    if (nz && told++ < 40) Log("weak spots of %016llx: %d of its %d parts (%d pass on more than their damage)", (unsigned long long)res, k->n, nz, more);
}
static void WeakFrame(void)
{
    static int at;
    for (int n = 0; n < 64; n++, at = (at + 1) % FOES) if (g_foe[at]) WeakLearn(g_foeRes[at]);
}
#define WEAK_HITS 64
static struct { _Atomic uint32_t target; float at[3]; uint32_t part; unsigned long long ms; } g_weakHit[WEAK_HITS];
static _Atomic unsigned g_weakNext;
/* the hit hook: what part each hit of hers met (hit +0x20 target, +0x34 place, +0x7C the part's name) */
static void NoteHitPart(const uint8_t* h)
{
    unsigned i = atomic_fetch_add(&g_weakNext, 1) % WEAK_HITS;
    atomic_store(&g_weakHit[i].target, 0);
    memcpy(g_weakHit[i].at, h + 0x34, 12);
    g_weakHit[i].part = Word(h + 0x7C);
    g_weakHit[i].ms = GetTickCount64();
    atomic_store(&g_weakHit[i].target, Word(h + 0x20));
}
static int WeakSpot(const HfDamageEvent* d)
{
    uint8_t id[24];
    const WeakKind* k = Descriptor(d->target, id) ? WeakOf(Quad(id)) : NULL;
    unsigned long long now = GetTickCount64();
    for (int i = 0; k && i < WEAK_HITS; i++)
    {
        if (atomic_load(&g_weakHit[i].target) != d->target || now - g_weakHit[i].ms > 400 || memcmp(g_weakHit[i].at, d->position, 12)) continue;
        for (int j = 0; j < k->n; j++) if (k->part[j] == g_weakHit[i].part) return 1;
        return 0;
    }
    return 0;
}
