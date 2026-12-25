/* The co-op half of Hina Boss without a second PC: the mod's real source, loaded once for each player, in a made-up lobby.
 *
 * What is real: every line of ../src. What is made up: the game (positions, who owns what, whether a round meets a body)
 * and the wire (messages and shared rows arrive LAG later, in order). So this proves what the machines tell each other and
 * what each does with it, not how the game carries her body or shows her.
 *
 *   gcc -std=gnu11 -O1 -shared -fPIC -fvisibility=hidden -w -I. -I<hellforge>/native/mod-sdk -o node.so lobby_node.c -lm
 *   gcc -std=gnu11 -O1 -o lobby_test lobby_test.c -ldl -lm && ./lobby_test ./node.so */
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lobby_node.h"
#define AVATAR 0x4D1C334D294DFA97ull
#define TO_ALL 0xFFFFFFFFFFFFFFFFull
#define TO_HOST 0xFFFFFFFFFFFFFFFEull
#define LAG 0.09
#define MAXN 4
enum { SOLO, HOST, JOINER };
typedef struct
{
    Sim sim;
    void (*init)(Sim*), (*tick)(float), (*message)(uint64_t, const void*, uint32_t), (*peek)(Peek*), (*yaw)(float*), (*set)(const char*, float);
    int32_t (*damage)(uint32_t, uint32_t, uint64_t, int32_t);
    int (*come)(void);
    void (*round)(uint32_t, uint32_t, uint64_t, int32_t, const float*, const float*, int);
    int in, hurt, hits, rounds, sentNow, sentMost;
    double sentAt, wrong;
    float dir[4096][3];
    uint8_t row[64]; uint32_t rowN; uint64_t rowKey;
} Node;
static Node N[MAXN];
static int g_n, g_host, g_fails, g_track = 1;
static double T;
typedef struct { double at; int to; uint64_t from; uint32_t n; uint8_t d[128]; int row; uint64_t key; } Mail;
static Mail g_mail[8192];
static int g_mails;
static uint32_t g_nextNet = 100;
#define CHECK(c, ...) do { if (!(c)) { g_fails++; printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static void Post(int to, uint64_t from, const void* d, uint32_t n, int row, uint64_t key)
{
    if (g_mails == 8192) { printf("mail full\n"); exit(1); }
    Mail* m = &g_mail[g_mails++];
    m->at = T + LAG; m->to = to; m->from = from; m->n = n; m->row = row; m->key = key;
    memcpy(m->d, d, n);
}
static void OnSend(int from, uint64_t to, const void* d, uint32_t n)
{
    Node* f = &N[from];
    if (T - f->sentAt >= 1) { f->sentAt = T; f->sentNow = 0; }
    if (++f->sentNow > f->sentMost) f->sentMost = f->sentNow;
    CHECK(f->sim.role != SOLO, "a message was sent in solo");
    for (int i = 0; i < g_n; i++)
        if (i != from && N[i].in && (to == TO_ALL || (to == TO_HOST && i == g_host) || to == N[i].sim.peer)) Post(i, f->sim.peer, d, n, 0, 0);
}
static int OnShare(int from, uint64_t key, const void* v, uint32_t n)
{
    CHECK(N[from].sim.role == HOST, "machine %d set a row without being the host", from);
    N[from].rowN = n; if (n) memcpy(N[from].row, v, n);
    for (int i = 0; i < g_n; i++) if (i != from && N[i].in) Post(i, 0, v ? v : "", n, 1, key);
    return 0;
}
static uint32_t OnShared(int id, uint64_t key, void* v, uint32_t cap) { memcpy(v, N[id].row, N[id].rowN < cap ? N[id].rowN : cap); return N[id].rowN; }
static Thing* ByNet(int i, uint32_t net) { for (int k = 0; k < N[i].sim.nthings; k++) if (N[i].sim.things[k].net == net) return &N[i].sim.things[k]; return NULL; }
static Thing* Boss(int i) { for (int k = 0; k < N[i].sim.nthings; k++) if (N[i].sim.things[k].res != AVATAR) return &N[i].sim.things[k]; return NULL; }
static Thing* Me(int i) { for (int k = 0; k < N[i].sim.nthings; k++) if (N[i].sim.things[k].peer == N[i].sim.peer) return &N[i].sim.things[k]; return NULL; }
static Thing* Add(int i, uint64_t res, uint32_t net, const float at[3], int mine, uint64_t peer)
{
    Thing* t = &N[i].sim.things[N[i].sim.nthings++];
    memset(t, 0, sizeof *t);
    t->entity = 1000u * (uint32_t)(i + 1) + net * 3 + 7;   /* entity ids differ between machines, as in the game */
    t->net = net; t->res = res; t->alive = 1; t->mine = mine; t->peer = peer;
    memcpy(t->at, at, 12);
    return t;
}
static void Drop(int i, uint32_t net) { Sim* s = &N[i].sim; for (int k = 0; k < s->nthings; k++) if (s->things[k].net == net) { s->things[k] = s->things[--s->nthings]; return; } }
static void OnSpawned(int id, uint64_t res, const float at[3], uint32_t* e)
{
    uint32_t net = g_nextNet++;
    CHECK(id == g_host, "machine %d made her, not the host", id);
    for (int i = 0; i < g_n; i++) if (N[i].in) { Thing* t = Add(i, res, net, at, i == id, 0); if (i == id) *e = t->entity; }
}
static void OnRemoved(int id, uint32_t e) { Thing* t = Boss(id); CHECK(id == g_host, "machine %d removed her", id); if (t) { uint32_t net = t->net; for (int i = 0; i < g_n; i++) if (N[i].in) Drop(i, net); } }
/* a round of hers on one machine: it hurts that machine's own Helldiver, as the game has it */
static void OnRound(int id, const float at[3], const float dir[3], uint32_t entity)
{
    Node* n = &N[id];
    if (n->rounds < 4096) memcpy(n->dir[n->rounds], dir, 12);
    n->rounds++;
    Thing *me = Me(id), *her = Boss(id);
    CHECK(her && her->entity == entity, "machine %d fired for entity %u", id, entity);
    if (!me || !me->alive || !her) return;
    float to[3] = {me->at[0] - at[0], me->at[1] - at[1], me->at[2] + 1 - at[2]}, a = to[0] * dir[0] + to[1] * dir[1] + to[2] * dir[2], off = 0;
    for (int k = 0; k < 3; k++) { float d = to[k] - a * dir[k]; off += d * d; }
    if (a > 0 && off < 0.6f * 0.6f) { n->hits++; n->hurt += n->damage(me->entity, her->net, 0, 90); }
}
static void Step(void)
{
    float dt = 1 / 60.0f;
    T += dt;
    for (int k = 0; k < g_mails; k++)
    {
        Mail m = g_mail[k];
        if (m.at > T) continue;
        memmove(&g_mail[k], &g_mail[k + 1], (size_t)(--g_mails - k) * sizeof m); k--;
        if (!N[m.to].in) continue;
        if (m.row) { N[m.to].rowN = m.n; memcpy(N[m.to].row, m.d, m.n); }
        else N[m.to].message(m.from, m.d, m.n);
    }
    for (int i = 0; i < g_n; i++) if (N[i].in) { N[i].sim.now = T; N[i].tick(dt); }
    /* the game's motion: the host's copy goes where the mod says, the others follow it; a machine's own correction wins */
    for (int i = 0; i < g_n; i++)
    {
        Peek p;
        Thing* t = N[i].in ? Boss(i) : NULL;
        if (!t) continue;
        N[i].peek(&p);
        if (t->mine || p.flying)
        {
            if (p.flying) { t->at[0] += p.v[0] * dt; t->at[1] += p.v[1] * dt; t->at[2] = p.z; }
            if (p.blink) { t->at[0] = p.to[0]; t->at[1] = p.to[1]; }
            if (t->mine) N[i].yaw(&t->yaw);
        }
        else if (g_track && N[g_host].in && Boss(g_host)) for (int k = 0; k < 3; k++) t->at[k] += (Boss(g_host)->at[k] - t->at[k]) * 0.2f;
    }
}
static void Run(double s) { double end = T + s; while (T < end) Step(); }
static Node* Join(const char* so, uint32_t role, float x, float y)
{
    char path[64], cmd[256];
    int i = g_n++;
    Node* n = &N[i];
    memset(n, 0, sizeof *n);
    snprintf(path, sizeof path, "/tmp/node%d_%d.so", (int)getpid(), i);   /* a copy each: its own statics */
    snprintf(cmd, sizeof cmd, "cp %s %s", so, path); if (system(cmd)) exit(1);
    void* h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    remove(path);
    if (!h) { puts(dlerror()); exit(1); }
    n->init = dlsym(h, "NodeInit"); n->tick = dlsym(h, "NodeTick"); n->message = dlsym(h, "NodeMessage"); n->peek = dlsym(h, "NodePeek");
    n->yaw = dlsym(h, "NodeYaw"); n->set = dlsym(h, "NodeSet"); n->damage = dlsym(h, "NodeDamage"); n->come = dlsym(h, "NodeCome"); n->round = dlsym(h, "NodeRound");
    Sim* s = &n->sim;
    s->id = i; s->peer = 7001 + (uint64_t)i; s->role = role; s->mission = 1; s->now = T; s->quiet = !getenv("LOUD");
    s->send = OnSend; s->share = OnShare; s->shared = OnShared; s->round = OnRound; s->spawned = OnSpawned; s->removed = OnRemoved;
    float at[3] = {x, y, 0};
    for (int k = 0; k < i; k++) if (N[k].in) { Thing* t = Me(k); Add(i, AVATAR, t->net, t->at, 0, t->peer); }
    if (i && N[g_host].in && Boss(g_host)) { Thing* b = Boss(g_host); Add(i, b->res, b->net, b->at, 0, 0); }
    uint32_t net = (uint32_t)(10 + i);
    Add(i, AVATAR, net, at, 1, s->peer);
    for (int k = 0; k < i; k++) if (N[k].in) Add(k, AVATAR, net, at, 0, s->peer);
    if (i && N[g_host].in) { n->rowN = N[g_host].rowN; memcpy(n->row, N[g_host].row, 64); }   /* a late joiner gets the table */
    n->in = 1;
    n->init(s);
    return n;
}
static void Reset(void) { memset(N, 0, sizeof N); g_n = g_host = g_mails = 0; g_track = 1; }
static Peek P(int i) { Peek p; N[i].peek(&p); return p; }
/* player i shoots her: every machine sees the shot, each with its own copy of the hit */
static void Shoot(int i, int amount)
{
    for (int k = 0; k < g_n; k++) if (N[k].in && Boss(k)) { Thing* s = ByNet(k, Me(i)->net); int left = N[k].damage(Boss(k)->entity, s->net, N[i].sim.peer, amount); CHECK(!left, "machine %d let the game take %d from her", k, left); }
}
static void Easy(void) { for (int i = 0; i < g_n; i++) { N[i].set("burst_idle", 2); N[i].set("smoke_cooldown", 6); N[i].set("ish_cooldown", 12); } }
static float Total(int i) { Peek p = P(i); return p.hp + p.shield; }

int main(int argc, char** argv)
{
    const char* so = argv[1];
    /* 1: alone, nothing is sent */
    Join(so, SOLO, 0, 0); Easy();
    Run(1);
    CHECK(N[0].come(), "she did not come");
    Run(12);
    CHECK(P(0).statePhase == 1 && N[0].rounds > 0 && N[0].hits > 0, "solo: phase %d, %d rounds, %d hits", P(0).statePhase, N[0].rounds, N[0].hits);
    printf("1 solo: %d rounds, %d hits on you\n", N[0].rounds, N[0].hits);

    /* 2: three players; the others see her, and all fire the same rounds */
    Reset();
    Join(so, HOST, 0, 0); Join(so, JOINER, 6, 3); Join(so, JOINER, -7, 5); Easy();
    Run(1);
    CHECK(!N[1].come(), "a joined player could bring her");
    CHECK(N[0].come(), "the host could not bring her");
    Run(1);
    for (int k = 0; k < 60 * 60 && P(0).step < 2; k++) Step();   /* the whole opening */
    Run(0.5);
    for (int i = 1; i < 3; i++) CHECK(P(i).entity == Boss(i)->entity && P(i).fight == P(0).fight && P(i).statePhase == 1, "machine %d does not follow", i);
    CHECK(P(0).entity != P(1).entity, "the test's entity ids must differ");
    CHECK(abs(N[0].rounds - N[1].rounds) <= 12 && abs(N[0].rounds - N[2].rounds) <= 12, "rounds %d %d %d", N[0].rounds, N[1].rounds, N[2].rounds);
    for (int i = 0; i < 3; i++) CHECK(N[i].hits > 0, "her opening never hit player %d", i);
    double worst = 0;
    int same = N[0].rounds < N[1].rounds ? N[0].rounds : N[1].rounds;
    for (int r = 0; r < same; r++) { float *a = N[0].dir[r], *b = N[1].dir[r]; double d = acos(fmin(1, a[0] * b[0] + a[1] * b[1] + a[2] * b[2])) * 57.3; if (d > worst) worst = d; }
    CHECK(worst < 6, "the same round went %.1f degrees apart on two machines", worst);
    printf("2 three players: rounds %d %d %d, hits %d %d %d, the same round at most %.2f degrees apart\n", N[0].rounds, N[1].rounds, N[2].rounds, N[0].hits, N[1].hits, N[2].hits, worst);

    /* 3: everyone's hits count once, wherever they were fired */
    for (int i = 0; i < 3; i++) N[i].set("dodge_hits", 0);   /* nothing misses her here */
    while (P(0).step != 2 && P(0).step != 3) Step();
    float before = Total(0);
    for (int k = 0; k < 10; k++) { Shoot(0, 100); Shoot(1, 70); Shoot(2, 30); Run(0.05); }
    Run(1);
    CHECK(fabsf(before - Total(0) - 2000) < 1, "2000 damage was dealt, she lost %.1f", (double)(before - Total(0)));
    CHECK(fabsf(P(1).stateHp + P(1).stateShield - Total(0)) < 1 && fabsf(P(2).stateHp + P(2).stateShield - Total(0)) < 1, "the bars differ: %.0f %.0f %.0f", (double)Total(0), (double)(P(1).stateHp + P(1).stateShield), (double)(P(2).stateHp + P(2).stateShield));
    for (int i = 0; i < 3; i++) if (Boss(i)) N[i].damage(Boss(i)->entity, 55, 0, 500);   /* an enemy's shot: on every machine, counted by the host */
    float mid = Total(0); Run(1);
    CHECK(fabsf(before - 2500 - mid) < 1, "an enemy's 500 took %.1f", (double)(before - 2000 - mid));
    printf("3 damage: 2000 by three players and 500 by an enemy took %.0f\n", (double)(before - Total(0)));

    /* a round that goes through six parts of her is one hit; two pellets, each on its own line, are two */
    float was = Total(0), way[3] = {0.6f, 0, -0.8f}, way2[3] = {0.61f, 0, -0.792401f};
    for (int k = 0; k < 6; k++) { float at[3] = {5 + 0.15f * (float)k * way[0], 2, 7 + 0.15f * (float)k * way[2]}; for (int i = 0; i < 3; i++) N[i].round(Boss(i)->entity, Me(1)->net, N[1].sim.peer, 1000, at, way, -2); }
    Run(1);
    CHECK(fabsf(was - Total(0) - 1000) < 1, "a round through six parts took %.0f, not 1000", (double)(was - Total(0)));
    was = Total(0);
    for (int k = 0; k < 2; k++) { float at[3] = {5, 2, 7}; for (int i = 0; i < 3; i++) N[i].round(Boss(i)->entity, Me(1)->net, N[1].sim.peer, 100, at, k ? way2 : way, -2); }
    Run(1);
    CHECK(fabsf(was - Total(0) - 200) < 1, "two pellets of 100 took %.0f", (double)(was - Total(0)));
    puts("  a round through six parts of her counts once, two pellets twice");
    /* her parts: a head shot, a limb below and past its health, the same limb broken, and a strike through all of her */
    #define PART(by, amount, z, p) do { float at_[3] = {5, 2, z}, w_[3] = {0, 0, -1}; for (int i = 0; i < 3; i++) N[i].round(Boss(i)->entity, Me(by)->net, N[by].sim.peer, amount, at_, w_, p); } while (0)
    #define TOOK(want, what) do { Run(1); float t_ = was - Total(0); CHECK(fabsf(t_ - (want)) < 1, what " took %.0f, not %.0f", (double)t_, (double)(want)); was = Total(0); } while (0)
    N[0].set("phase2_at", 0);   /* she stays in phase 1: Skybound would let nothing through */
    was = Total(0);
    PART(1, 100, 7, -1); TOOK(150, "a head shot of 100");
    PART(2, 10000, 7, -1); TOOK(11000, "a head shot of 10000");
    PART(1, 500, 7, 2); TOOK(250, "500 on a leg");
    PART(1, 900, 7, 2); PART(2, 900, 7, 2); TOOK(750, "1800 more on it by two players");
    for (int i = 0; i < 3; i++) CHECK(P(i).broken == 4, "machine %d has broken limbs %x", i, P(i).broken);
    PART(1, 500, 7, 2); TOOK(500, "500 on the broken leg");
    PART(0, 5000, 7, 0); PART(0, 5000, 6.9f, -1); PART(0, 5000, 6.8f, -2); PART(0, 5000, 6.5f, 2); PART(0, 5000, 6.4f, 3);
    TOOK(8000, "a 5000 strike through an arm, the head, the body, the broken leg and a leg");
    CHECK(P(2).broken == 13, "broken limbs %x", P(2).broken);
    N[0].set("phase2_at", 90);
    puts("  her parts: head, limbs and their breaking are the same for everyone");

    /* 4: phase 2 and 3: joined players get thrown and hit too */
    int guard = 0, thrown[3] = {0};
    N[0].hits = N[1].hits = N[2].hits = 0;
    while (P(0).phase < 2 && guard++ < 6000) { if (P(0).step == 3) Shoot(1, 400); Step(); }
    CHECK(P(0).phase == 2, "she did not reach phase 2");
    for (int k = 0; k < 60 * 240 && !(N[0].sim.throws && N[1].sim.throws && N[2].sim.throws); k++) Step();
    for (int i = 0; i < 3; i++) { thrown[i] = N[i].sim.throws; CHECK(thrown[i] > 0, "player %d was never thrown", i); CHECK(N[i].sim.lastThrow == 13, "player %d thrown at %.1f m/s", i, (double)N[i].sim.lastThrow); CHECK(N[i].sim.blasts > 0, "machine %d saw no smoke", i); }
    printf("4 phase 2: throws %d %d %d, smokes %d %d %d\n", thrown[0], thrown[1], thrown[2], N[0].sim.blasts, N[1].sim.blasts, N[2].sim.blasts);
    guard = 0;
    while (P(0).phase < 3 && guard++ < 60000) { if (P(0).step == 3) Shoot(2, 900); Step(); }
    CHECK(P(0).phase == 3, "she did not reach phase 3");
    int h[3] = {N[0].hurt, N[1].hurt, N[2].hurt};
    Run(60);
    while (P(0).volleyLeft || P(1).volleyLeft || P(2).volleyLeft || P(0).step != 3) Step();
    CHECK(P(0).rng == P(1).rng && P(0).rng == P(2).rng, "her rounds spread differently on each machine");
    CHECK(N[0].hurt > h[0] && N[1].hurt > h[1] && N[2].hurt > h[2], "phase 3 spared somebody: %d %d %d", N[0].hurt - h[0], N[1].hurt - h[1], N[2].hurt - h[2]);
    printf("  phase 3, 60 s: damage to the players %d %d %d\n", N[0].hurt - h[0], N[1].hurt - h[1], N[2].hurt - h[2]);

    /* 5: five hits by a joined player make her dodge, four do not */
    float a0[3];
    int dodged = 0;
    N[0].set("dodge_hits", 5);
    for (int round = 0; round < 2; round++)
    {
        for (int k = 0; k < 60 * 90 && P(0).step != 10; k++) Step();
        while (P(0).step != 3) Step();
        uint32_t was = P(0).dodges;
        Shoot(1, 1); Run(1.5);   /* whatever she had taken before is spent */
        for (int k = 0; k < 60 * 60 && P(0).step != 3; k++) Step();
        was = P(0).dodges;
        uint32_t had = P(0).hits;
        for (uint32_t k = had; k < 4; k++) { Shoot(1, 1); Shoot(1, 1); Run(0.1); }   /* two in one frame are one */
        Run(0.5);
        CHECK(P(0).dodges == was && P(0).hits == 4, "%u hits, %u dodges after 4", P(0).hits, P(0).dodges - was);
        memcpy(a0, Boss(0)->at, 12);
        Shoot(1, 1);
        for (int j = 0; j < 60 * 30 && P(0).dodges == was; j++) Step();
        Run(0.4);
        float dx = Boss(0)->at[0] - a0[0], dy = Boss(0)->at[1] - a0[1];
        dodged += P(0).dodges == was + 1 && dx * dx + dy * dy > 36;
    }
    CHECK(dodged == 2, "she dodged %d times of 2", dodged);
    puts("5 a joined player's fifth hit: she dodges");

    /* 6: her body lags on a joined machine: the mod brings it back */
    g_track = 0;
    Boss(1)->at[0] += 30;
    Run(3);
    float off = 0;
    for (int k = 0; k < 3; k++) { float d = Boss(1)->at[k] - Boss(0)->at[k]; off += d * d; }
    CHECK(sqrtf(off) < 4, "she is %.1f m from the host's place", (double)sqrtf(off));
    printf("6 the game stopped carrying her: %.1f m off after 3 s\n", (double)sqrtf(off));
    g_track = 1;

    /* 7: somebody joins in the middle */
    Join(so, JOINER, 3, -8); N[3].set("burst_idle", 2);
    Run(2);
    CHECK(P(3).statePhase == P(0).phase && P(3).entity == Boss(3)->entity, "the late joiner sees phase %d, not %d", P(3).statePhase, P(0).phase);
    CHECK(P(3).broken == 13, "the late joiner sees broken limbs %x", P(3).broken);
    Run(20);
    CHECK(N[3].rounds > 0, "she never fires on the late joiner's machine");
    printf("7 a late joiner: phase %d, %d rounds seen\n", P(3).statePhase, N[3].rounds);

    /* 8: the host leaves; the next one goes on with the same fight */
    float left = Total(0);
    uint32_t fight = P(0).fight, gone = Me(0)->net;
    int phase = P(0).phase;
    N[0].in = 0; g_host = 1;
    N[1].sim.role = HOST;
    for (int i = 1; i < 4; i++) { Drop(i, gone); if (Boss(i)) Boss(i)->mine = i == 1; }
    Run(1);
    CHECK(P(1).lead && P(1).phase == phase && P(1).fight == fight && fabsf(Total(1) - left) < 200, "the new host: phase %d (was %d), %.0f left (was %.0f)", P(1).phase, phase, (double)Total(1), (double)left);
    CHECK(P(1).broken == 13 && P(2).broken == 13, "broken limbs after the host left: %x %x", P(1).broken, P(2).broken);
    int r2 = N[2].rounds;
    Run(25);
    CHECK(N[2].rounds > r2 && P(2).fight == fight, "the fight stopped with the old host");
    printf("8 the host left: phase %d, %.0f of %.0f left, and she goes on\n", P(1).phase, (double)Total(1), (double)left);

    /* 9: a win pays everyone who fought, once */
    guard = 0;
    while (!P(1).won && guard++ < 60000) { if (P(1).step == 3 || P(1).step == 2) Shoot(3, 1500); Step(); }
    Run(2);
    for (int i = 1; i < 4; i++) CHECK(N[i].sim.rewards == 1, "player %d was paid %d times", i, N[i].sim.rewards);
    CHECK(!N[0].sim.rewards, "who left was paid");
    Run(6);
    for (int i = 1; i < 4; i++) CHECK(!Boss(i) && !P(i).statePhase && !P(i).entity && N[i].sim.rewards == 1, "machine %d still has a fight, or was paid again", i);
    puts("9 the win: everyone still there paid once, she is gone everywhere");

    /* 10: again in the same mission, and the messages stay under the channel's limit */
    CHECK(N[1].come(), "she would not come again");
    Run(20);
    CHECK(P(2).fight && P(2).fight != fight && P(2).statePhase == 1, "the second fight is not followed");
    int most = 0;
    for (int i = 0; i < 4; i++) if (N[i].sentMost > most) most = N[i].sentMost;
    CHECK(most < 64, "%d messages in a second", most);
    printf("10 a second fight; at most %d messages a second from one machine (the limit is 64)\n", most);

    /* 11: the mission ends in the middle of it */
    for (int i = 1; i < 4; i++) N[i].sim.mission = 0;
    Run(1);
    for (int i = 1; i < 4; i++) CHECK(!P(i).entity && !P(i).statePhase, "machine %d kept the fight after the mission", i);
    CHECK(!N[1].rowN, "the host left its row in the table");
    puts("11 the mission ended: forgotten everywhere");
    printf(g_fails ? "\n%d FAILED\n" : "\nall passed\n", g_fails);
    return g_fails != 0;
}
