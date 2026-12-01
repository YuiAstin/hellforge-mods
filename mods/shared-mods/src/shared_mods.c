/* Shared Mods: mods found on the battlefield, fitted to your Helldiver and (with a character kit installed) to each kit.
 *
 *   Two kinds. Helldiver mods fit any Helldiver, kit or not (one loadout for now: g_hd has room for more). Kit mods fit
 *   a character kit (each kit its own loadout) and are only dropped and shown while a kit is installed.
 *   Drops. A kill credited to this machine's player can drop a mod (drop_chance; heavies, enemies with at least
 *   heavy_health health, heavy_chance and better odds of the rarer ones). A rare one is kept at once; a common or
 *   uncommon one is carried until the mission ends, and kept only if it ended well: lost if the mission failed or was
 *   left (abandoned, quit, disconnected). The game's own exit from a mission (StateGame on_exit, game.dll+0xACDF50) says
 *   which: its bytes +0x12 (the mission came to a result) and +0x13 (that result a success), as the game's mission-end
 *   telemetry reads them (+0xACE84A).
 *   Ranks. A second copy of a mod ranks it up: rank r needs 1 + r(r+1)/2 copies (rank 5: 16). Each rank adds to it.
 *   Fitting. F9: the kits' options screen, hosted by Shared Mods (its id sorts first, so it starts before every kit;
 *   each kit joins with its own rows), with a SHARED MODS tab. Four slots and a capacity for the Helldiver, and for the
 *   kit picked in the character column. With no kit installed, the tab alone.
 *   Effects. Helldiver mods are applied here, to this machine's Helldiver: gun damage (its guns' hits, kinds 0, 1, 3),
 *   armour penetration (the game's hit calculation, kitbase/kb_hits.h), damage taken. Kit mods are published for the
 *   kits (kitbase/kb_extras.h: SharedMods(id)); a kit reads them at a mission's start.
 *
 * Saved to %LOCALAPPDATA%\HellForgeMods\shared-mods.ini (mods found, the loadouts); settings in shared-mods.ini in the mod
 * folder. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"

#include "kitbase/kb_core.h"
#include "kitbase/kb_roster.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_extras.h"
#include "kitbase/kb_options.h"            /* the screen itself: Shared Mods hosts it (KbOptionsHost) */

#define VERSION "0.3.2"
#define BUILD "25480438"
#define SLOTS 4
#define RANK_MAX 5

/* ---- the mods ------------------------------------------------------------------------------------------------------ */
enum { R_COMMON, R_UNCOMMON, R_RARE };
static const char* const kRarity[3] = {"COMMON", "UNCOMMON", "RARE"};
enum { SCOPE_HD, SCOPE_KIT };          /* fits a Helldiver, or a character kit */
enum { M_GUN, M_RESIST, M_AP, M_COOLDOWN, M_DURATION, M_DAMAGE, M_N };
typedef struct ModDef
{
    const char* key;    /* in the save file */
    const char* name;
    int scope, rarity;
    float per;          /* what each rank gives (rank 0 once, rank 5 six times); 0: a flat effect, flat */
    float flat;
    const char* what;   /* printf of the percentage (or of flat) */
} ModDef;
/* placeholders until the mod designs: one generic effect each */
static const ModDef kMods[M_N] = {
    {"gun_damage", "Gun Damage", SCOPE_HD, R_COMMON, 0.10f, 0, "Gun damage +%.0f%%"},
    {"resistance", "Resistance", SCOPE_HD, R_COMMON, 0.04f, 0, "Damage taken -%.0f%%"},
    {"armor_piercing", "Armor Piercing", SCOPE_HD, R_RARE, 0, 1, "Armor penetration +%.0f"},
    {"cooldown", "Cooldown", SCOPE_KIT, R_COMMON, 0.05f, 0, "Skill cooldowns -%.0f%%"},
    {"duration", "Duration", SCOPE_KIT, R_UNCOMMON, 0.08f, 0, "Skill durations +%.0f%%"},
    {"skill_damage", "Skill Damage", SCOPE_KIT, R_RARE, 0.10f, 0, "Skill damage +%.0f%%"},
};
static int CopiesFor(int rank) { return 1 + rank * (rank + 1) / 2; }
static int RankOf(int copies)
{
    int r = -1;
    while (r < RANK_MAX && copies >= CopiesFor(r + 1)) r++;
    return r;   /* -1: not found */
}
static float Effect(int m, int rank) { return rank < 0 ? 0 : kMods[m].per > 0 ? kMods[m].per * (float)(rank + 1) : kMods[m].flat; }
static float Shown(int m, int rank) { return kMods[m].per > 0 ? Effect(m, rank) * 100 : kMods[m].flat; }
static int Cost(int m, int rank) { return 2 + 2 * kMods[m].rarity + (rank < 0 ? 0 : rank); }

/* ---- settings ------------------------------------------------------------------------------------------------------ */
static float s_dropChance = 0.006f, s_heavyChance = 0.06f, s_heavyHealth = 1200;
static float s_odds[2][3] = {{0.70f, 0.22f, 0.08f}, {0.40f, 0.35f, 0.25f}};   /* common, uncommon, rare: a kill, a heavy */
static int s_capacity = 30, s_kitCapacity = 30;

/* ---- the collection (g_lock: the game thread finds, the screen fits) ----------------------------------------------- */
#define KITS 32
#define HD_LOADOUTS 1                  /* the Helldiver's loadouts: one for now (stub: more to come, picked by g_hdActive) */
typedef struct Loadout { char id[32]; int8_t slot[SLOTS]; } Loadout;   /* -1 empty */
static SRWLOCK g_lock = SRWLOCK_INIT;
static int g_copies[M_N];           /* kept */
static int g_pending[M_N];          /* found this mission, kept if it ends well */
static Loadout g_hd[HD_LOADOUTS];   /* the Helldiver's ("helldiver.<n>" in the save) */
static int g_hdActive;              /* the one worn (always 0 until there are more) */
static Loadout g_kit[KITS];         /* each kit's ("kit.<id>") */
static int g_nkit;
static char g_save[MAX_PATH * 2];
static atomic_int g_dirty;          /* a change to save */
static unsigned g_found[3], g_kept, g_lost;

static void Empty(Loadout* l, const char* id)
{
    memset(l, 0, sizeof *l);
    snprintf(l->id, sizeof l->id, "%s", id);
    for (int s = 0; s < SLOTS; s++) l->slot[s] = -1;
}
static Loadout* KitOf(const char* id, int make)
{
    if (!id || !id[0]) return NULL;
    for (int i = 0; i < g_nkit; i++) if (!strncmp(g_kit[i].id, id, 31)) return &g_kit[i];
    if (!make || g_nkit >= KITS) return NULL;
    Loadout* l = &g_kit[g_nkit++];
    Empty(l, id);
    return l;
}
static Loadout* Hd(void) { return &g_hd[g_hdActive >= 0 && g_hdActive < HD_LOADOUTS ? g_hdActive : 0]; }
static int Used(const Loadout* l)
{
    int c = 0;
    for (int s = 0; l && s < SLOTS; s++) if (l->slot[s] >= 0) c += Cost(l->slot[s], RankOf(g_copies[l->slot[s]]));
    return c;
}

/* a kit installed (one with the kits' roster; the Off doesn't count): kit mods drop and show only then */
static int KitsInstalled(void)
{
    KbRoster* r = Roster();
    if (!r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return 0;
    int n = 0;
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) n += strcmp(r->id[i], "~off") != 0;
    RosterUnlock();
    return n > 0;
}

/* what each kit's slots give, for the kits (kb_extras.h); under g_lock */
static void Publish(void)
{
    KbSmPub* p = SmPub();
    if (!p) return;
    InterlockedIncrement(&p->seq);
    MemoryBarrier();
    p->version = 1;
    uint32_t n = 0;
    for (int i = 0; i < g_nkit && n < KB_SM_KITS; i++)
    {
        KbSmBonus b;
        SmNone(&b, g_kit[i].id);
        for (int s = 0; s < SLOTS; s++)
        {
            int m = g_kit[i].slot[s];
            if (m < 0) continue;
            float e = Effect(m, RankOf(g_copies[m]));
            if (m == M_COOLDOWN) b.cooldown *= 1 - e;
            if (m == M_DURATION) b.duration *= 1 + e;
            if (m == M_DAMAGE) b.damage *= 1 + e;
        }
        p->kit[n++] = b;
    }
    p->count = n;
    p->magic = KB_SM_MAGIC;
    MemoryBarrier();
    InterlockedIncrement(&p->seq);
}

/* ---- the save file ------------------------------------------------------------------------------------------------- */
static int ModByKey(const char* k)
{
    for (int m = 0; m < M_N; m++) if (!strcmp(kMods[m].key, k)) return m;
    return -1;
}
static char* Trim(char* s)
{
    while (*s == ' ' || *s == '\t') s++;
    char* e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s;
}
/* "a,b,-,-" into the loadout: mods of its kind only, found, one of each */
static void ReadSlots(Loadout* l, char* v, int scope)
{
    for (int s = 0; l && s < SLOTS; s++)
    {
        char* comma = strchr(v, ',');
        if (comma) *comma = 0;
        int m = ModByKey(Trim(v));
        l->slot[s] = (int8_t)(m >= 0 && kMods[m].scope == scope && g_copies[m] > 0 ? m : -1);
        for (int o = 0; o < s; o++) if (l->slot[o] == l->slot[s]) l->slot[s] = -1;
        if (!comma) break;
        v = comma + 1;
    }
}
static void WriteSlots(FILE* o, const char* key, const Loadout* l)
{
    fprintf(o, "%s = ", key);
    for (int s = 0; s < SLOTS; s++) fprintf(o, "%s%s", s ? "," : "", l->slot[s] >= 0 ? kMods[l->slot[s]].key : "-");
    fprintf(o, "\n");
}
static void Load(void)
{
    for (int i = 0; i < HD_LOADOUTS; i++) { char n[16]; snprintf(n, sizeof n, "%d", i); Empty(&g_hd[i], n); }
    FILE* f = g_save[0] ? OpenUtf8(g_save, L"r") : NULL;
    if (!f) { Log("nothing saved yet (%s): no mods found", g_save); return; }
    char line[512];
    /* the copies first: a loadout keeps only mods found */
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        int m = strncmp(k, "copies.", 7) ? -1 : ModByKey(k + 7);
        if (m >= 0) g_copies[m] = atoi(v) < 0 ? 0 : atoi(v) > 9999 ? 9999 : atoi(v);
    }
    rewind(f);
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        if (!strncmp(k, "kit.", 4)) ReadSlots(KitOf(k + 4, 1), v, SCOPE_KIT);
        else if (!strcmp(k, "helldiver.active")) g_hdActive = atoi(v) >= 0 && atoi(v) < HD_LOADOUTS ? atoi(v) : 0;
        else if (!strncmp(k, "helldiver.", 10) && k[10] >= '0' && k[10] <= '9')
        {
            int i = atoi(k + 10);
            if (i >= 0 && i < HD_LOADOUTS) ReadSlots(&g_hd[i], v, SCOPE_HD);
        }
    }
    fclose(f);
    char found[160] = "";
    for (int m = 0; m < M_N; m++)
    {
        size_t n = strlen(found);
        if (g_copies[m]) snprintf(found + n, sizeof found - n, "%s%d %s", n ? ", " : "", g_copies[m], kMods[m].name);
    }
    Log("loaded %s: %s; %d kit loadout%s", g_save, found[0] ? found : "no mods", g_nkit, g_nkit == 1 ? "" : "s");
}
static void Save(void)
{
    if (!g_save[0]) return;
    char dir[MAX_PATH * 2];
    snprintf(dir, sizeof dir, "%s", g_save);
    char* cut = strrchr(dir, '\\');
    if (cut) { *cut = 0; wchar_t w[MAX_PATH * 2]; if (MultiByteToWideChar(CP_UTF8, 0, dir, -1, w, MAX_PATH * 2)) CreateDirectoryW(w, NULL); }
    AcquireSRWLockShared(&g_lock);
    FILE* o = OpenUtf8(g_save, L"w");
    if (!o) { ReleaseSRWLockShared(&g_lock); Log("could not save to %s", g_save); return; }
    fprintf(o, "; Shared Mods %s: the mods found (copies; rank r needs 1 + r(r+1)/2), the Helldiver's loadouts and each kit's.\n"
               "; Written by the mod at a mission's end and when the screen closes. Delete it to start over.\n", VERSION);
    for (int m = 0; m < M_N; m++) fprintf(o, "copies.%s = %d\n", kMods[m].key, g_copies[m]);
    fprintf(o, "helldiver.active = %d\n", g_hdActive);
    for (int i = 0; i < HD_LOADOUTS; i++) { char k[24]; snprintf(k, sizeof k, "helldiver.%d", i); WriteSlots(o, k, &g_hd[i]); }
    for (int i = 0; i < g_nkit; i++) { char k[48]; snprintf(k, sizeof k, "kit.%s", g_kit[i].id); WriteSlots(o, k, &g_kit[i]); }
    fclose(o);
    ReleaseSRWLockShared(&g_lock);
}
static void ReadIni(const char* path)
{
    FILE* f = OpenUtf8(path, L"r");
    if (!f) { Log("shared-mods.ini not found: the built-in settings"); return; }
    char line[512];
    while (fgets(line, sizeof line, f))
    {
        char* t = Trim(line);
        char* eq = strchr(t, '=');
        if (*t == ';' || !eq) continue;
        *eq = 0;
        char *k = Trim(t), *v = Trim(eq + 1);
        double d = atof(v);
        if (!strcmp(k, "drop_chance") && d >= 0 && d <= 1) s_dropChance = (float)d;
        else if (!strcmp(k, "heavy_chance") && d >= 0 && d <= 1) s_heavyChance = (float)d;
        else if (!strcmp(k, "heavy_health") && d >= 1) s_heavyHealth = (float)d;
        else if (!strcmp(k, "capacity") && d >= 1 && d <= 200) s_capacity = (int)d;
        else if (!strcmp(k, "kit_capacity") && d >= 1 && d <= 200) s_kitCapacity = (int)d;
        else if (!strcmp(k, "odds") || !strcmp(k, "heavy_odds"))
        {
            float c = 0, u = 0, r = 0;
            if (sscanf(v, "%f , %f , %f", &c, &u, &r) == 3 && c >= 0 && u >= 0 && r >= 0 && c + u + r > 0)
            {
                float* o = s_odds[k[0] == 'h'];
                o[0] = c / (c + u + r); o[1] = u / (c + u + r); o[2] = r / (c + u + r);
            }
        }
    }
    fclose(f);
}

/* ---- the drop notice (a screen of its own, no key: opened for a few seconds when a mod drops) ----------------------- */
static int g_notice;                /* its screen */
static struct { char title[64], line[96]; int rarity; unsigned long long at; int closing; } g_note;   /* at: GetTickCount64 of the drop */
static SRWLOCK g_noteLock = SRWLOCK_INIT;
static const HfColour kRarityRgb[3] = {HF_RGBA(225, 228, 230, 255), HF_RGBA(90, 170, 255, 255), HF_RGBA(255, 150, 40, 255)};
static HfColour Fade(HfColour c, float a) { return (c & 0x00FFFFFFu) | ((uint32_t)(((c >> 24) & 255) * a) << 24); }
static int NoticeDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    /* 0.2.0 counted dt from the screen's first frame, which came minutes after it was made: past 5 s at once, it closed
     * and was opened again every frame for the rest of the mission. Now the clock, and a close asked once. */
    if (in->closing) { g_note.closing = 0; return 0; }
    AcquireSRWLockExclusive(&g_noteLock);
    double t = (double)(GetTickCount64() - g_note.at) / 1000.0;
    char title[64], line[96];
    memcpy(title, g_note.title, sizeof title); memcpy(line, g_note.line, sizeof line);
    int r = g_note.rarity;
    ReleaseSRWLockExclusive(&g_noteLock);
    if (t >= 5) { if (!g_note.closing) { g_note.closing = 1; hf->screen_show(self, g_notice, 0); } return 1; }
    float a = t < 0.2 ? (float)(t / 0.2) : t > 4.4 ? (float)((5 - t) / 0.6) : 1;
    const float w = 460, x1 = d->width - 40, x0 = x1 - w, y0 = 250, y1 = y0 + 84;
    d->rect(x0, y0, x1, y1, HF_RGBA(14, 16, 18, (uint32_t)(225 * a)), Fade(kRarityRgb[r], a), 2);
    d->rect(x0, y0, x0 + 8, y1, Fade(kRarityRgb[r], a), 0, 0);
    d->text(x0 + 24, y0 + 26, title, 24, HF_FACE_TITLE, HF_ALIGN_LEFT, Fade(kRarityRgb[r], a));
    d->text(x0 + 24, y0 + 58, line, 19, HF_FACE_BODY, HF_ALIGN_LEFT, HF_RGBA(240, 240, 240, (uint32_t)(255 * a)));
    return 1;
}
static void Notice(int rarity, const char* title, const char* line)
{
    AcquireSRWLockExclusive(&g_noteLock);
    snprintf(g_note.title, sizeof g_note.title, "%s", title);
    snprintf(g_note.line, sizeof g_note.line, "%s", line);
    g_note.rarity = rarity;
    g_note.at = GetTickCount64();
    g_note.closing = 0;
    ReleaseSRWLockExclusive(&g_noteLock);
    if (g_notice) hf->screen_show(self, g_notice, 1);   /* already open: it shows the new drop for another 5 s */
}

/* ---- the mission --------------------------------------------------------------------------------------------------- */
static uint64_t g_peer;             /* this machine's player */
static int g_kits;                  /* a kit installed, this mission */
/* the Helldiver's loadout this mission (read at its start) */
static float g_gun = 1, g_taken = 1, g_ap;
static char g_acting[32];
static unsigned g_kills, g_heavies, g_resisted, g_gunHits, g_pierced, g_gunByLookup, g_gunByHook, g_gunOwnedNot;
static double g_resistedDamage, g_gunExtra;
static int g_settled;               /* this mission's carried mods were kept or lost */
static int g_endWait;               /* game updates left to wait for the exit hook after a mission */
static uint64_t g_rng = 0x9E3779B97F4A7C15ull;
static double Random(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (double)(g_rng >> 11) / 9007199254740992.0;
}

static float MaxHealth(uint64_t res)
{
    uint32_t stride = 0;
    uintptr_t h = res ? hf->component_record("HealthComponentData", res, &stride) : 0;
    int32_t hp = 0;
    return h && ReadAt(h, &hp, 4) && hp >= 1 && hp < 10000000 ? (float)hp : 0;
}

/* the kit acting this mission: the picked one, else the first by id; none with the Off picked */
static void ActingKit(char out[32])
{
    out[0] = 0;
    KbRoster* r = Roster();
    if (!r || r->magic != KB_ROSTER_MAGIC || !r->count || !RosterLock()) return;
    int picked = -1;
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) if (r->active[0] && !strncmp(r->id[i], r->active, 31)) picked = (int)i;
    if (picked < 0) picked = 0;
    snprintf(out, 32, "%s", r->id[picked]);
    RosterUnlock();
    if (!strcmp(out, "~off")) out[0] = 0;
}

static void Settle(int keep, const char* why)
{
    if (g_settled) return;
    g_settled = 1;
    int carried = 0;
    char list[160] = "";
    AcquireSRWLockExclusive(&g_lock);
    for (int m = 0; m < M_N; m++)
    {
        if (!g_pending[m]) continue;
        carried += g_pending[m];
        size_t n = strlen(list);
        snprintf(list + n, sizeof list - n, "%s%d %s", n ? ", " : "", g_pending[m], kMods[m].name);
        if (keep) g_copies[m] += g_pending[m];
        g_pending[m] = 0;
    }
    if (keep && carried) Publish();   /* a rank up changes what a fitted mod gives */
    ReleaseSRWLockExclusive(&g_lock);
    if (keep) g_kept += (unsigned)carried; else g_lost += (unsigned)carried;
    Log("mission over (%s): %s%s; %u kills credited here (%u heavies)", why, carried ? (keep ? "kept " : "lost ") : "no mods carried", list, g_kills, g_heavies);
    Log("this mission's Helldiver mods: Gun Damage %u hits (+%.0f damage; %u known by the dealer, %u by the hit hook; %u gun-kind hits she owns not counted), Armor Piercing %u hits, Resistance %u hits "
        "(-%.0f damage)", g_gunHits, g_gunExtra, g_gunByLookup, g_gunByHook, g_gunOwnedNot, g_pierced, g_resisted, g_resistedDamage);
    if (carried) atomic_store(&g_dirty, 1);
    if (carried) Notice(keep ? R_UNCOMMON : R_COMMON, keep ? "MODS EXTRACTED" : "MODS LOST", list);
}

/* the game leaving a mission: StateGame on_exit (game.dll+0xACDF50; the state is rcx). Its +0x12 and +0x13 as the game's
 * mission-end telemetry reads them (+0xACE854): +0x12 0 "abandoned"; else +0x13 0 "failed", other "partial".
 * Played 2026-11-29: a mission extracted from read 1 and 1. */
static void (*OnExitReal)(void* state, void* b);
static void OnExitHook(void* state, void* b)
{
    uint8_t flags[2] = {0, 0};
    int read = state && ReadAt((uintptr_t)state + 0x12, flags, 2);
    if (g_inMission || !g_settled)
    {
        const char* why = !read ? "the game's result could not be read" : !flags[0] ? "abandoned or left" : !flags[1] ? "failed" : "a result";
        Log("the game left the mission: +0x12 %u, +0x13 %u (%s)", flags[0], flags[1], why);
        Settle(read && flags[0] && flags[1], why);
    }
    OnExitReal(state, b);
}

static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (!g_inMission || !g_peer || k->creditor != g_peer) return;
    /* one roll a victim: the last few kills seen (an event can come twice for the same death) */
    static uint32_t seen[16];
    static unsigned at;
    for (int i = 0; i < 16; i++) if (seen[i] == k->victim) return;
    seen[at++ & 15] = k->victim;
    uint8_t vd[24];
    if (!Descriptor(k->victim, vd)) return;
    uint64_t res = Quad(vd);
    if (res == AVATAR) return;                       /* a Helldiver */
    float hp = MaxHealth(res);
    if (hp <= 0) return;                             /* not something with health of its own (a part, a prop) */
    int heavy = hp >= s_heavyHealth;
    g_kills++;
    g_heavies += (unsigned)heavy;
    if (Random() >= (heavy ? s_heavyChance : s_dropChance)) return;
    const float* odds = s_odds[heavy];
    double roll = Random();
    int rarity = roll < odds[0] ? R_COMMON : roll < odds[0] + odds[1] ? R_UNCOMMON : R_RARE;
    /* the mods of that rarity this game has room for (kit mods with a kit installed); none: the next rarity down */
    int pool[M_N], n = 0;
    for (; rarity >= 0 && !n; rarity -= n ? 0 : 1)
        for (int m = 0; m < M_N; m++) if (kMods[m].rarity == rarity && (kMods[m].scope == SCOPE_HD || g_kits)) pool[n++] = m;
    if (!n) return;
    int m = pool[(int)(Random() * n) % n];
    g_found[rarity]++;
    char title[64], line[96];
    AcquireSRWLockExclusive(&g_lock);
    int before = RankOf(g_copies[m] + g_pending[m]);
    if (rarity == R_RARE) g_copies[m]++; else g_pending[m]++;
    int after = RankOf(g_copies[m] + g_pending[m]);
    if (rarity == R_RARE) Publish();
    ReleaseSRWLockExclusive(&g_lock);
    snprintf(title, sizeof title, "%s %s MOD: %s", kRarity[rarity], kMods[m].scope == SCOPE_KIT ? "KIT" : "HELLDIVER", kMods[m].name);
    if (rarity == R_RARE) snprintf(line, sizeof line, after > before && before >= 0 ? "Kept. Rank %d now." : "Kept.", after);
    else snprintf(line, sizeof line, after > before && before >= 0 ? "Extract to keep it (rank %d then)." : "Extract to keep it.", after);
    Notice(rarity, title, line);
    Log("%s dropped %s (%s, from %s %u, type %016llx, max health %.0f); %s", heavy ? "a heavy" : "a kill", kMods[m].name, kRarity[rarity], heavy ? "heavy" : "enemy",
        k->victim, (unsigned long long)res, (double)hp, rarity == R_RARE ? "kept at once" : "carried until the mission ends");
    if (rarity == R_RARE) atomic_store(&g_dirty, 1);
}

static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (p->peer && p->peer != g_peer) { g_peer = p->peer; Log("this machine's player: peer %016llx", (unsigned long long)g_peer); }
    if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; LearnNet(); }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR || !s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}

/* A gun hit of hers: projectile, ricochet or beam (kinds 0, 1, 3) dealt by her Helldiver or a weapon she holds or carries.
 * The damage event names its dealer by network id: the entity it is now (entity_of_network), then who holds it (Mine:
 * a sentry or a dog holds itself, so theirs are not hers). Each dealer's answer is kept 2 s (a weapon dropped or picked
 * up changes it). 0.2.0 asked kb_player's MineHit, which knew her guns only through the hit hook's last target within a
 * quarter of a second: with several enemies hit at once most hits were missed (1,326 counted, 6,092 pierced). */
static int GunHit(const HfDamageEvent* d)
{
    if (!(d->kind == 0 || d->kind == 1 || d->kind == 3)) return 0;
    uint32_t me = atomic_load(&g_avatar);
    if (NetOk(g_avatarNet) && d->dealer == g_avatarNet) { g_gunByLookup++; return 1; }
    static struct { uint32_t net; int hers; unsigned long long ms; } cache[16];
    static unsigned next;
    const unsigned long long now = GetTickCount64();
    int hers = -1;
    if (NetOk(d->dealer) && hf->size >= offsetof(HfApi, entity_of_network) + sizeof hf->entity_of_network)
    {
        for (int i = 0; i < 16 && hers < 0; i++) if (cache[i].net == d->dealer && now - cache[i].ms < 2000) hers = cache[i].hers;
        if (hers < 0)
        {
            uint32_t e = hf->entity_of_network(self, d->dealer);
            hers = e != 0xFFFFFFFFu && e && (e == me || Mine(e));
            unsigned at = next++ & 15;
            cache[at].net = d->dealer; cache[at].hers = hers; cache[at].ms = now;
        }
        if (hers) { g_gunByLookup++; return 1; }
    }
    if (MineHit(d)) { g_gunByHook++; return 1; }   /* the hook's word (and how her Helldiver's network id is learned) */
    return 0;
}

/* gun damage (her guns' hits) and damage taken */
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)(void*)info;
    HfDamageEvent* d = &e->damage;
    if (!g_inMission || e->cancel || d->amount <= 0) return;
    uint32_t me = atomic_load(&g_avatar);
    if (!me) return;
    if (d->target == me)
    {
        if (g_taken >= 1) return;
        double a = floor(d->amount * (double)g_taken + 0.5);
        g_resisted++;
        g_resistedDamage += d->amount - a;
        d->amount = a < 1 ? 1 : (int32_t)a;
        return;
    }
    if (g_gun <= 1) return;
    if (!GunHit(d))
    {
        /* a gun-kind hit her Helldiver owns, not counted as hers (a sentry's, a dog's, or one missed): how many, and the first few */
        if ((d->kind == 0 || d->kind == 1 || d->kind == 3) && NetOk(g_avatarNet) && d->owner == g_avatarNet)
        {
            g_gunOwnedNot++;
            if (g_gunOwnedNot <= 6)
            {
                uint32_t e = hf->entity_of_network(self, d->dealer), by = 0;
                int held = e != 0xFFFFFFFFu && WielderOf(e, &by);
                Log("an owned gun-kind hit not counted: kind %u, dealer network %u (entity %u, %s %u), %d damage", d->kind, d->dealer, e,
                    held ? "held by" : "held by nothing", by, d->amount);
            }
        }
        return;
    }
    double a = floor(d->amount * (double)g_gun + 0.5);
    g_gunHits++;
    g_gunExtra += a - d->amount;
    d->amount = a > 2147483000.0 ? 2147483000 : (int32_t)a;
}

/* armour penetration: her projectiles' hits (the game's hit calculation, kb_hits.h), each of the hit's three values up */
static void HitBefore(KbHitCall* c)
{
    if (c->kind != KB_HIT_CALC || g_ap <= 0 || !g_inMission) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80), owner = Word(h + 0x100);
    if (kind != 0 || !target || target == me) return;
    if (!(dealer == me || (owner == me && (!dealer || Mine(dealer))))) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] + g_ap > 10 ? (c->saved[k] > 10 ? c->saved[k] : 10) : c->saved[k] + g_ap;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    g_pierced++;
}

static void Fitted(const Loadout* l, char* out, size_t size)
{
    out[0] = 0;
    for (int s = 0; l && s < SLOTS; s++)
        if (l->slot[s] >= 0)
        {
            size_t n = strlen(out);
            snprintf(out + n, size - n, "%s%s %d", n ? ", " : "", kMods[l->slot[s]].name, RankOf(g_copies[l->slot[s]]));
        }
    if (!out[0]) snprintf(out, size, "nothing");
}

/* ---- reinforcement log (research for a stealth-extraction bonus; logs only, changes nothing) ----------------------
 * Every enemy reinforcement (a bug breach, an Automaton or Illuminate dropship) goes through the director's encounter
 * update: PickReinforcementComposition (game.dll+0x957E10) picks what comes for a place, DispatchReinforcement
 * (+0x8B7900) sends it. Both are hooked through HellForge's named hooks and pass on unchanged; each call is logged with
 * the mission time, its arguments, a dump of what DispatchReinforcement's third argument points at, and the caller.
 * Stratagem beacons (the extraction's among them) are logged beside them, so a mission's log shows which
 * reinforcements came from alerts and which from objectives or the extraction. */
static HfFn_PickReinforcementComposition g_pickOrig;
static HfFn_DispatchReinforcement g_dispatchOrig;
static unsigned g_picks, g_dispatches;
static double g_missionAt;
static uintptr_t GameRva(uintptr_t a)
{
    static uintptr_t base;
    if (!base) base = hf->module_base("game.dll", NULL);
    return base && a >= base && a < base + 0x6000000 ? a - base : 0;
}
static uint32_t PickDetour(void* hivemind, void* rdx, const float* position, uint32_t r9)
{
    uint32_t r = g_pickOrig(hivemind, rdx, position, r9);
    if (g_inMission && g_picks++ < 200)
    {
        float p[3] = {0, 0, 0};
        if (position) hf->read((uintptr_t)position, p, sizeof p);
        Log("reinforce pick #%u at %.1f s: composition %u for %.1f %.1f %.1f (rdx %p, r9 %08x, from game+%llx)", g_picks, g_now - g_missionAt, r, (double)p[0],
            (double)p[1], (double)p[2], rdx, r9, (unsigned long long)GameRva((uintptr_t)__builtin_return_address(0)));
    }
    return r;
}
static float DispatchDetour(void* encounters, uint32_t rdx, void* r8)
{
    uint8_t before[0x38], after[0x38];
    uintptr_t recs = 0, rec = 0;
    int haveRec = encounters && hf->read((uintptr_t)encounters + 0x978, &recs, 8) == 0 && recs && hf->read((rec = recs + (uintptr_t)rdx * 0x38), before, sizeof before) == 0;
    float t = g_dispatchOrig(encounters, rdx, r8);
    if (g_inMission && haveRec && hf->read(rec, after, sizeof after) == 0)
    {
        uint32_t kind, source, sentB, sentA;
        memcpy(&kind, before + 0x0C, 4); memcpy(&source, before + 0x10, 4); memcpy(&sentB, before + 0x2C, 4); memcpy(&sentA, after + 0x2C, 4);
        if (g_dispatches < 200)
            Log("encounter %u (kind %u, source %08x): deliveries %u -> %u%s", rdx, kind, source, sentB, sentA, sentA > sentB ? "  << SENT" : "");
    }
    if (g_inMission && g_dispatches++ < 200)
    {
        uint32_t w[16];
        memset(w, 0, sizeof w);
        int ok = r8 && hf->read((uintptr_t)r8, w, sizeof w) == 0;
        char dump[200] = "";
        for (int i = 0; ok && i < 16; i++) { size_t l = strlen(dump); snprintf(dump + l, sizeof dump - l, "%s%08x", i ? " " : "", w[i]); }
        Log("REINFORCEMENT #%u at %.1f s: dispatch rdx %08x, r8 %p [%s], returns %.2f s (from game+%llx)", g_dispatches, g_now - g_missionAt, rdx, r8,
            ok ? dump : "unread", (double)t, (unsigned long long)GameRva((uintptr_t)__builtin_return_address(0)));
    }
    return t;
}
/* TriggerEncounter (game.dll+0x8F6990, 9 arguments: game mode, kind, position, entity, source entity, a second position,
 * a force byte, min and max distance): every encounter request goes through it, and its caller tells an enemy's alert
 * (the AI wrappers 0x4B01D0..0x4B0370, the AI event handler 0x39F3D0) from an objective's or the extraction's. Logged
 * from an assembly stub that keeps the call as it came (the arguments read from the caller's stack). */
__attribute__((used)) void* g_triggerOrig;
static unsigned g_triggers;
__attribute__((used)) void TriggerLog(uintptr_t ret, uint32_t kind, uintptr_t pos, uintptr_t sp)
{
    if (!g_inMission || g_triggers++ >= 300) return;
    float p[3] = {0, 0, 0};
    uint32_t source = 0;
    uint8_t force = 0;
    float mn = 0, mx = 0;
    if (pos) hf->read(pos, p, sizeof p);
    hf->read(sp + 0x28, &source, 4);
    hf->read(sp + 0x38, &force, 1);
    hf->read(sp + 0x40, &mn, 4);
    hf->read(sp + 0x48, &mx, 4);
    Log("encounter request #%u at %.1f s: kind %u at %.1f %.1f %.1f, source entity %08x, force %u, distance %.0f..%.0f (from game+%llx)", g_triggers,
        g_now - g_missionAt, kind, (double)p[0], (double)p[1], (double)p[2], source, force, (double)mn, (double)mx, (unsigned long long)GameRva(ret));
}
void TriggerStub(void);
__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl TriggerStub\n"
    "TriggerStub:\n"
    "    push rcx\n"
    "    push rdx\n"
    "    push r8\n"
    "    push r9\n"
    "    sub rsp, 0x68\n"
    "    movdqu [rsp+0x20], xmm0\n"
    "    movdqu [rsp+0x30], xmm1\n"
    "    movdqu [rsp+0x40], xmm2\n"
    "    movdqu [rsp+0x50], xmm3\n"
    "    lea r9, [rsp+0x88]\n"          /* the caller's rsp at entry: the return address at +0, the 5th argument at +0x28 */
    "    mov rcx, [r9]\n"
    "    mov r8, [rsp+0x70]\n"          /* the saved r8: the position */
    "    mov edx, [rsp+0x78]\n"         /* the saved rdx: the kind */
    "    call TriggerLog\n"
    "    movdqu xmm0, [rsp+0x20]\n"
    "    movdqu xmm1, [rsp+0x30]\n"
    "    movdqu xmm2, [rsp+0x40]\n"
    "    movdqu xmm3, [rsp+0x50]\n"
    "    add rsp, 0x68\n"
    "    pop r9\n"
    "    pop r8\n"
    "    pop rdx\n"
    "    pop rcx\n"
    "    jmp qword ptr [rip + g_triggerOrig]\n"
    ".att_syntax prefix\n");

static void OnStratagemLog(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (!g_inMission) return;
    Log("stratagem %u%s called at %.1f s, at %.1f %.1f %.1f", e->type,
        e->type == HF_STRATAGEM_EXTRACTION_BEACON || e->type == HF_STRATAGEM_EMERGENCY_EXTRACTION_BEACON || e->type == HF_STRATAGEM_IMMEDIATE_EXTRACTION_BEACON ? " (EXTRACTION)" : "",
        g_now - g_missionAt, (double)e->position[0], (double)e->position[1], (double)e->position[2]);
}
static void ReinforceLogInit(void)
{
    int a = hf_hook_PickReinforcementComposition(self, PickDetour, &g_pickOrig, 0);
    int b = hf_hook_DispatchReinforcement(self, DispatchDetour, &g_dispatchOrig, 0);
    hf->subscribe(self, HF_ON_STRATAGEM, OnStratagemLog, NULL, 0);
    uintptr_t game = hf->module_base("game.dll", NULL);
    const char* why = !game ? "no game.dll" : !hf->code_matches(game + 0x8F6990, "40 55 53 57 41 55 41 57 48 8D AC 24 F0 F6 FF FF") ? "not the reviewed code"
                    : hf->hook(self, game + 0x8F6990, (void*)TriggerStub, &g_triggerOrig) || !g_triggerOrig ? "refused" : NULL;
    Log("encounter-request log (TriggerEncounter): %s", why ? why : "on");
    Log("reinforcement log: pick hook %s, dispatch hook %s", a == 0 && g_pickOrig ? "on" : "REFUSED", b == 0 && g_dispatchOrig ? "on" : "REFUSED");
}

static void MissionStart(void)
{
    if (g_picks || g_dispatches) Log("reinforcement log: %u picks, %u dispatches last mission", g_picks, g_dispatches);
    g_picks = g_dispatches = g_triggers = 0;
    g_missionAt = g_now;
    g_kills = g_heavies = g_resisted = g_gunHits = g_pierced = g_gunByLookup = g_gunByHook = g_gunOwnedNot = 0;
    g_resistedDamage = g_gunExtra = 0;
    g_settled = 0;
    memset(g_found, 0, sizeof g_found);
    g_kits = KitsInstalled();
    ActingKit(g_acting);
    g_gun = g_taken = 1;
    g_ap = 0;
    char hd[128], kit[128];
    AcquireSRWLockShared(&g_lock);
    const Loadout* l = Hd();
    for (int s = 0; s < SLOTS; s++)
    {
        int m = l->slot[s];
        if (m < 0) continue;
        float e = Effect(m, RankOf(g_copies[m]));
        if (m == M_GUN) g_gun *= 1 + e;
        if (m == M_RESIST) g_taken *= 1 - e;
        if (m == M_AP) g_ap += e;
    }
    Fitted(l, hd, sizeof hd);
    Fitted(KitOf(g_acting, 0), kit, sizeof kit);
    ReleaseSRWLockShared(&g_lock);
    Log("mission start: Helldiver %s (gun damage x%.2f, damage taken x%.2f, armor penetration +%.0f)%s%s%s%s", hd, (double)g_gun, (double)g_taken, (double)g_ap,
        g_kits ? "; kit " : "; no kit installed", g_kits ? (g_acting[0] ? g_acting : "none acting") : "", g_kits && g_acting[0] ? ": " : "", g_kits && g_acting[0] ? kit : "");
}

/* ---- the screen: the SHARED MODS tab of the kits' options screen (kb_extras.h), or Shared Mods' own -------------- */
static int g_sel = -1;              /* the slot chosen: section x SLOTS + slot (-1: a pick goes to the first empty one) */
static LONG g_seenOpens = -1, g_seenCloses = -1;
static double g_msgUntil, g_clock;
static char g_msg[120];
static int In(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
static void Say(const char* m) { snprintf(g_msg, sizeof g_msg, "%s", m); g_msgUntil = g_clock + 3; }
static void Pips(const HfDraw* d, float x, float y, int rank, HfColour on, HfColour off)
{
    for (int i = 0; i < RANK_MAX + 1; i++) d->rect(x + i * 14, y - 4, x + i * 14 + 9, y + 4, i <= rank ? on : off, 0, 0);
}
typedef struct Ui { const HfDraw* d; const HfInput* in; float a; HfColour yellow, white, grey, ink, dim, red, rar[3]; int click, rclick; const char* tip; } Ui;

/* one loadout's four slots, in a row from y; section 0 the Helldiver's, 1 the kit's. 1: changed */
static int Slots(Ui* u, Loadout* l, int section, const char* label, int capacity, float x0, float x1, float y)
{
    const HfDraw* d = u->d;
    const HfInput* in = u->in;
    int used = Used(l), changed = 0;
    char head[96];
    snprintf(head, sizeof head, "CAPACITY %d / %d", used, capacity);
    d->text(x0, y, label, 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u->yellow);
    d->text(x1, y, head, 18, HF_FACE_TITLE, HF_ALIGN_RIGHT, used > capacity ? u->red : u->grey);
    const float sy0 = y + 20, sh = 104, gap = 14, sw = (x1 - x0 - gap * (SLOTS - 1)) / SLOTS;
    const uint32_t A = (uint32_t)(u->a * 255);
    for (int s = 0; s < SLOTS; s++)
    {
        float cx0 = x0 + s * (sw + gap), cx1 = cx0 + sw, cy1 = sy0 + sh;
        int m = l->slot[s], over = In(in, cx0, sy0, cx1, cy1), sel = g_sel == section * SLOTS + s;
        d->rect(cx0, sy0, cx1, cy1, HF_RGBA(24, 26, 28, A), sel ? u->yellow : over ? u->white : m >= 0 ? u->rar[kMods[m].rarity] : u->dim, sel ? 3 : 2);
        if (m >= 0)
        {
            int rank = RankOf(g_copies[m]);
            char e[48], c[24];
            snprintf(e, sizeof e, kMods[m].what, (double)Shown(m, rank));
            snprintf(c, sizeof c, "%d", Cost(m, rank));
            d->rect(cx0, sy0, cx1, sy0 + 6, u->rar[kMods[m].rarity], 0, 0);
            d->text(cx0 + 14, sy0 + 30, kMods[m].name, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, u->white);
            d->text(cx1 - 14, sy0 + 30, c, 20, HF_FACE_TITLE, HF_ALIGN_RIGHT, u->grey);
            d->text(cx0 + 14, sy0 + 62, e, 18, HF_FACE_BODY, HF_ALIGN_LEFT, u->white);
            Pips(d, cx0 + 14, sy0 + 88, rank, u->rar[kMods[m].rarity], u->dim);
        }
        else d->text((cx0 + cx1) / 2, (sy0 + cy1) / 2, sel ? "PICK A MOD BELOW" : "EMPTY", 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, sel ? u->yellow : u->grey);
        if (!over) continue;
        u->tip = m >= 0 ? "Click: choose this slot (a mod picked below goes here). Right click: take the mod out."
                        : "Click: choose this slot, then pick a mod below.";
        if (u->click) g_sel = sel ? -1 : section * SLOTS + s;
        if (u->rclick && m >= 0) { l->slot[s] = -1; changed = 1; }
    }
    return changed;
}

static void TabBody(const HfDraw* d, const HfInput* in, float dt, const KbOpBox* box, const char* kit, const char* kitName)
{
    KbExtras* x = kb_extras;
    if (x && x->opens != g_seenOpens) { g_seenOpens = x->opens; g_sel = -1; g_msgUntil = 0; }
    g_clock += dt;
    const float a = box->alpha;
    const uint32_t A = (uint32_t)(a * 255);
    Ui u = {d, in, a, HF_RGBA(255, 232, 0, A), HF_RGBA(240, 240, 240, A), HF_RGBA(150, 154, 158, A), HF_RGBA(14, 16, 18, A), HF_RGBA(60, 64, 68, A),
            HF_RGBA(220, 70, 60, A), {0, 0, 0}, (in->pressed & HF_MOUSE_LEFT) != 0, (in->pressed & HF_MOUSE_RIGHT) != 0, box->tip};
    for (int i = 0; i < 3; i++) u.rar[i] = Fade(kRarityRgb[i], a);
    const float x0 = box->x0, y0 = box->y0, x1 = box->x1, y1 = box->y1, W = x1 - x0;
    const int kits = KitsInstalled();
    d->rect(x0, y0, x1, y1, HF_RGBA(14, 16, 18, (uint32_t)(238 * a)), u.yellow, 2);
    d->rect(x0, y0, x1, y0 + 64, u.yellow, 0, 0);
    d->text(x0 + 28, y0 + 32, "SHARED MODS", 34, HF_FACE_TITLE, HF_ALIGN_LEFT, u.ink);
    d->text(x1 - 28, y0 + 32, kits ? (kit[0] ? (kitName[0] ? kitName : kit) : "NO KIT PICKED") : "HELLDIVER", 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, u.ink);

    AcquireSRWLockExclusive(&g_lock);
    Loadout* hd = Hd();
    Loadout* kl = kits && kit[0] ? KitOf(kit, 0) : NULL;
    Loadout blank;                  /* a kit not fitted yet: its slots shown empty, made on its first mod */
    Empty(&blank, kit);
    int changed = Slots(&u, hd, 0, "HELLDIVER", s_capacity, x0 + 28, x1 - 28, y0 + 92);
    float gy0 = y0 + 92 + 20 + 104 + 30;
    if (kits)
    {
        if (kit[0]) changed |= Slots(&u, kl ? kl : &blank, 1, "KIT (this character's four)", s_kitCapacity, x0 + 28, x1 - 28, gy0);
        else d->text(x0 + 28, gy0, "KIT: pick a character in the column to fit its kit mods.", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u.yellow);
        gy0 += kit[0] ? 20 + 104 + 30 : 40;
    }

    /* every mod: found (its copies and rank), carried this mission, or not found yet; kit mods only with a kit installed */
    d->text(x0 + 28, gy0, "FOUND", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, u.yellow);
    d->rect(x0 + 28, gy0 + 14, x1 - 28, gy0 + 16, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    gy0 += 28;
    const int cols = W > 1000 ? 4 : 3;
    const float gap = 14, gw = (W - 56 - gap * (cols - 1)) / cols, gh = 126;
    int shown = 0;
    for (int m = 0; m < M_N; m++)
    {
        if (kMods[m].scope == SCOPE_KIT && !kits) continue;
        float cx0 = x0 + 28 + (shown % cols) * (gw + gap), cy0 = gy0 + (shown / cols) * (gh + gap), cx1 = cx0 + gw, cy1 = cy0 + gh;
        shown++;
        if (cy1 > y1 - 70) break;
        int copies = g_copies[m], rank = RankOf(copies), have = copies > 0, over = In(in, cx0, cy0, cx1, cy1);
        Loadout* l = kMods[m].scope == SCOPE_HD ? hd : kl;
        int fittedAt = -1;
        for (int s = 0; l && s < SLOTS; s++) if (l->slot[s] == m) fittedAt = s;
        HfColour rc = u.rar[kMods[m].rarity];
        d->rect(cx0, cy0, cx1, cy1, HF_RGBA(24, 26, 28, A), over && have ? u.white : fittedAt >= 0 ? u.yellow : have ? rc : u.dim, fittedAt >= 0 ? 3 : 2);
        d->rect(cx0, cy0, cx1, cy0 + 6, have ? rc : u.dim, 0, 0);
        char tag[40], e[64], p[64];
        snprintf(tag, sizeof tag, "%s  %s", kRarity[kMods[m].rarity], kMods[m].scope == SCOPE_KIT ? "KIT" : "HELLDIVER");
        d->text(cx0 + 14, cy0 + 26, tag, 15, HF_FACE_TITLE, HF_ALIGN_LEFT, have ? rc : u.grey);
        if (fittedAt >= 0) d->text(cx1 - 14, cy0 + 26, "FITTED", 15, HF_FACE_TITLE, HF_ALIGN_RIGHT, u.yellow);
        d->text(cx0 + 14, cy0 + 52, kMods[m].name, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, have ? u.white : u.grey);
        snprintf(e, sizeof e, kMods[m].what, (double)Shown(m, rank < 0 ? 0 : rank));
        d->text(cx0 + 14, cy0 + 78, e, 17, HF_FACE_BODY, HF_ALIGN_LEFT, have ? u.white : u.grey);
        if (g_pending[m]) snprintf(p, sizeof p, "+%d carried: extract to keep", g_pending[m]);
        else if (!have) snprintf(p, sizeof p, "not found yet");
        else if (rank < RANK_MAX) snprintf(p, sizeof p, "%d / %d copies to rank %d  |  costs %d", copies, CopiesFor(rank + 1), rank + 1, Cost(m, rank));
        else snprintf(p, sizeof p, "max rank (%d copies)  |  costs %d", copies, Cost(m, rank));
        if (have) Pips(d, cx0 + 14, cy0 + 104, rank, rc, u.dim);
        d->text(cx0 + (have ? 104 : 14), cy0 + 104, p, 15, HF_FACE_BODY, HF_ALIGN_LEFT, g_pending[m] ? u.yellow : u.grey);
        if (!over) continue;
        u.tip = !have ? (kMods[m].rarity == R_RARE ? "A rare drop from kills (heavies drop more): kept as soon as it drops."
                                                   : "A drop from kills (heavies drop more): carried until the mission ends, kept if it ends well.")
              : fittedAt >= 0 ? "Fitted. Click: take it out. A copy found again ranks it up."
              : kMods[m].scope == SCOPE_KIT && !kit[0] ? "A kit mod: pick a character in the column first."
                                                        : "Click: fit it (the slot chosen above, else the first empty one).";
        if (!(u.click || u.rclick) || !have) continue;
        int section = kMods[m].scope == SCOPE_HD ? 0 : 1;
        if (section == 1 && !kit[0]) continue;
        if (section == 1 && !l) { l = kl = KitOf(kit, 1); if (!l) { Say("No room left for another kit's loadout."); continue; } }
        if (fittedAt >= 0) { l->slot[fittedAt] = -1; changed = 1; continue; }
        if (u.rclick) continue;
        int s = g_sel >= 0 && g_sel / SLOTS == section ? g_sel % SLOTS : -1;
        for (int t = 0; s < 0 && t < SLOTS; t++) if (l->slot[t] < 0) s = t;
        if (s < 0) { Say("All four slots are full: choose one above to swap, or right click one to empty it."); continue; }
        int old = l->slot[s];
        l->slot[s] = (int8_t)m;
        if (Used(l) > (section ? s_kitCapacity : s_capacity)) { l->slot[s] = (int8_t)old; Say("Not enough capacity for it."); continue; }
        g_sel = -1;
        changed = 1;
    }
    if (changed) { Publish(); atomic_store(&g_dirty, 1); }
    ReleaseSRWLockExclusive(&g_lock);

    /* the footer */
    const char* tip = g_msgUntil > g_clock ? g_msg : u.tip;
    d->rect(x0 + 2, y1 - 66, x1 - 2, y1 - 64, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    if (tip) d->text(x0 + 28, y1 - 42, tip, 19, HF_FACE_BODY, HF_ALIGN_LEFT, g_msgUntil > g_clock ? u.yellow : u.white);
    d->text(x0 + 28, y1 - 18, "Applies from the next mission  |  Click a mod to fit or take it out  |  Esc: close and save", 17, HF_FACE_BODY, HF_ALIGN_LEFT, u.grey);
}

/* ---- the frame ----------------------------------------------------------------------------------------------------- */
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    KbOptionsTick();                   /* the screen's pick and kits.ini, as the host */
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission) MyItems();
    if (inMission != g_inMission)
    {
        g_inMission = inMission;
        if (inMission) MissionStart();
        else
        {
            g_endWait = 600;   /* the exit hook may come a little after the state changed */
            Log("reinforcement log: %u picks, %u dispatches this mission", g_picks, g_dispatches);
            Log("this mission: %u common, %u uncommon, %u rare dropped; %u kept, %u lost so far this session", g_found[0], g_found[1], g_found[2], g_kept, g_lost);
        }
    }
    /* the exit hook settles; without it (or a mission it missed) carried mods are kept, and the log says so */
    if (g_endWait > 0 && (g_settled || --g_endWait == 0))
    {
        g_endWait = 0;
        if (!g_settled) Settle(1, "left the mission; the game's result was not seen, so kept");
    }
    KbExtras* x = kb_extras;
    if (x && x->closes != g_seenCloses) { if (g_seenCloses >= 0) atomic_store(&g_dirty, 1); g_seenCloses = x->closes; }
    if (atomic_exchange(&g_dirty, 0)) Save();
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0;
    uintptr_t g = hf->module_base("game.dll", &gameSize);
    if (!g || gameSize != 74727424u) { Log("REFUSED: game.dll is not build " BUILD "'s: no drops this session (fitting still works)"); return; }
    game = g;
    static int logged;
    if (!logged) { logged = 1; ReinforceLogInit(); }
    exe = hf->module_base("helldivers2.exe", NULL);
    const uintptr_t at = game + 0xACDF50;
    if (hf->code_matches(at, "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 18 FF FF FF") &&
        !hf->hook(self, at, (void*)OnExitHook, (void**)&OnExitReal))
        Log("the mission's end is read from the game's own exit (StateGame on_exit)");
    else Log("the mission's end can't be read (StateGame on_exit is not the reviewed code): carried mods are kept at every end");
    kb_hit_before = HitBefore;
    if (!HitsInstall("Armor Piercing")) g_ap = 0;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (api->version < 17 || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show)
    {
        api->log(mod, "Shared Mods needs HellForge's screens (SDK 17): off");
        return 1;
    }
    g_rng ^= (uint64_t)GetTickCount64() * 0x2545F4914F6CDD1Dull;
    char path[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\shared-mods.ini", api->mod_folder(mod));
    ReadIni(path);
    const char* local = getenv("LOCALAPPDATA");
    if (local) snprintf(g_save, sizeof g_save, "%s\\HellForgeMods\\shared-mods.ini", local);
    Load();
    AcquireSRWLockExclusive(&g_lock);
    Publish();
    ReleaseSRWLockExclusive(&g_lock);
    /* the kits' options screen: hosted here (this mod's id, yui.aaa-shared-mods, sorts before every kit's, so it starts
     * first and every kit joins it: a kit of any kitbase, since the screen draws each kit's own rows), with this tab */
    if (KbOptionsHost(api, mod))
        api->log(mod, "the options screen: key %d opens it (120 is F9; options_key in HellForgeMods\\kits.ini), hosted here for every character kit, with the SHARED MODS tab%s%s",
                 g_opKey, g_opPickSaved[0] ? "; picked last time: " : "", g_opPickSaved);
    else api->log(mod, "the options screen is another mod's (or this HellForge has no screens): the SHARED MODS tab shows only if its host draws tabs");
    if (!KbExtraAdd("shared-mods", "SHARED MODS", TabBody)) api->log(mod, "the options screen's tabs are unavailable");
    if (Extras()) g_seenCloses = kb_extras->closes;
    HfScreen notice = {sizeof notice, "Shared Mods: a drop", 0, 0, NULL, NoticeDraw, NULL, NULL};
    g_notice = api->add_screen(mod, &notice);
    if (!g_notice) api->log(mod, "the drop notice can't be shown (modloader.log says why); drops are still logged");
    api->log(mod, "Shared Mods %s: drops %.1f%% a kill, %.1f%% a heavy (%.0f health and up); capacity %d (kits %d); save %s", VERSION, (double)(s_dropChance * 100),
             (double)(s_heavyChance * 100), (double)s_heavyHealth, s_capacity, s_kitCapacity, g_save);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) api->log(mod, "no game-loaded event: no drops");
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) &&
             api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, -10) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: no drops");
    return 0;
}
