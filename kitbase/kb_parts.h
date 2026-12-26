/* kitbase parts: what an enemy is made of. A big enemy's parts (a tank's turret, a strider's guns, a trooper's shield or
 * pack) are enemies of their own to the game; RootOf and WholeOf find the enemy a part belongs to by what the game's
 * records say it carries (MountComponentData), so a kit's mark, lock or status counts them as one enemy.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after kb_core.h and kb_world.h (her foes: g_foe, g_foeRes; TargetPos, HealthOf, ResOf). Everything is static
 * and marked unused.
 *
 * From Lemuen 0.1.16 to 0.1.21 (her parts.h: Honesta Missio's lock and her marks); Macchiato's cold uses it. The
 * answers are kept a second, in tables with no lock: a kit that asks from the damage event's thread too (as both do)
 * accepts a stale answer there. */
#ifndef KB_PARTS_H
#define KB_PARTS_H
KB_FN float KbPartFlat2(const float a[3], const float b[3]) { float x = a[0] - b[0], y = a[1] - b[1]; return x * x + y * y; }
/* 0.1.19: her living foes and where they are, read once a frame at most: the aim helpers each walked all her foes with
 * a descriptor, a scene-graph and a health read apiece, several times a frame */
KB_VAR struct { uint32_t e, unit; uint64_t res; float p[3]; } kb_partFoe[FOES];
KB_VAR int kb_partFoes;
KB_VAR double kb_partFoesAt = -1;
KB_FN void KbPartFoes(void)
{
    if (kb_partFoesAt == g_now) return;
    kb_partFoesAt = g_now;
    kb_partFoes = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t f = g_foe[k], life;
        int32_t hp = 1;
        if (!f || !TargetPos(f, g_foeRes[k], kb_partFoe[kb_partFoes].p) || (HealthOf(f, &hp, &life) && hp <= 0)) continue;
        kb_partFoe[kb_partFoes].e = f; kb_partFoe[kb_partFoes].unit = UnitOf(f); kb_partFoe[kb_partFoes].res = g_foeRes[k]; kb_partFoes++;
    }
}
/* 0.1.16: what a kind carries: its Mount record's five slots (MountComponentData: each slot's entity is made a child of
 * it at spawn: a bot's gun, a shield, a tank's turret), read once a kind. So a thing
 * in her crosshair that is not one to hold is traced to the enemy that carries it by what the game says, not by how near
 * they stand */
KB_FN int KbPartSlots(uint64_t res, uint64_t out[5])
{
    static struct { uint64_t res, slot[5]; int ok; } c[256];
    unsigned h = (unsigned)(res ^ (res >> 29)) & 255;
    for (unsigned i = 0; i < 256; i++)
    {
        unsigned k = (h + i) & 255;
        if (c[k].res == res) { memcpy(out, c[k].slot, sizeof c[k].slot); return c[k].ok; }
        if (c[k].res) continue;
        /* 0.1.21: from the record itself. get_live reads fields of up to four bytes, so it answered 0 for these (eight) and
         * nothing was ever part of anything */
        uint32_t stride = 0;
        uint8_t rec[5 * 24];
        uintptr_t at = hf->component_record("MountComponentData", res, &stride);
        c[k].res = res;
        c[k].ok = 0;
        if (at && stride >= sizeof rec && ReadAt(at, rec, sizeof rec))
            for (int s = 0; s < 5; s++) { c[k].slot[s] = Quad(rec + 24 * s); if (c[k].slot[s]) c[k].ok = 1; }
        if (c[k].ok)
        {
            static unsigned told;
            if (told++ < 24) Log("what kind %016llx carries: %016llx %016llx %016llx %016llx %016llx", (unsigned long long)res, (unsigned long long)c[k].slot[0],
                                 (unsigned long long)c[k].slot[1], (unsigned long long)c[k].slot[2], (unsigned long long)c[k].slot[3], (unsigned long long)c[k].slot[4]);
        }
        memcpy(out, c[k].slot, sizeof c[k].slot);
        return c[k].ok;
    }
    memset(out, 0, 40);
    return 0;
}
/* does a thing of kind `owner` carry one of kind `item`, itself or through what it carries (two deep: a tank, its turret,
 * the turret's gun)? */
KB_FN int KbPartCarries(uint64_t owner, uint64_t item, int depth)
{
    uint64_t s[5];
    if (!owner || !item || !KbPartSlots(owner, s)) return 0;
    for (int i = 0; i < 5; i++) if (s[i] == item) return 1;
    if (depth < 2) for (int i = 0; i < 5; i++) if (s[i] && KbPartCarries(s[i], item, depth + 1)) return 1;
    return 0;
}
/* The enemy a thing hangs on, by the engine's own links, not by how near it stands: up its unit's parents (the unit
 * object's +0x1D0 is the object it hangs on, whose id is at +8; eight links at most) to the last one that is the unit of
 * one of her living foes. 0: it hangs on none of them. A tank's turret, a strider's guns and a bot's shield are made
 * children of their carrier at spawn (its Mount record), so this names the one enemy they belong to even with two of a
 * kind side by side (Yui: by distance, the marks were not consistent). */
KB_FN uint32_t KbPartParentUnit(uint32_t unit)
{
    uintptr_t o = UnitObject(unit), po = o ? Pointer(o + 0x1D0) : 0;
    uint32_t p = 0;
    return po && ReadAt(po + 8, &p, 4) && p != unit ? p : 0;
}
KB_FN uint32_t KbPartLinked(uint32_t e)
{
    uint32_t u = UnitOf(e), top = 0;
    KbPartFoes();
    for (int up = 0; u && up < 8; up++)
    {
        if (!(u = KbPartParentUnit(u))) break;
        for (int k = 0; k < kb_partFoes; k++) if (kb_partFoe[k].unit == u && kb_partFoe[k].e != e) top = kb_partFoe[k].e;
    }
    return top;
}
/* 0.1.18: one lock for a whole big enemy (Yui: a Factory Strider's body, chin guns and cannon are enemies of their
 * own, and the lock moved between them, the build-up starting over each time). The enemy an enemy is part of: the
 * enemy its unit hangs on (the engine's link); failing that, the nearest living foe within 30 m whose kind carries its
 * kind (the Mount record, itself or through what it carries); itself when there is none. Kept a second, so it is not worked out on every frame and every hit */
KB_FN uint32_t RootOf(uint32_t e, uint64_t res)
{
    static struct { uint32_t e, root; double at; } c[32];
    static unsigned next;
    float p[3], q[3];
    if (!e || !res) return e;
    for (int i = 0; i < 32; i++) if (c[i].e == e && g_now - c[i].at < 1.0) return c[i].root;
    uint32_t root = e, linked = KbPartLinked(e);
    uint64_t rres = 0;
    if (linked) { root = linked; rres = ResOf(linked); }   /* what it hangs on, when the engine says so */
    else if (TargetPos(e, res, p))
    {
        float best = 30.f * 30.f;
        KbPartFoes();
        for (int k = 0; k < kb_partFoes; k++)
        {
            uint32_t f = kb_partFoe[k].e;
            if (f == e || kb_partFoe[k].res == res || !KbPartCarries(kb_partFoe[k].res, res, 0)) continue;
            memcpy(q, kb_partFoe[k].p, 12);
            float d2 = (q[0] - p[0]) * (q[0] - p[0]) + (q[1] - p[1]) * (q[1] - p[1]) + (q[2] - p[2]) * (q[2] - p[2]);
            if (d2 >= best) continue;
            best = d2; root = f; rres = kb_partFoe[k].res;
        }
    }
    if (root != e)
    {
        static uint64_t told[16];
        static unsigned ntold;
        int seen = 0;
        for (unsigned g = 0; g < ntold && g < 16; g++) seen |= told[g] == res;
        if (!seen && ntold < 16) { told[ntold++] = res; Log("parts: entity %u (%016llx) is part of entity %u (%016llx), %s: they count as one enemy", e, (unsigned long long)res, root, (unsigned long long)rres, linked ? "by the engine's link" : "the nearest that carries its kind"); }
    }
    c[next % 32].e = e; c[next % 32].root = root; c[next % 32].at = g_now; next++;
    return root;
}
/* 0.1.21: the enemy this is part of, for her marks: RootOf's, up to three carriers up (a gun on a turret on a tank), each
 * within 15 m across the ground of what it carries (a Factory Strider's length). Its own answers kept a second */
KB_FN uint32_t WholeOf(uint32_t e, uint64_t res)
{
    static struct { uint32_t e, whole; double at; } c[256];
    unsigned h = e & 255;
    if (!e || !res) return e;
    if (c[h].e == e && g_now - c[h].at < 1.0 && g_now >= c[h].at) return c[h].whole;
    uint32_t at = e;
    uint64_t r = res;
    for (int up = 0; up < 3; up++)
    {
        float p[3], q[3];
        uint32_t w = RootOf(at, r);
        uint64_t wr = w != at ? ResOf(w) : 0;
        if (w == at || !wr || !TargetPos(at, r, p) || !TargetPos(w, wr, q) || KbPartFlat2(p, q) > 15.f * 15.f) break;
        at = w; r = wr;
    }
    c[h].e = e; c[h].whole = at; c[h].at = g_now;
    return at;
}
#endif
