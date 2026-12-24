/* What the game may not do to her: stun, stagger, push, down her, or run the AI of the trooper she is built on. And no
 * enemies spawn while she is out. */
static int OnHer(uint32_t e) { return e && e == g_boss.entity; }
static int HitOnHer(const void* hit) { uint32_t t = 0; return hit && g_boss.entity && ReadAt((uintptr_t)hit + 0x20, &t, 4) && t == g_boss.entity; }
/* a hit's outcome: its stagger (+0x0C), push (+0x10), knockdown (+0x1E) and reaction (+0x1F) cleared, its damage kept */
static void ClearPush(void* out, const void* hit)
{
    uint8_t* o = (uint8_t*)out;
    if (!o || !HitOnHer(hit)) return;
    memset(o + 0x0C, 0, 8);
    o[0x1E] = o[0x1F] = 0;
}
typedef uint64_t (*StartFn)(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed, uint64_t s6, uint64_t s7);
static StartFn s_start;
static uint64_t StartDetour(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed, uint64_t s6, uint64_t s7)
{
    return OnHer(entity) ? 0 : s_start(abilities, entity, ability, mode, speed, s6, s7);   /* its flinches and falls are abilities */
}
static HfFn_ApplyStatus s_status;
static void StatusDetour(void* receivers, uint32_t entity, uint32_t type, uint32_t r9, float buildup, uint32_t s6, uint64_t s7)
{
    if (OnHer(entity) && (type == 37 || type == 38 || type == 39 || type == 44 || type == 45 || type == 6)) return;   /* stuns, gas confusion, fire panic */
    s_status(receivers, entity, type, r9, buildup, s6, s7);
}
static HfFn_SetLifeState s_life;
static void LifeDetour(void* health, uint32_t index, uint32_t state, uint32_t kind, uint32_t element)
{
    uint8_t h[88];
    uintptr_t rec;
    if (state && g_boss.entity && health && (rec = HealthRec(g_boss.entity)) && ReadAt((uintptr_t)health + 4112, h, sizeof h) && rec >= (uintptr_t)Quad(h + 72) &&
        index == (uint32_t)((rec - (uintptr_t)Quad(h + 72)) / 440u)) return;   /* the fight's own count ends her */
    s_life(health, index, state, kind, element);
}
typedef uint64_t (*ReactFn)(void* mgr, uint32_t entity, void* dir, uint32_t stagger, uint64_t a5, uint64_t a6, uint64_t a7);
static ReactFn s_react;
static uint64_t ReactDetour(void* mgr, uint32_t entity, void* dir, uint32_t stagger, uint64_t a5, uint64_t a6, uint64_t a7)
{
    return OnHer(entity) ? 0 : s_react(mgr, entity, dir, stagger, a5, a6, a7);
}
typedef uintptr_t (*CalcFn)(uintptr_t a, void* out, const void* hit);
typedef void (*DispatchFn)(uintptr_t a, void* out, const void* hit);
typedef uintptr_t (*EmitFn)(uintptr_t a, void* result, const void* hit, uint32_t mode);
static CalcFn s_calc;
static DispatchFn s_dispatch;
static EmitFn s_emit;
static uintptr_t CalcDetour(uintptr_t a, void* out, const void* hit) { uintptr_t r = s_calc(a, out, hit); ClearPush(out, hit); return r; }
static void DispatchDetour(uintptr_t a, void* out, const void* hit) { s_dispatch(a, out, hit); ClearPush(out, hit); }
static uintptr_t EmitDetour(uintptr_t a, void* result, const void* hit, uint32_t mode) { ClearPush(result, hit); return s_emit(a, result, hit, mode); }
typedef uint8_t (*AllowFn)(uintptr_t ctx, uint32_t channel, uint8_t flag);
static AllowFn s_allow;
static uint8_t AllowDetour(uintptr_t ctx, uint32_t channel, uint8_t flag) { return g_boss.entity ? 0 : s_allow(ctx, channel, flag); }
/* the trooper's flinches as animation events, by the engine's hash of their names */
typedef uint64_t (*TrigFn)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static TrigFn s_trig;
static uint32_t g_swallow[21];
static uint32_t Thin(const char* s)
{
    const uint64_t m = 0xc6a4a7935bd1e995ULL;
    size_t len = strlen(s), n = len / 8, r = len & 7;
    uint64_t h = len * m;
    for (size_t i = 0; i < n; i++) { uint64_t k; memcpy(&k, s + 8 * i, 8); k *= m; k ^= k >> 47; k *= m; h ^= k; h *= m; }
    for (size_t i = r; i > 0; i--) h ^= (uint64_t)(unsigned char)s[8 * n + i - 1] << (8 * (i - 1));
    if (r) h *= m;
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
static uint64_t TrigDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    if (g_boss.unit && (uint32_t)a == g_boss.unit) for (int i = 0; i < 21; i++) if (g_swallow[i] == (uint32_t)b) return 0;
    return s_trig(a, b, c, d);
}
/* her AI: its update is skipped and its destinations refused, since fight.h drives her */
typedef void (*StateFn)(uintptr_t a, uintptr_t mgr, uint32_t index, uint32_t state, float dt);
typedef void (*DestFn)(void* unused, uint32_t entity, const float* pos);
static StateFn s_state;
static DestFn s_dest;
static void StateDetour(uintptr_t a, uintptr_t mgr, uint32_t index, uint32_t state, float dt)
{
    if (g_boss.entity && mgr)
    {
        uintptr_t infos = Pointer(mgr + 0x2348), info = infos ? Pointer(infos + 8u * index) : 0;
        uint32_t e = 0;
        if (info && ReadAt(info + 8, &e, 4) && OnHer(e)) return;
    }
    s_state(a, mgr, index, state, dt);
}
static void DestDetour(void* unused, uint32_t entity, const float* pos) { if (!OnHer(entity)) s_dest(unused, entity, pos); }
static int Guard(uintptr_t at, const char* code, void* detour, void** original, const char* what)
{
    int ok = hf->code_matches(at, code) && !hf->hook(self, at, detour, original);
    if (!ok) Log("%s: OFF (not the reviewed code, or refused)", what);
    return ok;
}
/* once the game is loaded; 0: she cannot be driven, so she must not come */
static int GuardInstall(void)
{
    static const char *const sizes[] = {"light", "medium", "heavy", "small", "large"}, *const dirs[] = {"front", "back", "left", "right"};
    char b[40];
    for (int i = 0; i < 20; i++) { snprintf(b, sizeof b, "hit_%s_%s", sizes[i / 4], dirs[i % 4]); g_swallow[i] = Thin(b); }
    g_swallow[20] = Thin("suppressed");
    Guard(game + 0x941A20, "48 8B C4 44 89 48 20 4C 89 40 18 48 89 48 08 53 41 57 48 83 EC 78 3B 15", (void*)ReactDetour, (void**)&s_react, "her stagger");
    Guard(game + 0x129D180, "48 89 4c 24 08 53 55 56 57 41 55 48 83 ec 60 41 8b 40 20 33 f6 3b 05 85 6a 1e 02 49 8b f8 44 0f", (void*)DispatchDetour, (void**)&s_dispatch, "pushes by explosions");
    Guard(game + 0x129DD30, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 81 ec a0 00 00 00 44", (void*)EmitDetour, (void**)&s_emit, "pushes sent");
    Guard(game + 0x129DC30, "48 89 5c 24 08 57 48 83 ec 30 33 c0 0f 57 c0 0f 11 02 49 8b f8 48 8b da 0f 11 42 10 89 42 20 41", (void*)CalcDetour, (void**)&s_calc, "pushes by hits");
    Guard(game + 0x952EB0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 4c 8b 15 a2 35 9d 02 45 33", (void*)AllowDetour, (void**)&s_allow, "holding enemy spawns");
    return Guard(game + 0xAA9B20, "40 56 48 83 EC 40 41 83 C1 FE 48 8B F2 41 83 F9 0D", (void*)StateDetour, (void**)&s_state, "her AI's update") &&
           Guard(game + 0x5B36C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50", (void*)DestDetour, (void**)&s_dest, "her AI's destinations");
}
/* the animation trigger's address is known only once the engine has filled its table */
static void GuardFrame(void)
{
    static int done;
    static double next;
    if (done || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs), g = Pointer(game + 0x3326308), api = g ? Pointer(g + 0x18) : 0, t = api ? Pointer(api + 0x370) : 0;
    if (!t || t < x || t >= x + xs) return;
    done = 1;
    if (Thin("idle") != 0xFF6F5373u || hf->hook(self, t, (void*)TrigDetour, (void**)&s_trig)) Log("her flinches: OFF (the animation trigger could not be hooked)");
}
