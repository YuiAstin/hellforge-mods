/* kitbase layer 1: the host's three actions for every player. Explosions, projectiles and statuses.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md ("Co-op").
 *
 * HellForge lets the host alone spawn an explosion or a projectile or apply a status, so a joiner's kit got nothing
 * from the three calls. KbBlast, KbShot and KbStatus stand in for them: solo or host, the call itself (the host tells
 * the other machines of an explosion); a joiner, a request to the host, whose copy of the same kit checks and does it.
 * A kit calls KbActInit once in hellforge_mod_init and nothing else. Not yet played in co-op. Include after kb_coop.h's
 * needs (kb_player.h). */
#ifndef KB_ACT_H
#define KB_ACT_H

#include "kb_coop.h"

#define KB_ACT_BLAST 0x4B414231u    /* "KAB1" */
#define KB_ACT_SHOT 0x4B415331u     /* "KAS1" */
#define KB_ACT_STATUS 0x4B415431u   /* "KAT1" */
#ifndef KB_ACT_REACH
#define KB_ACT_REACH 400.0f   /* a request's position: this far from its sender's Helldiver at most (m) */
#endif
#ifndef KB_ACT_RATE
#define KB_ACT_RATE 60        /* requests taken from one player a second */
#endif
#define KB_ACT_WAITS 16

typedef struct KbAskBlast { uint32_t type; float at[3]; } KbAskBlast;
typedef struct KbAskShot { uint32_t type; float at[3], dir[3]; } KbAskShot;
typedef struct KbAskStatus { uint32_t net, status; float buildup; } KbAskStatus;

/* the role and the game thread, kept for callers on other threads (the hit hooks): KbRole is the game thread's */
KB_VAR atomic_uint kb_actRole;
KB_VAR atomic_ulong kb_actThread;
KB_VAR unsigned kb_actAsked[3], kb_actDone[3], kb_actRefused[3];
KB_VAR struct { uint64_t peer; ULONGLONG second; int count; } kb_actRate[KB_PEERS];
/* requests whose packages were still loading on the host (HF_ACT_WAITING), tried again each update for 3 s */
KB_VAR struct { int kind; KbAskShot a; ULONGLONG until; } kb_actWait[KB_ACT_WAITS];
/* a joiner's requests made off the game thread, sent at the next update */
KB_VAR struct { atomic_int state; uint32_t tag, bytes; uint8_t data[sizeof(KbAskShot)]; } kb_actLater[KB_ACT_WAITS];

KB_FN int KbActJoiner(void) { return kb_coopOn && atomic_load(&kb_actRole) == HF_SESSION_JOINER; }
KB_FN int KbActOnGameThread(void) { return atomic_load(&kb_actThread) == GetCurrentThreadId(); }

/* the host's explosion told to the other machines, as KbExplosion does it, once the explosion itself is under way */
KB_FN void KbActTell(uint32_t type, const float at[3])
{
    if (HF_API(self)->size < offsetof(HfApi, rpc_send) + sizeof(void*) || !hf->rpc_send) return;
    uintptr_t user = Pointer(game + 0x347CEF0);
    uint64_t peer = 0;
    int32_t kind = (int32_t)type, from = (int32_t)NetOf(atomic_load(&g_avatar)), none = 0x7FFF;
    if (!from) from = none;
    if (user) ReadAt(user + 0xB398, &peer, 8);
    HfRpcArg a[6] = {{HF_RPC_KIND_VECTOR3, 12, at}, {1, 4, &kind}, {1, 4, &from}, {1, 4, &from}, {HF_RPC_KIND_U64, 8, &peer}, {1, 4, &none}};
    hf->rpc_send(self, 0x24A7BFCBu /* rpc_do_explosion */, HF_TO_ALL, a, 6);
}
KB_FN int KbActStarted(int r) { return r == (int)HF_ACT_DONE || r == (int)HF_ACT_REQUESTED; }

/* a joiner's request: sent now on the game thread, else kept for the next update. HF_ACT_REQUESTED, or 0. */
KB_FN int KbActAsk(int kind, uint32_t tag, const void* payload, uint32_t bytes)
{
    kb_actAsked[kind]++;
    if (KbActOnGameThread()) return KbSend(HF_TO_HOST, tag, payload, bytes) ? (int)HF_ACT_REQUESTED : 0;
    for (int i = 0; i < KB_ACT_WAITS; i++)
    {
        int empty = 0;
        if (!atomic_compare_exchange_strong(&kb_actLater[i].state, &empty, 1)) continue;
        kb_actLater[i].tag = tag;
        kb_actLater[i].bytes = bytes;
        memcpy(kb_actLater[i].data, payload, bytes);
        atomic_store(&kb_actLater[i].state, 2);
        return (int)HF_ACT_QUEUED;
    }
    return 0;
}

/* hf->spawn_explosion for a kit: every player sees it, whoever's skill it is */
KB_FN int KbBlast(uint32_t type, const float at[3])
{
    if (KbActJoiner()) { KbAskBlast a = {type, {at[0], at[1], at[2]}}; return KbActAsk(0, KB_ACT_BLAST, &a, sizeof a); }
    int r = hf->spawn_explosion(self, type, at);
    if (KbActStarted(r) && kb_coopOn && atomic_load(&kb_actRole) == HF_SESSION_HOST && KbActOnGameThread()) KbActTell(type, at);
    return r;
}
/* hf->spawn_projectile for a kit */
KB_FN int KbShot(uint32_t type, const float at[3], const float dir[3])
{
    if (!KbActJoiner()) return hf->spawn_projectile(self, type, at, dir);
    KbAskShot a = {type, {at[0], at[1], at[2]}, {dir[0], dir[1], dir[2]}};
    return KbActAsk(1, KB_ACT_SHOT, &a, sizeof a);
}
/* hf->apply_status for a kit */
KB_FN int KbStatus(uint32_t entity, uint32_t status, float buildup)
{
    if (!KbActJoiner()) return hf->apply_status(self, entity, status, buildup);
    KbAskStatus a = {NetOf(entity), status, buildup};
    return a.net ? KbActAsk(2, KB_ACT_STATUS, &a, sizeof a) : 0;
}

/* the host: is this request one to do? Its sender's Helldiver is known, it is near that Helldiver, and not too many. */
KB_FN int KbActAllowed(int kind, uint64_t peer, uint32_t caster, const float* at)
{
    const char* why = NULL;
    float me[3];
    uint8_t id[24];
    if (KbRole() != HF_SESSION_HOST) why = "this machine is not the host";
    else if (!caster) why = "its sender's Helldiver is not known here";
    else if (at && (!Descriptor(caster, id) || !UnitNode(Word(id + 12), 0, me))) why = "its sender's Helldiver has no place";
    else if (at)
    {
        float d[3] = {at[0] - me[0], at[1] - me[1], at[2] - me[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > KB_ACT_REACH * KB_ACT_REACH) why = "too far from its sender";
    }
    if (!why)
    {
        int slot = -1;
        ULONGLONG second = GetTickCount64() / 1000;
        for (int i = 0; i < KB_PEERS; i++) if (kb_actRate[i].peer == peer) { slot = i; break; }
        for (int i = 0; i < KB_PEERS && slot < 0; i++) if (!kb_actRate[i].peer) { kb_actRate[i].peer = peer; slot = i; }
        if (slot < 0) why = "more than 4 players";
        else
        {
            if (kb_actRate[slot].second != second) { kb_actRate[slot].second = second; kb_actRate[slot].count = 0; }
            if (++kb_actRate[slot].count > KB_ACT_RATE) why = "too many in a second";
        }
    }
    if (!why) return 1;
    if (kb_actRefused[kind]++ < 5) Log("co-op: a player's request refused: %s", why);
    return 0;
}
/* the host does a request; 1 when it is to be tried again (its packages are loading) */
KB_FN int KbActDo(int kind, const KbAskShot* a)
{
    int r = kind == 0 ? hf->spawn_explosion(self, a->type, a->at) : hf->spawn_projectile(self, a->type, a->at, a->dir);
    if (r == (int)HF_ACT_WAITING) return 1;
    if (KbActStarted(r)) { kb_actDone[kind]++; if (kind == 0) KbActTell(a->type, a->at); }
    else if (kb_actRefused[kind]++ < 5) Log("co-op: a player's %s was not made (HellForge's answer %d)", kind ? "projectile" : "explosion", r);
    return 0;
}
KB_FN void KbActDoOrWait(int kind, const KbAskShot* a)
{
    if (!KbActDo(kind, a)) return;
    for (int i = 0; i < KB_ACT_WAITS; i++)
        if (!kb_actWait[i].until) { kb_actWait[i].kind = kind; kb_actWait[i].a = *a; kb_actWait[i].until = GetTickCount64() + 3000; return; }
}
KB_FN void KbActBlastMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    KbAskBlast m;
    memcpy(&m, payload, sizeof m);
    if (!KbFinite(m.at, 3) || !KbActAllowed(0, peer, caster, m.at)) return;
    KbAskShot a = {m.type, {m.at[0], m.at[1], m.at[2]}, {0, 0, -1}};
    KbActDoOrWait(0, &a);
}
KB_FN void KbActShotMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    KbAskShot m;
    memcpy(&m, payload, sizeof m);
    if (!KbFinite(m.at, 3) || !KbFinite(m.dir, 3)) return;
    float n = sqrtf(m.dir[0] * m.dir[0] + m.dir[1] * m.dir[1] + m.dir[2] * m.dir[2]);
    if (!(n > 0.1f) || !KbActAllowed(1, peer, caster, m.at)) return;
    for (int i = 0; i < 3; i++) m.dir[i] /= n;
    KbActDoOrWait(1, &m);
}
KB_FN void KbActStatusMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    KbAskStatus m;
    memcpy(&m, payload, sizeof m);
    uint32_t e = EntityOfNet(m.net);
    if (!e || !isfinite(m.buildup) || m.buildup <= 0 || !KbActAllowed(2, peer, caster, NULL)) return;
    int r = hf->apply_status(self, e, m.status, m.buildup > 1000 ? 1000 : m.buildup);
    if (KbActStarted(r)) kb_actDone[2]++;
}

/* every game update: the role for the other threads, the host's waiting requests, a joiner's kept ones */
KB_FN void KbActTick(HfMod* mod, float dt, void* user)
{
    atomic_store(&kb_actThread, GetCurrentThreadId());
    atomic_store(&kb_actRole, KbRole());
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < KB_ACT_WAITS; i++)
    {
        if (kb_actWait[i].until && (now > kb_actWait[i].until || !KbActDo(kb_actWait[i].kind, &kb_actWait[i].a))) kb_actWait[i].until = 0;
        if (atomic_load(&kb_actLater[i].state) != 2) continue;
        KbSend(HF_TO_HOST, kb_actLater[i].tag, kb_actLater[i].data, kb_actLater[i].bytes);
        atomic_store(&kb_actLater[i].state, 0);
    }
}
/* a mission's end: what was asked and done, for bug reports */
KB_FN void KbActMissionEnd(HfMod* mod, const HfStateEvent* e, void* user)
{
    static const char* const name[3] = {"explosions", "projectiles", "statuses"};
    for (int i = 0; i < 3; i++)
    {
        if (kb_actAsked[i] || kb_actDone[i] || kb_actRefused[i])
            Log("co-op this mission: %s asked of the host %u, done for other players %u, refused %u", name[i], kb_actAsked[i], kb_actDone[i], kb_actRefused[i]);
        kb_actAsked[i] = kb_actDone[i] = kb_actRefused[i] = 0;
    }
    memset(kb_actWait, 0, sizeof kb_actWait);
    memset(kb_actRate, 0, sizeof kb_actRate);
    KbCoopEnd();
}
/* the kit's init, after hf, self and game are set: the listeners, the three kinds of request and the update. 1: in. */
KB_FN int KbActInit(void)
{
    int ok = KbCoopInit();
    ok = KbMsgOn(KB_ACT_BLAST, "explosion request", sizeof(KbAskBlast), sizeof(KbAskBlast), KbActBlastMessage) && ok;
    ok = KbMsgOn(KB_ACT_SHOT, "projectile request", sizeof(KbAskShot), sizeof(KbAskShot), KbActShotMessage) && ok;
    ok = KbMsgOn(KB_ACT_STATUS, "status request", sizeof(KbAskStatus), sizeof(KbAskStatus), KbActStatusMessage) && ok;
    ok = !hf_on_mission_end(self, KbActMissionEnd, NULL, 0) && ok;
    ok = hf->on_game_thread(self, KbActTick, NULL) && ok;
    if (!ok) Log("co-op: the kit's requests to the host could not be set up: a joiner's explosions, projectiles and statuses will not happen");
    return ok;
}

#endif
