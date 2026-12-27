/* kitbase roster: several character kits installed together, one acting.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after the C headers and the HellForge SDK headers. Everything is static and marked unused, so a kit only
 * pays for what it calls.
 *
 * There is no base mod: every kit joins a roster kept in a small block of named shared memory, one per game process
 * (Local\yui.kitbase.roster.<pid>), which every kit DLL in the game opens. With one kit installed it simply acts, as
 * before. With two or more, the HUDs offer a picker (Mod Options Menu: GFL2 Kits HUD > Active Character), and only the
 * picked kit acts; the others stand by (kb_kit_on 0: no keys, no body, no damage changes, no HUD; their hit hooks pass
 * every hit straight through). A pick takes effect at the next mission start.
 *
 * A kit:  RosterJoin("exusiai", "Exusiai") in hellforge_mod_init; KitDecide() at mission start (sets kb_kit_on);
 *         KB_ROSTER_EXPORTS(exusiai) once, for its HUD (exusiai_roster, exusiai_pick). */
#ifndef KB_ROSTER_H
#define KB_ROSTER_H

#include "kb_core.h"
#include <psapi.h>

#define KB_ROSTER_MAX 16
#define KB_ROSTER_MAGIC 0x52425953u   /* "SYBR" */
typedef struct KbRoster
{
    uint32_t magic, version, count, picks;
    char id[KB_ROSTER_MAX][32];       /* sorted by id, so every kit sees the same order */
    char name[KB_ROSTER_MAX][32];
    char active[32];                  /* the picked kit's id ("": none picked: the first) */
} KbRoster;
/* The roster above holds 16 and cannot grow: every kit released before 2026-12-25 is built with that layout. So the kits
 * are also kept in a second, big list (Local\\yui.kitbase.list.<pid>), which the options screen shows. The small roster
 * still says who is picked, for old kits and new ones alike: a kit picked while it is full takes the place of one that is
 * not picked (RosterRoom), and that one, no longer in it, stands by as it would anyway. The list's header gives its own
 * sizes, so a later kit base may make it bigger or its entries longer: always go through ListAt. */
#define KB_LIST_MAX 1024
#define KB_LIST_MAGIC 0x54534C59u     /* "YLST" */
typedef struct KbListKit
{
    char id[32], name[32];
    const void* icon;                 /* for the options screen (kb_options.h); NULL and NULL: a kit without its rows there */
    void* body;
    uint64_t spare[2];
} KbListKit;
typedef struct KbList
{
    uint32_t magic, header, entry, capacity;   /* bytes before the first kit, bytes a kit, how many fit */
    uint32_t count;
    uint32_t shown;                   /* the kit that owns the options screen reads this list */
    uint32_t spare[10];
} KbList;
KB_VAR KbList* kb_list;
KB_VAR KbRoster* kb_roster;
KB_VAR HANDLE kb_roster_lock;
KB_VAR const char* kb_my_id;

KB_FN KbRoster* Roster(void)
{
    if (kb_roster) return kb_roster;
    wchar_t name[64], lock[64];
    DWORD pid = GetCurrentProcessId();
    _snwprintf(name, 64, L"Local\\yui.kitbase.roster.%lu", (unsigned long)pid);
    _snwprintf(lock, 64, L"Local\\yui.kitbase.lock.%lu", (unsigned long)pid);
    if (!kb_roster_lock) kb_roster_lock = CreateMutexW(NULL, FALSE, lock);
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(KbRoster), name);
    if (!m) return NULL;
    /* the handle stays open for the process' life, so the block lives as long as any kit does */
    kb_roster = (KbRoster*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(KbRoster));
    return kb_roster;
}
KB_FN int RosterLock(void) { return kb_roster_lock && WaitForSingleObject(kb_roster_lock, 2000) == WAIT_OBJECT_0; }
KB_FN void RosterUnlock(void) { if (kb_roster_lock) ReleaseMutex(kb_roster_lock); }

/* the big list (every call but this one under the roster's lock); NULL: not available, only the small roster counts */
KB_FN KbList* List(void)
{
    if (kb_list) return kb_list;
    wchar_t name[64];
    _snwprintf(name, 64, L"Local\\yui.kitbase.list.%lu", (unsigned long)GetCurrentProcessId());
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD)(sizeof(KbList) + KB_LIST_MAX * sizeof(KbListKit)), name);
    KbList* l = m ? (KbList*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
    if (!l || !RosterLock()) return NULL;
    if (!l->magic) { l->header = sizeof(KbList); l->entry = sizeof(KbListKit); l->capacity = KB_LIST_MAX; l->magic = KB_LIST_MAGIC; }
    if (l->magic == KB_LIST_MAGIC && l->header >= sizeof(KbList) && l->entry >= sizeof(KbListKit)) kb_list = l;
    RosterUnlock();
    return kb_list;
}
KB_FN KbListKit* ListAt(uint32_t i) { return (KbListKit*)((uint8_t*)kb_list + kb_list->header + (size_t)i * kb_list->entry); }
KB_FN KbListKit* ListFind(const char* id)
{
    for (uint32_t i = 0; kb_list && i < kb_list->count; i++) if (!strncmp(ListAt(i)->id, id, 31)) return ListAt(i);
    return NULL;
}
KB_FN KbListKit* ListAdd(const char* id, const char* name)
{
    KbListKit* k = ListFind(id);
    if (k || !kb_list || kb_list->count >= kb_list->capacity) return k;
    k = ListAt(kb_list->count);
    snprintf(k->id, sizeof k->id, "%s", id);
    snprintf(k->name, sizeof k->name, "%s", name);
    kb_list->count++;
    return k;
}
KB_FN int RosterAt(const KbRoster* r, const char* id)
{
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) if (!strncmp(r->id[i], id, 31)) return (int)i;
    return -1;
}
/* the kits built before the big list, by their exports (<id>.dll with <id>_roster and <id>_pick): for the screen's owner */
KB_FN void ListOldKits(void)
{
    static HMODULE m[2048];
    DWORD bytes = 0;
    if (!List() || !kb_roster || !K32EnumProcessModules(GetCurrentProcess(), m, sizeof m, &bytes)) return;
    int n = (int)(bytes / sizeof m[0]);
    if (n > 2048) n = 2048;
    for (int i = 0; i < n; i++)
    {
        char id[64], want[80], name[32];
        DWORD len = K32GetModuleBaseNameA(GetCurrentProcess(), m[i], id, sizeof id);
        if (len < 5 || len > 35 || _stricmp(id + len - 4, ".dll")) continue;
        id[len - 4] = 0;
        snprintf(want, sizeof want, "%s_roster", id);
        if (!GetProcAddress(m[i], want)) continue;
        snprintf(want, sizeof want, "%s_pick", id);
        if (!GetProcAddress(m[i], want) || !RosterLock()) continue;
        if (!ListFind(id))
        {
            int at = RosterAt(kb_roster, id);
            snprintf(name, sizeof name, "%.31s", at >= 0 ? kb_roster->name[at] : id);
            if (*name >= 'a' && *name <= 'z') *name = (char)(*name - 32);
            ListAdd(id, name);
        }
        RosterUnlock();
    }
}
/* under the lock: a kit about to be picked that the full small roster left out gets a place in it */
KB_FN void RosterRoom(KbRoster* r, const char* id)
{
    const KbListKit* k = ListFind(id);
    if (!k || r->count < KB_ROSTER_MAX || RosterAt(r, id) >= 0) return;
    int out = -1, at = 0;
    /* one that is not picked, and that is on the big list (so it can come back; the Off never is) */
    for (int i = 0; i < KB_ROSTER_MAX; i++) if (ListFind(r->id[i]) && strncmp(r->id[i], r->active, 31)) out = i;
    if (out < 0) return;
    size_t after = (size_t)(KB_ROSTER_MAX - 1 - out);
    memmove(r->id[out], (const char*)r->id + 32 * (out + 1), 32 * after);
    memmove(r->name[out], (const char*)r->name + 32 * (out + 1), 32 * after);
    while (at < KB_ROSTER_MAX - 1 && strncmp(r->id[at], id, 31) < 0) at++;
    after = (size_t)(KB_ROSTER_MAX - 1 - at);
    memmove((char*)r->id + 32 * (at + 1), r->id[at], 32 * after);
    memmove((char*)r->name + 32 * (at + 1), r->name[at], 32 * after);
    memcpy(r->id[at], k->id, 32);
    memcpy(r->name[at], k->name, 32);
}
/* this kit joins the roster (from hellforge_mod_init) */
KB_FN void RosterJoin(const char* id, const char* name)
{
    kb_my_id = id;
    if (!hf) return;
    KbRoster* r = Roster();
    List();
    if (!r || !RosterLock()) { Log("roster: the shared roster is unavailable: this kit acts on its own"); return; }
    if (r->magic != KB_ROSTER_MAGIC) { memset(r, 0, sizeof *r); r->magic = KB_ROSTER_MAGIC; r->version = 1; }
    int at = (int)r->count, known = 0;
    for (uint32_t i = 0; i < r->count; i++)
    {
        int c = strncmp(r->id[i], id, 31);
        if (c == 0) { known = 1; break; }
        if (c > 0 && at == (int)r->count) at = (int)i;
    }
    if (!known && r->count < KB_ROSTER_MAX)
    {
        for (int i = (int)r->count; i > at; i--) { memcpy(r->id[i], r->id[i - 1], 32); memcpy(r->name[i], r->name[i - 1], 32); }
        snprintf(r->id[at], 32, "%s", id);
        snprintf(r->name[at], 32, "%s", name);
        r->count++;
    }
    ListAdd(id, name);
    uint32_t n = r->count;
    if (kb_list && kb_list->count > n) n = kb_list->count;
    RosterUnlock();
    Log("roster: %s joined (%u character kit%s installed)", name, n, n == 1 ? "" : "s");
}
/* whether this kit acts: alone, picked, or (nothing picked) first by id */
KB_FN int KitActive(void)
{
    KbRoster* r = Roster();
    if (!r || r->magic != KB_ROSTER_MAGIC || r->count <= 1 || !kb_my_id) return 1;
    int on;
    if (!RosterLock()) return 1;
    int picked = 0;
    for (uint32_t i = 0; i < r->count; i++) if (r->active[0] && !strncmp(r->id[i], r->active, 31)) picked = 1;
    on = picked ? !strncmp(r->active, kb_my_id, 31) : !strncmp(r->id[0], kb_my_id, 31);
    RosterUnlock();
    return on;
}
/* at mission start: this mission's answer */
KB_FN void KitDecide(void)
{
    int was = kb_kit_on;
    kb_kit_on = KitActive();
    KbRoster* r = kb_roster;
    if (r && r->magic == KB_ROSTER_MAGIC && r->count > 1 && (kb_kit_on != was || !kb_kit_on))
        Log(kb_kit_on ? "roster: this kit acts this mission (picked in GFL2 Kits HUD > Active Character)"
                      : "roster: standing by this mission: another character kit is picked (GFL2 Kits HUD > Active Character)");
}
/* for the HUD: "id:Name;id:Name" (sorted), and the active id after a '|' */
KB_FN int RosterText(char* out, int size)
{
    KbRoster* r = Roster();
    if (!out || size < 2) return 0;
    out[0] = 0;
    if (!r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return 0;
    int k = 0;
    for (uint32_t i = 0; i < r->count && k < size - 1; i++)
        k += snprintf(out + k, (size_t)(size - k), "%s%s:%s", i ? ";" : "", r->id[i], r->name[i]);
    if (k < size - 1) snprintf(out + k, (size_t)(size - k), "|%s", r->active);
    int n = (int)r->count;
    RosterUnlock();
    return n;
}
KB_FN int RosterPick(const char* id)
{
    KbRoster* r = Roster();
    if (!id || !r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return 0;
    RosterRoom(r, id);
    int ok = RosterAt(r, id) >= 0;
    if (ok && strncmp(r->active, id, 31)) { snprintf(r->active, 32, "%s", id); r->picks++; }
    RosterUnlock();
    if (ok) { static char told[32]; if (strncmp(told, id, 31)) { snprintf(told, 32, "%s", id); Log("roster: %s picked (from the next mission start)", id); } }
    return ok;
}
/* the HUD's two calls, named after the kit (exusiai_roster, exusiai_pick) */
#define KB_ROSTER_EXPORTS(kit) \
    HF_MOD_EXPORT int kit##_roster(char* out, int size) { return RosterText(out, size); } \
    HF_MOD_EXPORT int kit##_pick(const char* id) { return RosterPick(id); }

#endif
