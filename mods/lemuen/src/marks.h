/* Persecution: her marks, by watching, by the crosshair and by the players' pings. Included by lemuen.c after its reads and
 * parts.h; test/marks_test.c runs this file on a made-up game. */
#ifndef LEMUEN_MARKS_H
#define LEMUEN_MARKS_H
#define MARKS 64
/* 0.1.6d: mate, an enemy riding with it (a rider and its vehicle): one mark, both marked. noMark: a mark replaced by a
 * newer one is not marked again by watching until then (0.1.6c's queue swapped six enemies every 0.2 s) */
#define MATES 3   /* 0.1.6e: a strider is three entities (walker, pilot, its seat): a mark holds the one it was made on and up to three riding with it */
/* 0.1.21: by, who it stands on: BY_HER (watched, aimed at or pinged by the player) or a squadmate's ping alone; pinged */
#define BY_HER 1
#define BY_FRIEND 2
typedef struct Mark { uint32_t e, mate[MATES]; uint64_t res, mateRes[MATES]; double seen, last, until, made, noMark; int by, pinged; } Mark;
static int MateIndex(const Mark* m, uint32_t e) { for (int j = 0; j < MATES; j++) if (e && m->mate[j] == e) return j; return -1; }
static int Mates(const Mark* m) { int n = 0; for (int j = 0; j < MATES; j++) n += m->mate[j] != 0; return n; }
static void DropMate(Mark* m, int j) { for (; j < MATES - 1; j++) { m->mate[j] = m->mate[j + 1]; m->mateRes[j] = m->mateRes[j + 1]; } m->mate[MATES - 1] = 0; m->mateRes[MATES - 1] = 0; }
/* the first mate takes the lead (the one it was made on died) */
static int Promote(Mark* m) { if (!m->mate[0]) return 0; m->e = m->mate[0]; m->res = m->mateRes[0]; DropMate(m, 0); return 1; }
static Mark g_marks[MARKS];
static int Elite(uint32_t e, uint64_t res)
{
    int32_t hp;
    uint32_t life;
    if (ArmourOf(res) >= s_markArmour) return 1;
    return s_markHealth > 0 && HealthOf(e, &hp, &life) && hp >= s_markHealth;
}
static unsigned MarkedCount(void);
static Mark* MarkOf(uint32_t e) { for (int i = 0; i < MARKS; i++) if (e && (g_marks[i].e == e || MateIndex(&g_marks[i], e) >= 0)) return &g_marks[i]; return NULL; }
static Mark* StandingOf(uint32_t e) { for (int i = 0; i < MARKS; i++) if (e && g_marks[i].until > g_now && (g_marks[i].e == e || MateIndex(&g_marks[i], e) >= 0)) return &g_marks[i]; return NULL; }
/* 0.1.21: a hit on what a marked enemy carries (a tank's turret, a shield) is a hit on it */
static int Marked(uint32_t e)
{
    if (!e) return 0;
    if (StandingOf(e)) return 1;
    if (!MarkedCount()) return 0;
    uint32_t w = WholeOf(e, ResOf(e));
    return w != e && StandingOf(w) != NULL;
}
static unsigned MarkedCount(void) { unsigned n = 0; for (int i = 0; i < MARKS; i++) n += g_marks[i].e && g_marks[i].until > g_now; return n; }
/* 0.1.21: does a kind carry seats (a Scout Strider, a gun emplacement)? */
static int HasSeats(uint64_t res) { uint32_t st; return res && hf->component_record("SeatCollectionComponentData", res, &st) != 0; }
/* 0.1.21: do these two ride together? One of them has seats, they are of different kinds, and they stand within 2.5 m
 * across the ground and 6 m up or down (spawned together: entity numbers within 4) or within 1.2 m (an emplacement's
 * gunner). Until now any two kinds spawned together within 2.5 m counted, so an enemy beside a marked one was taken for
 * part of it and could not be marked; and what an enemy carries (a tank's turret, a shield, a strider's guns: enemies of
 * their own to the game, some farther off than 2.5 m) got a mark of its own. WholeOf handles those now */
static int Rides(uint32_t a, uint64_t ares, const float pa[3], uint32_t b, uint64_t bres, const float pb[3])
{
    if (!a || !b || a == b || ares == bres || (!HasSeats(ares) && !HasSeats(bres)) || fabsf(pa[2] - pb[2]) > 6) return 0;
    float d2 = Flat2(pa, pb);
    return d2 < 1.2f * 1.2f || (d2 < 2.5f * 2.5f && (a > b ? a - b : b - a) <= 4);
}
/* the enemies riding with it join its mark (a strider and its pilot), the nearest first. One already in a group is
 * taken only if this mark is nearer to it; one with a mark of its own and no group joins, its mark freed */
static void FindMates(Mark* m, const float q[3])
{
    for (int pass = 0; pass < MATES && Mates(m) < MATES; pass++)
    {
        uint32_t best = 0;
        uint64_t bestRes = 0;
        float bestD2 = 2.5f * 2.5f;
        for (int k = 0; k < FOES; k++)
        {
            uint32_t f = g_foe[k];
            float p[3], d2;
            int32_t hp;
            uint32_t life;
            if (!f || f == m->e || MateIndex(m, f) >= 0 || g_foeRes[k] == m->res) continue;
            if (!TargetPos(f, g_foeRes[k], p) || (d2 = Flat2(p, q)) >= bestD2 || !Rides(m->e, m->res, q, f, g_foeRes[k], p) || !HealthOf(f, &hp, &life) || hp <= 0) continue;
            int taken = 0;
            for (int i = 0; i < MARKS && !taken; i++)
            {
                Mark* o = &g_marks[i];
                float op[3];
                if (o == m || !o->e || o->until <= g_now) continue;
                if (MateIndex(o, f) >= 0 && TargetPos(o->e, o->res, op) && Flat2(op, p) <= d2) taken = 1;   /* nearer to its group */
                if (o->e == f && Mates(o)) taken = 1;                                                    /* leads a group already */
            }
            if (taken) continue;
            best = f; bestRes = g_foeRes[k]; bestD2 = d2;
        }
        if (!best) return;
        for (int i = 0; i < MARKS; i++)
        {
            Mark* o = &g_marks[i];
            int j;
            if (o == m) continue;
            if (o->e == best) { if (o->until > g_now) { m->by |= o->by; m->pinged |= o->pinged; } memset(o, 0, sizeof *o); }   /* its own entry or mark goes: one mark for the group */
            else if ((j = MateIndex(o, best)) >= 0) DropMate(o, j);   /* it leaves a farther group */
        }
        int slot = Mates(m);
        m->mate[slot] = best; m->mateRes[slot] = bestRes;
        static unsigned told;
        if (told++ < 16) Log("Persecution: entity %u (%016llx) rides with entity %u (%.1f m across): one mark for the group", best, (unsigned long long)bestRes, m->e, sqrtf(bestD2));
    }
}
static int64_t Crosshair(const float cam[3], const float fwd[3]);
static int HoldableAs(uint32_t e, uint64_t res, int hull);
#include "pings.h"
/* 0.1.21: a mark the player took away by pinging: neither watching nor the crosshair brings it back for mark_rewatch s */
static struct { uint32_t e; double until; } g_block[32];
static unsigned g_blockNext;
static int Blocked(uint32_t e) { for (int i = 0; i < 32; i++) if (g_block[i].e == e && g_block[i].until > g_now) return 1; return 0; }
static void Unblock(uint32_t e) { for (int i = 0; i < 32; i++) if (g_block[i].e == e) g_block[i].e = 0; }
static void Block(uint32_t e)
{
    if (!e) return;
    Unblock(e);
    unsigned k = g_blockNext++ % 32;
    g_block[k].e = e; g_block[k].until = g_now + s_markRewatch;
}
/* the standing mark this enemy (a whole one) comes under: its own, or that of what it rides or what rides it */
static Mark* CoverOf(uint32_t e, uint64_t res, const float q[3])
{
    Mark* m = StandingOf(e);
    float p[3];
    if (m) return m;
    for (int i = 0; i < MARKS; i++)
    {
        m = &g_marks[i];
        if (!m->e || m->until <= g_now || !TargetPos(m->e, m->res, p) || !Rides(m->e, m->res, p, e, res, q)) continue;
        int slot = Mates(m);
        if (slot < MATES) { m->mate[slot] = e; m->mateRes[slot] = res; }
        return m;
    }
    return NULL;
}
/* an entry for an enemy not yet marked. Entries still waiting out mark_rewatch are kept as long as there is room (0.1.20
 * used the first that stood idle, so a mark that gave way could be watched back at once) */
static Mark* EntryFor(uint32_t e, uint64_t res)
{
    Mark* m = MarkOf(e);
    if (m) return m;
    for (int pass = 0; pass < 3 && !m; pass++)
        for (int i = 0; i < MARKS && !m; i++)
        {
            Mark* o = &g_marks[i];
            if (pass == 0 ? !o->e : o->until < g_now && g_now - o->last > 2 && (pass == 2 || o->noMark <= g_now)) m = o;
        }
    if (!m) return NULL;
    memset(m, 0, sizeof *m);
    m->e = e; m->res = res;
    return m;
}
/* the mark goes up. Past mark_max the oldest gives way: 0.1.21, one no player pinged first; a mark by watching never
 * takes a pinged one's place (0: no room for it) */
static int Raise(Mark* m, const float q[3], int by, int pinged, const char* how)
{
    Mark* oldest = NULL;
    int standing = 0;
    for (int i = 0; i < MARKS; i++)
    {
        Mark* o = &g_marks[i];
        if (!o->e || o->until <= g_now || o == m) continue;
        standing++;
        if (!oldest || o->pinged < oldest->pinged || (o->pinged == oldest->pinged && o->made < oldest->made)) oldest = o;
    }
    if (standing >= s_markMax && oldest)
    {
        if (oldest->pinged && !pinged && !*how) return 0;
        oldest->until = 0; oldest->seen = 0; oldest->noMark = g_now + s_markRewatch; oldest->by = oldest->pinged = 0;
        static unsigned toldOut;
        if (toldOut++ < 10) Log("Persecution: entity %u gives way to a newer mark (mark_max %d)", oldest->e, s_markMax);
    }
    m->made = g_now;
    m->by = by;
    m->pinged = pinged;
    memset(m->mate, 0, sizeof m->mate);
    m->until = s_markLast > 0 ? g_now + s_markLast : 1e18;   /* 0.1.6b: mark_last 0, a mark stands until it is replaced or dies (Yui) */
    FindMates(m, q);
    g_marksMade++;
    static unsigned told;
    if (told++ < 24) Log("Persecution: entity %u (%016llx) marked%s", m->e, (unsigned long long)m->res, how);
    return 1;
}
/* 0.1.21: two marks that turn out to be on one enemy (its rider came later, or its parts were read later) become one */
static void MergeMarks(void)
{
    static double next;
    if (g_now < next && next - g_now < 1) return;
    next = g_now + 0.5;
    for (int i = 0; i < MARKS; i++)
    {
        Mark* a = &g_marks[i];
        float p[3], q[3];
        if (!a->e || a->until <= g_now || !TargetPos(a->e, a->res, p)) continue;
        for (int j = 0; j < MARKS; j++)
        {
            Mark* b = &g_marks[j];
            if (i == j || !b->e || b->until <= g_now || !TargetPos(b->e, b->res, q)) continue;
            int part = WholeOf(b->e, b->res) == a->e, ride = !part && a->made <= b->made && Rides(a->e, a->res, p, b->e, b->res, q);
            if (!part && !ride) continue;
            static unsigned told;
            if (told++ < 16) Log("Persecution: entity %u (%016llx) is %s entity %u: their two marks become one", b->e, (unsigned long long)b->res, part ? "part of" : "riding with", a->e);
            a->by |= b->by; a->pinged |= b->pinged;
            if (b->made < a->made) a->made = b->made;
            uint32_t be = b->e;
            uint64_t br = b->res;
            memset(b, 0, sizeof *b);
            int slot = Mates(a);
            if (ride && slot < MATES) { a->mate[slot] = be; a->mateRes[slot] = br; }
        }
    }
}
static int IsFoe(uint32_t e);
/* 0.1.21: a ping on an enemy marks it, whatever she could see of it: the player (or a squadmate) says it is one. One the
 * kit had not taken for an enemy becomes one of her foes */
static void PingMark(uint32_t e, uint32_t who, int mine)
{
    static unsigned told, toldNo;
    uint64_t res = ResOf(e);
    uint32_t w, by = 0, life;
    int32_t hp = 0;
    float q[3];
    if (!res || res == AVATAR || FriendRes(res)) return;
    if (!HealthOf(e, &hp, &life) && WielderOf(e, &by) && by && by != e) { uint64_t r = ResOf(by); if (r && r != AVATAR && !FriendRes(r)) { e = by; res = r; } }
    w = WholeOf(e, res);
    if (w != e) { e = w; res = ResOf(w); }
    if (!HealthOf(e, &hp, &life) || hp <= 0 || !TargetPos(e, res, q))
    {
        if (toldNo++ < 12) Log("ping: entity %u (%016llx) by %s: not marked (%s)", e, (unsigned long long)res, mine ? "the player" : "a squadmate", hp <= 0 ? "no living thing" : "its place is not read");
        return;
    }
    int known = IsFoe(e);
    if (!known) AddFoe(e, res);
    if (told++ < 40) Log("ping: entity %u (%016llx) by %s%s", e, (unsigned long long)res, mine ? "the player" : "a squadmate", known ? "" : ": not known for an enemy until now, one of her foes from here");
    if (mine) Unblock(e);
    else if (Blocked(e)) return;                                    /* the player took this mark away */
    Mark* m = CoverOf(e, res, q);
    if (m)
    {
        if (mine && s_pingAgain == 2 && (m->pinged & BY_HER)) { uint32_t lead = m->e; memset(m, 0, sizeof *m); Block(lead); Block(e); Log("ping: entity %u pinged again: its mark is gone", e); return; }
        m->by |= mine ? BY_HER : BY_FRIEND;
        m->pinged |= mine ? BY_HER : BY_FRIEND;
        return;
    }
    m = EntryFor(e, res);
    if (m) Raise(m, q, mine ? BY_HER : BY_FRIEND, mine ? BY_HER : BY_FRIEND, mine ? " (pinged)" : " (a squadmate's ping)");
    (void)who;
}
static void PingUnmark(uint32_t e, uint32_t who, int mine)
{
    uint64_t res = ResOf(e);
    int32_t hp = 0;
    uint32_t life, w = res ? WholeOf(e, res) : 0;
    if (!w || !HealthOf(w, &hp, &life) || hp <= 0) return;          /* it died: the mark goes with it */
    Mark* m = StandingOf(w);
    if (!m) m = StandingOf(e);
    if (!m) return;
    if (!mine)
    {
        /* a squadmate takes their own ping back: only a mark that stands on squadmates' pings alone goes, and only the last */
        if ((m->by & BY_HER) || PingBy(e, atomic_load(&g_avatar), who)) return;
    }
    uint32_t lead = m->e, mate[MATES];
    memcpy(mate, m->mate, sizeof mate);
    memset(m, 0, sizeof *m);
    if (mine) { Block(lead); for (int j = 0; j < MATES; j++) Block(mate[j]); }
    static unsigned told;
    if (told++ < 24) Log("ping: %s took the ping on entity %u away: its mark is gone", mine ? "the player" : "a squadmate", e);
}
static void OnPing(int what, uint32_t who, uint32_t enemy)
{
    uint32_t me = atomic_load(&g_avatar);
    int mine = who == me;
    if (!mine && (!s_pingFriends || ResOf(who) != AVATAR)) return;
    if (what == PING_NEW) PingMark(enemy, who, mine);
    else if ((what == PING_REMOVED || what == PING_AGAIN) && s_pingAgain) PingUnmark(enemy, who, mine);
}
/* the local player's place in the squad, as the game numbers it: the player manager's map from Helldiver to row */
static uint32_t SquadSlot(void)
{
    uint32_t i, slot;
    uintptr_t m = Pointer(game + 0x3326468);
    if (!m || !Lookup(m + 0xD0, atomic_load(&g_avatar), 1024, &i) || i >= 64 || !ReadAt(m + 0x3B4 + 0x20ull * i, &slot, 4) || slot >= 4) return PING_NONE;
    return slot;
}
/* once a frame. Where the ring cannot be read nothing here happens, and she marks as before */
static void PingFrame(void)
{
    static uint8_t ring[PING_SLOTS * PING_SIZE];
    static int was = -1;
    uint32_t ends[2], none = 0, me = atomic_load(&g_avatar);
    if (!s_pingMark || !me) { PingsForget(); return; }
    uintptr_t sys = Pointer(game + 0x347CE30);
    int ok = g_pingsOk && sys && ReadAt(sys + 8, ends, sizeof ends) && ends[0] < PING_SLOTS && ends[1] < PING_SLOTS &&
             ReadAt(sys + 0x10, ring, sizeof ring) && ReadAt(game + 0x348478C, &none, 4);
    if (ok != was) { was = ok; Log(ok ? "pings: read (squad place %d)" : "pings: the game's markers cannot be read: no marks from pings", (int)SquadSlot()); }
    if (!ok) { PingsForget(); return; }
    /* by the wall clock: g_now leaves out a frame longer than a second, and a ping that ran out during one would read as taken away */
    PingScan(ring, ends[0], ends[1], none, me, SquadSlot(), (double)GetTickCount64() / 1000.0, OnPing);
}
static void MarkFrame(void)
{
    static double next;
    if (g_now < next) return;
    double step = 0.2;
    next = g_now + step;
    MergeMarks();
    if (!s_markAuto) return;   /* 0.1.21: pings alone mark */
    float cam[3], fwd[3], q[3];
    int fp;
    if (!View(cam, fwd, &fp)) return;
    /* 0.1.6d: in first person, the enemy under her crosshair (within mark_aim degrees, in sight, any enemy) is marked at
     * once (Yui) */
    uint32_t aimed = 0;
    /* 0.1.11: the first thing the crosshair ray meets, as Honesta Missio holds it: a big enemy aimed at anywhere on
     * its body (a War Strider's hull is metres above the point the cone measured to), and one the spawn test missed
     * becomes one of her foes here (Yui: a War Strider was marked only after Honesta Missio held it) */
    int64_t ray = fp ? Crosshair(cam, fwd) : -1;
    if (ray > 0)
    {
        uint32_t e = (uint32_t)ray;
        uint64_t r = ResOf(e);
        float d;
        /* 0.1.21: a thing that is health alone can be held by Honesta Missio, but the crosshair does not mark it */
        if (r && HoldableAs(e, r, 0) && TargetPos(e, r, q) && (Off(cam, fwd, q, &d), d <= s_markRange))
        {
            int known = 0;
            for (int k = 0; k < FOES && !known; k++) known = g_foe[k] == e;
            if (!known) AddFoe(e, r);
            aimed = e;
        }
    }
    else if (fp && ray < 0)
    {
        float bestOff = s_markAim;
        for (int k = 0; k < FOES; k++)
        {
            uint32_t e = g_foe[k];
            int32_t hp;
            uint32_t life;
            float d, o;
            if (!e || !TargetPos(e, g_foeRes[k], q) || (o = Off(cam, fwd, q, &d)) >= bestOff || d > s_markRange) continue;
            if (!HealthOf(e, &hp, &life) || hp <= 0 || !InSight(cam, fwd, q, e)) continue;
            bestOff = o; aimed = e;
        }
    }
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        int32_t hp;
        uint32_t life;
        if (!e || !TargetPos(e, g_foeRes[k], q)) continue;
        float d;
        if (e != aimed)
        {
            if (Off(cam, fwd, q, &d) > s_markCone || d > s_markRange) continue;
            if (!HealthOf(e, &hp, &life) || hp <= 0 || !Elite(e, g_foeRes[k])) continue;
            if (!InSight(cam, fwd, q, e)) continue;                                         /* 0.1.6: not through walls */
        }
        /* 0.1.21: what it is part of is what gets the mark (seen once a step, however many of its parts are in view) */
        int aim = e == aimed;
        uint64_t res = g_foeRes[k];
        uint32_t w = WholeOf(e, res);
        if (w != e) { e = w; res = ResOf(w); if (!res || !TargetPos(e, res, q)) continue; }
        if (Blocked(e)) continue;
        Mark* m = CoverOf(e, res, q);
        if (!m) m = EntryFor(e, res);
        if (!m) continue;
        int again = m->last == g_now;
        if (!again) m->seen = g_now - m->last <= 2 * step + 0.05 ? m->seen + step : step;   /* in sight without a break */
        m->last = g_now;
        if (aim && m->until <= g_now) m->seen = s_markSeconds, m->noMark = 0;
        else if (m->until <= g_now && g_now < m->noMark) continue;
        if (m->seen < s_markSeconds) continue;
        if (m->until <= g_now) { if (!Raise(m, q, BY_HER, 0, aim ? " (aimed at)" : "")) m->seen = 0; }
        else if (!again)
        {
            m->by |= BY_HER;
            m->until = s_markLast > 0 ? g_now + s_markLast : 1e18;
        }
    }
}
#endif
