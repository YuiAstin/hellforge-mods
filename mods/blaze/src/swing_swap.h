/* Blaze: her swings on her chainsaw (Swing Probe 0.7.8, played 2026-12-12: her clip plays, arms and torso as made).
 *
 * The CQC-9's two swings are its own states in the Helldiver's state machine (resource 0x4D1C334D294DFA97, the loaded
 * file read in place). While her chainsaw is in her hands the swing states' clip ids point at her clips; when it is put
 * away the game's are written back. The edit is to the loaded machine every Helldiver shares: anyone swinging a CQC-9
 * while she holds hers swings hers too.
 *
 * Found by the engine's own lookup (CanGetResource exe+0x321930, then ResourceManagerGet exe+0x5F2290 on the resource
 * manager [[exe+0x1A10208]+0x3F8]: 1.5 us, played), its clip lists checked against the game's before any write; the
 * quick pass over 64 KB boundaries (0.4 s, in a thread) if it does not answer.
 *
 * The lists (offsets from state 323's clip list, the anchor):
 *   layer 9 (mask 40: the saw in her right hand): 226, 230 swing A; 228, 232 swing B
 *   the body: layer 0 S52 (A) / S51 (B), 5 clips by aim; layer 1 A 15/17/19/53/55/57, B 14/16/18/52/54/56, the standing
 *   slot (index 0) only: the walking ones keep the game's step
 *   the left arm's IK (chain 4) in the four layer-9 states: 0 (her swing is one-handed)
 *   layer 18's melee_generic states: mask 40 (the game's 41 moved her left arm)
 *   swing_constraint 0: the 18 swing states' constraint lists emptied (tested with it; the turn was her clip's spine) */
#include "legs.h"
#define SM_TYPE UINT64_C(0xA486D4045106165C)
#define SM_NAME UINT64_C(0x4D1C334D294DFA97)
#define SM_CLIPS_323 0x236798u
#define SM_FILE_SIZE 0xACC9C0u
#define NCLIP 10
static const uint64_t kAnchor[NCLIP] = {
    UINT64_C(0x392084A6E95789F2), UINT64_C(0xC36EBDD506F380F4), UINT64_C(0x44C3A101FD11392E), UINT64_C(0x690629AD604B2051), UINT64_C(0xE13280C59B10573E),
    UINT64_C(0x1FB1B25C63AFBEAC), UINT64_C(0xA81B8FB128C2394E), UINT64_C(0x7681FEF7500CD789), UINT64_C(0xC07B6D5967ECEF20), UINT64_C(0xC36EBDD506F380F4)};
static const uint64_t kSawA = UINT64_C(0xCB9A5AD7E030B0A4), kSawB = UINT64_C(0x952AADD5222D97C4);
static const uint64_t kStepA0 = UINT64_C(0x8E608EDBA425A259), kStepB0 = UINT64_C(0x8A59CC2FC7950DF1);
typedef struct { int32_t delta; uint32_t n; int swing; int hand; const char* what; } SwTarget;   /* swing 0 A, 1 B */
static const SwTarget kSw[] = {
    {0x49428, 1, 0, 1, "L9 S226 A"}, {0x4A378, 1, 0, 1, "L9 S230 A"}, {0x49BD0, 1, 1, 1, "L9 S228 B"}, {0x4AB20, 1, 1, 1, "L9 S232 B"},
    {-0x226928, 5, 0, 0, "L0 S52 A"}, {-0x20CF48, 1, 0, 0, "L1 S15 A"}, {-0x20C3A8, 10, 0, 0, "L1 S17 A"}, {-0x20B608, 10, 0, 0, "L1 S19 A"},
    {-0x201160, 1, 0, 0, "L1 S53 A"}, {-0x200560, 10, 0, 0, "L1 S55 A"}, {-0x1FF760, 10, 0, 0, "L1 S57 A"},
    {-0x226E78, 5, 1, 0, "L0 S51 B"}, {-0x20D418, 1, 1, 0, "L1 S14 B"}, {-0x20CA78, 10, 1, 0, "L1 S16 B"}, {-0x20BCD8, 10, 1, 0, "L1 S18 B"},
    {-0x201660, 1, 1, 0, "L1 S52 B"}, {-0x200C60, 10, 1, 0, "L1 S54 B"}, {-0x1FFE60, 10, 1, 0, "L1 S56 B"},
};
#define NSW (int)(sizeof kSw / sizeof kSw[0])
static const uint32_t kIkWeight[4] = {0x4975C, 0x49F04, 0x4A6AC, 0x4AE54};
static const uint32_t kGenericMask[6] = {0x870DC4, 0x873C14, 0x8759FC, 0x877084, 0x877ADC, 0x87A944};
static const int32_t kConstraintCount[] = {-2256560, -2255200, -2151504, -2150272, -2149040, -2147296, -2145552, -2143808, -2102936,
                                           -2101656, -2100376, -2098584, -2096792, -2095000, 300016, 301976, 303936, 305896};
#define NCON (int)(sizeof kConstraintCount / sizeof kConstraintCount[0])

static uint64_t s_swingA = UINT64_C(11399503632073724079);   /* yui/blaze/swing_a, in data/ */
static uint64_t s_swingB = 0;                                /* 0: swing A on both swings */
static atomic_uintptr_t g_lists;          /* state 323's clip list in memory (0: not found yet) */
static atomic_int g_smState;              /* 0 not looked for, 1 looking, 2 found, 3 not found */
static uint64_t g_swSaved[NSW][NCLIP];
static int32_t g_maskSaved[6];
static float g_ikSaved[4];
static uint32_t g_conSaved[NCON];
static int g_swHave, g_swOn;
static unsigned g_swOns;

static int SwVerify(uintptr_t cand)
{
    uint64_t got[NCLIP], q = 0;
    if (hf->read(cand, got, sizeof got) || memcmp(got, kAnchor, sizeof got)) return 0;
    for (int i = 0; i < NSW; i++)
    {
        if (!kSw[i].hand) continue;
        if (hf->read(cand + (uintptr_t)(intptr_t)kSw[i].delta, &q, 8)) return 0;
        /* the game's, or ours from an earlier session's write that the game did not reload */
        if (q != (kSw[i].swing ? kSawB : kSawA) && q != s_swingA && (!s_swingB || q != s_swingB)) return 0;
    }
    if (hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD96D8u, &q, 8) || q != kStepA0) return 0;
    if (hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD9188u, &q, 8) || q != kStepB0) return 0;
    return 1;
}
typedef uint8_t (*SwCanGetFn)(uint64_t type, uint64_t name);
typedef void* (*SwGetFn)(void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved);
/* 1 found, 0 not yet, -1 not this way */
static int SwFast(void)
{
    static SwCanGetFn canGet;
    static SwGetFn get;
    static int proven;
    if (!proven)
    {
        canGet = hf->code_matches(exe + 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D C3 E8 6E 01 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00") ? (SwCanGetFn)(exe + 0x321930) : NULL;
        get = hf->code_matches(exe + 0x5F2290, "4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 44 8B 99 C0 02 00 00 33 F6") ? (SwGetFn)(exe + 0x5F2290) : NULL;
        proven = canGet && get ? 1 : -1;
    }
    if (proven < 0) return -1;
    uintptr_t core = Pointer(exe + 0x1A10208), manager = core ? Pointer(core + 0x3F8) : 0;
    if (!manager || !canGet(SM_TYPE, SM_NAME)) return 0;
    uint64_t type = SM_TYPE, name = SM_NAME, resolved = 0;
    uintptr_t data = (uintptr_t)get((void*)manager, &type, &name, &resolved);
    if (data && SwVerify(data + SM_CLIPS_323)) { atomic_store(&g_lists, data + SM_CLIPS_323); return 1; }
    return -1;
}
static DWORD WINAPI SwQuickThread(LPVOID arg)
{
    (void)arg;
    MEMORY_BASIC_INFORMATION mi;
    uintptr_t found = 0;
    for (uintptr_t a = 0x10000; !found && a < UINT64_C(0x7FFFFFFF0000) && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD p = mi.Protect & 0xFF;
        if (mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (p == PAGE_READWRITE || p == PAGE_READONLY || p == PAGE_WRITECOPY) &&
            mi.RegionSize >= SM_FILE_SIZE)
            for (uintptr_t b = (base + 0xFFFF) & ~(uintptr_t)0xFFFF; b + 0x80 + SM_CLIPS_323 + sizeof kAnchor <= end; b += 0x10000)
            {
                uint64_t q = 0;
                SIZE_T got = 0;
                if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(b + 0x80 + SM_CLIPS_323), &q, 8, &got) && got == 8 && q == kAnchor[0] &&
                    SwVerify(b + 0x80 + SM_CLIPS_323)) { found = b + 0x80 + SM_CLIPS_323; break; }
            }
        if (end <= a) break;
        a = end;
    }
    if (found) atomic_store(&g_lists, found);
    atomic_store(&g_smState, found ? 2 : 3);
    return 0;
}
/* game thread, while she is in a mission: the lookup (retried each second for 20 s), then the quick pass */
static void SwFind(void)
{
    static double next, deadline;
    if (!s_swingSwap || atomic_load(&g_smState) >= 2 || g_now < next) return;
    if (atomic_load(&g_smState) == 1) return;   /* the quick pass runs */
    if (!deadline) deadline = g_now + 20;
    next = g_now + 1;
    int r = SwFast();
    if (r == 1) { atomic_store(&g_smState, 2); Log("her swings: the Helldiver's state machine found (the engine's lookup)"); return; }
    if (r == 0 && g_now < deadline) return;
    atomic_store(&g_smState, 1);
    HANDLE h = CreateThread(NULL, 0, SwQuickThread, NULL, 0, NULL);
    if (h) { CloseHandle(h); Log("her swings: the engine's lookup did not answer; looking through memory (in the background)"); }
    else { atomic_store(&g_smState, 3); Log("her swings: the search could not start: the game's swings stay"); }
}
static int SwWrite(uintptr_t at, const void* v, size_t n)
{
    uint8_t got[80];
    return n <= sizeof got && !hf->write(at, v, n) && !hf->read(at, got, n) && !memcmp(got, v, n);
}
/* 0.1.31: her legs free (legs.h): layer 1's swing states masked off the legs, layer 0 kept out of its swing states.
 * 0.1.36 (Yui: the new clip steps, but its legs were masked away): decided per swing as it starts: moving, her legs stay
 * the game's walk; standing, the clip's own legs (its step). */
static atomic_int g_legMoving = 1;
static int g_legOn, g_legSeen;
static int SwLegs(uintptr_t lists, int legWant)
{
    int bad = 0;
    if (!lists) return 0;
    if (!g_legSeen)
    {
        int32_t m = 0;
        g_legSeen = 1;
        if (!hf->read(lists + (uintptr_t)(intptr_t)kLegMask[0], &m, 4) && m == 51) g_legOn = 1;   /* ours from before a reload */
    }
    if (legWant == g_legOn) return 0;
    int ok = 1;
    for (int i = 0; i < 12 && ok; i++) { int32_t m = 0; ok = !hf->read(lists + (uintptr_t)(intptr_t)kLegMask[i], &m, 4) && m == (g_legOn ? 51 : -1); }
    for (int i = 0; i < 40 && ok; i++) { uint32_t h = 0; ok = !hf->read(lists + (uintptr_t)(intptr_t)kLegEvent[i], &h, 4) && h == kLegEventHash[i] + (g_legOn ? 1u : 0u); }
    if (!ok) { static unsigned t; if (t++ < 3) Log("her swings: her legs stay as they are (the machine is not as expected there)"); return 0; }
    for (int i = 0; i < 12; i++) { int32_t m = legWant ? 51 : -1; bad += !SwWrite(lists + (uintptr_t)(intptr_t)kLegMask[i], &m, 4); }
    for (int i = 0; i < 40; i++) { uint32_t h = kLegEventHash[i] + (legWant ? 1u : 0u); bad += !SwWrite(lists + (uintptr_t)(intptr_t)kLegEvent[i], &h, 4); }
    g_legOn = legWant;
    return bad;
}
static void SwingSwap(int on)
{
    uintptr_t lists = atomic_load(&g_lists);
    if (!s_swingSwap && on) on = 0;
    if (on == g_swOn || !lists) return;
    if (!g_swHave)
    {
        int ok = 1;
        for (int i = 0; i < NSW && ok; i++) ok = !hf->read(lists + (uintptr_t)(intptr_t)kSw[i].delta, g_swSaved[i], 8 * kSw[i].n);
        for (int i = 0; i < 6 && ok; i++) ok = !hf->read(lists + kGenericMask[i], &g_maskSaved[i], 4);
        for (int i = 0; i < 4 && ok; i++) ok = !hf->read(lists + kIkWeight[i], &g_ikSaved[i], 4);
        for (int i = 0; i < NCON && ok; i++) ok = !hf->read(lists + (uintptr_t)(intptr_t)kConstraintCount[i], &g_conSaved[i], 4);
        if (!ok) { Log("her swings: the game's lists could not be read: the game's swings stay"); s_swingSwap = 0; return; }
        /* lists still ours from an earlier write (the mod reloaded, the game did not): the game's ids go back in */
        for (int i = 0; i < NSW; i++)
            for (uint32_t k = 0; k < kSw[i].n; k++)
                if (g_swSaved[i][k] == s_swingA || (s_swingB && g_swSaved[i][k] == s_swingB))
                    g_swSaved[i][k] = kSw[i].hand ? (kSw[i].swing ? kSawB : kSawA) : (k == 0 ? (kSw[i].swing ? kStepB0 : kStepA0) : g_swSaved[i][k]);
        g_swHave = 1;
    }
    int bad = 0;
    for (int i = 0; i < NSW; i++)
    {
        uint64_t want[NCLIP];
        memcpy(want, g_swSaved[i], 8 * kSw[i].n);
        if (on) want[0] = kSw[i].swing && s_swingB ? s_swingB : s_swingA;   /* the hand's clip, and the body's standing slot */
        /* 0.1.34 (Yui: swinging while moving is not my animation): with her legs free (swing_legs), the body states'
         * walking slots get her clip too; the mask keeps her legs in the game's walk, her upper body is all hers */
        if (on && s_swingLegs && !kSw[i].hand)
            for (uint32_t k = 1; k < kSw[i].n; k++) want[k] = want[0];
        bad += !SwWrite(lists + (uintptr_t)(intptr_t)kSw[i].delta, want, 8 * kSw[i].n);
    }
    for (int i = 0; i < 4; i++) { float w = on ? 0.0f : g_ikSaved[i]; bad += !SwWrite(lists + kIkWeight[i], &w, 4); }
    for (int i = 0; i < 6; i++) { int32_t m = on ? 40 : g_maskSaved[i]; bad += !SwWrite(lists + kGenericMask[i], &m, 4); }
    if (!s_swingConstraint || !on)
        for (int i = 0; i < NCON; i++) { uint32_t c = on ? 0 : g_conSaved[i]; bad += !SwWrite(lists + (uintptr_t)(intptr_t)kConstraintCount[i], &c, 4); }
    bad += SwLegs(lists, on && s_swingLegs && atomic_load(&g_legMoving));
    g_swOn = on;
    if (on) g_swOns++;
    static unsigned told;
    if (told++ < 6 || bad) Log("her swings: %s%s", on ? "hers on her chainsaw" : "the game's back", bad ? " (some writes failed)" : "");
}
