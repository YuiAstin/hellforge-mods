/* Lock & Load: Hina's passive, as the mod she leaves when she is beaten (Boss Probe). One copy, no ranks; it never drops
 * and is not sold.
 *
 * An emptied magazine of the gun in her hands reloads at once, and her shots deal more for a while; once each cooldown
 * for each kind of gun. As in the playable Hina (mods/hina, ReloadFrame), whose own passive it leaves alone: with her
 * picked, the mod does nothing. This machine's Helldiver only: her gun's rounds and her hits are decided here, so it
 * works the same for a client. */
#ifndef LOCK_LOAD_H
#define LOCK_LOAD_H

#include "kitbase/kb_wield.h"

#define LL_GUNS 8
static float s_llBuff = 0.21f, s_llSeconds = 16, s_llCooldown = 60;
static int g_llOn;                      /* fitted, this mission */
static uint64_t g_llRes[LL_GUNS];       /* the kinds of gun it was spent on, and when */
static double g_llAt[LL_GUNS];
static double g_llUntil;                /* the damage lasts till then */
static uint32_t g_llHeld, g_llWait;     /* the gun held last frame; the one whose reload is waited on */
static int g_llRounds = -1;
static double g_llWaitUntil;
static unsigned g_llReloads, g_llHits, g_llTold;
static double g_llExtra;

static void LlMission(int on)
{
    g_llOn = on;
    memset(g_llRes, 0, sizeof g_llRes);
    memset(g_llAt, 0, sizeof g_llAt);
    g_llUntil = g_llExtra = 0;
    g_llHeld = g_llWait = 0;
    g_llRounds = -1;
    g_llReloads = g_llHits = g_llTold = 0;
}
static double LlLeft(uint64_t res)
{
    for (int k = 0; k < LL_GUNS; k++) if (g_llRes[k] == res) return g_llAt[k] + s_llCooldown - g_now;
    return 0;
}
static void LlSpend(uint64_t res)
{
    int at = 0;
    for (int k = 0; k < LL_GUNS; k++)
    {
        if (g_llRes[k] == res) { at = k; break; }
        if (g_llAt[k] < g_llAt[at]) at = k;
    }
    g_llRes[at] = res;
    g_llAt[at] = g_now;
}
/* A weapon loaded round by round keeps its loaded rounds in the WeaponRounds manager (game.dll+0x3326CF0). Its fill,
 * 0x77A6F0 (unused, weapon, rounds), reads index -1 for a weapon not in the map, so the map is looked in first. */
static int LlByRounds(uint32_t w)
{
    uintptr_t m = 0, buckets = 0;
    uint32_t size = 0, empty = 0, mult = 0, e[2];
    if (!w || !ReadAt(game + 0x3326CF0u, &m, 8) || !m || !ReadAt(m + 0x28, &buckets, 8) || !buckets || !ReadAt(m + 0x30, &size, 4) ||
        !ReadAt(m + 0x34, &empty, 4) || !ReadAt(m + 0x38, &mult, 4) || !size || (size & (size - 1)) || size > (1u << 22)) return 0;
    for (uint32_t k = 0; k < size; k++)
    {
        if (!ReadAt(buckets + 8ull * ((k + mult * w) & (size - 1)), e, 8) || e[0] == empty) return 0;
        if (e[0] == w) return e[1] != UINT32_MAX;
    }
    return 0;
}
static int LlFill(uint32_t w)
{
    int cap = MagCapacity(w);
    if (cap >= 1 && cap < 3) return 0;          /* one or two rounds a magazine: every shot would empty it */
    if (cap >= 3) { MagAdd(w, cap); return 1; }
    HfFn_MagazineCapacity capacity = hf_fn_MagazineCapacity(self);
    int32_t n = capacity && LlByRounds(w) ? capacity(NULL, w) : 0;
    if (n < 3) return 0;
    ((void (*)(void*, uint32_t, int32_t))(game + 0x77A6F0u))(NULL, w, n);
    return 1;
}
/* every game update of a mission; w: the gun in her hands */
static void LlFrame(uint32_t w)
{
    if (!g_llOn) return;
    int r = w ? MagRounds(w) : -1;
    if (g_llWait)
    {
        /* its rounds read a frame or more late; the time is spent only when the reload lands */
        uint64_t res = ResOf(g_llWait);
        if (res && MagRounds(g_llWait) > 0)
        {
            LlSpend(res);
            g_llReloads++;
            g_llUntil = g_now + s_llSeconds;
            if (g_llTold++ < 20) Log("Lock & Load: gun %u (%016llx) reloaded at once; its next in %.0f s", g_llWait, (unsigned long long)res, (double)s_llCooldown);
            g_llWait = 0;
        }
        else if (!res || g_now >= g_llWaitUntil)
        {
            if (g_llTold++ < 20) Log("Lock & Load: gun %u's reload did not land: its time is not spent", g_llWait);
            g_llWait = 0;
        }
    }
    if (w && w == g_llHeld && r == 0 && g_llRounds > 0 && w != g_llWait)
    {
        uint64_t res = ResOf(w);
        if (res && LlLeft(res) <= 0 && LlFill(w)) { g_llWait = w; g_llWaitUntil = g_now + 0.5; }
    }
    g_llHeld = w;
    g_llRounds = r;
}
/* the damage of one of her shots (kinds 0, 1, 3: projectile, melee projectile, beam), while the bonus lasts */
static double LlDamage(const HfDamageEvent* d)
{
    uint8_t t[24];
    if (!g_llOn || g_now >= g_llUntil || !MineHit(d) || (d->kind != 0 && d->kind != 1 && d->kind != 3) || (Descriptor(d->target, t) && Quad(t) == AVATAR)) return 1;
    g_llHits++;
    g_llExtra += d->amount * (double)s_llBuff;
    return 1 + (double)s_llBuff;
}
#endif
