/* Her cold, the shatter, the barrier and what her shots deal, on a made-up game: the shipped cold.h and the damage handlers'
 * order as OnDamagePre calls them.
 *   gcc -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-unused-variable -fsanitize=address,undefined -o t cold_test.c -lm && ./t */
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define FOES 16
#define HF_STATUS_STUN_LARGE 1
#define HF_STATUS_FLAMER_SLOWED 2
#define HF_TO_ALL 0
typedef struct { uint32_t target, owner, kind; int32_t amount; float position[3]; } HfDamageEvent;
typedef struct { HfDamageEvent damage; int cancel; } HfDamagePreEvent;
static struct { int (*apply_status)(void); } api = {(int (*)(void))1}, *hf = &api;
static double g_now = 100;
static uint32_t g_foe[FOES] = {1, 2, 3};
static int g_hp[FOES] = {1000, 1000, 1000}, g_sent, g_lastState;
static float s_frigidSeconds = 5, s_frozenSeconds = 8, s_shatterMult = 8, s_stunBuildup = 200, s_slowBuildup = 60;
static void Log(const char* f, ...) { (void)f; }
static int Act(const char* w, int r) { return r; }
static int KbStatus(uint32_t e, uint32_t s, float b) { return 1; }
static int KbInCoop(void) { return 1; }
static uint32_t NetOf(uint32_t e) { return e + 100; }
static uint32_t EntityOfNet(uint32_t n) { return n - 100; }
static int KbSend(uint64_t to, uint32_t tag, const void* p, uint32_t n);
static int HealthOf(uint32_t e, int32_t* hp, uint32_t* l) { *hp = g_hp[e - 1]; return 1; }
static void ScaleDamage(HfDamageEvent* d, double m) { d->amount = (int32_t)floor(d->amount * m + 0.5); }
static int g_bursts; static void BurstEnemy(uint32_t e) { g_bursts++; }
static uint64_t ResOf(uint32_t e) { return e; } static uint32_t WholeOf(uint32_t e, uint64_t r) { return e > 100 ? e - 100 : e; }
static int g_noted; static void KbShatterNote(const float* p, float a) { g_noted++; }
#include "../src/cold.h"
static int KbSend(uint64_t to, uint32_t tag, const void* p, uint32_t n) { g_sent++; g_lastState = (int)((const MsgCold*)p)->state; return 1; }
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAILED line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static int Hit(uint32_t e, uint32_t owner, uint32_t kind, int amount, int weak, int* what)
{
    HfDamagePreEvent p = {{e, owner, kind, amount, {0, 0, 0}}, 0};
    int w = ColdHit(&p, &p.damage, weak);
    if (what) *what = w;
    return p.cancel ? 0 : p.damage.amount;
}
int main(void)
{
    int w;
    CHECK(Hit(1, 7, 0, 100, 1, &w) == 100 && w == 0, "a warm enemy's hit changed");
    Chill(1, 50, "t"); CHECK(Frozen(1) && !Frigid(1), "first cold: Frozen");
    CHECK(g_sent == 1 && g_lastState == 1, "Frozen told once (%d)", g_sent);
    Chill(1, 50, "t"); CHECK(!Frigid(1), "half way"); CHECK(g_sent == 1, "told again");
    CHECK(Hit(1, 7, 0, 100, 0, NULL) == 100, "a Frozen enemy takes hits");
    Chill(1, 50, "t"); CHECK(Frigid(1) && g_lastState == 2, "third cold hit: Frigid");
    uint32_t l[4]; CHECK(FrigidList(l, 4) == 1 && l[0] == 1, "held");
    CHECK(Hit(1, 7, 0, 100, 0, &w) == 0 && w == 1, "a body shot is shrugged off");
    CHECK(Hit(1, 7, 2, 5, 0, NULL) == 0, "burning is shrugged off");
    CHECK(Hit(1, 7, 0, 100, 1, &w) == 800 && w == 2, "a weak spot shatters");
    CHECK(!Frigid(1) && !Frozen(1), "thawed"); CHECK(Hit(1, 7, 0, 100, 1, NULL) == 100, "once");
    CHECK(atomic_load(&g_doIn) == 1 && g_do[0].what == DO_THAW, "the thaw is told");
    g_now += 1; MakeFrigid(2, "t");
    CHECK(Hit(2, 9, 4, 8, 0, &w) == 0 && w == 1 && Frigid(2), "a blast in the moment it froze is shrugged off");
    g_now += 0.5;
    CHECK(Hit(2, 9, 0, 500, 0, NULL) == 0, "a shell's hit"); CHECK(Hit(2, 9, 4, 200, 0, NULL) == 5600, "and its blast: one shatter of both");
    g_now += 1; MakeFrigid(2, "t"); g_now += 0.5; CHECK(Hit(2, 9, 4, 200, 0, NULL) == 1600, "blast first"); CHECK(Hit(2, 9, 0, 500, 0, NULL) == 4000, "then its shell's hit");
    CHECK(Hit(2, 9, 0, 500, 0, NULL) == 500, "only once");
    MakeFrigid(3, "t"); g_now += 5.1; CHECK(!Frigid(3) && Hit(3, 7, 0, 10, 0, NULL) == 10, "Frigid ends by itself");
    Chill(3, 50, "t"); g_now += 8.1; Chill(3, 99, "t"); CHECK(!Frigid(3), "cold does not add up after Frozen ran out");
    g_hp[2] = 0; ColdSet(3, 0, 0); Chill(3, 50, "t"); CHECK(!Frozen(3), "the dead stay warm");
    MsgCold m = {101, 2, 5}; ColdMessage(0, 0, &m, sizeof m); CHECK(Frigid(1), "a friend's Frigid is ours too");
    m.state = 0; ColdMessage(0, 0, &m, sizeof m); CHECK(!Frigid(1) && g_bursts == 1, "and its thaw, with a burst");
    m.seconds = NAN; m.state = 2; ColdMessage(0, 0, &m, sizeof m); CHECK(!Frigid(1), "nonsense refused");
    m.seconds = 5; m.net = 199; ColdMessage(0, 0, &m, sizeof m);
    CHECK(Hit(9, 7, 0, 10, 1, NULL) == 10, "an unknown target");
    g_hp[2] = 1000; g_now += 20; MakeFrigid(3, "t"); g_now += 4; int sentBefore = g_sent; Chill(3, 30, "t");
    CHECK(g_sent == sentBefore + 1 && g_lastState == 3, "more cold on a Frigid enemy is told");
    g_now += 4; CHECK(Frigid(3), "and keeps it Frigid past its first time"); Chill(3, 30, "t"); Chill(3, 30, "t"); g_now += 0.1; Chill(3, 30, "t");
    g_now += 4.8; CHECK(Frigid(3), "again"); g_now += 0.3; CHECK(!Frigid(3) && !Frozen(3), "then it ends");
    m.net = 102; m.state = 3; m.seconds = 5; ColdMessage(0, 0, &m, sizeof m); CHECK(!Frigid(2), "a friend's 'longer' does not freeze a warm enemy");
    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
