/* kitbase options: the character kits' options screen, drawn over the game by HellForge's overlay host (SDK 17:
 * add_screen; docs/modding/overlay.md). One screen for every installed kit: a kit's numbers at the left (the names of its
 * .ini; the Mod Options Menu's rows), the characters at the right with their mod icons and an Off.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after kb_roster.h and kb_settings.h. (Its files are written through "o", not "f": tools/inigen.py takes a kit's
 * first fprintf to f of a line starting with a semicolon for its default .ini.)
 *
 * A kit:  #include "kit_options.h" (tools/optgen.py: kOpRows from its HUD's OPTIONS, kOpIcon from its icon.png)
 *         KbOptionsStart(api, mod, "lenna", "Lenna", VERSION, kOpRows, n, kOpIcon, KB_OP_ICON, 0xRRGGBB, key) in
 *           hellforge_mod_init after LoadSettings();
 *         KbOptionsTick() every game-thread tick (before any "not in a mission" return);
 *         KB_OPTIONS_EXPORTS(lenna) once, for its HUD (lenna_options_screen: 1 keeps its rows off the Mod Options Menu).
 *
 * How the kits share one screen: each joins a hub, a second block of named shared memory (Local\yui.kitbase.options.<pid>)
 * holding, for every kit, its icon and the function that draws its rows. The first kit HellForge lets add a screen owns
 * it (the key, the frame, the character column) and calls the shown kit's function for the rest; the pointers are good
 * in every kit DLL, all being in the game's process. A kit without this header is still in the column (from the
 * roster), without an icon or rows.
 *
 * Threads: the screen is drawn on the host's render thread and never calls the game. A changed value waits in g_opWant
 * and a pick in g_opPickWant; KbOptionsTick (the game thread) sets them. What differs from the kit's .ini is saved to
 * %LOCALAPPDATA%\HellForgeMods\<kit>.ini when the screen closes (HellForge keeps mod folders read-only while the game
 * runs) and read after the kit's .ini at the next start; the picked character and the key to HellForgeMods\kits.ini.
 *
 * On a HellForge without screens (or an SDK without them) nothing is added and the Mod Options Menu stays.
 *
 * Skills (2026-11-30, ElectroDasher's idea, first on Mostima): a kit that sets kb_op_skills (and kb_op_nskills) gets a
 * SKILLS button in its title bar. It swaps her rows for her portrait (kb_op_portrait, kb_op_portrait_size squared RGBA8;
 * NULL: her icon) and a short line on each skill, her numbers filled in: {setting} is a setting's value, {setting%} its
 * value as a percentage. A kit without them shows no button.
 *
 * Skill demos (2026-12-01, first on Faelynn): a skill's demo is a GIF in the kit's folder (KbOpSkill.demo, "demos/x.gif"),
 * played under its text while it is on screen (kb_gif.h decodes one frame at a time; a demo scrolled out of view, or the
 * view closed, is freed). A missing file shows nothing. */
#ifndef KB_OPTIONS_H
#define KB_OPTIONS_H

#include "kb_roster.h"
#include "kb_settings.h"
#include "kb_gif.h"

/* a row's control: a slider (few steps), a switch (0 or 1), a field to type in with - and + (a wide range: its limits
 * are the setting's own in the .ini, not the slider's), or one button a choice (choices: "A|B|C" for 0, 1, 2) */
enum { OP_SLIDER, OP_TOGGLE, OP_FIELD, OP_CHOICE };
/* adv: in the Advanced section (collapsed until opened); when: OP_LIVE, or when a change takes effect (shown beside it) */
enum { OP_LIVE, OP_NEXT_MISSION, OP_RESTART };
typedef struct OpRow { const char* name; const char* group; const char* label; int kind; float lo, hi, step; const char* tip; const char* choices; int adv, when; } OpRow;
#define KB_OP_ICON 96                  /* a kit's icon: KB_OP_ICON x KB_OP_ICON RGBA8 */
#define KB_OP_MAX 192                  /* most rows a kit shows */
#define KB_OP_OFF_ID "~off"

KB_VAR int g_opOn;                     /* this kit's rows are in the hub */
KB_FN int KbOptionsOn(void);           /* and a screen shows them: its HUD then leaves its rows off the Mod Options Menu */
#define KB_OPTIONS_EXPORTS(kit) HF_MOD_EXPORT int kit##_options_screen(unsigned version) { return version == 1 && KbOptionsOn(); }

/* her three skill keys' names on the screen: kOpKeyLabels, from kit_options.h (tools/optgen.py: the HUD's skill names) */
KB_VAR const char* const* kb_op_keys;
#define KbOptionsStart(...) do { kb_op_keys = kOpKeyLabels; KbOptionsStart_(__VA_ARGS__); } while (0)

#ifndef HF_SCREEN_MODAL
KB_FN void KbOptionsStart_(const HfApi* api, HfMod* mod, const char* id, const char* name, const char* version, const OpRow* rows, int nrows,
                          const unsigned char* icon, int iconSize, unsigned accent, int key)
{
    api->log(mod, "options screen: built without screens over the game (SDK 17); the numbers stay on the MODS tab");
}
KB_FN void KbOptionsTick(void) {}
KB_FN int KbOptionsOn(void) { return 0; }
#else

typedef struct KbOpBox { float x0, y0, x1, y1, alpha; const char* tip; } KbOpBox;
typedef struct KbOpKit
{
    char id[32];
    const unsigned char* icon;         /* KB_OP_ICON squared RGBA8, in that kit's DLL; NULL none */
    void (*body)(const HfDraw* d, const HfInput* in, float dt, const KbOpBox* box);
} KbOpKit;
#define KB_OPHUB_MAGIC 0x4855504Fu
typedef struct KbOpHub
{
    uint32_t magic, version, count;
    uint32_t screen;                   /* a kit owns the screen */
    volatile LONG opens, closes;       /* counted by the owner; every kit saves at a close */
    KbOpKit kit[KB_ROSTER_MAX];
} KbOpHub;
KB_VAR KbOpHub* kb_ophub;
KB_FN KbOpHub* OpHub(void)
{
    if (kb_ophub) return kb_ophub;
    wchar_t name[64];
    _snwprintf(name, 64, L"Local\\yui.kitbase.options.%lu", (unsigned long)GetCurrentProcessId());
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(KbOpHub), name);
    if (!m) return NULL;
    kb_ophub = (KbOpHub*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(KbOpHub));
    return kb_ophub;
}

KB_FN int KbOptionsOn(void) { return g_opOn && kb_ophub && kb_ophub->screen; }

/* her skills, for the SKILLS view: key 0..2 (her skill keys), -1 a passive */
typedef struct KbOpSkill { int key; const char* name; const char* text; const char* demo; } KbOpSkill;
KB_VAR const KbOpSkill* kb_op_skills;
KB_VAR int kb_op_nskills;
KB_VAR const char* kb_op_role;         /* one line under her name, or NULL */
KB_VAR const unsigned char* kb_op_portrait;
KB_VAR int kb_op_portrait_size;
KB_VAR int g_opInfo;                   /* the SKILLS view is shown */
/* A kit's choices it does not offer this player (a row's name and a choice's index: 1 leaves its button out), such as
 * premium content the profile does not own. NULL: every choice is offered. */
KB_VAR int (*kb_op_choice_off)(const char* row, int choice);
KB_FN int OpChoiceOn(const OpRow* r, int c) { return !kb_op_choice_off || !kb_op_choice_off(r->name, c); }
KB_VAR float g_opInfoScroll;
KB_VAR HfImage* g_opPortraitImg;
KB_VAR const unsigned char* g_opPortraitOf;
/* the skill demos' players (one per skill, while on screen) */
#define KB_OP_DEMOS 12
typedef struct OpDemo { KbGif* gif; HfImage* img; uint8_t* rgba; float wait; int failed; } OpDemo;
KB_VAR OpDemo g_opDemo[KB_OP_DEMOS];

KB_VAR const OpRow* kb_op_rows;
KB_VAR int kb_op_n;
KB_VAR const char* kb_op_id;
KB_VAR char kb_op_title[32], kb_op_version[32];
KB_VAR unsigned kb_op_accent = 0xFFE800;
KB_VAR int g_opOwner, g_opScreen;      /* this kit owns the screen; its id */
KB_VAR double g_opIni[KB_OP_MAX];      /* each row's value from the .ini (or its built-in default): what "reset" means */
KB_VAR double g_opLo[KB_OP_MAX], g_opHi[KB_OP_MAX];
KB_VAR _Atomic double g_opWant[KB_OP_MAX];
KB_VAR atomic_uint g_opDirty[KB_OP_MAX];
KB_VAR LONG g_opCloses, g_opOpens;
KB_VAR char g_opPath[MAX_PATH * 2], g_opKitsPath[MAX_PATH * 2];
KB_VAR int g_opKey = 120, g_opKeyFile; /* F9; kits.ini's options_key when it has one */

KB_FN double OpNow(int i) { double v = 0; OptionGet(kb_op_rows[i].name, &v); return v; }
KB_FN double OpSnap(int i, double v)
{
    const OpRow* r = &kb_op_rows[i];
    if (r->kind != OP_FIELD && r->step > 0) v = r->lo + floor((v - r->lo) / r->step + 0.5) * r->step;
    if (r->kind == OP_FIELD) v = floor(v * 100 + 0.5) / 100;
    return v < g_opLo[i] ? g_opLo[i] : v > g_opHi[i] ? g_opHi[i] : v;
}
KB_FN void OpAsk(int i, double v)
{
    atomic_store(&g_opWant[i], OpSnap(i, v));
    atomic_store(&g_opDirty[i], 1);
}
/* what the screen shows: a value asked for and not set yet, else the live one */
KB_FN double OpShown(int i) { return atomic_load(&g_opDirty[i]) ? atomic_load(&g_opWant[i]) : OpNow(i); }

/* ---- the characters --------------------------------------------------------------------------------------------- */
/* "Off" is a kit of its own in the shared roster ("~off": last by id, so it is never the one that acts unpicked). With
 * it picked, no real kit is the picked one, so every kit stands by: kits without this header need no change for it. */
KB_FN void RosterAddOff(void)
{
    KbRoster* r = Roster();
    if (!r || !RosterLock()) return;
    if (r->magic == KB_ROSTER_MAGIC && r->count < KB_ROSTER_MAX)
    {
        int known = 0;
        for (uint32_t i = 0; i < r->count; i++) if (!strncmp(r->id[i], KB_OP_OFF_ID, 31)) known = 1;
        if (!known) { snprintf(r->id[r->count], 32, "%s", KB_OP_OFF_ID); snprintf(r->name[r->count], 32, "Off"); r->count++; }
    }
    RosterUnlock();
}
/* a kit that joins after the Off went in belongs before it (the roster is sorted by id): seen to on the game thread */
KB_FN void RosterOffLast(void)
{
    KbRoster* r = kb_roster;
    if (!r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return;
    for (uint32_t i = 0; i + 1 < r->count; i++)
        if (!strncmp(r->id[i], KB_OP_OFF_ID, 31))
        {
            char id[32], name[32];
            memcpy(id, r->id[i], 32); memcpy(name, r->name[i], 32);
            memmove(r->id[i], r->id[i + 1], 32 * (r->count - 1 - i)); memmove(r->name[i], r->name[i + 1], 32 * (r->count - 1 - i));
            memcpy(r->id[r->count - 1], id, 32); memcpy(r->name[r->count - 1], name, 32);
            break;
        }
    RosterUnlock();
}
/* the render thread's copy of every character: the big list's and the small roster's (kits built before the big list, and
 * the Off), sorted by id; each with its place in kit[] (-1: a kit without the screen) */
#define KB_SHOWN_MAX (KB_ROSTER_MAX + KB_LIST_MAX)
KB_VAR struct { int n, active; char id[KB_SHOWN_MAX][32], name[KB_SHOWN_MAX][32]; int hub[KB_SHOWN_MAX]; KbOpKit kit[KB_SHOWN_MAX]; int nkit; } g_opKits;
KB_FN void OpKitsAdd(const char* id, const char* name)
{
    int n = g_opKits.n, at = 0;
    if (n >= KB_SHOWN_MAX) return;
    while (at < n && strncmp(g_opKits.id[at], id, 31) < 0) at++;
    if (at < n && !strncmp(g_opKits.id[at], id, 31)) return;
    memmove((char*)g_opKits.id + 32 * (at + 1), g_opKits.id[at], 32 * (size_t)(n - at));
    memmove((char*)g_opKits.name + 32 * (at + 1), g_opKits.name[at], 32 * (size_t)(n - at));
    snprintf(g_opKits.id[at], 32, "%.31s", id);
    snprintf(g_opKits.name[at], 32, "%.31s", name);
    g_opKits.n++;
}
KB_FN void OpKitsRead(void)
{
    KbRoster* r = kb_roster;
    KbOpHub* h = kb_ophub;
    g_opKits.n = 0;
    if (!r || r->magic != KB_ROSTER_MAGIC || !RosterLock()) return;
    int nk = h && h->magic == KB_OPHUB_MAGIC ? (int)(h->count > KB_ROSTER_MAX ? KB_ROSTER_MAX : h->count) : 0;
    for (int k = 0; k < nk; k++) g_opKits.kit[k] = h->kit[k];
    const int old = nk;                /* (both only grow, so a kit keeps its place, and its icon's picture) */
    for (uint32_t i = 0; kb_list && i < kb_list->count && i < KB_LIST_MAX; i++)
    {
        const KbListKit* l = ListAt(i);
        OpKitsAdd(l->id, l->name);
        int known = 0;
        for (int k = 0; k < old; k++) known |= !strncmp(g_opKits.kit[k].id, l->id, 31);
        if (known || !l->body) continue;
        memcpy(g_opKits.kit[nk].id, l->id, 32);
        g_opKits.kit[nk].icon = (const unsigned char*)l->icon;
        memcpy(&g_opKits.kit[nk].body, &l->body, sizeof l->body);
        nk++;
    }
    for (uint32_t i = 0; i < r->count && i < KB_ROSTER_MAX; i++) OpKitsAdd(r->id[i], r->name[i]);
    g_opKits.nkit = nk;
    g_opKits.active = 0;
    for (int i = 0; i < g_opKits.n; i++)
    {
        if (r->active[0] && !strncmp(g_opKits.id[i], r->active, 31)) g_opKits.active = i;
        g_opKits.hub[i] = -1;
        for (int k = 0; k < nk; k++) if (!strncmp(g_opKits.kit[k].id, g_opKits.id[i], 31)) g_opKits.hub[i] = k;
    }
    RosterUnlock();
}
KB_VAR char g_opPickSaved[32];         /* kits.ini's pick, set once its kit has joined (kits load one after another) */
KB_VAR double g_opPickUntil = 90, g_opPickAt, g_opClock;
KB_VAR _Atomic int g_opPickWant = -1;  /* the screen's pick: an index into g_opKits */
KB_FN void OpMakeDir(const char* path)
{
    char dir[MAX_PATH * 2];
    snprintf(dir, sizeof dir, "%s", path);
    char* cut = strrchr(dir, '\\');
    if (cut) { *cut = 0; CreateDirectoryA(dir, NULL); }
}
KB_FN void OpKitsSave(const char* id)
{
    if (!g_opKitsPath[0]) return;
    OpMakeDir(g_opKitsPath);
    FILE* o = fopen(g_opKitsPath, "w");
    if (!o) { Log("the picked character could not be saved to %s", g_opKitsPath); return; }
    fprintf(o, "; The character kits' options screen. active: the picked kit (~off: none acts). options_key: the screen's key\n"
               "; (a Windows virtual-key number; 120 is F9; 0 none). Delete this file to forget both.\nactive = %s\n", id);
    if (g_opKeyFile) fprintf(o, "options_key = %d\n", g_opKey);
    fclose(o);
}

/* ---- loading and saving ----------------------------------------------------------------------------------------- */
/* after the kit's .ini: its values kept as each row's reset, then the screen's saved choices */
/* ---- her three skill keys (s_keys, kb_key_names: kb_settings.h) ----------------------------------------------------
 * A row each at the top of her list: click it, press the key (with Shift, Ctrl or Alt for a combo; Mouse3, Mouse4 or
 * Mouse5 too). The render thread asks (g_opKeyWant), KbOptionsTick sets s_keys on the game thread, and a key that differs
 * from the .ini's is saved like the other choices, as the .ini writes it (key_s1 = Shift+Q). A key another of her skills
 * has is swapped with it. F5 and F8 (HellForge's) and this screen's own key are refused. */
KB_VAR float g_opScroll, g_opT;
KB_VAR float g_opKitScroll;            /* the character column's scroll, in px */
KB_VAR Key g_opKeyIni[KB_KEYS], g_opKeyWant[KB_KEYS];
KB_VAR atomic_uint g_opKeyDirty[KB_KEYS];
KB_VAR int g_opKeyEdit = -1, g_opKeyHeld, g_opKeyX1, g_opKeyX2;
KB_VAR char g_opKeyMsg[160];
KB_VAR float g_opKeyMsgUntil;
KB_FN int OpKeys(void) { int n = 0; while (n < KB_KEYS && kb_key_names[n]) n++; return n; }
KB_FN int OpKeySame(const Key* a, const Key* b) { return a->vk == b->vk && a->mods == b->mods; }
KB_FN Key OpKeyShown(int k) { return atomic_load(&g_opKeyDirty[k]) ? g_opKeyWant[k] : s_keys[k]; }
/* as the .ini writes it: ParseKey reads it back */
KB_FN void OpKeyText(const Key* k, char out[40])
{
    char name[16];
    int vk = k->vk;
    if (!vk) { snprintf(out, 40, "None"); return; }   /* (a key left unbound) */
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) snprintf(name, sizeof name, "%c", vk);
    else if (vk >= VK_F1 && vk <= VK_F24) snprintf(name, sizeof name, "F%d", vk - VK_F1 + 1);
    else if (KbKeyOf(vk)) snprintf(name, sizeof name, "%s", KbKeyOf(vk)->text);   /* Space, Num0, Mouse4 ... */
    else if (vk == VK_SHIFT) snprintf(name, sizeof name, "Shift");
    else if (vk == VK_CONTROL) snprintf(name, sizeof name, "Ctrl");
    else if (vk == VK_MENU) snprintf(name, sizeof name, "Alt");
    else snprintf(name, sizeof name, "#%d", vk);
    snprintf(out, 40, "%s%s%s%s", k->mods & KM_CTRL ? "Ctrl+" : "", k->mods & KM_ALT ? "Alt+" : "", k->mods & KM_SHIFT ? "Shift+" : "", name);
}
/* a key the game itself answers to, unmodified: the game does both */
KB_FN const char* OpGameKey(const Key* k)
{
    if (k->mods) return NULL;
    switch (k->vk)
    {
    case 'W': case 'A': case 'S': case 'D': return "to move";
    case 'R': return "to reload";
    case 'E': return "to interact";
    case 'F': return "for the flashlight and melee";
    case 'G': return "to throw";
    case VK_SPACE: return "to jump and dive";
    case VK_SHIFT: return "to sprint";
    case VK_CONTROL: return "for stratagems";
    case VK_TAB: return "for the map";
    case '1': case '2': case '3': case '4': return "for weapons";
    }
    return NULL;
}
KB_FN void OpKeyAsk(int k, Key key)
{
    Key was = OpKeyShown(k);
    char a[40], b[40];
    g_opKeyMsg[0] = 0;
    for (int j = 0; j < OpKeys(); j++)
    {
        Key other = OpKeyShown(j);
        if (j == k || !OpKeySame(&other, &key)) continue;
        g_opKeyWant[j] = was;
        atomic_store(&g_opKeyDirty[j], 1);
        OpKeyText(&key, a); OpKeyText(&was, b);
        snprintf(g_opKeyMsg, sizeof g_opKeyMsg, "%s was on %s: swapped, it is on %s now.", a, kb_op_keys && kb_op_keys[j] ? kb_op_keys[j] : kb_key_names[j], b);
    }
    g_opKeyWant[k] = key;
    atomic_store(&g_opKeyDirty[k], 1);
    const char* game = OpGameKey(&key);
    if (game && !g_opKeyMsg[0]) { OpKeyText(&key, a); snprintf(g_opKeyMsg, sizeof g_opKeyMsg, "The game uses %s %s too: a press does both.", a, game); }
    g_opKeyMsgUntil = g_opT + 5;
}
/* capturing: the next key pressed (or a modifier let go alone) is the key */
KB_FN void OpKeyCapture(const HfInput* in)
{
    int k = g_opKeyEdit, vk = 0, cancel = 0;
    int mods = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
               ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0);
    for (uint32_t i = 0; i < in->key_count && i < 16; i++)
    {
        uint32_t key = in->keys[i];
        if (key == VK_BACK || key == VK_ESCAPE) cancel = 1;
        else if (key == VK_SHIFT || key == VK_LSHIFT || key == VK_RSHIFT) g_opKeyHeld = VK_SHIFT;
        else if (key == VK_CONTROL || key == VK_LCONTROL || key == VK_RCONTROL) g_opKeyHeld = VK_CONTROL;
        else if (key == VK_MENU || key == VK_LMENU || key == VK_RMENU) g_opKeyHeld = VK_MENU;
        else if (key > VK_XBUTTON2) vk = (int)key;
    }
    if (in->pressed & HF_MOUSE_MIDDLE) vk = VK_MBUTTON;
    int x1 = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0, x2 = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;
    if (x1 && !g_opKeyX1) vk = VK_XBUTTON1;
    if (x2 && !g_opKeyX2) vk = VK_XBUTTON2;
    g_opKeyX1 = x1; g_opKeyX2 = x2;
    if (!vk && g_opKeyHeld && !(GetAsyncKeyState(g_opKeyHeld) & 0x8000)) { vk = g_opKeyHeld; mods = 0; }   /* a modifier alone */
    if (cancel) { g_opKeyEdit = -1; g_opKeyHeld = 0; return; }
    if (!vk) return;
    g_opKeyEdit = -1;
    g_opKeyHeld = 0;
    Key key;
    char t[48];
    Key probe = {vk, mods, ""};
    OpKeyText(&probe, t);
    if (vk == VK_F5 || vk == VK_F8) snprintf(g_opKeyMsg, sizeof g_opKeyMsg, "F5 and F8 are HellForge's: pick another key.");
    else if (vk == g_opKey) snprintf(g_opKeyMsg, sizeof g_opKeyMsg, "%s opens this screen: pick another key.", t);
    else if (!ParseKey(t, &key)) snprintf(g_opKeyMsg, sizeof g_opKeyMsg, "That key cannot be used: pick another.");
    else { OpKeyAsk(k, key); return; }
    g_opKeyMsgUntil = g_opT + 5;
}

KB_FN void OpLoad(void)
{
    for (int k = 0; k < OpKeys(); k++) g_opKeyIni[k] = s_keys[k];
    for (int i = 0; i < kb_op_n; i++)
    {
        g_opIni[i] = OpNow(i);
        g_opLo[i] = kb_op_rows[i].lo; g_opHi[i] = kb_op_rows[i].hi;
        /* a field takes what the .ini itself would take */
        if (kb_op_rows[i].kind == OP_FIELD)
            for (unsigned n = 0; n < kb_nsettings; n++)
                if (!strcmp(kb_settings[n].name, kb_op_rows[i].name)) { g_opLo[i] = kb_settings[n].lo; g_opHi[i] = kb_settings[n].hi; }
    }
    char local[MAX_PATH], line[256];
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (!n || n >= sizeof local) return;
    snprintf(g_opPath, sizeof g_opPath, "%s\\HellForgeMods\\%s", local, kb_ini);
    snprintf(g_opKitsPath, sizeof g_opKitsPath, "%s\\HellForgeMods\\kits.ini", local);
    FILE* f = fopen(g_opPath, "r");
    if (f)
    {
        int got = 0;
        while (fgets(line, sizeof line, f))
        {
            char* c = strchr(line, ';');
            if (c) *c = 0;
            char* eq = strchr(line, '=');
            char key[64], *end;
            if (!eq) continue;
            *eq = 0;
            if (sscanf(line, " %63s", key) != 1) continue;
            int isKey = 0;
            for (int k = 0; k < OpKeys(); k++)
                if (!strcmp(key, kb_key_names[k])) { Key p; isKey = 1; if (ParseKey(eq + 1, &p)) { s_keys[k] = p; s_badKey &= ~(1 << k); got++; } }
            if (isKey) continue;
            double v = strtod(eq + 1, &end);
            if (end == eq + 1) continue;
            for (int i = 0; i < kb_op_n; i++) if (!strcmp(key, kb_op_rows[i].name)) { Setting(key, v); got++; break; }
        }
        fclose(f);
        hf->log(self, "settings: %d of the options screen's choices from %s", got, g_opPath);
    }
    f = fopen(g_opKitsPath, "r");
    if (f)
    {
        while (fgets(line, sizeof line, f))
        {
            char* c = strchr(line, ';');
            if (c) *c = 0;
            char id[32];
            int key;
            if (sscanf(line, " active = %31s", id) == 1) snprintf(g_opPickSaved, sizeof g_opPickSaved, "%s", id);
            if (sscanf(line, " options_key = %d", &key) == 1 && key >= 0 && key < 256) { g_opKey = key; g_opKeyFile = 1; }
        }
        fclose(f);
    }
}
KB_FN void OpSave(void)
{
    if (!g_opPath[0]) return;
    int n = 0;
    for (int i = 0; i < kb_op_n; i++) if (fabs(OpNow(i) - g_opIni[i]) > 1e-6) n++;
    for (int k = 0; k < OpKeys(); k++) if (!OpKeySame(&s_keys[k], &g_opKeyIni[k])) n++;
    static int had = -1;
    if (had < 0) { FILE* t = fopen(g_opPath, "r"); had = t != NULL; if (t) fclose(t); }
    if (!n && !had) return;            /* nothing chosen, and no file to bring up to date */
    OpMakeDir(g_opPath);
    FILE* o = fopen(g_opPath, "w");
    if (!o) { Log("the options screen's choices could not be saved to %s", g_opPath); return; }
    fprintf(o, "; %s: the options screen's choices (read after the mod's %s). Delete this file to go back to it.\n", kb_op_title, kb_ini);
    for (int i = 0; i < kb_op_n; i++)
        if (fabs(OpNow(i) - g_opIni[i]) > 1e-6) fprintf(o, "%s = %g\n", kb_op_rows[i].name, OpNow(i));
    for (int k = 0; k < OpKeys(); k++)
        if (!OpKeySame(&s_keys[k], &g_opKeyIni[k])) { char t[40]; OpKeyText(&s_keys[k], t); fprintf(o, "%s = %s\n", kb_key_names[k], t); }
    fclose(o);
    had = 1;
    Log("options screen: %d choice(s) saved to %s", n, g_opPath);
}

/* ---- this kit's rows (called by the screen's owner, on the render thread) --------------------------------------- */
KB_VAR int g_opDrag = -1, g_opSel = -1;
KB_VAR int g_opEdit = -1;              /* the field being typed in */
KB_VAR char g_opText[16];

/* the n-th of "A|B|C" */
KB_FN void OpChoice(const char* choices, int n, char* out, int size)
{
    out[0] = 0;
    if (!choices) return;
    while (n > 0 && *choices) { if (*choices == '|') n--; choices++; }
    int k = 0;
    while (*choices && *choices != '|' && k < size - 1) out[k++] = *choices++;
    out[k] = 0;
}
KB_FN void OpValueText(int i, double v, char out[32])
{
    const OpRow* r = &kb_op_rows[i];
    if (r->kind == OP_CHOICE) { OpChoice(r->choices, (int)(v + 0.5), out, 32); return; }
    if (r->kind == OP_TOGGLE) snprintf(out, 32, "%s", v != 0 ? "ON" : "OFF");
    else if (r->kind == OP_FIELD) { snprintf(out, 32, "%.2f", v); char* e = out + strlen(out) - 1; while (*e == '0') *e-- = 0; if (*e == '.') *e = 0; }
    else if (r->step >= 1) snprintf(out, 32, "%.0f", v);
    else if (r->step >= 0.1f) snprintf(out, 32, "%.1f", v);
    else snprintf(out, 32, "%.2f", v);
}
KB_FN void OpEditCommit(void)
{
    if (g_opEdit >= 0 && g_opText[0]) { char* end; double v = strtod(g_opText, &end); if (end != g_opText) OpAsk(g_opEdit, v); }
    g_opEdit = -1;
}
KB_FN int OpIn(const HfInput* in, float x0, float y0, float x1, float y1) { return in->x >= x0 && in->x < x1 && in->y >= y0 && in->y < y1; }
KB_FN int OpHead(int i) { return i == 0 || kb_op_rows[i].adv != kb_op_rows[i - 1].adv || strcmp(kb_op_rows[i].group, kb_op_rows[i - 1].group); }
KB_VAR int g_opAdvOpen;                /* the Advanced section is open */
/* the first Advanced row (kb_op_n: none); the rows shown: all of them, or those before it while it is closed */
KB_FN int OpFirstAdv(void) { for (int i = 0; i < kb_op_n; i++) if (kb_op_rows[i].adv) return i; return kb_op_n; }
/* a skill's text with her numbers: {name} her setting's value, {name%} as a percentage */
KB_FN void OpFill(const char* text, char* out, size_t size)
{
    size_t n = 0;
    for (const char* p = text; *p && n + 1 < size;)
    {
        const char* e = *p == '{' ? strchr(p, '}') : NULL;
        if (!e || e - p > 40) { out[n++] = *p++; continue; }
        char name[48];
        size_t len = (size_t)(e - p - 1);
        memcpy(name, p + 1, len);
        name[len] = 0;
        int pct = len && name[len - 1] == '%';
        if (pct) name[--len] = 0;
        double v = 0;
        char num[32];
        if (!OptionGet(name, &v)) snprintf(num, sizeof num, "?");
        else if (pct) snprintf(num, sizeof num, "%g%%", floor(v * 1000 + 0.5) / 10);
        else snprintf(num, sizeof num, "%g", floor(v * 100 + 0.5) / 100);
        n += (size_t)snprintf(out + n, size - n, "%s", num);
        if (n >= size) n = size - 1;
        p = e + 1;
    }
    out[n] = 0;
}
/* text broken into lines at spaces to fit width; returns the height used (drawn when draw is set) */
KB_FN float OpWrap(const HfDraw* d, float x, float y, float width, const char* text, float size, HfColour colour, int draw, float clipTop, float clipBottom)
{
    char line[400];
    const float step = size * 1.35f;
    float h = 0;
    const char* p = text;
    while (*p)
    {
        size_t best = 0, n = 0;
        while (p[n] && p[n] != '\n' && n < sizeof line - 1)
        {
            memcpy(line, p, n + 1);
            line[n + 1] = 0;
            if (d->text_width(line, size, HF_FACE_BODY) > width && best) break;
            if (p[n] == ' ' || !p[n + 1]) best = n + 1;
            n++;
        }
        if (!best) best = n ? n : 1;
        if (p[n] == '\n' && n < sizeof line - 1 && (!p[n] || d->text_width(line, size, HF_FACE_BODY) <= width)) best = n;
        memcpy(line, p, best);
        line[best] = 0;
        if (draw && y + h + step > clipTop && y + h < clipBottom) d->text(x, y + h + step / 2, line, size, HF_FACE_BODY, HF_ALIGN_LEFT, colour);
        h += step;
        p += best;
        while (*p == ' ' || *p == '\n') p++;
    }
    return h;
}
/* a demo off screen: its decoder, pixels and picture freed (failed stays, so a missing file is not looked for again) */
KB_FN void OpDemoFree(const HfDraw* d, int i)
{
    OpDemo* m = &g_opDemo[i];
    if (m->gif) KbGifClose(m->gif);
    free(m->rgba);
    if (m->img && d && d->image_free) d->image_free(m->img);
    m->gif = NULL; m->rgba = NULL; m->img = NULL; m->wait = 0;
}
KB_FN void OpDemosFree(const HfDraw* d) { for (int i = 0; i < KB_OP_DEMOS; i++) OpDemoFree(d, i); }
/* a demo on screen: opened if need be, moved on by dt, drawn in r (fitted, its sides kept) */
KB_FN void OpDemoDraw(const HfDraw* d, int i, const char* file, HfRect r, float dt, uint32_t A)
{
    OpDemo* m = &g_opDemo[i];
    const int canUpdate = d->size >= offsetof(HfDraw, image_free) + sizeof d->image_free && d->image_update && d->image_free;
    if (!m->gif && !m->failed && canUpdate)
    {
        char path[MAX_PATH * 2];
        snprintf(path, sizeof path, "%s\\%s", hf->mod_folder(self), file);
        for (char* c = path; *c; c++) if (*c == '/') *c = '\\';
        m->gif = KbGifOpen(OpenUtf8(path, L"rb"));
        if (m->gif) m->rgba = (uint8_t*)malloc((size_t)m->gif->width * m->gif->height * 4);
        if (!m->gif || !m->rgba)
        {
            m->failed = 1;
            OpDemoFree(d, i);
            hf->log(self, "options: no skill demo at %s", path);
            return;
        }
        int ms = KbGifNext(m->gif, m->rgba);
        m->img = ms ? d->image_create(m->gif->width, m->gif->height, m->rgba) : NULL;
        if (!m->img) { m->failed = 1; OpDemoFree(d, i); return; }
        m->wait = ms / 1000.0f;
    }
    if (!m->img) return;
    m->wait -= dt;
    if (m->wait < -0.5f) m->wait = 0;   /* after a stall: on from here, not a burst of frames */
    if (m->wait <= 0)
    {
        int steps = 0, ms = 0;
        while (m->wait <= 0 && steps++ < 4) { ms = KbGifNext(m->gif, m->rgba); if (!ms) break; m->wait += ms / 1000.0f; }
        if (ms) d->image_update(m->img, m->rgba);
    }
    float w = r.x1 - r.x0, h = r.y1 - r.y0, gw = (float)m->gif->width, gh = (float)m->gif->height;
    float s = w / gw < h / gh ? w / gw : h / gh, cx = (r.x0 + r.x1) / 2, cy = (r.y0 + r.y1) / 2;
    HfRect fit = {cx - gw * s / 2, cy - gh * s / 2, cx + gw * s / 2, cy + gh * s / 2};
    d->image(m->img, &fit, NULL, HF_RGBA(255, 255, 255, A));
}
/* the SKILLS view: her portrait, her name and role, each skill with its key (and its demo) */
KB_FN void OpInfo(const HfDraw* d, const HfInput* in, const KbOpBox* box, float top, float bottom, float dt)
{
    const float x0 = box->x0, x1 = box->x1, a = box->alpha;
    const uint32_t A = (uint32_t)(a * 255);
    const HfColour yellow = HF_RGBA(255, 232, 0, A), white = HF_RGBA(240, 240, 240, A), grey = HF_RGBA(150, 154, 158, A),
                   accent = HF_RGBA((kb_op_accent >> 16) & 255, (kb_op_accent >> 8) & 255, kb_op_accent & 255, A);
    const float lx = x0 + 44, width = x1 - 44 - lx, pic = 200;
    const float demoW = width < 540 ? width : 540, demoH = demoW * 9 / 16;
    if (in->x < x1) g_opInfoScroll -= in->wheel * 46 * 2;
    /* the content's height first, for the scroll */
    float content = pic + 36;
    char text[600], head[96], key[40];
    for (int i = 0; i < kb_op_nskills; i++)
    {
        OpFill(kb_op_skills[i].text, text, sizeof text);
        content += 40 + OpWrap(d, lx, 0, width, text, 20, white, 0, 0, 0) + 18;
        if (kb_op_skills[i].demo && !(i < KB_OP_DEMOS && g_opDemo[i].failed)) content += demoH + 22;
    }
    float maxScroll = content - (bottom - top);
    if (maxScroll < 0) maxScroll = 0;
    if (g_opInfoScroll > maxScroll) g_opInfoScroll = maxScroll;
    if (g_opInfoScroll < 0) g_opInfoScroll = 0;
    d->clip_push(x0 + 2, top, x1 - 2, bottom);
    float y = top + 12 - g_opInfoScroll;
    /* her portrait (her icon when the kit has none) */
    const unsigned char* px = kb_op_portrait ? kb_op_portrait : NULL;
    int size = kb_op_portrait ? kb_op_portrait_size : 0;
    if (px && g_opPortraitOf != px) { g_opPortraitOf = px; g_opPortraitImg = d->image_create((uint32_t)size, (uint32_t)size, px); }
    if (g_opPortraitImg)
    {
        HfRect r = {lx, y, lx + pic, y + pic};
        d->image(g_opPortraitImg, &r, NULL, HF_RGBA(255, 255, 255, A));
    }
    d->rect(lx, y, lx + pic, y + pic, 0, accent, 2);
    d->text(lx + pic + 28, y + 40, kb_op_title, 40, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
    if (kb_op_role) OpWrap(d, lx + pic + 28, y + 70, width - pic - 28, kb_op_role, 20, grey, 1, top, bottom);
    y += pic + 36;
    for (int i = 0; i < kb_op_nskills; i++)
    {
        const KbOpSkill* k = &kb_op_skills[i];
        if (k->key >= 0 && k->key < OpKeys()) { Key shown = OpKeyShown(k->key); OpKeyText(&shown, key); snprintf(head, sizeof head, "[%s]  %s", key, k->name); }
        else snprintf(head, sizeof head, "PASSIVE  %s", k->name);
        if (y + 40 > top && y < bottom)
        {
            d->text(lx, y + 18, head, 24, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
            d->rect(lx, y + 36, x1 - 28, y + 38, HF_RGBA(255, 232, 0, (uint32_t)(60 * a)), 0, 0);
        }
        y += 40;
        OpFill(k->text, text, sizeof text);
        y += OpWrap(d, lx, y, width, text, 20, white, 1, top, bottom) + 18;
        if (k->demo && i < KB_OP_DEMOS && !g_opDemo[i].failed)
        {
            if (y + demoH > top && y < bottom)
            {
                d->rect(lx, y, lx + demoW, y + demoH, HF_RGBA(8, 9, 10, (uint32_t)(200 * a)), accent, 1);
                OpDemoDraw(d, i, k->demo, (HfRect){lx + 1, y + 1, lx + demoW - 1, y + demoH - 1}, dt, A);
            }
            else OpDemoFree(d, i);
            y += demoH + 22;
        }
    }
    d->clip_pop();
    if (maxScroll > 0)
    {
        float h = bottom - top, bar = h * h / content, by = top + (h - bar) * (g_opInfoScroll / maxScroll);
        d->rect(x1 - 12, top, x1 - 8, bottom, HF_RGBA(70, 74, 78, (uint32_t)(120 * a)), 0, 0);
        d->rect(x1 - 12, by, x1 - 8, by + bar, yellow, 0, 0);
    }
    d->rect(x0 + 2, bottom + 8, x1 - 2, bottom + 10, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    d->text(x0 + 28, bottom + 38, box->tip ? box->tip : "Her skills, with your numbers. SETTINGS goes back to them.", 19, HF_FACE_BODY, HF_ALIGN_LEFT, white);
    d->text(x0 + 28, box->y1 - 18, "Mouse wheel: scroll  |  Esc: close and save", 17, HF_FACE_BODY, HF_ALIGN_LEFT, grey);
}
KB_FN void OpBody(const HfDraw* d, const HfInput* in, float dt, const KbOpBox* box)
{
    const OpRow* rows = kb_op_rows;
    const int firstAdv = OpFirstAdv(), hasAdv = firstAdv < kb_op_n;
    const int N = g_opAdvOpen ? kb_op_n : firstAdv;   /* the rows shown */
    KbOpHub* hub = kb_ophub;
    if (hub && hub->opens != g_opOpens) { OpDemosFree(d); g_opOpens = hub->opens; g_opDrag = -1; g_opEdit = -1; g_opKeyEdit = -1; g_opT = 0; g_opKeyMsgUntil = 0; }
    g_opT += dt;
    float a = box->alpha;
    uint32_t A = (uint32_t)(a * 255);
    const HfColour yellow = HF_RGBA(255, 232, 0, A), white = HF_RGBA(240, 240, 240, A), grey = HF_RGBA(150, 154, 158, A), ink = HF_RGBA(14, 16, 18, A),
                   track = HF_RGBA(70, 74, 78, A), accent = HF_RGBA((kb_op_accent >> 16) & 255, (kb_op_accent >> 8) & 255, kb_op_accent & 255, A);
    int click = (in->pressed & HF_MOUSE_LEFT) != 0;
    const float x0 = box->x0, y0 = box->y0, x1 = box->x1, y1 = box->y1, W = x1 - x0;
    d->rect(x0, y0, x1, y1, HF_RGBA(14, 16, 18, (uint32_t)(238 * a)), yellow, 2);
    d->rect(x0, y0, x1, y0 + 64, yellow, 0, 0);
    d->rect(x0, y0, x0 + 10, y0 + 64, accent, 0, 0);
    d->text(x0 + 28, y0 + 32, kb_op_title, 34, HF_FACE_TITLE, HF_ALIGN_LEFT, ink);
    d->text(x1 - 28, y0 + 32, kb_op_version, 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, ink);
    const char* tip = box->tip;
    /* the SKILLS button, beside her name (a kit that sets kb_op_skills) */
    if (kb_op_nskills > 0 && kb_op_skills)
    {
        float tw = d->text_width(kb_op_title, 34, HF_FACE_TITLE), bx0 = x0 + 28 + tw + 28, bx1 = bx0 + 170, by0 = y0 + 14, by1 = y0 + 50;
        int over = OpIn(in, bx0, by0, bx1, by1);
        d->rect(bx0, by0, bx1, by1, ink, over ? white : ink, 2);
        d->text((bx0 + bx1) / 2, (by0 + by1) / 2, g_opInfo ? "SETTINGS" : "SKILLS", 22, HF_FACE_TITLE, HF_ALIGN_CENTRE, yellow);
        if (over && click) { g_opInfo = !g_opInfo; g_opInfoScroll = 0; click = 0; g_opEdit = -1; g_opKeyEdit = -1; if (!g_opInfo) OpDemosFree(d); }
        if (g_opInfo) { OpInfo(d, in, box, y0 + 74, y1 - 96, dt); return; }
    }

    /* the list: a group's heading, then its rows */
    const float top = y0 + 74, bottom = y1 - 96, rowH = 46, headH = 44, advH = 56;
    const float lx = x0 + 44, vx = x1 - 44, tx1 = vx - 156, tx0 = tx1 - (W > 1000 ? 420 : 300);
    float content = 0;
    for (int i = 0; i < N; i++) content += rowH + (OpHead(i) ? headH : 0);
    if (hasAdv) content += advH;
    const int nkeys = OpKeys();
    const float keysH = nkeys ? headH + nkeys * rowH : 0;
    content += keysH;
    const int capturing = g_opKeyEdit >= 0;
    if (capturing) OpKeyCapture(in);
    float maxScroll = content - (bottom - top);
    if (maxScroll < 0) maxScroll = 0;
    if (in->x < x1) g_opScroll -= in->wheel * rowH * 2;
    int keyMoved = 0;
    for (uint32_t k = 0; !capturing && k < in->key_count; k++)   /* a key being bound takes the keys */
    {
        uint32_t key = in->keys[k];
        if (g_opEdit >= 0)
        {
            /* typing a number: digits, one point, Backspace; Enter or Tab takes it */
            size_t n = strlen(g_opText);
            int digit = key >= '0' && key <= '9' ? (int)key - '0' : key >= VK_NUMPAD0 && key <= VK_NUMPAD9 ? (int)key - VK_NUMPAD0 : -1;
            if (digit >= 0 && n < 9) { g_opText[n] = (char)('0' + digit); g_opText[n + 1] = 0; }
            else if ((key == VK_OEM_PERIOD || key == VK_DECIMAL || key == VK_OEM_COMMA) && n < 9 && !strchr(g_opText, '.')) { g_opText[n] = '.'; g_opText[n + 1] = 0; }
            else if (key == VK_BACK && n) g_opText[n - 1] = 0;
            else if (key == VK_RETURN || key == VK_TAB) OpEditCommit();
            continue;
        }
        if (key == VK_DOWN) { g_opSel = g_opSel < N - 1 ? g_opSel + 1 : N - 1; keyMoved = 1; }
        if (key == VK_UP) { g_opSel = g_opSel > 0 ? g_opSel - 1 : 0; keyMoved = 1; }
        if (g_opSel >= N) g_opSel = N - 1;
        if ((key == VK_LEFT || key == VK_RIGHT) && g_opSel >= 0)
        {
            if (rows[g_opSel].kind == OP_TOGGLE) OpAsk(g_opSel, key == VK_RIGHT);
            else OpAsk(g_opSel, OpShown(g_opSel) + (key == VK_RIGHT ? 1 : -1) * rows[g_opSel].step);
        }
        if ((key == VK_RETURN || key == VK_SPACE) && g_opSel >= 0)
        {
            if (rows[g_opSel].kind == OP_TOGGLE) OpAsk(g_opSel, OpShown(g_opSel) == 0);
            else if (rows[g_opSel].kind == OP_CHOICE)
            {
                int c = (int)OpShown(g_opSel);
                for (int k = 0; k <= (int)rows[g_opSel].hi; k++)
                {
                    c = c >= rows[g_opSel].hi ? 0 : c + 1;
                    if (OpChoiceOn(&rows[g_opSel], c)) break;
                }
                OpAsk(g_opSel, c);
            }
            else if (rows[g_opSel].kind == OP_FIELD) { g_opEdit = g_opSel; g_opText[0] = 0; }
        }
        if ((key == VK_BACK || key == VK_DELETE) && g_opSel >= 0) OpAsk(g_opSel, g_opIni[g_opSel]);
        if (key == VK_NEXT) g_opScroll += (bottom - top) * 0.8f;
        if (key == VK_PRIOR) g_opScroll -= (bottom - top) * 0.8f;
    }
    if (!(in->down & HF_MOUSE_LEFT)) g_opDrag = -1;
    int inList = OpIn(in, x0, top, x1, bottom), hover = -1, clickedField = 0;
    /* a row chosen by the keys is scrolled into view */
    if (keyMoved && g_opSel >= 0)
    {
        float y = 0;
        y += keysH;
        for (int i = 0; i <= g_opSel; i++) { if (hasAdv && i == firstAdv) y += advH; if (OpHead(i)) y += headH; if (i < g_opSel) y += rowH; }
        if (y - headH < g_opScroll) g_opScroll = y - headH;
        if (y + rowH > g_opScroll + (bottom - top)) g_opScroll = y + rowH - (bottom - top);
    }
    if (g_opScroll > maxScroll) g_opScroll = maxScroll;
    if (g_opScroll < 0) g_opScroll = 0;

    d->clip_push(x0 + 2, top, x1 - 2, bottom);
    float y = top - g_opScroll;
    int overAdv = 0, overKey = -1, clickedKey = 0;
    /* her keys first: a row each, its key in a box; click the box, then press the key */
    if (nkeys)
    {
        if (y + headH > top && y < bottom)
        {
            d->text(lx - 16, y + headH * 0.58f, "Keys", 22, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
            d->rect(lx - 16, y + headH - 5, x1 - 28, y + headH - 3, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
        }
        y += headH;
        for (int k = 0; k < nkeys; k++, y += rowH)
        {
            if (y + rowH <= top || y >= bottom) continue;
            const float cy = y + rowH / 2, bx1 = vx, bx0 = vx - 238, by0 = cy - 17, by1 = cy + 17;
            int over = inList && g_opDrag < 0 && in->y >= y && in->y < y + rowH, overBox = over && OpIn(in, bx0, by0, bx1, by1), editing = g_opKeyEdit == k;
            if (over) overKey = k;
            if (over || editing) d->rect(x0 + 14, y + 2, x1 - 14, y + rowH - 2, HF_RGBA(255, 255, 255, (uint32_t)(22 * a)), 0, 0);
            Key shown = OpKeyShown(k);
            int changed = !OpKeySame(&shown, &g_opKeyIni[k]);
            d->text(lx, cy, kb_op_keys && kb_op_keys[k] ? kb_op_keys[k] : kb_key_names[k], 22, HF_FACE_BODY, HF_ALIGN_LEFT, white);
            d->rect(bx0, by0, bx1, by1, HF_RGBA(24, 26, 28, A), editing ? yellow : overBox ? white : grey, 2);
            if (editing) d->text((bx0 + bx1) / 2, cy, fmodf(g_opT, 1.0f) < 0.6f ? "PRESS A KEY" : "", 19, HF_FACE_TITLE, HF_ALIGN_CENTRE, yellow);
            else d->text((bx0 + bx1) / 2, cy, shown.label, 22, HF_FACE_TITLE, HF_ALIGN_CENTRE, changed ? yellow : white);
            if (overBox && click && !capturing)
            {
                OpEditCommit();
                g_opKeyEdit = k; g_opKeyHeld = 0;
                g_opKeyX1 = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0; g_opKeyX2 = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;
                g_opKeyMsgUntil = 0;
                clickedKey = 1;
            }
            if (over && (in->pressed & HF_MOUSE_RIGHT)) { if (editing) g_opKeyEdit = -1; OpKeyAsk(k, g_opKeyIni[k]); g_opKeyMsgUntil = 0; }
        }
    }
    else y += keysH;
    if (capturing && click && !clickedKey) g_opKeyEdit = -1;   /* a click elsewhere: no new key */
    for (int i = 0; i <= N; i++)
    {
        /* the Advanced section's bar: before its first row, open or closed */
        if (hasAdv && i == firstAdv)
        {
            if (y + advH > top && y < bottom)
            {
                overAdv = inList && g_opDrag < 0 && in->y >= y + 8 && in->y < y + advH - 4;
                d->rect(x0 + 14, y + 8, x1 - 14, y + advH - 4, HF_RGBA(255, 255, 255, (uint32_t)((overAdv ? 30 : 14) * a)), overAdv ? yellow : grey, 2);
                char bar[64];
                snprintf(bar, sizeof bar, "%s  ADVANCED  (%d)", g_opAdvOpen ? "-" : "+", kb_op_n - firstAdv);
                d->text(lx - 16, y + advH / 2 + 2, bar, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, overAdv ? yellow : white);
                d->text(x1 - 32, y + advH / 2 + 2, g_opAdvOpen ? "click to close" : "click to open", 17, HF_FACE_BODY, HF_ALIGN_RIGHT, grey);
                if (overAdv && click) { OpEditCommit(); g_opAdvOpen = !g_opAdvOpen; g_opSel = -1; }
            }
            y += advH;
        }
        if (i == N) break;
        const OpRow* r = &rows[i];
        if (OpHead(i))
        {
            if (y + headH > top && y < bottom)
            {
                d->text(lx - 16, y + headH * 0.58f, r->group, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, yellow);
                d->rect(lx - 16, y + headH - 5, x1 - 28, y + headH - 3, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
            }
            y += headH;
        }
        if (y + rowH > top && y < bottom)
        {
            int over = inList && g_opDrag < 0 && in->y >= y && in->y < y + rowH;
            if (over) { hover = i; if (in->pressed || !keyMoved) g_opSel = i; }
            int sel = i == g_opSel || i == g_opDrag || i == g_opEdit;
            if (sel) d->rect(x0 + 14, y + 2, x1 - 14, y + rowH - 2, HF_RGBA(255, 255, 255, (uint32_t)(22 * a)), 0, 0);
            double v = OpShown(i);
            int changed = fabs(v - g_opIni[i]) > 1e-6;
            float cy = y + rowH / 2;
            char text[32];
            OpValueText(i, v, text);
            d->text(lx, cy, r->label, 22, HF_FACE_BODY, HF_ALIGN_LEFT, white);
            if (r->when)
            {
                /* when a change takes effect, beside the label */
                float lw = d->text_width(r->label, 22, HF_FACE_BODY);
                d->text(lx + lw + 12, cy + 1, r->when == OP_RESTART ? "after restart" : "next mission", 16, HF_FACE_BODY, HF_ALIGN_LEFT, grey);
            }
            if (over && (in->pressed & HF_MOUSE_RIGHT)) { if (g_opEdit == i) g_opEdit = -1; OpAsk(i, g_opIni[i]); }
            if (r->kind == OP_TOGGLE)
            {
                /* a switch: a pill with its knob at the right when on */
                const float sw = 76, sh = 32, sx = vx - sw, sy = cy - sh / 2;
                int on = v != 0;
                d->rect(sx, sy, vx, sy + sh, on ? (sel ? yellow : accent) : track, on ? 0 : grey, 2);
                float kx = on ? vx - sh + 4 : sx + 4;
                d->rect(kx, sy + 4, kx + sh - 8, sy + sh - 4, on ? ink : white, 0, 0);
                d->text(sx - 16, cy, text, 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, changed ? yellow : white);
                if (over && click && in->x >= tx0) { OpEditCommit(); OpAsk(i, !on); }
            }
            else if (r->kind == OP_CHOICE)
            {
                /* one button a choice, the chosen one lit */
                float bx1 = vx;
                for (int c = (int)r->hi; c >= 0; c--)
                {
                    if (!OpChoiceOn(r, c)) continue;
                    char name[48];
                    OpChoice(r->choices, c, name, sizeof name);
                    float w = d->text_width(name, 19, HF_FACE_TITLE) + 28, bx0 = bx1 - w;
                    int on = (int)(v + 0.5) == c, overB = over && OpIn(in, bx0, cy - 17, bx1, cy + 17);
                    d->rect(bx0, cy - 17, bx1, cy + 17, on ? (sel ? yellow : accent) : HF_RGBA(40, 43, 46, A), overB && !on ? yellow : 0, 2);
                    d->text((bx0 + bx1) / 2, cy, name, 19, HF_FACE_TITLE, HF_ALIGN_CENTRE, on ? ink : white);
                    if (overB && click) { OpEditCommit(); OpAsk(i, c); }
                    bx1 = bx0 - 8;
                }
            }
            else if (r->kind == OP_FIELD)
            {
                /* a field to type in, with - and + (one step) either side */
                const float bw = 40, fw = 150, px0 = vx - bw, fx1 = px0 - 8, fx0 = fx1 - fw, mx1 = fx0 - 8, mx0 = mx1 - bw, by0 = cy - 17, by1 = cy + 17;
                int editing = g_opEdit == i, overM = over && OpIn(in, mx0, by0, mx1, by1), overP = over && OpIn(in, px0, by0, vx, by1),
                    overF = over && OpIn(in, fx0, by0, fx1, by1);
                d->rect(mx0, by0, mx1, by1, HF_RGBA(40, 43, 46, A), overM ? yellow : 0, 2);
                d->text((mx0 + mx1) / 2, cy, "-", 24, HF_FACE_TITLE, HF_ALIGN_CENTRE, white);
                d->rect(px0, by0, vx, by1, HF_RGBA(40, 43, 46, A), overP ? yellow : 0, 2);
                d->text((px0 + vx) / 2, cy, "+", 24, HF_FACE_TITLE, HF_ALIGN_CENTRE, white);
                d->rect(fx0, by0, fx1, by1, HF_RGBA(24, 26, 28, A), editing ? yellow : overF ? white : grey, 2);
                if (editing)
                {
                    d->text(fx1 - 14, cy, g_opText, 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, yellow);
                    if (fmodf(g_opT, 1.0f) < 0.5f) d->rect(fx1 - 11, cy - 11, fx1 - 9, cy + 11, yellow, 0, 0);
                }
                else d->text(fx1 - 14, cy, text, 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, changed ? yellow : white);
                if (click && (overM || overP)) { OpEditCommit(); OpAsk(i, OpShown(i) + (overP ? 1 : -1) * r->step); }
                if (click && overF) { if (g_opEdit != i) { OpEditCommit(); g_opEdit = i; g_opText[0] = 0; } clickedField = 1; }
            }
            else
            {
                /* the slider: its track, the part up to the value, a handle; a tick where the .ini's value is */
                float span = r->hi - r->lo, t = span > 0 ? (float)((v - r->lo) / span) : 0;
                float ti = span > 0 ? (float)((g_opIni[i] - r->lo) / span) : 0;
                t = t < 0 ? 0 : t > 1 ? 1 : t;
                d->rect(tx0, cy - 3, tx1, cy + 3, track, 0, 0);
                d->rect(tx0, cy - 3, tx0 + (tx1 - tx0) * t, cy + 3, sel ? yellow : accent, 0, 0);
                if (ti >= 0 && ti <= 1) d->rect(tx0 + (tx1 - tx0) * ti - 1, cy - 9, tx0 + (tx1 - tx0) * ti + 1, cy + 9, grey, 0, 0);
                d->circle(tx0 + (tx1 - tx0) * t, cy, sel ? 10 : 8, sel ? yellow : white, 0, 0);
                d->text(vx, cy, text, 22, HF_FACE_TITLE, HF_ALIGN_RIGHT, changed ? yellow : white);
                if (over && click && in->x >= tx0 - 16 && in->x <= tx1 + 16) { OpEditCommit(); g_opDrag = i; }
            }
        }
        if (g_opDrag == i)
        {
            float t = (in->x - tx0) / (tx1 - tx0);
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            OpAsk(i, r->lo + (r->hi - r->lo) * t);
        }
        y += rowH;
    }
    d->clip_pop();
    if (click && !clickedField) OpEditCommit();                            /* a click anywhere else takes what was typed */
    /* a scroll bar when the list is longer than its box */
    if (maxScroll > 0)
    {
        float h = bottom - top, bar = h * h / content, by = top + (h - bar) * (g_opScroll / maxScroll);
        d->rect(x1 - 12, top, x1 - 8, bottom, HF_RGBA(70, 74, 78, (uint32_t)(120 * a)), 0, 0);
        d->rect(x1 - 12, by, x1 - 8, by + bar, yellow, 0, 0);
    }
    /* the footer: what the thing under the mouse (or the row chosen by the keys) does, and the screen's own keys */
    int tipRow = hover >= 0 ? hover : g_opDrag >= 0 ? g_opDrag : g_opEdit >= 0 ? g_opEdit : g_opSel;
    if (tipRow >= N) tipRow = -1;
    if (!tip && tipRow >= 0) tip = rows[tipRow].tip;
    if (overKey >= 0 && !box->tip)
        tip = "Click the box, then press the key. Picking another of her skills' keys swaps the two. Right click: back to the .ini's key.";
    if (g_opKeyEdit >= 0 && !box->tip)
        tip = "Press the key for it: a letter, digit, F1-F24 or Mouse3/4/5, with Shift, Ctrl or Alt held for a combo. Backspace or a click elsewhere: no change.";
    if (g_opKeyMsg[0] && g_opT < g_opKeyMsgUntil) tip = g_opKeyMsg;
    if (!tip && overAdv)
        tip = g_opAdvOpen ? "The rest of her settings from the .ini. Saved the same way; right click puts one back."
                          : "The rest of her settings from the .ini: finer numbers for her skills and her Sinveiler. Leave them be unless you want to tune her.";
    d->rect(x0 + 2, bottom + 8, x1 - 2, bottom + 10, HF_RGBA(255, 232, 0, (uint32_t)(70 * a)), 0, 0);
    if (tip)
    {
        /* up to two lines, broken at a space */
        char one[200], two[200];
        snprintf(one, sizeof one, "%s", tip);
        two[0] = 0;
        if (d->text_width(one, 19, HF_FACE_BODY) > W - 56)
            for (char* sp = one + strlen(one); sp > one; sp--)
                if (*sp == ' ') { *sp = 0; if (d->text_width(one, 19, HF_FACE_BODY) <= W - 56) { snprintf(two, sizeof two, "%s", tip + (sp - one) + 1); break; } *sp = ' '; }
        d->clip_push(x0 + 28, bottom + 12, x1 - 28, bottom + 66);
        d->text(x0 + 28, bottom + (two[0] ? 28 : 38), one, 19, HF_FACE_BODY, HF_ALIGN_LEFT, white);
        if (two[0]) d->text(x0 + 28, bottom + 52, two, 19, HF_FACE_BODY, HF_ALIGN_LEFT, white);
        d->clip_pop();
    }
    if (!box->tip && tipRow >= 0 && rows[tipRow].kind == OP_FIELD)
    {
        char range[80], lo[32], hi[32];
        OpValueText(tipRow, g_opLo[tipRow], lo); OpValueText(tipRow, g_opHi[tipRow], hi);
        snprintf(range, sizeof range, "%s to %s", lo, hi);
        d->text(x1 - 28, y1 - 18, range, 17, HF_FACE_BODY, HF_ALIGN_RIGHT, grey);
    }
    char keys[200];
    snprintf(keys, sizeof keys, W > 1000 ? "Click a field to type, Enter takes it  |  Right click or Backspace: back to %s's value  |  Esc: close and save"
                                         : "Right click or Backspace: %s's value  |  Esc: close and save", kb_ini);
    d->text(x0 + 28, y1 - 18, keys, 17, HF_FACE_BODY, HF_ALIGN_LEFT, grey);
}

/* ---- the screen (its owner only) -------------------------------------------------------------------------------- */
KB_VAR float g_opOpenT, g_opKitsT = 1;
KB_VAR char g_opView[32];              /* the kit whose rows are shown */
KB_VAR HfImage* g_opImage[KB_SHOWN_MAX];
KB_VAR const unsigned char* g_opImageOf[KB_SHOWN_MAX];
KB_FN int OpScreenDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    g_opOpenT += dt;
    float a = g_opOpenT < 0.12f ? g_opOpenT / 0.12f : 1;                  /* a short fade in */
    uint32_t A = (uint32_t)(a * 255);
    const HfColour yellow = HF_RGBA(255, 232, 0, A), white = HF_RGBA(240, 240, 240, A), grey = HF_RGBA(150, 154, 158, A), ink = HF_RGBA(14, 16, 18, A),
                   red = HF_RGBA(200, 60, 50, A);
    int click = (in->pressed & HF_MOUSE_LEFT) != 0;
    d->backdrop(0.55f * a, 0.35f * a, 10);
    g_opKitsT += dt;
    if (g_opKitsT > 0.5f) { g_opKitsT = 0; OpKitsRead(); }
    int wanted = atomic_load(&g_opPickWant);
    int picked = wanted >= 0 && wanted < g_opKits.n ? wanted : g_opKits.active;
    /* whose rows: the one clicked, else the picked kit, else this one's own */
    int view = -1;
    for (int k = 0; k < g_opKits.nkit; k++) if (g_opView[0] && !strncmp(g_opKits.kit[k].id, g_opView, 31)) view = k;
    if (view < 0 && picked < g_opKits.n && g_opKits.hub[picked] >= 0) view = g_opKits.hub[picked];
    if (view < 0) for (int k = 0; k < g_opKits.nkit; k++) if (!strncmp(g_opKits.kit[k].id, kb_op_id, 31)) view = k;
    if (view >= 0) snprintf(g_opView, sizeof g_opView, "%s", g_opKits.kit[view].id);

    /* the frame: the rows at the left, the characters in a column at the right */
    const float gap = 14, colW = g_opKits.n >= 2 ? 330 : 0, y0 = 70, y1 = 1010;
    float bodyW = d->width - 80 - (colW ? colW + gap : 0);
    if (bodyW > 1180) bodyW = 1180;
    const float total = bodyW + (colW ? colW + gap : 0), x0 = (d->width - total) / 2, bx1 = x0 + bodyW, cx0 = bx1 + gap, cx1 = cx0 + colW;
    const char* tip = NULL;
    int overTile = -1;
    if (colW > 0)
    {
        d->rect(cx0, y0, cx1, y1, HF_RGBA(14, 16, 18, (uint32_t)(238 * a)), yellow, 2);
        d->rect(cx0, y0, cx1, y0 + 64, yellow, 0, 0);
        d->text(cx0 + 22, y0 + 32, "CHARACTER", 28, HF_FACE_TITLE, HF_ALIGN_LEFT, ink);
        const float top = y0 + 74, bottom = y1 - 44;
        /* tiles of 64 to 78 px: more characters than fit scroll with the mouse wheel over the column (they shrank to
         * fit before, tiny with many kits: Yui) */
        float th = (bottom - top) / g_opKits.n;
        if (th > 78) th = 78;
        if (th < 64) th = 64;
        float maxKitScroll = th * g_opKits.n - (bottom - top);
        if (maxKitScroll < 0) maxKitScroll = 0;
        if (in->x >= cx0 && in->x < cx1) g_opKitScroll -= in->wheel * th;
        if (g_opKitScroll > maxKitScroll) g_opKitScroll = maxKitScroll;
        if (g_opKitScroll < 0) g_opKitScroll = 0;
        if (maxKitScroll > 0)
        {
            float h = bottom - top, bar = h * h / (th * g_opKits.n), by = top + (h - bar) * (g_opKitScroll / maxKitScroll);
            d->rect(cx1 - 7, by, cx1 - 3, by + bar, HF_RGBA(255, 255, 255, (uint32_t)(70 * a)), 0, 0);
        }
        const int images = d->size >= offsetof(HfDraw, image) + sizeof d->image;
        for (int i = 0; i < g_opKits.n; i++)
        {
            float ty = top + th * i - g_opKitScroll, isz = th - 12, ix = cx0 + 14, iy = ty + 6;
            if (ty < top - 0.5f || ty + th > bottom + 0.5f) continue;   /* only whole tiles: the column has no clip */
            int k = g_opKits.hub[i], off = !strcmp(g_opKits.id[i], KB_OP_OFF_ID), on = i == picked, shown = k >= 0 && k == view;
            int over = OpIn(in, cx0 + 2, ty, cx1 - 2, ty + th);
            if (over) overTile = i;
            if (on) d->rect(cx0 + 6, ty + 2, cx1 - 6, ty + th - 2, off ? HF_RGBA(200, 60, 50, (uint32_t)(70 * a)) : HF_RGBA(255, 232, 0, (uint32_t)(48 * a)), off ? red : yellow, 2);
            else if (over || shown) d->rect(cx0 + 6, ty + 2, cx1 - 6, ty + th - 2, HF_RGBA(255, 255, 255, (uint32_t)((over ? 26 : 14) * a)), 0, 0);
            /* its mod icon; a kit without the screen (or an older HellForge): its initial */
            HfImage* img = NULL;
            if (images && k >= 0 && g_opKits.kit[k].icon)
            {
                if (g_opImageOf[k] != g_opKits.kit[k].icon) { g_opImageOf[k] = g_opKits.kit[k].icon; g_opImage[k] = d->image_create(KB_OP_ICON, KB_OP_ICON, g_opKits.kit[k].icon); }
                img = g_opImage[k];
            }
            d->rect(ix, iy, ix + isz, iy + isz, HF_RGBA(30, 33, 36, A), on ? (off ? red : yellow) : HF_RGBA(90, 94, 98, A), 2);
            if (img) { HfRect box = {ix + 2, iy + 2, ix + isz - 2, iy + isz - 2}; d->image(img, &box, NULL, HF_RGBA(255, 255, 255, A)); }
            else if (off)
            {
                d->circle(ix + isz / 2, iy + isz / 2, isz * 0.3f, 0, on ? red : grey, 4);
                HfPoint bar[2] = {{ix + isz * 0.29f, iy + isz * 0.71f}, {ix + isz * 0.71f, iy + isz * 0.29f}};
                d->lines(bar, 2, on ? red : grey, 4, 0);
            }
            else { char one[2] = {g_opKits.name[i][0], 0}; d->text(ix + isz / 2, iy + isz / 2, one, isz * 0.5f, HF_FACE_TITLE, HF_ALIGN_CENTRE, grey); }
            float nx = ix + isz + 14, mid = ty + th / 2;
            d->text(nx, on ? mid - 10 : mid, g_opKits.name[i], 23, HF_FACE_TITLE, HF_ALIGN_LEFT, on ? (off ? white : yellow) : white);
            if (on) d->text(nx, mid + 14, off ? "NO KIT ACTS" : i == g_opKits.active && wanted < 0 ? "ACTIVE" : "ACTIVE NEXT MISSION", 15, HF_FACE_BODY, HF_ALIGN_LEFT, grey);
            if (over)
                tip = off ? "Off: no character kit acts, a plain Helldiver. From the next mission start."
                    : k < 0 ? "Only the picked kit acts (keys, body, skills, HUD), from the next mission start. This kit's build has no rows here: its numbers are on the MODS tab."
                            : "Only the picked kit acts (keys, body, skills, HUD), from the next mission start. Its numbers are shown at the left.";
            if (over && click)
            {
                if (i != picked) atomic_store(&g_opPickWant, i);
                if (k >= 0) { view = k; snprintf(g_opView, sizeof g_opView, "%s", g_opKits.kit[k].id); }
            }
        }
        d->text((cx0 + cx1) / 2, y1 - 22, "A pick starts at the next mission", 16, HF_FACE_BODY, HF_ALIGN_CENTRE, grey);
    }
    (void)overTile;
    if (view >= 0 && g_opKits.kit[view].body)
    {
        KbOpBox box = {x0, y0, bx1, y1, a, tip};
        g_opKits.kit[view].body(d, in, dt, &box);
    }
    return 1;
}
KB_FN void OpScreenOpened(void* user, int open)
{
    KbOpHub* h = kb_ophub;
    if (open) { g_opOpenT = 0; g_opKitsT = 1; g_opView[0] = 0; if (h) InterlockedIncrement(&h->opens); }
    else if (h) InterlockedIncrement(&h->closes);
}

/* the game thread: what the screen asked for is set, and saved once it has closed */
KB_FN void KbOptionsTick(void)
{
    KbOpHub* h = kb_ophub;
    if (!g_opOn || !h) return;
    LONG closes = h->closes;
    int closed = closes != g_opCloses;
    if (closed) { g_opCloses = closes; OpEditCommit(); }
    for (int i = 0; i < kb_op_n; i++)
        if (atomic_load(&g_opDirty[i])) { OptionSet(kb_op_rows[i].name, atomic_load(&g_opWant[i])); atomic_store(&g_opDirty[i], 0); }
    for (int k = 0; k < OpKeys(); k++)
        if (atomic_load(&g_opKeyDirty[k]))
        {
            Key was = s_keys[k];
            s_keys[k] = g_opKeyWant[k];
            s_badKey &= ~(1 << k);
            atomic_store(&g_opKeyDirty[k], 0);
            if (!OpKeySame(&was, &s_keys[k])) Log("key %s: %s -> %s (options)", kb_key_names[k], was.label, s_keys[k].label);
        }
    if (closed) OpSave();
    if (!g_opOwner) return;
    int want = atomic_exchange(&g_opPickWant, -1);
    if (want >= 0 && want < g_opKits.n)
    {
        char id[32];
        snprintf(id, sizeof id, "%s", g_opKits.id[want]);
        if (RosterPick(id)) { OpKitsSave(id); g_opPickSaved[0] = 0; }
    }
    /* once a second: the Off kept last, and kits.ini's pick set as soon as its kit is there */
    g_opClock += 1.0 / 60;             /* a rough clock is enough here */
    if (g_opClock - g_opPickAt < 1) return;
    g_opPickAt = g_opClock;
    static int looks;
    if (looks < 20) { looks++; ListOldKits(); }   /* (every mod is loaded by the first look; the rest are for a late one) */
    RosterOffLast();
    if (g_opPickSaved[0] && g_opClock < g_opPickUntil && RosterPick(g_opPickSaved)) g_opPickSaved[0] = 0;
}

/* at init, after the settings: this kit's rows join the hub, and the screen is added by the first kit that may */
KB_FN void KbOptionsStart_(const HfApi* api, HfMod* mod, const char* id, const char* name, const char* version, const OpRow* rows, int nrows,
                          const unsigned char* icon, int iconSize, unsigned accent, int key)
{
    /* the kit's rows, and the HUD's own after its main ones (before the Advanced section) */
    static OpRow all[KB_OP_MAX];
    int n = 0, put = 0;
    if (nrows > KB_OP_MAX - 1) nrows = KB_OP_MAX - 1;
    for (int i = 0; i <= nrows; i++)
    {
        if (!put && (i == nrows || rows[i].adv))
        {
            all[n++] = (OpRow){"hud_cooldowns", "HUD", "Always Show Cooldowns", OP_TOGGLE, 0, 1, 1,
                               "Her skills on cooldown stay on screen while the stratagem list is closed.", NULL, 0, OP_LIVE};
            put = 1;
        }
        if (i < nrows) all[n++] = rows[i];
    }
    kb_op_rows = all;
    kb_op_n = n;
    kb_op_id = id;
    kb_op_accent = accent;
    snprintf(kb_op_title, sizeof kb_op_title, "%s", name);
    for (char* c = kb_op_title; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    snprintf(kb_op_version, sizeof kb_op_version, "OPTIONS  %s", version);
    if (key >= 0) g_opKey = key;
    OpLoad();
    if (api->version < 17 || api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show)
    {
        api->log(mod, "options screen: this HellForge has no screens over the game (SDK 17); the numbers stay on the MODS tab (Mod Options Menu)");
        return;
    }
    KbOpHub* h = OpHub();
    if (!h || !Roster() || !RosterLock()) { api->log(mod, "options screen: its shared block is unavailable; the numbers stay on the MODS tab"); return; }
    if (h->magic != KB_OPHUB_MAGIC) { memset(h, 0, sizeof *h); h->magic = KB_OPHUB_MAGIC; h->version = 1; }
    int at = -1, own = 0;
    for (uint32_t i = 0; i < h->count; i++) if (!strncmp(h->kit[i].id, id, 31)) at = (int)i;
    if (at < 0 && h->count < KB_ROSTER_MAX) at = (int)h->count++;
    if (at >= 0)
    {
        snprintf(h->kit[at].id, 32, "%s", id);
        h->kit[at].icon = iconSize == KB_OP_ICON ? icon : NULL;
        h->kit[at].body = OpBody;
    }
    KbListKit* mine = ListAdd(id, name);
    if (mine)
    {
        void (*body)(const HfDraw*, const HfInput*, float, const KbOpBox*) = OpBody;
        mine->icon = iconSize == KB_OP_ICON ? icon : NULL;
        memcpy(&mine->body, &body, sizeof mine->body);
    }
    g_opCloses = h->closes;
    int had = h->screen != 0;
    /* the big list counts when its reader has the screen, or when this kit is about to add it */
    if (at < 0 && mine && (!had || kb_list->shown)) at = 0;
    RosterUnlock();
    if (at < 0) { api->log(mod, "options screen: no room left on it; the numbers stay on the MODS tab"); return; }
    if (!had && g_opKey > 0)
    {
        HfScreen screen = {sizeof screen, "Character kits' options", (uint32_t)g_opKey, HF_SCREEN_MODAL, NULL, OpScreenDraw, OpScreenOpened, NULL};
        g_opScreen = api->add_screen(mod, &screen);
        if (g_opScreen && RosterLock()) { own = !h->screen; h->screen = 1; if (own && kb_list) kb_list->shown = 1; RosterUnlock(); }
        if (own) { g_opOwner = 1; RosterAddOff(); }
        else if (!g_opScreen) api->log(mod, "options screen: HellForge refused this kit's (modloader.log says why; the manifest needs \"sdk\": 17); another kit may add it");
    }
    g_opOn = 1;
    if (g_opOwner)
        api->log(mod, "options screen: key %d opens it (120 is F9; options_key in HellForgeMods\\kits.ini), for every character kit, with the picker and an Off%s%s",
                 g_opKey, g_opPickSaved[0] ? "; picked last time: " : "", g_opPickSaved);
    else api->log(mod, "options screen: %s", had ? "joined (another kit's key opens it)" : g_opKey > 0 ? "its rows wait for a kit that may add the screen" : "no key (options_key 0)");
}
#endif /* HF_SCREEN_MODAL */
#endif
