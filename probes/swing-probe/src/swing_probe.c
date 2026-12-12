/* Swing Probe (yui.swing-probe): research for Blaze's own chainsaw swings. Can one weapon play other swing clips than
 * the game's, for her alone, without changing every Helldiver's?
 *
 * The Helldiver's state machine (resource 0x4D1C334D294DFA97, layer 8) plays a melee weapon's swing from one of four
 * states, entered by the event the weapon sends: melee_weapon_lat (state 323), melee_weapon_one_hand (324),
 * melee_weapon_two_hand (325), melee_weapon_shouldermounted (326). Each is a blend of 10 clips by move direction
 * (standing, then 8 directions). Which one the CQC-9 Defoliation Tool sends is the first thing this logs.
 *
 * Ctrl+Shift+Y cycles three modes (the log says which):
 *   0 watch  nothing changed. Each melee event to your Helldiver is logged by name with the held weapon's resource, and
 *            every other event in the next 1.5 s.
 *   1 swap   the four states' clip lists in the loaded state machine are pointed at another state's clips (two-hand
 *            swings play one-hand clips and the reverse; lat and shoulder-mounted play two-hand / one-hand), but only
 *            while the weapon you held when you picked mode 1 is in your hands. Put it away: the game's clips are back.
 *            The state machine is found once by a memory scan for state 323's clip list (in the background, logged).
 *   2 play   the state machine is left alone. On each melee event your Helldiver also gets the other set's standing
 *            clip played directly (UnitCrossfadeAnimation, outside the state machine) on layer L. Ctrl+Shift+T cycles
 *            L through 0, 1, 2, 8, 18. Whether it shows, or the state machine overrides it, is the question.
 *
 * 0.2.0 (0.1.0 played: the CQC-9, held in the support slot, sends melee_generic, none of the four; the scan took 80 s
 *   and UnitCrossfadeAnimation was not mapped by name): melee_generic's states join the swap: layer 18's upper-body
 *   states 4, 20, 46, 62 (5 clips blended by aim_horizontal) and 32, 42 (one clip) play the two-hand swing's standing
 *   clip instead. The scan starts on its own at the first mission (mode 1 swaps once it is done; the log says when).
 *   UnitCrossfadeAnimation is found by its code when HellForge does not map it. Every event to your Helldiver is
 *   logged now (repeats folded), so the chainsaw's own sawing (fire) shows too.
 *
 * 0.3.0 (0.2.0 played: swapped, still the old swing): the CQC-9's swings are their own moves. Each swing sends a pair of
 *   events, alternating (#3beedd43 + #a8a77297, then #eba137f8 + #46a591eb): one plays the swing on the upper body
 *   (layer 9: states 226 and 230 clip 0xCB9A5AD7E030B0A4, states 228 and 232 clip 0x952AADD5222D97C4, mask 40), the
 *   other the step under it (layers 0 and 1). Mode 1 now swaps the two upper-body swing clips for the two-hand weapon
 *   swing's standing clip (a big, plain difference) and leaves everything else alone. The scan looks at large regions
 *   first.
 *
 * 0.4.0 (0.3.0 played: works, the stand-in points the chainsaw back at her head): Yui's own clips. swing-probe.ini names
 *   them (swing_a, swing_b: clip ids, decimal or 0x hex; 0 keeps the stand-in); their patch goes in data/, as the
 *   kits ship theirs. A swing set to its own id plays that one; swing_b = 0 with swing_a set plays swing A for both.
 *
 * 0.5.0 (0.4.0 played: her swing shows, oddly; Yui: the left-arm IK): the chainsaw's four swing states hold IK chain 4
 *   (the left arm onto the weapon) at weight 1.0, so the game pulled her left hand back to the saw through her
 *   one-handed swing. While swapped, their chain-4 weight is 0 (left_ik in swing-probe.ini: 0 to 1, default 0).
 *
 * 0.5.1 (0.5.0's session ended 4 s after the scan found the machine: the swap never ran): the scan reads with
 *   ReadProcessMemory (one kernel copy per 4 MB, not a checked read per call) and starts as soon as your Helldiver is
 *   there, on the ship too, so it is done before the drop. Its progress is logged every 2 GB.
 *
 * 0.6.0 (0.5.x played: still the game's swing, left to right, arms out): layer 9's swing clips only move the right
 *   hand's fingers, attach_hand_r and weapon_aim (mask 40), so they hold the saw. The body's swing is the other event
 *   of each pair: full-body states on layers 0 and 1 (A: L0 52, L1 15 17 19 53 55 57; B: L0 51, L1 14 16 18 52 54 56;
 *   one clip, or 5 or 10 blended by stance and move direction). Mode 1 now puts Yui's clip in all of them too, so her
 *   whole body plays it. hand_clip in swing-probe.ini: 1 (default) her clip in the hand slots as well, 0 the game's.
 *
 * 0.6.1 (0.6.0 played: mode 1 was picked with the pistol in hand, so it swapped for the pistol and put the game's
 *   clips back when the chainsaw came out): mode 1 swaps while the CQC-9 Defoliation Tool (bf4cfd2aeabfb5a4) is in
 *   hand, whatever was held when the mode was picked.
 *
 * 0.6.2 (0.6.1 played: her swing shows, but she stops walking while swinging): the body states on layer 1 blend 10
 *   clips, standing plus 8 move directions (move_speed, move_angle). Her clip is a standing swing, so by default it now
 *   takes only the standing slot; the 9 moving slots keep the game's walking swings (moving = 0 in swing-probe.ini;
 *   moving = 1 puts hers in all of them, as 0.6.x did).
 *
 * 0.7.0 (research: the 75 s scan): the state machine is asked of the engine first (CanGetResource, then
 *   ResourceManagerGet with its type and name: docs/research/resource-lookup.md), then a quick pass, then the old scan.
 *   With verify_scan = 1 in swing-probe.ini (the default here) the scan runs anyway and the log compares the addresses
 *   ("COMPARE: ... SAME"); mode 1 waits for it. verify_scan = 0 skips the scan once the lookup is checked.
 *
 * 0.7.1 (0.6.1 played: her legs follow her clip (she stops walking), but the arms stay spread and sweep left to right
 *   as the game's; her Blender pose at frame 10 matches what the patch holds): the arms come from a layer above the body.
 *   melee_generic, which every chainsaw swing also sends, puts layer 18 in an upper-body state (4, 20, 32, 42, 46, 62;
 *   mask 41: chest, both arms, head) whose clips do not run on their own (speed 0) and are blended by aim_horizontal,
 *   so the game's arm sweep is likely that variable moving across them. While swapped, those six states get mask
 *   generic_mask (default 40: only the saw's attach point and aim; 41 the game's), so her clip below shows on the arms.
 *
 * 0.7.2 (0.7.1 played: the saw in her right hand, but not the pose Yui made): the pose the game actually shows, recorded.
 *   After each melee_generic (the first 4 swings in each mode) the probe logs 45 frames of 20 bones' positions (her unit's
 *   scene graph, UnitWorldPose, relative to her root node) as POSE lines, to set beside what the patch holds.
 *
 * 0.7.3 (0.7.2's recording: in mode 1 her chest, hips and left arm follow her clip, but for the first 0.35 s of each
 *   swing the RIGHT hand and elbow follow the game's swing path to within 0.1-0.35 m, as in mode 0): something other
 *   than her clip moves the right arm. Suspect: an aim blend (many layers blend right-arm poses by aim_horizontal) with
 *   the game sweeping aim_horizontal through the swing. POSE lines now carry aim_horizontal and aim_vertical, and the
 *   probe hooks UnitAnimationSetVariable: with hold_aim = 1 (swing-probe.ini) aim_horizontal is held at its value from
 *   the swing's start for 1.5 s while swapped. The log counts the calls it saw, to tell whether the game sets it there.
 *
 * 0.7.4 (0.7.3 played: aim_horizontal stays at ~0.42 through every swing, and SetVariable never sees it, so no sweep;
 *   with weapon_aim held still in her patch the right hand still follows the game's swing for 0.1-0.3 s): the hip-aim
 *   layers. Each swing sends aim_hip, which puts layer 3 in a hip-aim state picked by weapon_selected; most have masks
 *   over the right arm (18: right arm and head; 44, 61). With free_right_arm = 1 every non-empty state of layers 2 and 3
 *   whose mask moves the right arm (82 states, arm_states.h) gets mask 40 while swapped. POSE lines carry
 *   weapon_selected too, to pick the one state later.
 *
 * 0.7.5 (0.7.4 played: with the hip-aim layers masked the right hand still follows the game's swing; weapon_selected is
 *   51 for the CQC-9): find the layer by elimination. mute_layers in swing-probe.ini lists layers (e.g. 2-8,10-30) whose
 *   every state gets mask 40 (only the saw's attach point) while swapped, so they stop moving the body; halve the list
 *   until the right arm changes. All 2380 states' mask fields are in all_states.h.
 *
 * 0.7.6 (0.7.5 played: with every other layer muted her right hand still sweeps early; but matched frame by frame,
 *   her clip IS playing: its frame 23-24 at 0.09 s into the swing, frame 44-45 by 0.26 s, then held. The swing state
 *   starts her 1.5 s clip about 0.75 s in and runs it fast, skipping her wind-up): POSE lines now carry the body swing
 *   states' playback speed variables (#0a81dff0, layer 1's swing states' speed; attack_speed).
 *
 * 0.7.7 (0.7.6 played: both speed variables stay 1.0, so nothing plays her clip fast; matching world positions through
 *   a guessed skeleton was not exact enough to say more): LOCAL lines log each recorded bone's local rotation as the
 *   game evaluated it (UnitLocalPose: its 3x3 rotation, as a quaternion x y z w), to set bone by bone against the
 *   clip's own keys with no skeleton guess in between.
 *
 * 0.7.8 (0.7.7 played with layers 2-8 and 10-30 muted: spine1, spine2 and chest still 10-57 degrees off her clip while
 *   the arms, neck and head match it to 0-3, so no other layer moves her spine): constraints, applied after the clips.
 *   Her body swing states on layer 1 each name constraint 3 in their 0x70 list, the hand states on layer 9 constraint 0.
 *   With no_constraint = 1 those lists are emptied (count 0) while swapped, to see whether one of them turns her spine.
 * 0.7.9: the keys are Ctrl+Shift+Y (mode) and T (layer): J and K are the Boss Probe's. (0.7.8 showed the turn was her
 *   clip's spine1, not a constraint.)
 * Changing mode or leaving the mission puts the game's clips back (the change lives only in memory). Solo or host. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.7.9"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "anim_names.h"
#include "arm_states.h"
#include "all_states.h"

#define NSTATE 4
#define NCLIP 10

/* the four melee weapon states of layer 8, from the game's file (offsets from state 323's clip list) */
static const uint32_t kEvent[NSTATE] = {0x8383E730u, 0x3C7794BBu, 0x857D4A53u, 0x37042E4Fu};
static const char* kStateName[NSTATE] = {"lat (323)", "one hand (324)", "two hand (325)", "shoulder-mounted (326)"};
static const uint64_t kClips[NSTATE][NCLIP] = {
    {UINT64_C(0x392084A6E95789F2), UINT64_C(0xC36EBDD506F380F4), UINT64_C(0x44C3A101FD11392E), UINT64_C(0x690629AD604B2051), UINT64_C(0xE13280C59B10573E),
     UINT64_C(0x1FB1B25C63AFBEAC), UINT64_C(0xA81B8FB128C2394E), UINT64_C(0x7681FEF7500CD789), UINT64_C(0xC07B6D5967ECEF20), UINT64_C(0xC36EBDD506F380F4)},
    {UINT64_C(0xD49218CC91A4E973), UINT64_C(0x5959517688D7F861), UINT64_C(0x3CD81B3BD3557B64), UINT64_C(0x8D38C6B8D3BA89BB), UINT64_C(0x034DD9CBE0BEB32E),
     UINT64_C(0xE4CEFA0DCFA70776), UINT64_C(0xCC5C76EA346AAC19), UINT64_C(0x86D6B57E8F4EDC0D), UINT64_C(0x3FADCFA92474F1A3), UINT64_C(0x5959517688D7F861)},
    {UINT64_C(0xD06D126B61B72316), UINT64_C(0x9FF5406DA8B962C5), UINT64_C(0xF19DAEF878596D53), UINT64_C(0x917081F451BEB9A1), UINT64_C(0x6C1CE4E2B32B2BC4),
     UINT64_C(0x6CA145A5BE790DF9), UINT64_C(0x4668291B4F34C5C5), UINT64_C(0x2936F830AE0DF69D), UINT64_C(0x85634E5BDF4DE379), UINT64_C(0x9FF5406DA8B962C5)},
    {UINT64_C(0x5E022A4B005F4539), UINT64_C(0x9C2D2DE942D0B440), UINT64_C(0x690EF32C957B8E74), UINT64_C(0xBBCBF0161DCA698D), UINT64_C(0x6E01A730DB1091A4),
     UINT64_C(0x227808D4A6727646), UINT64_C(0x24E07912F8FF51C0), UINT64_C(0x267F7898448CF2E5), UINT64_C(0xA2FA0E93604562EE), UINT64_C(0x9C2D2DE942D0B440)},
};
static const int kSwapFrom[NSTATE] = {2, 2, 1, 1};   /* which state's clips each plays in mode 1 and 2 */
#define EV_MELEE_GENERIC 0x1B0C7B25u

/* every clip list the swap changes: where (from state 323's list), how many, the game's clips, the stand-in */
typedef struct { uint32_t delta, n; const uint64_t* game; int from; const char* what; } Target;
static const uint64_t kSaw1[1] = {UINT64_C(0xCB9A5AD7E030B0A4)}, kSaw2[1] = {UINT64_C(0x952AADD5222D97C4)};
static uint64_t g_swingA, g_swingB;   /* Yui's clips (swing-probe.ini), 0: the stand-in */
static float g_leftIk = 0.0f;          /* the left-arm IK weight in the swings while swapped (the game's: 1) */
/* chain 4's weight in the four swing states' IK lists (offsets from state 323's clip list) */
static const uint32_t kIkWeight[4] = {0x4975C, 0x49F04, 0x4A6AC, 0x4AE54};
/* layer 18's melee_generic states: their blend-mask field (state +0x6C), offsets from state 323's clip list */
static const uint32_t kGenericMask[6] = {0x870DC4, 0x873C14, 0x8759FC, 0x877084, 0x877ADC, 0x87A944};
static int32_t g_genericMask = 40;
#define NARM (int)(sizeof kArmMask / sizeof kArmMask[0])
static int32_t g_armSaved[NARM];
static int g_armHave, g_freeArm = 1;
#define NALL (int)(sizeof kAllStates / sizeof kAllStates[0])
static int32_t g_allSaved[NALL];
static int g_allHave;
static uint32_t g_muteLayers;   /* bit per layer */
/* the swing states' constraint-list counts (state +0x70), offsets from state 323's clip list: L0 51, 52; L1 14-19, 52-57; L9 226-232 */
static const int32_t kConstraintCount[] = {-2256560, -2255200, -2151504, -2150272, -2149040, -2147296, -2145552, -2143808, -2102936,
                                           -2101656, -2100376, -2098584, -2096792, -2095000, 300016, 301976, 303936, 305896};
#define NCON (int)(sizeof kConstraintCount / sizeof kConstraintCount[0])
static uint32_t g_conSaved[NCON];
static int g_conHave, g_noConstraint;
static const uint64_t kStepA0[5] = {UINT64_C(0x8E608EDBA425A259)}, kStepB0[5] = {UINT64_C(0x8A59CC2FC7950DF1)};
static const Target kTargets[] = {
    {0x0, NCLIP, kClips[0], -2, "L8 S323 lat (the scan's anchor, never written)"},
    {0x49428, 1, kSaw1, -1, "L9 S226 chainsaw swing A"}, {0x4A378, 1, kSaw1, -1, "L9 S230 chainsaw swing A"},
    {0x49BD0, 1, kSaw2, -1, "L9 S228 chainsaw swing B"}, {0x4AB20, 1, kSaw2, -1, "L9 S232 chainsaw swing B"},
    /* the body: full-body states (the game's clips are read from memory before the first swap) */
    {(uint32_t)-0x226928, 5, NULL, -3, "L0 S52 body A"}, {(uint32_t)-0x20CF48, 1, NULL, -3, "L1 S15 body A"},
    {(uint32_t)-0x20C3A8, 10, NULL, -3, "L1 S17 body A"}, {(uint32_t)-0x20B608, 10, NULL, -3, "L1 S19 body A"},
    {(uint32_t)-0x201160, 1, NULL, -3, "L1 S53 body A"}, {(uint32_t)-0x200560, 10, NULL, -3, "L1 S55 body A"},
    {(uint32_t)-0x1FF760, 10, NULL, -3, "L1 S57 body A"},
    {(uint32_t)-0x226E78, 5, NULL, -4, "L0 S51 body B"}, {(uint32_t)-0x20D418, 1, NULL, -4, "L1 S14 body B"},
    {(uint32_t)-0x20CA78, 10, NULL, -4, "L1 S16 body B"}, {(uint32_t)-0x20BCD8, 10, NULL, -4, "L1 S18 body B"},
    {(uint32_t)-0x201660, 1, NULL, -4, "L1 S52 body B"}, {(uint32_t)-0x200C60, 10, NULL, -4, "L1 S54 body B"},
    {(uint32_t)-0x1FFE60, 10, NULL, -4, "L1 S56 body B"},
};
#define NTARGET (int)(sizeof kTargets / sizeof kTargets[0])
static uint64_t g_saved[NTARGET][NCLIP];   /* the game's clips of each list, read before the first swap */
static int g_haveSaved;
static int g_handClip = 1, g_moving = 0;
/* the stand-in: the two-hand weapon swing's standing clip, in every slot */
#define STANDIN_GENERIC UINT64_C(0xD06D126B61B72316)
static void StandIn(const Target* t, uint64_t* out)
{
    uint64_t b = g_swingB ? g_swingB : g_swingA;
    uint64_t own = t->game == kSaw1 || t->from == -3 ? g_swingA : t->game == kSaw2 || t->from == -4 ? b : 0;
    int hand = t->game == kSaw1 || t->game == kSaw2;
    int ti = (int)(t - kTargets);
    for (uint32_t i = 0; i < t->n; i++)
        if ((t->from == -3 || t->from == -4) && t->n == NCLIP && i > 0 && !g_moving && g_haveSaved) out[i] = g_saved[ti][i];
        else out[i] = t->from >= 0 ? kClips[t->from][i] : t->from == -2 ? t->game[i] : (hand && !g_handClip) ? t->game[i] : own ? own : STANDIN_GENERIC;
}
static const int32_t kLayers[] = {0, 1, 2, 8, 18};
#define NLAYERS (int)(sizeof kLayers / sizeof kLayers[0])

static const char* EventName(uint32_t h)
{
    size_t lo = 0, hi = sizeof kEvents / sizeof kEvents[0];
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (kEvents[mid].hash == h) return kEvents[mid].name;
        if (kEvents[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}
static int MeleeState(uint32_t ev)
{
    for (int i = 0; i < NSTATE; i++)
        if (kEvent[i] == ev) return i;
    return -1;
}

static atomic_int g_mode;          /* 0 watch, 1 swap, 2 play */
static atomic_uint g_unit;         /* your Helldiver's scene unit */
static int g_layer;                /* index into kLayers */
static uint64_t g_heldRes;         /* the held weapon's resource */
static uint64_t g_swapRes;         /* mode 1: the weapon it swaps for */
static HfFn_UnitCrossfadeAnimation s_crossfade;

/* ---- the event trigger ---- */
typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger;
#define QN 1024
static uint32_t g_q[QN];
static atomic_int g_qUsed[QN];
static atomic_long g_head;
static long g_tail;
static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t unit = atomic_load(&g_unit);
    if (unit && (uint32_t)a == unit)
    {
        long n = atomic_fetch_add(&g_head, 1);
        if (!atomic_load(&g_qUsed[n % QN])) { g_q[n % QN] = (uint32_t)b; atomic_store(&g_qUsed[n % QN], 1); }
    }
    return s_trigger(a, b, c, d);
}
static int g_trigHooked;
static void HookTrigger(void)
{
    static double next;
    if (g_trigHooked || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    uintptr_t g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, t = unitApi ? Pointer(unitApi + 0x370) : 0;
    if (!t || t < x || t >= x + xs) return;
    g_trigHooked = 1;
    if (hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger)) Log("the event trigger (exe+0x%llx) could not be hooked: off", (unsigned long long)(t - x));
    else Log("event trigger hooked: exe+0x%llx", (unsigned long long)(t - x));
}

/* ---- finding the loaded state machine ----
 * 0.7.0: first the engine's own resource lookup (docs/research/resource-lookup.md), on the game thread, in well under a
 * millisecond: CanGetResource(type, name), then ResourceManagerGet(manager, &type, &name, &resolved), whose result is
 * where the file's bytes start; state 323's clip list is at file offset 0x236798. If that is not there or does not
 * check out, a quick pass (the file at +0x80 of each 64 KB boundary, where every scan so far found it), then the old
 * full scan. verify_scan = 1 in swing-probe.ini (the default in this version) runs the scan too, to compare. */
#define SM_TYPE UINT64_C(0xA486D4045106165C)
#define SM_NAME UINT64_C(0x4D1C334D294DFA97)
#define SM_CLIPS_323 0x236798u        /* state 323's clip list, from the file's start (helldiver_sm.bin) */
#define SM_FILE_SIZE 0xACC9C0u        /* the file's size */
static const uint32_t kSmHeader[4] = {0x16, 0x1F, 0x50, 0x50F};   /* the file's first 16 bytes: (?), 31 layers at +0x50, 1295 events */
static atomic_int g_scan;          /* 0 not started, 1 running, 2 found, 3 not found */
static atomic_uintptr_t g_lists;   /* state 323's clip list in memory */
static atomic_uintptr_t g_fastData;   /* where the engine's lookup said the file starts (0: it did not) */
static int g_verifyScan = 1;
static atomic_int g_scanRunning;   /* the scan thread is reading (mode 1 waits: a swapped list would not match) */
/* every list the probe knows checks out at cand (state 323's clip list) */
static int Verify(uintptr_t cand)
{
    uint64_t got[NCLIP], first = 0;
    if (hf->read(cand, got, sizeof kClips[0]) || memcmp(got, kClips[0], sizeof kClips[0])) return 0;
    for (int s = 1; s < NTARGET; s++)
        if (kTargets[s].game && (hf->read(cand + kTargets[s].delta, got, 8 * kTargets[s].n) || memcmp(got, kTargets[s].game, 8 * kTargets[s].n))) return 0;
    /* the body lists: their first clip must be the game's */
    if (hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD96D8u, &first, 8) || first != kStepA0[0]) return 0;
    if (hf->read(cand + (uintptr_t)(intptr_t)(int32_t)0xFFDD9188u, &first, 8) || first != kStepB0[0]) return 0;
    return 1;
}
static void LogRegion(const char* what, uintptr_t at)
{
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery((LPCVOID)at, &mi, sizeof mi) != sizeof mi) return;
    Log("  %s %llx: allocation %llx (+0x%llx), region %llx size 0x%llx, protect %lx", what, (unsigned long long)at,
        (unsigned long long)(uintptr_t)mi.AllocationBase, (unsigned long long)(at - (uintptr_t)mi.AllocationBase),
        (unsigned long long)(uintptr_t)mi.BaseAddress, (unsigned long long)mi.RegionSize, (unsigned long)mi.Protect);
}

/* the engine's lookup (game thread). 1 found, 0 not yet (try again), -1 not available or it did not check out */
typedef uint8_t (*CanGetFn)(uint64_t type, uint64_t name);
typedef void* (*GetFn)(void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved);
static int FastLookup(void)
{
    static CanGetFn canGet;
    static GetFn get;
    static int proven;   /* 0 not tried, 1 ok, -1 refused */
    if (!proven)
    {
        /* CanGetResource's bytes hold EngineCore's cell (exe+0x1A10208, rip-relative) and the manager's +0x3F8 */
        static const char kCanGet[] = "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D C3 E8 6E 01 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00";
        static const char kGet[] = "4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 44 8B 99 C0 02 00 00 33 F6";
        canGet = hf->code_matches(exe + 0x321930, kCanGet) ? (CanGetFn)(exe + 0x321930) : NULL;
        get = hf->code_matches(exe + 0x5F2290, kGet) ? (GetFn)(exe + 0x5F2290) : NULL;
        proven = canGet && get ? 1 : -1;
        if (proven < 0) Log("fast lookup: %s%s not the reviewed code: off", canGet ? "" : "CanGetResource (exe+0x321930) ", get ? "" : "ResourceManagerGet (exe+0x5F2290)");
    }
    if (proven < 0) return -1;
    uintptr_t core = Pointer(exe + 0x1A10208), manager = core ? Pointer(core + 0x3F8) : 0;
    if (!manager) return 0;
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    if (!canGet(SM_TYPE, SM_NAME)) return 0;
    uint64_t type = SM_TYPE, name = SM_NAME, resolved = 0;
    uintptr_t data = (uintptr_t)get((void*)manager, &type, &name, &resolved);
    QueryPerformanceCounter(&t1);
    double us = (double)(t1.QuadPart - t0.QuadPart) * 1e6 / (double)f.QuadPart;
    uint32_t head[8] = {0};
    int readable = data && ReadAt(data, head, sizeof head);
    Log("fast lookup: ResourceManagerGet(%llx, state_machine, %016llx) = %llx (resolved %016llx) in %.1f us; first bytes %08x %08x %08x %08x %08x %08x",
        (unsigned long long)manager, (unsigned long long)SM_NAME, (unsigned long long)data, (unsigned long long)resolved, us,
        head[0], head[1], head[2], head[3], head[4], head[5]);
    if (!readable) return -1;
    atomic_store(&g_fastData, data);
    if (memcmp(head, kSmHeader, sizeof kSmHeader)) Log("  the header is not the file's (16 00 00 00 1f 00 00 00 50 00 00 00 0f 05 00 00)");
    if (Verify(data + SM_CLIPS_323))
    {
        atomic_store(&g_lists, data + SM_CLIPS_323);
        Log("  FAST: the file starts there; state 323's clip list at %llx", (unsigned long long)(data + SM_CLIPS_323));
        LogRegion("data", data);
        return 1;
    }
    /* not the bytes themselves: a pointer to them in the first 0x100 bytes? */
    for (uint32_t o = 0; o < 0x100; o += 8)
    {
        uintptr_t q = Pointer(data + o);
        if (q && Verify(q + SM_CLIPS_323))
        {
            atomic_store(&g_lists, q + SM_CLIPS_323);
            Log("  FAST (one step): the file starts at [data+0x%x] = %llx; state 323's clip list at %llx", o, (unsigned long long)q, (unsigned long long)(q + SM_CLIPS_323));
            LogRegion("data", q);
            return 1;
        }
    }
    Log("  the clip lists are not at data+0x%x, nor behind a pointer in its first 0x100 bytes: the scan decides", SM_CLIPS_323);
    return -1;
}

/* the quick pass: the file at +0x80 of a 64 KB boundary (where every scan of 0.5-0.6 found it) */
static uintptr_t QuickPass(unsigned long long* probes)
{
    MEMORY_BASIC_INFORMATION mi;
    for (uintptr_t a = 0x10000; a < UINT64_C(0x7FFFFFFF0000) && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD p = mi.Protect & 0xFF;
        if (mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (p == PAGE_READWRITE || p == PAGE_READONLY || p == PAGE_WRITECOPY) &&
            mi.RegionSize >= SM_FILE_SIZE)
            for (uintptr_t b = (base + 0xFFFF) & ~(uintptr_t)0xFFFF; b + 0x80 + SM_CLIPS_323 + sizeof kClips[0] <= end; b += 0x10000)
            {
                uint64_t q = 0;
                SIZE_T got = 0;
                (*probes)++;
                if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(b + 0x80 + SM_CLIPS_323), &q, 8, &got) && got == 8 && q == kClips[0][0] &&
                    Verify(b + 0x80 + SM_CLIPS_323))
                    return b + 0x80 + SM_CLIPS_323;
            }
        if (end <= a) break;
        a = end;
    }
    return 0;
}

static DWORD WINAPI ScanThread(LPVOID arg)
{
    (void)arg;
    const uint8_t* want = (const uint8_t*)kClips[0];
    size_t wantLen = sizeof kClips[0], chunk = 4u << 20;
    uintptr_t found = 0, a = 0x10000;
    unsigned long long scanned = 0, hits = 0, probes = 0;
    ULONGLONG t0 = GetTickCount64();
    found = QuickPass(&probes);
    Log("quick pass (64 KB boundaries + 0x80): %s after %llu reads in %.3f s", found ? "found" : "not found", probes, (GetTickCount64() - t0) / 1000.0);
    if (found) Log("  quick: state 323's clip list at %llx", (unsigned long long)found);
    uintptr_t quick = found;
    found = 0;
    t0 = GetTickCount64();
    uint8_t* buf = (uint8_t*)malloc(chunk + 64);
    MEMORY_BASIC_INFORMATION mi;
    for (int pass = 0; pass < 2 && !found && (!quick || g_verifyScan); pass++)
    for (a = 0x10000; buf && !found && a < UINT64_C(0x7FFFFFFF0000) && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD p = mi.Protect & 0xFF;
        int readable = mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                       (p == PAGE_READWRITE || p == PAGE_READONLY || p == PAGE_WRITECOPY);
        int big = mi.RegionSize >= (8u << 20);
        if (readable && mi.RegionSize >= wantLen && (pass == 0 ? big : !big))
        {
            for (uintptr_t at = base; at < end && !found; at += chunk)
            {
                size_t n = end - at < chunk + wantLen ? end - at : chunk + wantLen;
                SIZE_T got = 0;
                if (n < wantLen || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, buf, n, &got) || got != n) continue;
                if ((scanned >> 31) != ((scanned + n) >> 31)) Log("  scan: %.0f GB read", (scanned + n) / 1e9);
                scanned += n;
                for (size_t i = 0; i + wantLen <= n; i += 8)
                    if (Quad(buf + i) == kClips[0][0] && !memcmp(buf + i, want, wantLen))
                    {
                        hits++;
                        if (Verify(at + i)) { found = at + i; break; }
                    }
            }
        }
        if (found || end <= a) break;
        a = end;
    }
    free(buf);
    if (scanned)
    {
        Log("state machine scan: %s after %.1f GB in %.1f s (%llu partial matches)", found ? "found" : "NOT found", scanned / 1e9,
            (GetTickCount64() - t0) / 1000.0, hits);
        if (found) { Log("  state 323's clip list at %llx", (unsigned long long)found); LogRegion("clip list", found); }
    }
    uintptr_t best = found ? found : quick, fast = atomic_load(&g_lists);
    uintptr_t data = atomic_load(&g_fastData);
    if (data && best) Log("COMPARE: fast data %llx + 0x%x = %llx; %s %llx: %s", (unsigned long long)data, SM_CLIPS_323, (unsigned long long)(data + SM_CLIPS_323),
                          found ? "scan" : "quick pass", (unsigned long long)best, data + SM_CLIPS_323 == best ? "SAME" : "DIFFERENT");
    if (quick && found && quick != found) Log("COMPARE: the quick pass and the scan differ (%llx, %llx)", (unsigned long long)quick, (unsigned long long)found);
    if (!fast && best) atomic_store(&g_lists, best);
    atomic_store(&g_scan, atomic_load(&g_lists) ? 2 : 3);
    if (!atomic_load(&g_lists)) Log("the Helldiver's state machine was not found: mode 1 can't swap");
    atomic_store(&g_scanRunning, 0);
    return 0;
}
static void StartScan(void)
{
    atomic_store(&g_scanRunning, 1);
    HANDLE h = CreateThread(NULL, 0, ScanThread, NULL, 0, NULL);
    if (!h) atomic_store(&g_scanRunning, 0);
    if (h) { CloseHandle(h); Log("scanning memory for the Helldiver's state machine (in the background)%s", atomic_load(&g_lists) ? ": to compare" : ""); }
    else { atomic_store(&g_scan, atomic_load(&g_lists) ? 2 : 3); Log("the scan thread could not start%s", atomic_load(&g_lists) ? "" : ": mode 1 can't swap"); }
}
/* game thread, while your Helldiver is there: the fast lookup (retried each second for 20 s while the engine says it
 * cannot have the resource yet), then the scan if it did not answer or to compare */
static void FindMachine(void)
{
    static double next, deadline;
    int idle = 0;
    if (atomic_load(&g_scan) != 0 || g_now < next) return;
    if (!deadline) deadline = g_now + 20;
    next = g_now + 1;
    int r = FastLookup();
    if (r == 0 && g_now < deadline) return;
    if (r == 0) Log("fast lookup: the engine could not give the state machine in 20 s");
    if (!atomic_compare_exchange_strong(&g_scan, &idle, 1)) return;
    if (r == 1) atomic_store(&g_scan, 2);
    if (r != 1 || g_verifyScan) StartScan();
}

/* ---- the swap ---- */
static int g_swapped;
static void Swap(int on)
{
    uintptr_t lists = atomic_load(&g_lists);
    if (on == g_swapped || !lists || (on && atomic_load(&g_scanRunning))) return;
    int bad = 0;
    if (!g_haveSaved)
    {
        for (int i = 0; i < NTARGET; i++)
            if (hf->read(lists + (uintptr_t)(intptr_t)(int32_t)kTargets[i].delta, g_saved[i], 8 * kTargets[i].n)) { Log("could not read %s: no swap", kTargets[i].what); return; }
        g_haveSaved = 1;
    }
    if (!g_allHave)   /* every state's mask, before any of this probe's writes */
    {
        int ok = 1;
        for (int i = 0; i < NALL && ok; i++) ok = !hf->read(lists + (uintptr_t)(intptr_t)kAllStates[i].delta, &g_allSaved[i], 4);
        g_allHave = ok;
    }
    for (int i = 1; i < NTARGET; i++)
    {
        uint64_t want[NCLIP], got[NCLIP];
        const Target* t = &kTargets[i];
        uintptr_t at = lists + (uintptr_t)(intptr_t)(int32_t)t->delta;
        if (on) StandIn(t, want);
        else memcpy(want, g_saved[i], 8 * t->n);
        if (hf->write(at, want, 8 * t->n) || hf->read(at, got, 8 * t->n) || memcmp(got, want, 8 * t->n))
        {
            bad++;
            Log("  %s: the write FAILED or did not stick", t->what);
        }
    }
    for (int i = 0; i < 4; i++)
    {
        float w = on ? g_leftIk : 1.0f, got = -1;
        if (hf->write(lists + kIkWeight[i], &w, 4) || hf->read(lists + kIkWeight[i], &got, 4) || got != w) { bad++; Log("  left-arm IK weight %d: the write FAILED", i); }
    }
    if (on) Log("  left-arm IK in the swings: %.2f (the game's 1.00)", (double)g_leftIk);
    for (int i = 0; i < 6; i++)
    {
        int32_t m = on ? g_genericMask : 41, got = -2;
        if (hf->write(lists + kGenericMask[i], &m, 4) || hf->read(lists + kGenericMask[i], &got, 4) || got != m) { bad++; Log("  melee_generic mask %d: the write FAILED", i); }
    }
    if (on) Log("  melee_generic's arm layer (L18): mask %d (the game's 41)", (int)g_genericMask);
    if (!g_armHave)
    {
        int ok = 1;
        for (int i = 0; i < NARM && ok; i++) ok = !hf->read(lists + (uintptr_t)(intptr_t)kArmMask[i], &g_armSaved[i], 4);
        g_armHave = ok;
        if (!ok) Log("  the hip-aim masks could not be read: left alone");
    }
    if (g_armHave && (g_freeArm || !on))
    {
        int changed = 0;
        for (int i = 0; i < NARM; i++)
        {
            int32_t m = on ? 40 : g_armSaved[i];
            if (hf->write(lists + (uintptr_t)(intptr_t)kArmMask[i], &m, 4)) bad++;
            else changed++;
        }
        if (on) Log("  hip-aim layers 2 and 3: %d right-arm states masked to 40", changed);
    }
    if (!g_conHave)
    {
        int ok = 1;
        for (int i = 0; i < NCON && ok; i++) ok = !hf->read(lists + (uintptr_t)(intptr_t)kConstraintCount[i], &g_conSaved[i], 4);
        g_conHave = ok;
    }
    if (g_conHave && g_noConstraint)
    {
        for (int i = 0; i < NCON; i++)
        {
            uint32_t c = on ? 0 : g_conSaved[i];
            if (hf->write(lists + (uintptr_t)(intptr_t)kConstraintCount[i], &c, 4)) bad++;
        }
        if (on) Log("  the swing states' constraint lists emptied (%d states)", NCON);
    }
    if (g_muteLayers)
    {
        int changed = 0;
        for (int i = 0; g_allHave && i < NALL; i++)
        {
            if (!(g_muteLayers >> kAllStates[i].layer & 1)) continue;
            int32_t m = on ? 40 : g_allSaved[i];
            if (!hf->write(lists + (uintptr_t)(intptr_t)kAllStates[i].delta, &m, 4)) changed++;
        }
        if (on) Log("  muted layers %08x: %d states masked to 40", g_muteLayers, changed);
    }
    g_swapped = on;
    Log("%s%s", on ? "SWAPPED: the chainsaw's two swings, body and hand, play the clips named above" : "the game's clips are back",
        bad ? " (some writes failed)" : "");
}

/* ---- the pose the game shows (0.7.2) ---- */
static const char* kPoseBones[] = {"hips", "spine1", "spine2", "chest", "neck", "head", "r_clavicle", "r_shoulder", "r_elbow", "r_hand",
                                   "l_clavicle", "l_shoulder", "l_elbow", "l_hand", "r_thigh", "r_knee", "r_foot", "l_thigh", "l_knee", "l_foot",
                                   "attach_hand_r", "attach_weapon", "aim_weapon", "weapon_aim"};
#define NPOSE (int)(sizeof kPoseBones / sizeof kPoseBones[0])
typedef const float* (*WorldPoseFn)(uint32_t unit, int32_t node);
typedef uint32_t (*NodeFn)(uint32_t unit, uint32_t name);
static WorldPoseFn s_worldPose, s_localPose;
static HfFn_UnitAnimationFindVariable s_findVar;
static HfFn_UnitAnimationGetVariable s_getVar;
static HfFn_UnitAnimationSetVariable o_setVar;
static int32_t g_aimH = -1, g_aimV = -1, g_ws = -1, g_spd = -1, g_atk = -1;
static atomic_int g_holdAim;                  /* hold_aim in the .ini */
static atomic_uint g_holdUnit;
static _Atomic float g_holdValue;
static _Atomic unsigned long long g_holdUntilMs;
static atomic_uint g_setCalls, g_setAimH, g_setHeld;
static void SetVarDetour(uint32_t unit, int32_t index, float value)
{
    atomic_fetch_add(&g_setCalls, 1);
    if (index == g_aimH && unit == atomic_load(&g_holdUnit))
    {
        atomic_fetch_add(&g_setAimH, 1);
        if (atomic_load(&g_holdAim) && GetTickCount64() < atomic_load(&g_holdUntilMs)) { atomic_fetch_add(&g_setHeld, 1); value = atomic_load(&g_holdValue); }
    }
    o_setVar(unit, index, value);
}
static NodeFn s_node;
static HfFn_UnitHasNode s_hasNode;
static int32_t g_poseNode[NPOSE];
static uint32_t g_poseUnit;
static int g_poseLeft, g_poseFrame, g_poseShots[3];
static uint32_t Murmur32(const char* str)
{
    const uint64_t m = UINT64_C(0xC6A4A7935BD1E995);
    size_t len = strlen(str), whole = len / 8 * 8;
    uint64_t h = (uint64_t)len * m;
    for (size_t i = 0; i < whole; i += 8)
    {
        uint64_t k;
        memcpy(&k, str + i, 8);
        k *= m; k ^= k >> 47; k *= m;
        h ^= k; h *= m;
    }
    if (whole != len)
    {
        uint64_t t = 0;
        memcpy(&t, str + whole, len - whole);
        h ^= t; h *= m;
    }
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
static void PoseNodes(uint32_t unit)
{
    if (unit == g_poseUnit || !s_node || !s_hasNode) return;
    g_poseUnit = unit;
    int found = 0;
    for (int i = 0; i < NPOSE; i++)
    {
        uint32_t h = Murmur32(kPoseBones[i]);
        g_poseNode[i] = unit && s_hasNode(unit, h) ? (int32_t)s_node(unit, h) : -1;
        found += g_poseNode[i] >= 0;
    }
    Log("pose capture: %d of %d bones found on your Helldiver", found, NPOSE);
    if (s_findVar && unit) { g_aimH = s_findVar(unit, Murmur32("aim_horizontal")); g_aimV = s_findVar(unit, Murmur32("aim_vertical")); g_ws = s_findVar(unit, Murmur32("weapon_selected"));
                              g_spd = s_findVar(unit, 0x0A81DFF0u); g_atk = s_findVar(unit, Murmur32("attack_speed")); }
    atomic_store(&g_holdUnit, unit);
    Log("aim variables: aim_horizontal %d, aim_vertical %d", (int)g_aimH, (int)g_aimV);
}
static void PoseStart(void)
{
    int m = atomic_load(&g_mode);
    if (g_swapped && s_getVar && g_aimH >= 0 && g_poseUnit && atomic_load(&g_holdAim))
    {
        atomic_store(&g_holdValue, s_getVar(g_poseUnit, g_aimH));
        atomic_store(&g_holdUntilMs, GetTickCount64() + 1500);
    }
    if (m > 2 || g_poseShots[m] >= 4 || !s_worldPose) return;
    g_poseShots[m]++;
    if (g_swapped && s_getVar && g_aimH >= 0 && g_poseUnit)
    {
        atomic_store(&g_holdValue, s_getVar(g_poseUnit, g_aimH));
        atomic_store(&g_holdUntilMs, GetTickCount64() + 1500);
    }
    g_poseLeft = 110;   /* about 1.6 s at the game's ~70 fps */
    g_poseFrame = 0;
    Log("POSE start: mode %d, swing %d%s", m, g_poseShots[m], g_swapped ? " (swapped)" : "");
}
static void PoseFrame(uint32_t unit)
{
    if (g_poseLeft <= 0 || !unit) return;
    const float* r = s_worldPose(unit, 0);
    if (!r) return;
    float root[16];
    memcpy(root, r, sizeof root);
    char line[2048];
    int n = snprintf(line, sizeof line, "POSE f%d", g_poseFrame);
    if (s_getVar && g_aimH >= 0) n += snprintf(line + n, sizeof line - n, " aim_h=%.3f aim_v=%.3f ws=%.1f", (double)s_getVar(unit, g_aimH), (double)(g_aimV >= 0 ? s_getVar(unit, g_aimV) : 0), (double)(g_ws >= 0 ? s_getVar(unit, g_ws) : -1));
    if (s_getVar) n += snprintf(line + n, sizeof line - n, " spd=%.3f atk=%.3f", (double)(g_spd >= 0 ? s_getVar(unit, g_spd) : -1), (double)(g_atk >= 0 ? s_getVar(unit, g_atk) : -1));
    for (int i = 0; i < NPOSE && n < (int)sizeof line - 64; i++)
    {
        if (g_poseNode[i] < 0) continue;
        const float* w = s_worldPose(unit, g_poseNode[i]);
        if (!w) continue;
        float d[3] = {w[12] - root[12], w[13] - root[13], w[14] - root[14]};
        /* into the root's frame: its rows 0..2 are its axes */
        float x = d[0] * root[0] + d[1] * root[1] + d[2] * root[2];
        float y = d[0] * root[4] + d[1] * root[5] + d[2] * root[6];
        float z = d[0] * root[8] + d[1] * root[9] + d[2] * root[10];
        n += snprintf(line + n, sizeof line - n, " %s=%.3f,%.3f,%.3f", kPoseBones[i], (double)x, (double)y, (double)z);
    }
    Log("%s", line);
    if (s_localPose)
    {
        n = snprintf(line, sizeof line, "LOCAL f%d", g_poseFrame);
        for (int i = 0; i < NPOSE && n < (int)sizeof line - 80; i++)
        {
            if (g_poseNode[i] < 0) continue;
            const float* m = s_localPose(unit, g_poseNode[i]);
            if (!m) continue;
            /* rows of the 3x3 (9 floats) to a quaternion; logged with the 9 raw values' first row to check the layout */
            float m00 = m[0], m01 = m[1], m02 = m[2], m10 = m[3], m11 = m[4], m12 = m[5], m20 = m[6], m21 = m[7], m22 = m[8];
            float tr = m00 + m11 + m22, qw, qx, qy, qz;
            if (tr > 0) { float k = sqrtf(tr + 1.0f) * 2; qw = 0.25f * k; qx = (m21 - m12) / k; qy = (m02 - m20) / k; qz = (m10 - m01) / k; }
            else if (m00 > m11 && m00 > m22) { float k = sqrtf(1.0f + m00 - m11 - m22) * 2; qw = (m21 - m12) / k; qx = 0.25f * k; qy = (m01 + m10) / k; qz = (m02 + m20) / k; }
            else if (m11 > m22) { float k = sqrtf(1.0f + m11 - m00 - m22) * 2; qw = (m02 - m20) / k; qx = (m01 + m10) / k; qy = 0.25f * k; qz = (m12 + m21) / k; }
            else { float k = sqrtf(1.0f + m22 - m00 - m11) * 2; qw = (m10 - m01) / k; qx = (m02 + m20) / k; qy = (m12 + m21) / k; qz = 0.25f * k; }
            n += snprintf(line + n, sizeof line - n, " %s=%.4f,%.4f,%.4f,%.4f", kPoseBones[i], (double)qx, (double)qy, (double)qz, (double)qw);
        }
        Log("%s", line);
    }
    g_poseFrame++;
    g_poseLeft--;
    if (g_poseLeft == 0) Log("POSE end: SetVariable calls seen %u, aim_horizontal on you %u, held %u", atomic_load(&g_setCalls), atomic_load(&g_setAimH), atomic_load(&g_setHeld));
}

/* ---- the log and the direct play ---- */
static int g_pendingPlay = -1;
static void Drain(void)
{
    static uint32_t last;
    static unsigned repeats;
    while (g_tail < atomic_load(&g_head))
    {
        int slot = (int)(g_tail % QN);
        if (!atomic_load(&g_qUsed[slot])) break;
        uint32_t ev = g_q[slot];
        atomic_store(&g_qUsed[slot], 0);
        g_tail++;
        if (ev == last) { repeats++; continue; }
        if (repeats) Log("    (x%u more)", repeats);
        repeats = 0;
        last = ev;
        const char* name = EventName(ev);
        int st = MeleeState(ev);
        if (st >= 0 || ev == 0xE6201CE8u || ev == EV_MELEE_GENERIC)
        {
            Log("MELEE %s (%08x)%s%s, held weapon %016llx, mode %d%s", name ? name : "#?", ev, st >= 0 ? ": state " : "", st >= 0 ? kStateName[st] : "",
                (unsigned long long)g_heldRes, atomic_load(&g_mode), g_swapped ? " (swapped)" : "");
            if (ev == EV_MELEE_GENERIC) PoseStart();
            if (atomic_load(&g_mode) == 2) g_pendingPlay = st >= 0 ? kSwapFrom[st] : 2;
        }
        else Log("  event %s%s (%08x)", name ? name : "#", name ? "" : "?", ev);
    }
}
static void PlayDirect(uint32_t unit)
{
    if (g_pendingPlay < 0) return;
    int set = g_pendingPlay;
    g_pendingPlay = -1;
    if (!s_crossfade || !unit) { Log("  play: UnitCrossfadeAnimation is not there"); return; }
    uint64_t clip = kClips[set][0];
    int32_t layer = kLayers[g_layer];
    int32_t id = s_crossfade(unit, clip, layer, 0.1f, 0, 0);
    Log("  play: %016llx (the %s standing clip) on layer %d: returned %d", (unsigned long long)clip, kStateName[set], layer, id);
}

static void OnWeaponProbe(HfMod* mod, const HfEventInfo* info, void* user)
{
    OnWeapon(mod, info, user);
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar))
    {
        g_heldRes = w->entity ? w->resource : 0;
        Log("weapon in hand: %016llx (selection %u)", (unsigned long long)g_heldRes, w->selection);
    }
}

static int KeyDown(int vk) { return Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000); }

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prevJ, prevK;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    HookTrigger();
    uint8_t d[24];
    uint32_t av = atomic_load(&g_avatar), unit = av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
    atomic_store(&g_unit, g_inMission ? unit : 0);
    if (unit) FindMachine();
    if (!g_inMission) { Swap(0); return; }
    int j = KeyDown('Y'), k = KeyDown('T');
    if (j && !prevJ)
    {
        int m = (atomic_load(&g_mode) + 1) % 3;
        atomic_store(&g_mode, m);
        Swap(0);
        if (m == 1) g_swapRes = UINT64_C(0xBF4CFD2AEABFB5A4);   /* the CQC-9 Defoliation Tool */
        static const char* kNames[3] = {"0 watch: the game's swings, logged", "1 swap: her clips while the CQC-9 is in hand",
                                         "2 play: the other set's clip played directly on each swing"};
        Log("Ctrl+Shift+Y: mode %s", kNames[m]);
        if (m == 1 && g_swapRes) Log("  swaps while %016llx is in hand%s", (unsigned long long)g_swapRes, atomic_load(&g_scan) == 2 ? "" : " (once the scan is done)");
    }
    if (k && !prevK)
    {
        g_layer = (g_layer + 1) % NLAYERS;
        Log("Ctrl+Shift+T: mode 2 plays on layer %d", kLayers[g_layer]);
    }
    prevJ = j;
    prevK = k;
    Swap(atomic_load(&g_mode) == 1 && g_swapRes && g_heldRes == g_swapRes);
    PoseNodes(unit);
    Drain();
    PoseFrame(unit);
    PlayDirect(unit);
}
static uint64_t IniClip(const char* text, const char* key)
{
    const char* p = strstr(text, key);
    while (p && p != text && p[-1] != '\n') p = strstr(p + 1, key);
    if (!p) return 0;
    p += strlen(key);
    while (*p == ' ' || *p == '\t' || *p == '=') p++;
    return strtoull(p, NULL, 0);
}
static void ReadIni(void)
{
    char path[1024], text[4096] = {0};
    const char* dir = hf->mod_folder ? hf->mod_folder(self) : NULL;
    if (!dir) return;
    snprintf(path, sizeof path, "%s/swing-probe.ini", dir);
    FILE* f = fopen(path, "rb");
    if (!f) { Log("no swing-probe.ini: the stand-in plays"); return; }
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    g_swingA = IniClip(text, "swing_a");
    g_swingB = IniClip(text, "swing_b");
    const char* h = strstr(text, "\nhand_clip");
    if (h) { h += 10; while (*h == ' ' || *h == '=') h++; g_handClip = atoi(h) != 0; }
    Log("hand slots: %s", g_handClip ? "her clip" : "the game's");
    const char* nc = strstr(text, "\nno_constraint");
    if (nc) { nc += 14; while (*nc == ' ' || *nc == '=') nc++; g_noConstraint = atoi(nc) != 0; }
    Log("no_constraint: %d", g_noConstraint);
    const char* ml = strstr(text, "\nmute_layers");
    if (ml)
    {
        ml += 12;
        while (*ml == ' ' || *ml == '=') ml++;
        while (*ml >= '0' && *ml <= '9')
        {
            char* e;
            long a = strtol(ml, &e, 10), b = a;
            ml = e;
            if (*ml == '-') { b = strtol(ml + 1, &e, 10); ml = e; }
            for (long k = a; k <= b && k < 32; k++) if (k >= 0 && k != 9) g_muteLayers |= 1u << k;
            while (*ml == ',' || *ml == ' ') ml++;
        }
    }
    Log("mute_layers: %08x (layer 9, the saw's own, is never muted)", g_muteLayers);
    const char* fa = strstr(text, "\nfree_right_arm");
    if (fa) { fa += 15; while (*fa == ' ' || *fa == '=') fa++; g_freeArm = atoi(fa) != 0; }
    Log("free_right_arm: %d", g_freeArm);
    const char* ha = strstr(text, "\nhold_aim");
    if (ha) { ha += 9; while (*ha == ' ' || *ha == '=') ha++; atomic_store(&g_holdAim, atoi(ha) != 0); }
    Log("hold_aim: %d", atomic_load(&g_holdAim));
    const char* gm = strstr(text, "\ngeneric_mask");
    if (gm) { gm += 13; while (*gm == ' ' || *gm == '=') gm++; g_genericMask = atoi(gm); if (g_genericMask < 0 || g_genericMask > 80) g_genericMask = 40; }
    const char* mv = strstr(text, "\nmoving");
    if (mv) { mv += 7; while (*mv == ' ' || *mv == '=') mv++; g_moving = atoi(mv) != 0; }
    const char* vs = strstr(text, "\nverify_scan");
    if (vs) { vs += 12; while (*vs == ' ' || *vs == '=') vs++; g_verifyScan = atoi(vs) != 0; }
    Log("verify_scan: %s", g_verifyScan ? "the scan runs too, to compare" : "no scan once the fast lookup is checked");
    Log("moving swings: %s", g_moving ? "her clip" : "the game's (hers only when standing)");
    const char* k = strstr(text, "\nleft_ik");
    if (k) { k += 8; while (*k == ' ' || *k == '=') k++; g_leftIk = strtof(k, NULL); if (!(g_leftIk >= 0 && g_leftIk <= 1)) g_leftIk = 0; }
    Log("swing A: %s %016llx, swing B: %s %016llx", g_swingA ? "Yui's" : "the stand-in", (unsigned long long)(g_swingA ? g_swingA : STANDIN_GENERIC),
        g_swingB || g_swingA ? "Yui's" : "the stand-in", (unsigned long long)(g_swingB ? g_swingB : g_swingA ? g_swingA : STANDIN_GENERIC));
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    ReadIni();
    s_worldPose = (WorldPoseFn)hf_fn_UnitWorldPose(self);
    s_node = (NodeFn)hf_fn_UnitNode(self);
    s_localPose = (WorldPoseFn)hf_fn_UnitLocalPose(self);
    if (!s_localPose && hf->code_matches(x + 0x1FC520, "40 53 48 83 EC 20 48 63 DA E8 92 13 EA FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1")) s_localPose = (WorldPoseFn)(x + 0x1FC520);
    s_hasNode = hf_fn_UnitHasNode(self);
    if (!s_worldPose && hf->code_matches(x + 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 92 06 EA FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1")) s_worldPose = (WorldPoseFn)(x + 0x1FD220);
    if (!s_hasNode && hf->code_matches(x + 0x1FE590, "40 53 48 83 EC 20 8B DA E8 23 F3 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10")) s_hasNode = (HfFn_UnitHasNode)(x + 0x1FE590);
    if (!s_node && hf->code_matches(x + 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 D3 F2 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44")) s_node = (NodeFn)(x + 0x1FE5E0);
    s_findVar = hf_fn_UnitAnimationFindVariable(self);
    s_getVar = hf_fn_UnitAnimationGetVariable(self);
    if (!s_findVar && hf->code_matches(x + 0x201C20, "48 89 5C 24 08 57 48 83 EC 20 8B DA E8 8F BC E9 FF 48 8B C8 48 8B F8 4C 8B 00 41 FF 90 B0 01 00 00"))
        s_findVar = (HfFn_UnitAnimationFindVariable)(x + 0x201C20);
    if (!s_getVar && hf->code_matches(x + 0x201D50, "48 89 5C 24 08 57 48 83 EC 20 8B FA E8 5F BB E9 FF 48 8B C8 48 8B D8 4C 8B 00 41 FF 90 B0 01 00 00"))
        s_getVar = (HfFn_UnitAnimationGetVariable)(x + 0x201D50);
    if (hf->code_matches(x + 0x201DF0, "48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20 0F 28 F2 8B FA E8 B7 BA E9 FF 48 8B C8 48 8B D8 4C 8B 00"))
        Log("UnitAnimationSetVariable %s", hf->hook(self, x + 0x201DF0, (void*)SetVarDetour, (void**)&o_setVar) ? "could not be hooked" : "hooked");
    else Log("UnitAnimationSetVariable is not the reviewed code: not hooked");
    Log("pose capture: %s", s_worldPose && s_node && s_hasNode ? "ready" : "off (the node functions were not found)");
    s_crossfade = hf_fn_UnitCrossfadeAnimation(self);
    if (!s_crossfade && hf->code_matches(x + 0x200D80, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 81 EC 90 00 00 00 0F 29 B4 24 80 00 00 00"))
        s_crossfade = (HfFn_UnitCrossfadeAnimation)(x + 0x200D80);
    Log("ready: swing a melee weapon in a mission (mode 0 watch); Ctrl+Shift+Y cycles 0 watch, 1 swap, 2 play; Ctrl+Shift+T the layer for 2%s",
        s_crossfade ? "" : " (UnitCrossfadeAnimation not found: mode 2 off)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Swing Probe " VERSION ": other swing clips for one weapon (research)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeaponProbe, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
