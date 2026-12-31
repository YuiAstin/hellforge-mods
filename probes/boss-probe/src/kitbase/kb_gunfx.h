/* kitbase layer 2: a gun that is only a model, heard and seen: a game weapon's firing sounds and muzzle flash.
 *
 * The game posts these for a weapon somebody carries. A model hung on a hand (kb_offhand.h) has no weapon behind it, so
 * they are posted here, as Hoshino's left gun did first. Nothing of the game's is copied: the events, the effect and
 * their package are read from the donor weapon's own records. Heard and seen on this machine only.
 * Game thread. Include after kb_core.h and kb_offhand.h. */
#ifndef KB_GUNFX_H
#define KB_GUNFX_H

#define KB_FX_START 0x1779A10u
typedef struct KbShotEffect { uint64_t effect; float offset[3], turn[3]; uint32_t joint, event, link, flags; } KbShotEffect;
_Static_assert(sizeof(KbShotEffect) == 0x30, "the game's effect record");
typedef int32_t (*KbStartEffectFn)(void* world, uint32_t unit, const void* effect, const float place[4], const float turn[4]);

typedef struct KbGunFx
{
    int state;              /* 0 not read yet, 1 its package is loading, 2 ready, -1 none */
    uint64_t package, flash;
    uint32_t start, stop, single;
    uint32_t looping;       /* the entity its firing loop plays at (0: quiet) */
    double shotAt;
    unsigned shots, heard, flashed;   /* this mission: shots shown, sounds and flashes the game took */
} KbGunFx;

/* The sound source on a unit's root node. The API's "unit source" (+0x590) MAKES one with every call, and it stays until
 * its unit goes: a new one for every shot filled the unit's list, and after about 1000 shots the game closed (2026-12-31).
 * So one is made for a unit and kept, and another only once the game no longer knows it, as the game does for its own
 * weapons (0x614A16). */
KB_FN void* KbSoundObject(HfWwiseApi* api, uintptr_t world, uint64_t unit)
{
    static struct { uintptr_t world; uint64_t unit; uint32_t source; } kept[8];
    static unsigned next;
    void* (*objectOf)(void*, uint32_t) = (void* (*)(void*, uint32_t))api->source_object;
    int at = -1;
    for (int i = 0; i < 8; i++) if (kept[i].unit == unit && kept[i].world == world) at = i;
    if (at >= 0)
    {
        void* o = objectOf((void*)world, kept[at].source);
        if (o && o != (void*)(intptr_t)-1) return o;
    }
    else at = (int)(next++ % 8);
    uint32_t source = ((uint32_t (*)(void*, uint64_t, uint32_t))api->unit_source)((void*)world, unit, 0);
    kept[at].world = world; kept[at].unit = source != UINT32_MAX ? unit : 0; kept[at].source = source;
    void* o = source != UINT32_MAX ? objectOf((void*)world, source) : NULL;
    return o == (void*)(intptr_t)-1 ? NULL : o;
}
/* A sound at an entity, posted as the game posts a weapon's shot: on the source of its unit's root node. 0: the entity
 * has no source now, and nothing was posted. */
KB_FN int KbEntitySound(uint32_t entity, uint32_t event)
{
    HfWwiseApi* api = hf_global_WwiseApi(self);
    HfGame* g = hf_global_Game(self);
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    uintptr_t world = g ? (uintptr_t)g->wwise_world : 0;
    const uint8_t* d = entity && desc ? (const uint8_t*)desc(entity) : NULL;
    uintptr_t eng = Pointer(game + 0x3326308u), ut = eng ? Pointer(eng + 0x18) : 0, unitOf = ut ? Pointer(ut + 0x748) : 0;
    uint32_t index = 0, flags = 0;
    if (!api || !world || !event || !api->post || !api->unit_source || !api->source_object || !d || !unitOf) return 0;
    if (!ReadAt((uintptr_t)d + 0xC, &index, 4) || !ReadAt((uintptr_t)d + 0x14, &flags, 4) || !(flags & 1)) return 0;
    uint64_t unit = ((uint64_t (*)(uint32_t))unitOf)(index);
    void* object = unit ? KbSoundObject(api, world, unit) : NULL;
    if (!object) return 0;
    ((uint64_t (*)(void*, uint32_t, void*, uint64_t))api->post)((void*)world, event, object, 0);
    return 1;
}
/* The donor weapon's sounds and flash, its package asked for. Call until it answers 1. */
KB_FN int KbGunFxReady(KbGunFx* x, uint64_t weapon)
{
    if (x->state == 0)
    {
        uint32_t ws = 0, ls = 0;
        const HfProjectileWeapon* w = (const HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", weapon, &ws);
        uintptr_t l = hf->component_record("LoadoutPackageComponentData", weapon, &ls);
        x->state = -1;
        if (!w || ws < sizeof *w || !l || !ReadAt(l + 8, &x->package, 8)) { Log("gun effects: %016llx has no record to read", (unsigned long long)weapon); return 0; }
        x->start = w->fire_loop_start_audio_event;
        x->stop = w->fire_loop_stop_audio_event;
        x->single = w->fire_single_audio_event;
        if (!x->start || !x->stop) x->start = x->stop = 0;
        ReadAt((uintptr_t)w + 0xE0, &x->flash, 8);
        if (!hf->code_matches(game + KB_FX_START, "4C 8B DC 49 89 5B 10 55 56 57 41 54 41 55 41 56 41 57 49 8D AB C8 FD FF")) x->flash = 0;
        Log("gun effects: %016llx's sounds %08x to %08x, each shot %08x; flash %016llx; package %016llx", (unsigned long long)weapon, x->start, x->stop, x->single,
            (unsigned long long)x->flash, (unsigned long long)x->package);
        x->state = 1;
    }
    if (x->state == 1)
    {
        int st = hf->load_package(self, x->package);
        if (st == HF_PACKAGE_RESIDENT) { x->state = 2; Log("gun effects: loaded"); }
        else if (st != HF_PACKAGE_LOADING) { x->state = -1; Log("gun effects: the package was refused: no sound or flash"); }
    }
    return x->state == 2;
}
/* One shot: the flash on the model `unit` at the muzzle, the sound at `entity`. A weapon with a firing loop starts it
 * with its first shot, and KbGunFxFrame ends it. */
KB_FN void KbGunFxShot(KbGunFx* x, uint32_t entity, uint32_t unit, const float at[3], const float dir[3])
{
    if (x->state != 2) return;
    x->shots++;
    x->shotAt = g_now;
    if (x->start) { if (!x->looping && KbEntitySound(entity, x->start)) { x->looping = entity; x->heard++; } }
    else if (x->single) x->heard += (unsigned)KbEntitySound(entity, x->single);
    uintptr_t world = Pointer(game + 0x346BFA0u);
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    if (!world || !x->flash || !KbOffLive(unit) || !can || !(can(UINT64_C(0xA8193123526FAD64) /* particles */, x->flash) & 1)) return;
    KbShotEffect flash = {x->flash, {0, 0.1f, 0}, {0, 0, 0}, 0, 0xF5EACFD8u, 0, 1 | 8 /* turned; at the place given */};
    float yaw = atan2f(-dir[0], dir[1]) / 2, up = asinf(dir[2] > 1 ? 1 : dir[2] < -1 ? -1 : dir[2]) / 2;
    float p[4] = {at[0], at[1], at[2], 1};
    float q[4] = {cosf(yaw) * sinf(up), sinf(yaw) * sinf(up), sinf(yaw) * cosf(up), cosf(yaw) * cosf(up)};   /* +Y along the shot */
    if (isfinite(q[0] + q[1] + q[2] + q[3] + p[0] + p[1] + p[2])) x->flashed += ((KbStartEffectFn)(game + KB_FX_START))((void*)world, unit, &flash, p, q) != 0;
}
/* The firing loop ended `after` s past the last shot, or at once when its entity is another or gone. */
KB_FN void KbGunFxFrame(KbGunFx* x, uint32_t entity, float after)
{
    if (!x->looping || (x->looping == entity && g_now - x->shotAt < after)) return;
    KbEntitySound(x->looping, x->stop);
    x->looping = 0;
}
#endif
