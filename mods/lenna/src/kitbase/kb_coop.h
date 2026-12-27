/* kitbase layer 1: co-op. Who acts for everyone, the mod channel and its checks, and a co-op log.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md ("Co-op").
 *
 * The rules (HellForge's docs/modding/concepts.md "Co-op"): the host alone may spawn explosions, projectiles and
 * statuses, and each machine applies the hits on what it simulates. So a kit acts on the shared world only where
 * KbActsForAll() (solo or host); a joiner sends the host a request and the host acts. Effects every player should see
 * travel as messages, and each machine draws its own. Entities travel as network ids, looked up on arrival.
 *
 * A message: KbMsg, then the kit's own payload. The tag names the kind, seq numbers it per sender (older or repeated
 * ones are dropped), net is the sender's Helldiver. A handler runs on the game thread with the sender's Helldiver
 * found on this machine (or 0 when it is not known here). Include after kb_player.h. */
#ifndef KB_COOP_H
#define KB_COOP_H

#include "kb_player.h"

typedef struct KbMsg { uint32_t tag, seq, net, bytes; } KbMsg;
typedef void (*KbMsgFn)(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes);
typedef struct KbMsgKind { uint32_t tag, minBytes, maxBytes; KbMsgFn fn; const char* name; unsigned in, out, refused; } KbMsgKind;
#define KB_MSG_KINDS 16
#define KB_PEERS 4
KB_VAR KbMsgKind kb_msgKinds[KB_MSG_KINDS];
KB_VAR int kb_msgKindCount;
KB_VAR uint32_t kb_msgSeq;
KB_VAR struct { uint64_t peer; uint32_t seq; uint32_t avatar; } kb_peers[KB_PEERS];
KB_VAR uint32_t kb_role = HF_SESSION_SOLO, kb_roleVersion = UINT32_MAX;
/* the kit's co-op switch (0: the kit acts as if solo on every machine, sends nothing and takes no messages) */
KB_VAR int kb_coopOn = 1;

/* the role now: HF_SESSION_SOLO, _HOST or _JOINER (solo when HellForge has no session call) */
KB_FN uint32_t KbRole(void)
{
    HfSession s = {0};
    s.role = HF_SESSION_SOLO;
    if (hf && hf->session) hf->session(self, &s);
    if (s.version != kb_roleVersion || s.role != kb_role)
    {
        if (kb_roleVersion != UINT32_MAX || s.role != HF_SESSION_SOLO)
            Log("co-op: %s", s.role == HF_SESSION_HOST ? "hosting" : s.role == HF_SESSION_JOINER ? "joined a host" : "solo");
        kb_roleVersion = s.version;
        kb_role = s.role;
    }
    return s.role;
}
/* solo or host: this machine may act on the shared world (explosions, projectiles, statuses, spawns, enemies) */
KB_FN int KbActsForAll(void) { return !kb_coopOn || KbRole() != HF_SESSION_JOINER; }
/* co-op: there are other machines to tell */
KB_FN int KbInCoop(void) { return kb_coopOn && KbRole() != HF_SESSION_SOLO; }

/* an entity's network id, checked both ways; 0 when it has none */
KB_FN uint32_t NetOf(uint32_t entity)
{
    uint8_t d[24];
    if (!entity || !hf->entity_of_network || !Descriptor(entity, d)) return 0;
    uint32_t net = Word(d + 16);
    return NetOk(net) && hf->entity_of_network(self, net) == entity ? net : 0;
}
/* the entity a network id names here, 0 when none */
KB_FN uint32_t EntityOfNet(uint32_t net)
{
    if (!NetOk(net) || !hf->entity_of_network) return 0;
    uint32_t e = hf->entity_of_network(self, net);
    return e && e != UINT32_MAX ? e : 0;
}
KB_FN int KbIsHelldiver(uint32_t entity)
{
    uint8_t d[24];
    return entity && Descriptor(entity, d) && Quad(d) == AVATAR;
}
KB_FN int KbFinite(const float* v, int n)
{
    for (int i = 0; i < n; i++) if (!isfinite(v[i])) return 0;
    return 1;
}

/* the other players' Helldivers, from HellForge's player events: a message's sender must be the Helldiver of the peer
 * that sent it */
KB_FN void KbPlayerSpawn(HfMod* mod, const HfPlayerEvent* p, void* user)
{
    if (!p->peer || p->local || !p->entity) return;
    int slot = -1;
    for (int i = 0; i < KB_PEERS; i++)
    {
        if (kb_peers[i].peer == p->peer) { slot = i; break; }
        if (!kb_peers[i].peer && slot < 0) slot = i;
    }
    if (slot < 0) return;
    if (kb_peers[slot].peer != p->peer) kb_peers[slot].seq = 0;
    kb_peers[slot].peer = p->peer;
    kb_peers[slot].avatar = p->entity;
    Log("co-op: player %016llx's Helldiver is entity %u", (unsigned long long)p->peer, p->entity);
}
KB_FN int KbPeerSlot(uint64_t peer)
{
    for (int i = 0; i < KB_PEERS; i++) if (kb_peers[i].peer == peer) return i;
    for (int i = 0; i < KB_PEERS; i++) if (!kb_peers[i].peer) { kb_peers[i].peer = peer; kb_peers[i].seq = 0; kb_peers[i].avatar = 0; return i; }
    return -1;
}

/* a kind of message this kit sends and takes: its tag, the payload's size range and the handler */
KB_FN int KbMsgOn(uint32_t tag, const char* name, uint32_t minBytes, uint32_t maxBytes, KbMsgFn fn)
{
    if (kb_msgKindCount >= KB_MSG_KINDS || maxBytes + sizeof(KbMsg) > HF_MESSAGE_MAX) return 0;
    kb_msgKinds[kb_msgKindCount++] = (KbMsgKind){tag, minBytes, maxBytes, fn, name, 0, 0, 0};
    return 1;
}
KB_FN KbMsgKind* KbMsgKindOf(uint32_t tag)
{
    for (int i = 0; i < kb_msgKindCount; i++) if (kb_msgKinds[i].tag == tag) return &kb_msgKinds[i];
    return NULL;
}
/* sends a payload to HF_TO_ALL or HF_TO_HOST; 1 sent. Nothing is sent in solo. */
KB_FN int KbSend(uint64_t to, uint32_t tag, const void* payload, uint32_t bytes)
{
    KbMsgKind* k = KbMsgKindOf(tag);
    if (!k || !hf->send || !KbInCoop() || bytes > k->maxBytes || bytes < k->minBytes) return 0;
    if (to == HF_TO_HOST && KbRole() == HF_SESSION_HOST) return 0;
    uint8_t buf[HF_MESSAGE_MAX];
    KbMsg h = {tag, ++kb_msgSeq, g_avatarNet ? g_avatarNet : NetOf(atomic_load(&g_avatar)), bytes};
    memcpy(buf, &h, sizeof h);
    if (bytes) memcpy(buf + sizeof h, payload, bytes);
    int ok = hf->send(self, to, buf, (uint32_t)sizeof h + bytes) == 0;
    if (ok) k->out++;
    else if (k->refused++ < 5) Log("co-op: a %s message was not sent (HellForge refused it: its log says why)", k->name);
    return ok;
}
/* HF_ON_MESSAGE: checks the frame, the sender and the order, then the kind's handler */
KB_FN void KbMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    static unsigned told;
    const HfMessageEvent* m = (const HfMessageEvent*)info;
    KbMsg h;
    if (!kb_coopOn || !m->from || m->bytes < sizeof h) return;
    memcpy(&h, m->data, sizeof h);
    KbMsgKind* k = KbMsgKindOf(h.tag);
    const char* why = NULL;
    int slot = KbPeerSlot(m->from);
    uint32_t caster = EntityOfNet(h.net);
    if (!k) why = "an unknown kind";
    else if (h.bytes + sizeof h != m->bytes || h.bytes < k->minBytes || h.bytes > k->maxBytes) why = "the wrong size";
    else if (!g_inMission) why = "not in a mission here";
    else if (slot < 0) why = "more than 4 players";
    else if (h.seq && (int32_t)(h.seq - kb_peers[slot].seq) <= 0) why = "older than one already taken";
    else if (caster && !KbIsHelldiver(caster)) why = "its sender is not a Helldiver";
    else if (caster && kb_peers[slot].avatar && kb_peers[slot].avatar != caster && KbIsHelldiver(kb_peers[slot].avatar)) why = "its sender is another player's Helldiver";
    if (why)
    {
        if (k) k->refused++;
        if (told++ < 30) Log("co-op: a message from %016llx dropped: %s (tag %08x)", (unsigned long long)m->from, why, h.tag);
        return;
    }
    kb_peers[slot].seq = h.seq;
    if (caster) kb_peers[slot].avatar = caster;   /* a respawn: the old Helldiver is gone */
    k->in++;
    k->fn(m->from, caster, m->data + sizeof h, h.bytes);
}
/* An explosion that every player sees. hf->spawn_explosion makes it in the host's world alone (the game's
 * RequestExplosion: "this machine's world"), so a joiner saw nothing of one a kit set off (Melee Sword's AOE: its charge
 * and blast are explosions; the sounds and the slash, drawn by each machine, were there). The game's own callers send
 * rpc_do_explosion to the other machines themselves (game.dll+0x4C89C0 through 0xBE1340): the position, the type, the
 * source's and the owner's network ids, the creditor's peer id and a third entity, none (0x7FFF). This does the same
 * after the host's own. Each machine then runs the explosion for what it owns, as it does for an enemy's. Types are the
 * same numbers everywhere: HellForge only lets players with the same mods play together. source: the Helldiver it comes
 * from. Returns spawn_explosion's answer; 0 on a joiner (ask the host). Not yet played in co-op. */
KB_FN int KbExplosion(uint32_t type, const float at[3], uint32_t source)
{
    if (!KbActsForAll()) return 0;
    int done = hf->spawn_explosion(self, type, at);
    if (!done || !KbInCoop() || HF_API(self)->size < offsetof(HfApi, rpc_send) + sizeof(void*) || !hf->rpc_send) return done;
    uintptr_t user = Pointer(game + 0x347CEF0);   /* the local peer, as HellForge's own explosion call reads it */
    uint64_t peer = 0;
    int32_t kind = (int32_t)type, from = (int32_t)NetOf(source), none = 0x7FFF;
    if (!from) from = none;
    if (user) ReadAt(user + 0xB398, &peer, 8);
    HfRpcArg a[6] = {{HF_RPC_KIND_VECTOR3, 12, at}, {1, 4, &kind}, {1, 4, &from}, {1, 4, &from}, {HF_RPC_KIND_U64, 8, &peer}, {1, 4, &none}};
    static unsigned told;
    if (hf->rpc_send(self, 0x24A7BFCBu /* rpc_do_explosion */, HF_TO_ALL, a, 6) && told++ < 5)
        Log("co-op: explosion %u was not sent to the other players (HellForge's log says why): they will not see it", type);
    return done;
}
/* the kit's init: the message and player listeners (before any KbMsgOn is fine) */
KB_FN int KbCoopInit(void)
{
    if (!hf->send || !hf->entity_of_network)
    {
        Log("co-op: this HellForge has no mod channel: other players will not see this kit's effects");
        return 1;
    }
    return !hf_on_player_spawn(self, KbPlayerSpawn, NULL, 0) && hf->subscribe(self, HF_ON_MESSAGE, KbMessage, NULL, 0);
}
/* a mission's end: a summary for bug reports, and the peers forgotten */
KB_FN void KbCoopEnd(void)
{
    for (int i = 0; i < kb_msgKindCount; i++)
    {
        KbMsgKind* k = &kb_msgKinds[i];
        if (k->in || k->out || k->refused) Log("co-op this mission: %s sent %u, taken %u, dropped or refused %u", k->name, k->out, k->in, k->refused);
        k->in = k->out = k->refused = 0;
    }
    memset(kb_peers, 0, sizeof kb_peers);
}

#endif
