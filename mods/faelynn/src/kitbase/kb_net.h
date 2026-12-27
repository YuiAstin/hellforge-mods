/* kitbase net: co-op for a kit. Each machine tells the lobby what its own Helldiver has from the kit (a kit's own flag
 * bits: gas immunity, fire immunity, ...), so whichever machine applies a status or a hit to her (her own, the host,
 * another player's) can apply her passives too, even where that machine's player picked another kit.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after kb_core.h and kb_player.h (g_avatar, g_avatarNet, g_inMission, g_now, Log, NetOk).
 *
 * How: the host keeps the lobby's rows in HellForge's shared table (share_set: every machine holds them, a late joiner
 * gets them all), key her network id, value {magic, flags}. A joined machine sends its own row to the host (send), and
 * the host puts it in the table. Solo: the row stays on this machine. Every machine reads the rows (HF_ON_SHARE) and
 * finds each row's entity (entity_of_network) twice a second.
 *
 * The kit:
 *   KbNetInit(api, mod)   in hellforge_mod_init, after hf/self are set: subscribes HF_ON_MESSAGE and HF_ON_SHARE
 *                         (off, with a log line, on a HellForge before SDK 16)
 *   kb_net_flags = ...    its own flags each frame (0 when the kit isn't picked or the passive is off)
 *   KbNetFrame()          in its frame loop: sends the row when the flags, her network id or the session change
 *   KbNetFlagsOf(entity)  the flags of any player's Helldiver (her own included); 0 for anything else
 * Every machine of a lobby runs the same mods (HellForge's mod sync), so the host has the kit to keep the table. */
#ifndef KB_NET_H
#define KB_NET_H

#define KB_NET_MAGIC 0x314E424Bu   /* "KBN1" */
#define KB_NET_ROWS 8
KB_VAR uint32_t kb_net_flags;
typedef struct KbNetRow { uint32_t net, flags, entity; double resolved; } KbNetRow;
KB_VAR KbNetRow g_netRows[KB_NET_ROWS];
KB_VAR int g_netOn;
KB_VAR uint32_t g_netSentNet = 0xFFFFFFFFu, g_netSentFlags = 0xFFFFFFFFu, g_netSentRole = 0xFFFFFFFFu;
KB_VAR double g_netSentAt;
typedef struct KbNetWire { uint32_t magic, net, flags; } KbNetWire;

KB_FN uint32_t KbNetRole(void)
{
    HfSession s;
    memset(&s, 0, sizeof s);
    hf->session(self, &s);
    return s.role;
}
/* this machine's copy of a row (flags 0: gone) */
KB_FN void KbNetPut(uint32_t net, uint32_t flags)
{
    int free_ = -1;
    for (int i = 0; i < KB_NET_ROWS; i++)
    {
        if (g_netRows[i].net == net && net) { if (flags) { g_netRows[i].flags = flags; g_netRows[i].resolved = 0; } else memset(&g_netRows[i], 0, sizeof g_netRows[i]); return; }
        if (!g_netRows[i].net && free_ < 0) free_ = i;
    }
    if (flags && free_ >= 0) { g_netRows[free_].net = net; g_netRows[free_].flags = flags; g_netRows[free_].entity = 0; g_netRows[free_].resolved = 0; }
}
/* the host's table, and this machine's copy of it */
KB_FN void KbNetHostSet(uint32_t net, uint32_t flags)
{
    KbNetWire w = {KB_NET_MAGIC, net, flags};
    if (hf->share_set(self, (uint64_t)net, &w, flags ? (uint32_t)sizeof w : 0u)) Log("co-op: the shared row for network %u could not be set", net);
    KbNetPut(net, flags);
}
KB_FN void KbNetOnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* m = (const HfMessageEvent*)(const void*)info;
    KbNetWire w;
    if (m->bytes != sizeof w) return;
    memcpy(&w, m->data, sizeof w);
    if (w.magic != KB_NET_MAGIC || !NetOk(w.net) || KbNetRole() != HF_SESSION_HOST) return;
    static unsigned told;
    if (told++ < 16) Log("co-op: a player's Helldiver (network %u) has flags %08X", w.net, w.flags);
    KbNetHostSet(w.net, w.flags);
}
KB_FN void KbNetOnShare(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfShareEvent* s = (const HfShareEvent*)(const void*)info;
    KbNetWire w;
    if (!s->bytes) { KbNetPut((uint32_t)s->key, 0); return; }
    if (s->bytes != sizeof w) return;
    memcpy(&w, s->value, sizeof w);
    if (w.magic == KB_NET_MAGIC && NetOk(w.net)) KbNetPut(w.net, w.flags);
}
KB_FN void KbNetInit(const HfApi* api, HfMod* mod)
{
    if (api->version < 16 || api->size < offsetof(HfApi, share_row) + sizeof api->share_row) { Log("co-op: HellForge is older than SDK 16: her passives reach only her own machine"); return; }
    if (!api->subscribe(mod, HF_ON_MESSAGE, KbNetOnMessage, NULL, 0) || !api->subscribe(mod, HF_ON_SHARE, KbNetOnShare, NULL, 0))
    { Log("co-op: the message events could not be subscribed: her passives reach only her own machine"); return; }
    g_netOn = 1;
}
KB_FN void KbNetFrame(void)
{
    if (!g_netOn) return;
    uint32_t role = KbNetRole(), net = g_avatarNet, flags = g_inMission ? kb_net_flags : 0;
    if (!NetOk(net)) net = 0;
    /* again when something changed; a joiner also every 10 s (the host may have joined after it, or restarted) */
    int changed = net != g_netSentNet || flags != g_netSentFlags || role != g_netSentRole;
    if (changed || (role == HF_SESSION_JOINER && flags && g_now - g_netSentAt > 10))
    {
        /* the old row goes when her network id or the session changes */
        if (changed && NetOk(g_netSentNet) && g_netSentNet != net)
        {
            if (g_netSentRole == HF_SESSION_HOST && role == HF_SESSION_HOST) KbNetHostSet(g_netSentNet, 0);
            else if (role == HF_SESSION_JOINER) { KbNetWire w = {KB_NET_MAGIC, g_netSentNet, 0}; hf->send(self, HF_TO_HOST, &w, sizeof w); }
            KbNetPut(g_netSentNet, 0);
        }
        if (net)
        {
            if (role == HF_SESSION_HOST) KbNetHostSet(net, flags);
            else if (role == HF_SESSION_JOINER) { KbNetWire w = {KB_NET_MAGIC, net, flags}; if (hf->send(self, HF_TO_HOST, &w, sizeof w) == 0) KbNetPut(net, flags); }
            else KbNetPut(net, flags);
        }
        if (changed && (net || NetOk(g_netSentNet))) Log("co-op: her Helldiver (network %u) has flags %08X (%s)", net, flags, role == HF_SESSION_HOST ? "host: shared" : role == HF_SESSION_JOINER ? "joined: sent to the host" : "solo");
        g_netSentNet = net; g_netSentFlags = flags; g_netSentRole = role; g_netSentAt = g_now;
    }
    /* each row's entity on this machine (entities change on a respawn) */
    for (int i = 0; i < KB_NET_ROWS; i++)
        if (g_netRows[i].net && g_now - g_netRows[i].resolved > 0.5)
        {
            uint32_t e = hf->entity_of_network(self, g_netRows[i].net);
            g_netRows[i].entity = e == 0xFFFFFFFFu ? 0 : e;
            g_netRows[i].resolved = g_now;
        }
}
/* the flags of any player's Helldiver; any thread (a status or damage hook) */
KB_FN uint32_t KbNetFlagsOf(uint32_t entity)
{
    if (!entity) return 0;
    if (entity == atomic_load(&g_avatar)) return g_inMission ? kb_net_flags : 0;
    for (int i = 0; i < KB_NET_ROWS; i++) if (g_netRows[i].entity == entity && g_netRows[i].net) return g_netRows[i].flags;
    return 0;
}

#endif
