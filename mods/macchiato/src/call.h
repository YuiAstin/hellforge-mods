/* Her WA 2000 on a key (key_rifle, bound to nothing until the player gives it one): for players who would rather not carry it in their loadout.
 * As Loreley's DSR-50: the key puts it in her support slot, the key again gives her a support weapon of her own kind
 * back. The swap is kitbase wield's: the rifle spawned at her feet with its package loaded, the inventory's take into
 * the slot (it drops what the slot held, removed after) and her switch request. */
enum { W_IDLE, W_PACKAGE, W_PUTAWAY, W_SPAWNED, W_HELD, W_BACKPACKAGE, W_BACKSPAWNED };
static int g_w;
static uint32_t g_called, g_wOld, g_wNew, g_wSel;
static uint64_t g_wOldRes, g_wPkg, g_calledPkg;
static double g_wAt, g_wSwapAt, g_wMadeAt, g_callLeft;
static unsigned g_frame, g_wMadeFrame;
static struct { uint32_t e; uint64_t res; double at; } g_wGone[4];
static void RemoveNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOf(e) == res && remove && em) remove(em, e);
}
static void RemoveLater(uint32_t e, uint64_t res)
{
    for (int i = 0; i < 4; i++)
        if (!g_wGone[i].e) { g_wGone[i].e = e; g_wGone[i].res = res; g_wGone[i].at = g_now + 0.5; return; }
    RemoveNow(e, res);
}
static void GoneFrame(void)
{
    for (int i = 0; i < 4; i++)
        if (g_wGone[i].e && g_now >= g_wGone[i].at) { RemoveNow(g_wGone[i].e, g_wGone[i].res); g_wGone[i].e = 0; }
}
static void CallAbort(const char* why)
{
    if (g_w == W_IDLE) return;
    Log("her rifle on its key: stopped (%s)", why);
    if (g_inMission && g_called) RemoveNow(g_called, g_waRes);
    g_called = g_wNew = 0;
    g_w = W_IDLE;
}
static void CallOut(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec;
    if (g_callLeft > 0) { Log("her rifle on its key: %.1f s of cooldown left", g_callLeft); return; }
    if (!g_waRes || !WieldReady()) { Log("her rifle on its key: the swap is off (no WA 2000, or the game's code is not the reviewed one)"); return; }
    if (!(rec = InventoryRecord(me)) || !ReadAt(rec, slots, sizeof slots)) { Log("her rifle on its key: her inventory was not found"); return; }
    g_wSel = slots[7] >= 1 && slots[7] <= 3 ? slots[7] : 1;
    g_wOld = slots[2];
    g_wOldRes = ResOf(g_wOld);
    /* its unit and its material are in the Diligence's bundle (hellforge-data.json), so the Diligence's package is the one
     * to load: with another primary in her loadout the game does not have the WA 2000's unit (0.1.24 played: no rifle came) */
    if (!g_calledPkg && !LoadoutPackage(UINT64_C(0x03e67a19b07c6523), &g_calledPkg) && !LoadoutPackage(g_waRes, &g_calledPkg)) g_calledPkg = ~0ull;
    g_wPkg = g_calledPkg == ~0ull ? 0 : g_calledPkg;
    g_w = W_PACKAGE;
    g_wAt = g_now + 8;
    Log("her rifle on its key: out (her selection %u, her support weapon %u, %016llx; package %016llx)", g_wSel, g_wOld, (unsigned long long)g_wOldRes, (unsigned long long)g_wPkg);
}
static void CallBack(void)
{
    g_callLeft = s_callCd;
    g_wPkg = 0;
    if (g_wOldRes && !LoadoutPackage(g_wOldRes, &g_wPkg)) g_wPkg = 0;
    g_w = W_BACKPACKAGE;
    g_wAt = g_now + 8;
    Log("her rifle on its key: back (her support weapon %016llx)", (unsigned long long)g_wOldRes);
}
static void CallPress(void)
{
    if (g_now < g_wSwapAt + 1.5) return;   /* (a swap a moment ago: let it settle) */
    if (g_w == W_IDLE) CallOut();
    else if (g_w == W_HELD) CallBack();
}
static void CallFrame(float dt)
{
    uint32_t me = atomic_load(&g_avatar);
    g_frame++;
    if (g_callLeft > 0) g_callLeft -= dt;
    GoneFrame();
    if (g_w == W_IDLE) return;
    uintptr_t rec = InventoryRecord(me);
    if (!g_alive || !rec) { CallAbort("she is down or gone"); return; }
    switch (g_w)
    {
    case W_PACKAGE:
    case W_BACKPACKAGE:
    {
        int st = g_wPkg ? hf->load_package(self, g_wPkg) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_wAt) CallAbort("a package did not load"); break; }
        if (g_w == W_PACKAGE)
        {
            /* the package is asked for: its unit may take a few frames more */
            if (EntityLoaded(g_waRes) == 0 && g_now <= g_wAt) break;
            if (!(g_called = SpawnNear(g_waRes, "her WA 2000"))) { CallAbort("no rifle came"); break; }
            g_w = W_SPAWNED;
        }
        else if (g_wOldRes)
        {
            if (!(g_wNew = SpawnNear(g_wOldRes, "a support weapon of her own kind"))) { g_wOldRes = 0; break; }
            g_w = W_BACKSPAWNED;
        }
        else
        {
            WieldDrop(me, g_called, 0x8);
            RemoveLater(g_called, g_waRes);
            g_called = 0;
            WieldAsk(g_wSel == 3 ? 1 : g_wSel, "her own weapon back in hand");
            g_w = W_IDLE;
            g_wSwapAt = g_now;
            Log("her rifle on its key: put away (she had no support weapon)");
            break;
        }
        /* its spawn has to finish before it is taken, and a spawned gun reads the frame it is asked for: two frames and
         * readable (kb_wield.h) */
        g_wMadeAt = g_now;
        g_wMadeFrame = g_frame;
        break;
    }
    case W_SPAWNED:
    {
        if (g_frame < g_wMadeFrame + 2 || (ResOf(g_called) != g_waRes && g_now < g_wMadeAt + 1.5)) break;
        if (ResOf(g_called) != g_waRes) { CallAbort("the rifle does not read as one"); break; }
        /* a support weapon in her hands is put away first (taken while held, the swap misbehaved: Hina's gun) */
        uint32_t sel = 0;
        ReadAt(rec + 0x1C, &sel, 4);
        if (sel == 3 && g_wOld) { WieldAsk(1, "her support weapon put away first"); g_w = W_PUTAWAY; g_wAt = g_now + 0.8; g_wMadeAt = g_now; break; }
        g_w = W_PUTAWAY;
        g_wAt = g_wMadeAt = g_now;
        /* fall through */
    }
    case W_PUTAWAY:
    {
        uint32_t sel = 0;
        ReadAt(rec + 0x1C, &sel, 4);
        if (g_now < g_wAt && !(sel == 1 && g_now >= g_wMadeAt + 0.1)) break;
        WieldTake(me, g_called, KB_SLOT_SUPPORT);   /* drops her support weapon */
        if (g_wOld) RemoveLater(g_wOld, g_wOldRes);
        WieldAsk(KB_SLOT_SUPPORT, "her WA 2000 in hand");
        /* her spare magazines (a spawned weapon carries none): a resupply's worth; ammo boxes refill it like any gun */
        {
            HfFn_WeaponRefill refill = hf_fn_WeaponRefill(self);
            if (refill) refill(0, g_called, 1.0f);
        }
        g_w = W_HELD;
        g_wSwapAt = g_now;
        Log("her rifle on its key: in her hands (%u), %d rounds", g_called, MagRounds(g_called));
        break;
    }
    case W_HELD:
    {
        uint32_t support = 0;
        if (ResOf(g_called) != g_waRes) { CallAbort("the rifle is gone"); g_callLeft = s_callCd; break; }
        ReadAt(rec + 8, &support, 4);
        if (support != g_called && g_now > g_wSwapAt + 1)
        {
            Log("her rifle on its key: no longer in her support slot (dropped or swapped): gone");
            RemoveLater(g_called, g_waRes);
            g_called = 0; g_w = W_IDLE; g_callLeft = s_callCd;
        }
        break;
    }
    case W_BACKSPAWNED:
        if (g_frame < g_wMadeFrame + 2 || (ResOf(g_wNew) != g_wOldRes && g_now < g_wMadeAt + 1.5)) break;
        if (ResOf(g_wNew) != g_wOldRes) { Log("her rifle on its key: her new support weapon does not read as one: the rifle stays"); g_w = W_HELD; break; }
        WieldTake(me, g_wNew, KB_SLOT_SUPPORT);   /* drops the rifle */
        RemoveLater(g_called, g_waRes);
        FillUp(g_wNew);
        WieldAsk(g_wSel, "her own weapon back in hand");
        Log("her rifle on its key: put away, her support weapon %u back", g_wNew);
        g_wSwapAt = g_now;
        g_called = g_wNew = 0;
        g_w = W_IDLE;
        break;
    default: g_w = W_IDLE;
    }
}
