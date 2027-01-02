#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "windows.h"
#define __declspec(x)
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "lobby_node.h"
#define KB_CORE_H
#define KB_PLAYER_H
#define KB_FRIENDS_H
#define KB_WORLD_H
#define KB_SPAWN_H
#define KB_OFFHAND_H
#define KB_GUNFX_H
#define KB_WALLET_H
#define ST static __attribute__((unused))
static Sim* S;
uint32_t GetTickCount(void) { return (uint32_t)(S->now * 1000) + 77u * (uint32_t)S->id; }

/* ---- the kit base ---- */
#define AVATAR UINT64_C(0x4D1C334D294DFA97)
#define NODE_HEAD 90u
#define FOES 64
#define KB_REQUISITION 0
#define KB_COMMON 1
#define KB_RARE 2
#define KB_SUPER 3
#define KB_MEDALS 4
static const HfApi* hf; static HfMod* self; static uintptr_t game, exe;
static double g_now; static atomic_uint g_avatar; ST uint32_t g_avatarNet; static int g_inMission;
static uint32_t g_foe[FOES]; static uint64_t g_foeRes[FOES];
ST uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
ST uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
ST int ReadAt(uintptr_t a, void* out, size_t n) { if (a < 0x10000) return 0; memcpy(out, (void*)a, n); return 1; }
ST uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) ? v : 0; }
ST int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* i) { *i = 0; return 1; }
static Thing* Of(uint32_t e) { for (int i = 0; i < S->nthings; i++) if (e && S->things[i].entity == e) return &S->things[i]; return NULL; }
ST int Descriptor(uint32_t e, uint8_t out[24]) { Thing* t = Of(e); uint32_t f; if (!t) return 0; f = (uint32_t)t->mine; memcpy(out, &t->res, 8); memcpy(out + 8, &e, 4); memcpy(out + 12, &e, 4); memcpy(out + 16, &t->net, 4); memcpy(out + 20, &f, 4); return 1; }
ST int UnitNode(uint32_t u, uint32_t node, float out[3]) { Thing* t = Of(u); if (!t) return 0; memcpy(out, t->at, 12); if (node == NODE_HEAD) out[2] += 1.6f; if (node == 11) { out[0] += -2 * sinf(t->yaw); out[1] += 2 * cosf(t->yaw); } return 1; }
ST float Dist2(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
ST int NetOk(uint32_t n) { return n && n != 0x7FFF && n != UINT32_MAX; }
ST void Log(const char* fmt, ...) { va_list a; if (S->quiet) return; printf("   [%d %6.2f] ", S->id, S->now); va_start(a, fmt); vprintf(fmt, a); va_end(a); puts(""); }
ST int Focused(void) { return 1; }
ST int Alive(uint32_t e) { Thing* t = Of(e); return t && t->alive; }
ST uintptr_t HealthRec(uint32_t e) { return 0; }
ST uint32_t UnitOf(uint32_t e) { return Of(e) ? e : 0; }
ST uintptr_t UnitObject(uint32_t u) { return 0; }
ST int WorldId(uint32_t* id) { return 0; }
ST float FirstWall(uint32_t id, const float f[3], const float d[3], float len, uint32_t me, uint32_t tu, uint32_t skip, int* hit) { return len + 1; }
ST int PlayerPose(float p[3], float aim[3]) { Thing* t = Of(atomic_load(&g_avatar)); if (!t) return 0; memcpy(p, t->at, 12); if (aim) { aim[0] = -sinf(t->yaw); aim[1] = cosf(t->yaw); aim[2] = 0; } return 1; }
ST int Mine(uint32_t net) { return 0; }
ST void DropFoe(uint32_t e) {}
ST void AddFoe(uint32_t e, uint64_t r) {}
ST int FoeKind(uint64_t r) { return 0; }
ST void OnWeapon(HfMod* m, const HfEventInfo* i, void* u) {}
ST int KbLoadFor(uint64_t r) { return HF_PACKAGE_RESIDENT; }
ST int KbUnitLoaded(uint64_t r) { return 1; }
ST uint32_t KbSpawnEntity(uint64_t r, const float at[3], const char* w) { uint32_t e = 0; S->spawned(S->id, r, at, &e); return e; }
ST int KbRemoveEntity(uint32_t e, uint64_t r) { S->removed(S->id, e); return 1; }
ST void KbSpawnInstall(void) {} ST void KbWorldInstall(void) {} ST int KbOffInstall(void) { return 1; }
static int kb_offReady; ST float g_pose[16];
ST const float* kb_offWorldPose(uint32_t u, int32_t n) { Thing* t = Of(u); if (!t) return NULL; g_pose[4] = -sinf(t->yaw); g_pose[5] = cosf(t->yaw); return g_pose; }
ST int KbOffLive(uint32_t u) { return Of(u) != NULL; }
ST void (*kb_offShow)(uint32_t, uint8_t, uint8_t);
typedef struct { uint32_t unit, owner; int32_t node; } KbOff;
ST void KbOffLoose(KbOff* o) {} typedef const float* (*KbOffPoseFn)(uint32_t, int32_t); typedef uint8_t (*KbOffHasFn)(uint32_t, uint32_t); typedef uint32_t (*KbOffNodeFn)(uint32_t, uint32_t); typedef void (*KbOffSetPoseFn)(uint32_t, int32_t, const float*);
ST KbOffHasFn kb_offHas; ST KbOffNodeFn kb_offNode; ST KbOffSetPoseFn kb_offSetPose; ST uint32_t KbOffName(const char* s) { return 0; }
ST int KbOffKids(uint32_t u, uint32_t o[], int j[], int m) { return 0; } ST uint64_t kb_offRes(uint32_t u) { return 0; } ST void* kb_offObj(uint32_t u) { return NULL; }
ST int KbOffPut(KbOff* o, uint64_t r, uint32_t w, const char* j, const float h[12]) { return 0; } ST void KbOffForget(KbOff* o, const char* w) {}
typedef struct { double shotAt; uint32_t looping; unsigned shots, heard, flashed; float single, start; } KbGunFx;
ST void KbGunFxShot(KbGunFx* x, uint32_t e, uint32_t u, const float a[3], const float d[3]) {} ST void KbGunFxFrame(KbGunFx* x, uint32_t e, float a) {} ST int KbGunFxReady(KbGunFx* x, uint64_t w) { return 1; }
ST int KbReward(uint32_t m, int n) { if (m == KB_REQUISITION) S->rewards++; return 1; } ST int KbRewardInit(const char* n) { return 1; }

#include "../src/hina_boss.c"

/* ---- the SDK ---- */
static struct { const HfApi* api; } g_mod;
static HfApi g_api;
static uint8_t* g_game;
static uint64_t g_list[256], g_shots[16], g_user[0x1800], g_ragdolls[256], g_queue[16];
static HfListener g_onMessage, g_onDamagePre;
static const char* FBuild(void) { return BUILD; }
static void FSession(HfMod* m, HfSession* o) { memset(o, 0, sizeof *o); o->role = S->role; }
static int FSend(HfMod* m, uint64_t to, const void* d, uint32_t n) { S->send(S->id, to, d, n); return 0; }
static int FShareSet(HfMod* m, uint64_t k, const void* v, uint32_t n) { return S->share(S->id, k, v, n); }
static uint32_t FShareGet(HfMod* m, uint64_t k, void* v, uint32_t c) { return S->shared(S->id, k, v, c); }
static uint32_t FOfNet(HfMod* m, uint32_t net) { for (int i = 0; i < S->nthings; i++) if (S->things[i].net == net) return S->things[i].entity; return UINT32_MAX; }
static int FAuthority(HfMod* m, uint32_t e) { Thing* t = Of(e); return t ? t->mine : -1; }
static uint64_t FHash(const char* s) { uint64_t h = 14695981039346656037ull; while (*s) h = (h ^ (uint8_t)*s++) * 1099511628211ull; return h; }
static uintptr_t FBase(const char* n, size_t* size) { *size = 0; return 0; }
static int FFolder() { return 0; }
static int FBlast(HfMod* m, uint32_t t, const float p[3]) { S->blasts++; return 1; }
static int FLive(HfMod* m, HfRef r, const HfField* f, HfLiveValue* v) { return 0; }
static void FFire(void* s, uint32_t t, const float* at, const float* d, uint32_t e, uint32_t z, uint64_t z2) { S->round(S->id, at, d, e); }
static uint64_t FRequest(void* q, const float* p, uint32_t t, uint32_t a, uint32_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i, uint64_t j, uint64_t k, uint64_t l) { S->blasts++; return 0; }
static void* FFunction(HfMod* m, const char* n) { return !strcmp(n, "FireProjectile") ? (void*)FFire : !strcmp(n, "RequestExplosion") ? (void*)FRequest : NULL; }
static int FHookFunction(HfMod* m, const char* n, void* d, void** o, int32_t p) { static int none; *o = &none; return 0; }
static int FSubscribe(HfMod* m, uint32_t kind, HfListener l, void* u, int32_t p) { if (kind == HF_ON_MESSAGE) g_onMessage = l; if (kind == HF_ON_DAMAGE_PRE) g_onDamagePre = l; return 1; }
static uint8_t FakeThrow(uintptr_t c, const void* w) { S->throws++; return 1; }
static void FakeSpeed(void* u, uint32_t e, const float* v) { S->lastThrow = v[2]; }

__attribute__((visibility("default"))) void NodeInit(Sim* s)
{
    S = s;
    g_api.size = sizeof g_api; g_api.version = 17; g_api.build_id = FBuild; g_api.session = FSession; g_api.send = FSend; g_api.share_set = FShareSet; g_api.share_get = FShareGet;
    g_api.entity_of_network = FOfNet; g_api.is_authority = FAuthority; g_api.resource_hash = (void*)FHash; g_api.spawn_explosion = FBlast; g_api.get_live = (void*)FLive;
    g_api.module_base = (void*)FBase; g_api.mod_folder = (void*)FFolder;
    g_api.function = (void*)FFunction; g_api.hook_function = (void*)FHookFunction; g_api.subscribe = (void*)FSubscribe;
    g_mod.api = &g_api; hf = &g_api; self = (HfMod*)&g_mod;
    g_game = calloc(1, 74727424);
    game = (uintptr_t)g_game;
    *(uintptr_t*)(game + 0x347CEA8) = (uintptr_t)g_shots; *(uintptr_t*)(game + PLAYER_LIST) = (uintptr_t)g_list; *(uintptr_t*)(game + LOCAL_USER) = (uintptr_t)g_user;
    *(uintptr_t*)(game + AVATARS) = (uintptr_t)g_ragdolls; *(uintptr_t*)(game + 0x346D558) = (uintptr_t)g_queue;
    g_ragdoll = FakeThrow; g_ragdollSpeed = FakeSpeed; g_ragdollAt = 0; g_avatarStride = 0;
    g_res = FHash("hina"); g_roundRow = 1; g_round = 1; g_canLead = 1; s_move = (HfFn_MoveObject)(uintptr_t)1;
    srand(1000u + (unsigned)s->id);
}
__attribute__((visibility("default"))) void NodeTick(float dt)
{
    uint8_t* l = (uint8_t*)g_list;
    uint32_t n = 0, me = 0;
    for (int i = 0; i < S->nthings; i++)
    {
        Thing* t = &S->things[i];
        if (t->res != AVATAR) continue;
        memcpy(l + 0x2C8 + 0x38 * n, &t->peer, 8); memcpy(l + 0x3A8 + 0x20 * n, &t->net, 4);
        if (t->peer == S->peer) me = t->entity;
        n++;
    }
    memcpy(l + 0x84, &n, 4);
    memcpy((uint8_t*)g_user + 0xB398, &S->peer, 8);
    memcpy((uint8_t*)g_ragdolls + 0x398, &me, 4);
    ((uint8_t*)g_shots)[0x28] = (uint8_t)S->mission;
    Tick(self, dt, NULL);
}
__attribute__((visibility("default"))) void NodeMessage(uint64_t from, const void* d, uint32_t n) { HfMessageEvent e; memset(&e, 0, sizeof e); e.from = from; e.bytes = n; memcpy(e.data, d, n); OnMessage(self, &e.info, NULL); }
__attribute__((visibility("default"))) int32_t NodeDamage(uint32_t target, uint32_t dealerNet, uint64_t creditor, int32_t amount) { HfDamagePreEvent e; memset(&e, 0, sizeof e); g_hitWay.part = PART_BODY; e.damage.target = target; e.damage.dealer = e.damage.owner = dealerNet; e.damage.creditor = creditor; e.damage.amount = amount; OnDamagePre(self, &e.damage.info, NULL); return e.damage.amount; }
/* one part of a round's way through her: at, and the way it goes */
__attribute__((visibility("default"))) void NodeRound(uint32_t target, uint32_t dealerNet, uint64_t creditor, int32_t amount, const float at[3], const float way[3], int part)
{
    HfDamagePreEvent e;
    memset(&e, 0, sizeof e);
    e.damage.target = target; e.damage.dealer = e.damage.owner = dealerNet; e.damage.creditor = creditor; e.damage.amount = amount;
    memcpy(e.damage.position, at, 12); memcpy(g_hitWay.at, at, 12); memcpy(g_hitWay.way, way, 12); g_hitWay.part = part;
    OnDamagePre(self, &e.damage.info, NULL);
}
__attribute__((visibility("default"))) int NodeCome(void) { return Come(); }
__attribute__((visibility("default"))) void NodePeek(Peek* p)
{
    memset(p, 0, sizeof *p);
    p->entity = g_boss.entity; p->fight = g_boss.fight; p->phase = g_fight.phase; p->step = g_fight.step; p->statePhase = g_state.phase; p->won = g_state.won; p->flying = g_flying; p->blink = InterlockedExchange(&g_flyBlink, 0);
    p->lead = g_lead; p->paid = g_paid; p->hp = g_fight.hp; p->shield = g_fight.shield; p->stateHp = g_state.hp; p->stateShield = g_state.shield; p->v[0] = g_flyV[0]; p->v[1] = g_flyV[1]; p->z = g_flyZ; p->to[0] = g_flyTo[0]; p->to[1] = g_flyTo[1];
    p->target = g_target; p->volleyLeft = (uint32_t)(g_volley.left > 0 ? g_volley.left : 0); p->volleyLost = g_volley.lost; p->rng = g_volley.rng; p->hits = g_fight.hits; p->dodges = g_fight.dodges; p->broken = g_state.broken;
}
__attribute__((visibility("default"))) void NodeYaw(float* yaw) { *yaw = g_fly.yaw; }
__attribute__((visibility("default"))) void NodeSet(const char* k, float v) { for (size_t i = 0; i < sizeof kConfig / sizeof kConfig[0]; i++) if (!strcmp(kConfig[i].name, k)) { if (kConfig[i].f) *kConfig[i].f = v; else *kConfig[i].i = (int)v; } }
