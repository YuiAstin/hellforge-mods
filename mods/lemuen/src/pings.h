/* The players' own pings, read from the game's ring of HUD markers (docs/lemuen-pings.md). Every machine's game gets
 * every player's ping in it, so nothing is sent and nothing hooked. This file only tells what happened to each ping;
 * what a ping does is lemuen.c's. It reads no game memory itself, so test/pings_test.c runs it on a made-up ring.
 *
 * A ping ends in four ways and the ring shows them all as "age = life": its 8 s ran out, its player pinged the same
 * enemy again (which takes the marker away), a new ping of theirs pushed it out, or the enemy died. The age it had
 * the frame before tells the first; a new ping of the same player in the same frame tells the third; the caller
 * tells the last. */
#ifndef LEMUEN_PINGS_H
#define LEMUEN_PINGS_H

#define PING_SLOTS 128u
#define PING_SIZE 0x58u
#define PING_NONE 0xFFFFFFFFu   /* no player slot */
#define PING_MARGIN 0.35        /* s: this near its end, a ping ran out (one taken away then is not told from it) */

enum { PING_NEW, PING_AGAIN, PING_REMOVED, PING_CAPPED, PING_EXPIRED };
/* what: PING_NEW, `who` pinged the enemy (or answered another player's ping on it); PING_AGAIN, `who` answered that ping
 * a second time, the other way; PING_REMOVED, `who` took their ping away; the rest: the marker is gone by itself */
typedef void (*PingFn)(int what, uint32_t who, uint32_t enemy);

typedef struct PingRow { uint32_t type, owner, enemy, flags; float life, age; double at; int live; } PingRow;
static PingRow g_pings[PING_SLOTS];

static PingRow PingParse(const uint8_t* b)
{
    PingRow r;
    memset(&r, 0, sizeof r);
    memcpy(&r.type, b, 4); memcpy(&r.life, b + 0x10, 4); memcpy(&r.age, b + 0x14, 4);
    memcpy(&r.owner, b + 0x18, 4); memcpy(&r.flags, b + 0x1C, 4); memcpy(&r.enemy, b + 0x20, 4);
    return r;
}
static int PingSame(const PingRow* a, const PingRow* b) { return a->type == b->type && a->owner == b->owner && a->enemy == b->enemy; }
static void PingsForget(void) { memset(g_pings, 0, sizeof g_pings); }
/* is a ping of a player other than `me` standing on this enemy (but for `not_`'s)? */
static int PingBy(uint32_t enemy, uint32_t me, uint32_t not_)
{
    for (unsigned i = 0; i < PING_SLOTS; i++) if (g_pings[i].live && g_pings[i].enemy == enemy && g_pings[i].owner != me && g_pings[i].owner != not_) return 1;
    return 0;
}
/* ring: the 128 entries; head, tail: the ones in use; none: the game's "no entity"; me: the local player's Helldiver;
 * slot: the local player's place in the squad (0 to 3), whose two answer bits are 1 << slot and 1 << (slot + 4) */
static void PingScan(const uint8_t* ring, uint32_t head, uint32_t tail, uint32_t none, uint32_t me, uint32_t slot, double now, PingFn fn)
{
    static struct { int what; uint32_t who, enemy, group; } ev[PING_SLOTS * 2];
    unsigned n = 0;
    uint32_t mine = slot < 4 ? 0x11u << slot : 0, used = (tail - head) & 127;
    if (head >= PING_SLOTS || tail >= PING_SLOTS) return;
    for (uint32_t i = 0; i < PING_SLOTS; i++)
    {
        PingRow c = PingParse(ring + i * PING_SIZE), *p = &g_pings[i];
        int in = ((i - head) & 127) < used;
        int enemy = c.type >= 1 && c.type <= 8 && c.enemy && c.enemy != none && c.owner && c.owner != none && isfinite(c.life) && isfinite(c.age) && c.life > 0;
        c.at = now;
        c.live = in && enemy && c.age < c.life;
        uint32_t group = c.type <= 4 ? 1u : 2u;   /* the types that share a limit */
        int same = PingSame(p, &c);
        if (p->live && same && !c.live && enemy)
        {
            int out = p->age + (now - p->at) + PING_MARGIN >= c.life;
            ev[n].what = out ? PING_EXPIRED : PING_REMOVED; ev[n].who = c.owner; ev[n].enemy = c.enemy; ev[n++].group = group;
        }
        else if (c.live && (!p->live || !same || (c.age >= 0 && c.age < p->age - 0.5f)))
        {
            ev[n].what = PING_NEW; ev[n].who = c.owner; ev[n].enemy = c.enemy; ev[n++].group = group;
            if (c.owner != me && me && (c.flags & mine)) { ev[n].what = PING_NEW; ev[n].who = me; ev[n].enemy = c.enemy; ev[n++].group = 0; }
        }
        else if (c.live && c.owner != me && me && (c.flags & mine) != (p->flags & mine) && (c.flags & mine))
        {
            ev[n].what = p->flags & mine ? PING_AGAIN : PING_NEW; ev[n].who = me; ev[n].enemy = c.enemy; ev[n++].group = 0;
        }
        *p = c;
    }
    for (unsigned i = 0; i < n; i++)
        if (ev[i].what == PING_REMOVED)
            for (unsigned j = 0; j < n; j++) if (ev[j].what == PING_NEW && ev[j].who == ev[i].who && ev[j].group == ev[i].group) ev[i].what = PING_CAPPED;
    /* what ended first, then the new ones */
    for (unsigned i = 0; i < n; i++) if (ev[i].what != PING_NEW) fn(ev[i].what, ev[i].who, ev[i].enemy);
    for (unsigned i = 0; i < n; i++) if (ev[i].what == PING_NEW) fn(PING_NEW, ev[i].who, ev[i].enemy);
}
#endif
