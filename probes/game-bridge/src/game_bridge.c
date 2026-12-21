/* Game Bridge (yui.game-bridge): a test tool, no gameplay purpose. Commands from a file, answers to a file.
 *
 * Why: testing a mod took a person in the game for every look at it. With this, the tester's assistant writes a
 * command, the mod does it on the game thread and writes what came of it; a screenshot is a file it can open.
 *
 * Files, in %LOCALAPPDATA%\HellForgeMods\bridge (HellForge's userdata\environment\Local\...):
 *   cmd.txt     lines "<number> <command> [arguments]"; a line is done once, numbers rising (kept across restarts)
 *   out.txt     one line per command done: "<number>\t<ok|error>\t<text>"
 *   alive.txt   rewritten every 2 s: the version, the time, in a mission or not, the last number done
 *   shots\      screenshots, <number>-<name>.jpg
 * Commands: ping; where; key <name> [ms]; focus; shot [name] [width]; pose <unit hex> <joint>; kids <unit hex>;
 * note <text>. Only these: the file cannot make the game do anything else. Never shipped with a release. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.1.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_offhand.h"

static char g_dir[MAX_PATH];
static unsigned long long g_done;   /* the last command number done */
static int g_inMission;
static volatile LONG g_me;          /* the local player's entity */
static double g_clock;

/* ---- Windows, found at run time (a source mod links nothing but the C runtime) ------------------------------- */
typedef struct { uint32_t type; uint32_t pad; union { struct { uint16_t vk, scan; uint32_t flags, time; uintptr_t extra; } ki; struct { int32_t dx, dy; uint32_t data, flags, time; uintptr_t extra; } mi; } u; } BridgeInput;
static UINT (WINAPI* u_SendInput)(UINT, BridgeInput*, int);
static UINT (WINAPI* u_MapVirtualKeyA)(UINT, UINT);
static BOOL (WINAPI* u_EnumWindows)(WNDENUMPROC, LPARAM);
static DWORD (WINAPI* u_GetWindowThreadProcessId)(HWND, DWORD*);
static BOOL (WINAPI* u_IsWindowVisible)(HWND);
static BOOL (WINAPI* u_GetClientRect)(HWND, RECT*);
static HDC (WINAPI* u_GetDC)(HWND);
static int (WINAPI* u_ReleaseDC)(HWND, HDC);
static BOOL (WINAPI* u_ClientToScreen)(HWND, POINT*);
static BOOL (WINAPI* u_PrintWindow)(HWND, HDC, UINT);
static BOOL (WINAPI* u_AttachThreadInput)(DWORD, DWORD, BOOL);
static BOOL (WINAPI* u_BringWindowToTop)(HWND);
static BOOL (WINAPI* u_SetForegroundWindow)(HWND);
static HWND (WINAPI* u_GetForegroundWindow)(void);
static HDC (WINAPI* g_CreateCompatibleDC)(HDC);
static HBITMAP (WINAPI* g_CreateCompatibleBitmap)(HDC, int, int);
static HGDIOBJ (WINAPI* g_SelectObject)(HDC, HGDIOBJ);
static BOOL (WINAPI* g_DeleteObject)(HGDIOBJ);
static BOOL (WINAPI* g_DeleteDC)(HDC);
static BOOL (WINAPI* g_BitBlt)(HDC, int, int, int, int, HDC, int, int, DWORD);
static BOOL (WINAPI* g_StretchBlt)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
static int (WINAPI* g_SetStretchBltMode)(HDC, int);
static int (WINAPI* p_Startup)(uintptr_t*, const void*, void*);
static int (WINAPI* p_FromHBITMAP)(HBITMAP, void*, void**);
static int (WINAPI* p_Save)(void*, const WCHAR*, const GUID*, const void*);
static int (WINAPI* p_Dispose)(void*);
static uintptr_t g_gdiplus;
static int g_winOk, g_shotOk;

static void* Proc(HMODULE m, const char* name) { return m ? (void*)GetProcAddress(m, name) : NULL; }
static void WindowsInstall(void)
{
    HMODULE u = LoadLibraryA("user32.dll"), g = LoadLibraryA("gdi32.dll"), p = LoadLibraryA("gdiplus.dll");
    u_SendInput = Proc(u, "SendInput");
    u_MapVirtualKeyA = Proc(u, "MapVirtualKeyA");
    u_EnumWindows = Proc(u, "EnumWindows");
    u_GetWindowThreadProcessId = Proc(u, "GetWindowThreadProcessId");
    u_IsWindowVisible = Proc(u, "IsWindowVisible");
    u_GetClientRect = Proc(u, "GetClientRect");
    u_GetDC = Proc(u, "GetDC");
    u_ReleaseDC = Proc(u, "ReleaseDC");
    u_ClientToScreen = Proc(u, "ClientToScreen");
    u_PrintWindow = Proc(u, "PrintWindow");
    u_AttachThreadInput = Proc(u, "AttachThreadInput");
    u_BringWindowToTop = Proc(u, "BringWindowToTop");
    u_SetForegroundWindow = Proc(u, "SetForegroundWindow");
    u_GetForegroundWindow = Proc(u, "GetForegroundWindow");
    g_CreateCompatibleDC = Proc(g, "CreateCompatibleDC");
    g_CreateCompatibleBitmap = Proc(g, "CreateCompatibleBitmap");
    g_SelectObject = Proc(g, "SelectObject");
    g_DeleteObject = Proc(g, "DeleteObject");
    g_DeleteDC = Proc(g, "DeleteDC");
    g_BitBlt = Proc(g, "BitBlt");
    g_StretchBlt = Proc(g, "StretchBlt");
    g_SetStretchBltMode = Proc(g, "SetStretchBltMode");
    p_Startup = Proc(p, "GdiplusStartup");
    p_FromHBITMAP = Proc(p, "GdipCreateBitmapFromHBITMAP");
    p_Save = Proc(p, "GdipSaveImageToFile");
    p_Dispose = Proc(p, "GdipDisposeImage");
    g_winOk = u_SendInput && u_MapVirtualKeyA && u_EnumWindows && u_GetWindowThreadProcessId && u_IsWindowVisible && u_GetClientRect && u_SetForegroundWindow &&
              u_GetForegroundWindow;
    g_shotOk = g_winOk && u_GetDC && u_ReleaseDC && u_ClientToScreen && g_CreateCompatibleDC && g_CreateCompatibleBitmap && g_SelectObject && g_DeleteObject &&
               g_DeleteDC && g_BitBlt && g_StretchBlt && g_SetStretchBltMode && p_Startup && p_FromHBITMAP && p_Save && p_Dispose;
    if (g_shotOk)
    {
        struct { uint32_t version; void* debug; int32_t noThread, noCodecs; } in = {1, NULL, 0, 0};
        g_shotOk = p_Startup(&g_gdiplus, &in, NULL) == 0;
    }
    Log("Windows calls: keys %s, screenshots %s", g_winOk ? "ready" : "not found", g_shotOk ? "ready" : "not found");
}

/* the game's window: this process's largest visible one */
static HWND g_window;
static long g_windowArea;
static BOOL CALLBACK WindowSeen(HWND w, LPARAM unused)
{
    DWORD pid = 0;
    RECT r;
    u_GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !u_IsWindowVisible(w) || !u_GetClientRect(w, &r)) return TRUE;
    long area = (r.right - r.left) * (r.bottom - r.top);
    if (area > g_windowArea) { g_windowArea = area; g_window = w; }
    return TRUE;
}
static HWND GameWindow(void)
{
    g_window = NULL;
    g_windowArea = 0;
    if (g_winOk) u_EnumWindows(WindowSeen, 0);
    return g_window;
}

/* ---- answers ---------------------------------------------------------------------------------------------------- */
static void Answer(unsigned long long n, int ok, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
static void Answer(unsigned long long n, int ok, const char* fmt, ...)
{
    char text[900], path[MAX_PATH + 16];
    va_list a;
    va_start(a, fmt);
    vsnprintf(text, sizeof text, fmt, a);
    va_end(a);
    for (char* c = text; *c; c++) if (*c == '\n' || *c == '\r' || *c == '\t') *c = ' ';
    snprintf(path, sizeof path, "%s\\out.txt", g_dir);
    FILE* f = fopen(path, "ab");
    if (f) { fprintf(f, "%llu\t%s\t%s\n", n, ok ? "ok" : "error", text); fclose(f); }
    Log("command %llu: %s: %s", n, ok ? "ok" : "error", text);
}

/* ---- keys ------------------------------------------------------------------------------------------------------- */
static struct { int vk, mouse; double upAt; } g_held[8];
static int KeyOf(const char* name, int* mouse)
{
    static const struct { const char* name; int vk, mouse; } k[] = {
        {"SPACE", VK_SPACE, 0}, {"TAB", VK_TAB, 0}, {"ESC", VK_ESCAPE, 0}, {"ENTER", VK_RETURN, 0}, {"SHIFT", VK_LSHIFT, 0}, {"CTRL", VK_LCONTROL, 0},
        {"ALT", VK_LMENU, 0}, {"UP", VK_UP, 0}, {"DOWN", VK_DOWN, 0}, {"LEFT", VK_LEFT, 0}, {"RIGHT", VK_RIGHT, 0}, {"END", VK_END, 0},
        {"LMB", VK_LBUTTON, 1}, {"RMB", VK_RBUTTON, 2}, {"MMB", VK_MBUTTON, 3},
    };
    *mouse = 0;
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) if (!_stricmp(name, k[i].name)) { *mouse = k[i].mouse; return k[i].vk; }
    if (strlen(name) == 1 && ((name[0] >= 'A' && name[0] <= 'Z') || (name[0] >= '0' && name[0] <= '9'))) return name[0];
    if (strlen(name) == 1 && name[0] >= 'a' && name[0] <= 'z') return name[0] - 32;
    int f = 0;
    if ((name[0] == 'F' || name[0] == 'f') && sscanf(name + 1, "%d", &f) == 1 && f >= 1 && f <= 12) return VK_F1 + f - 1;
    return 0;
}
static void KeySend(int vk, int mouse, int down)
{
    BridgeInput in;
    memset(&in, 0, sizeof in);
    if (mouse)
    {
        static const uint32_t flag[4][2] = {{0, 0}, {0x0004, 0x0002}, {0x0010, 0x0008}, {0x0040, 0x0020}};   /* up, down: left, right, middle */
        in.type = 0;
        in.u.mi.flags = flag[mouse][down ? 1 : 0];
    }
    else
    {
        in.type = 1;
        in.u.ki.vk = (uint16_t)vk;
        in.u.ki.scan = (uint16_t)u_MapVirtualKeyA((UINT)vk, 0);
        in.u.ki.flags = down ? 0 : 2;
    }
    u_SendInput(1, &in, sizeof in);
}
static void KeysFrame(void)
{
    for (int i = 0; i < 8; i++)
        if (g_held[i].vk && g_clock >= g_held[i].upAt) { KeySend(g_held[i].vk, g_held[i].mouse, 0); g_held[i].vk = 0; }
}

/* ---- a screenshot of the game's window, as a JPEG ------------------------------------------------------------------
 * Taken on a thread of its own: asking the window for its picture (PrintWindow) from the game thread froze the game,
 * since Windows waits for the window and the window waits for that thread. From another thread the game answers on
 * its next frame, and the picture is the window's own even when another window covers it. When that fails, the
 * screen is copied where the window is. */
static int Shot(HWND win, const char* file, int width, int* w, int* h, const char** how)
{
    static const GUID jpeg = {0x557CF401, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}};
    static const GUID quality = {0x1D5BE4B5, 0xFA4A, 0x452D, {0x9C, 0xDD, 0x5D, 0xB3, 0x51, 0x05, 0xE7, 0xEB}};
    RECT r;
    POINT at = {0, 0};
    if (!win || !u_GetClientRect(win, &r) || r.right <= 0 || r.bottom <= 0 || !u_ClientToScreen(win, &at)) { *how = "the game's window was not found"; return 0; }
    int sw = r.right, sh = r.bottom, dw = sw > width ? width : sw, dh = (int)((double)sh * dw / sw);
    HDC wdc = u_GetDC(NULL), full = g_CreateCompatibleDC(wdc), small = g_CreateCompatibleDC(wdc);
    HBITMAP fb = g_CreateCompatibleBitmap(wdc, sw, sh), sb = g_CreateCompatibleBitmap(wdc, dw, dh);
    HGDIOBJ of = g_SelectObject(full, fb), os = g_SelectObject(small, sb);
    int ok = 0;
    /* 1: the client area only; 2: what the graphics card drew (a plain copy of a game's window is black) */
    if (u_PrintWindow && u_PrintWindow(win, full, 1 | 2)) *how = "the window's own picture";
    else
    {
        *how = u_GetForegroundWindow() == win ? "a copy of the screen where the game is" : "a copy of the screen where the game is, but it was NOT in front: another window may cover it";
        g_BitBlt(full, 0, 0, sw, sh, wdc, at.x, at.y, 0x00CC0020);
    }
    g_SetStretchBltMode(small, 4);
    g_StretchBlt(small, 0, 0, dw, dh, full, 0, 0, sw, sh, 0x00CC0020);
    g_SelectObject(small, os);
    void* image = NULL;
    if (p_FromHBITMAP(sb, NULL, &image) == 0 && image)
    {
        WCHAR wide[MAX_PATH * 2];
        uint32_t q = 85;
        struct { uint32_t count; GUID guid; uint32_t values, type; void* value; } params = {1, quality, 1, 4, &q};
        MultiByteToWideChar(CP_ACP, 0, file, -1, wide, MAX_PATH * 2);
        ok = p_Save(image, wide, &jpeg, &params) == 0;
        p_Dispose(image);
        if (!ok) *how = "the picture could not be saved";
    }
    else *how = "the picture could not be made";
    g_SelectObject(full, of);
    g_DeleteObject(fb);
    g_DeleteObject(sb);
    g_DeleteDC(full);
    g_DeleteDC(small);
    u_ReleaseDC(NULL, wdc);
    *w = dw;
    *h = dh;
    return ok;
}

static struct { volatile LONG busy, done; unsigned long long n; HWND win; int width, ok, w, h; const char* how; char file[MAX_PATH + 200], name[64]; double since; } g_shot;
static DWORD WINAPI ShotThread(LPVOID unused)
{
    g_shot.ok = Shot(g_shot.win, g_shot.file, g_shot.width, &g_shot.w, &g_shot.h, &g_shot.how);
    InterlockedExchange(&g_shot.done, 1);
    return 0;
}
static void ShotFrame(void)
{
    if (!g_shot.busy) return;
    if (g_shot.done)
    {
        if (g_shot.ok) Answer(g_shot.n, 1, "shots\\%llu-%s.jpg %dx%d (%s)", g_shot.n, g_shot.name, g_shot.w, g_shot.h, g_shot.how);
        else Answer(g_shot.n, 0, "no screenshot: %s", g_shot.how);
        InterlockedExchange(&g_shot.done, 0);
        InterlockedExchange(&g_shot.busy, 0);
    }
    else if (g_clock - g_shot.since > 10 && g_shot.n)
    {
        Answer(g_shot.n, 0, "no screenshot: its thread has not finished in 10 s (no more screenshots this session)");
        g_shot.n = 0;   /* busy stays set: a stuck thread is never started again */
    }
}

/* ---- commands --------------------------------------------------------------------------------------------------- */
static uint32_t MyUnit(void)
{
    uint8_t d[24];
    uint32_t me = (uint32_t)g_me;
    return me && Descriptor(me, d) ? Word(d + 12) : 0;
}
static unsigned State(void) { return hf->size >= offsetof(HfApi, game_state) + sizeof hf->game_state ? (unsigned)hf->game_state(self) : 99u; }
static void Do(unsigned long long n, char* line)
{
    char cmd[32] = "", a1[128] = "", a2[128] = "";
    int words = sscanf(line, "%31s %127s %127s", cmd, a1, a2);
    if (words < 1) { Answer(n, 0, "an empty command"); return; }
    if (!strcmp(cmd, "ping"))
    {
        HfSession s;
        memset(&s, 0, sizeof s);
        hf->session(self, &s);
        HWND win = GameWindow();
        Answer(n, 1, "Game Bridge %s; game build %s; %s; game state %u; session role %u; the game's window %s", VERSION, hf->build_id(),
               g_inMission ? "in a mission" : "not in a mission", State(), (unsigned)s.role, !win ? "not found" : win == u_GetForegroundWindow() ? "in front" : "not in front");
    }
    else if (!strcmp(cmd, "where"))
    {
        uint32_t unit = MyUnit();
        float p[3] = {0, 0, 0};
        if (!unit || !UnitNode(unit, 0, p)) { Answer(n, 0, "no Helldiver of this player (entity %u): not spawned yet", (uint32_t)g_me); return; }
        Answer(n, 1, "entity %u unit %08x at %.2f %.2f %.2f; %s", (uint32_t)g_me, unit, (double)p[0], (double)p[1], (double)p[2], g_inMission ? "in a mission" : "not in a mission");
    }
    else if (!strcmp(cmd, "key"))
    {
        int mouse = 0, vk = KeyOf(a1, &mouse), ms = words > 2 ? atoi(a2) : 80, slot = -1;
        if (!g_winOk) { Answer(n, 0, "Windows' input calls were not found"); return; }
        if (!vk) { Answer(n, 0, "no such key: %s (a letter, a digit, F1 to F12, SPACE TAB ESC ENTER SHIFT CTRL ALT UP DOWN LEFT RIGHT END LMB RMB MMB)", a1); return; }
        if (ms < 20) ms = 20;
        if (ms > 10000) ms = 10000;
        for (int i = 0; i < 8; i++) if (!g_held[i].vk) { slot = i; break; }
        if (slot < 0) { Answer(n, 0, "8 keys are held already"); return; }
        KeySend(vk, mouse, 1);
        g_held[slot].vk = vk;
        g_held[slot].mouse = mouse;
        g_held[slot].upAt = g_clock + ms / 1000.0;
        Answer(n, 1, "%s down for %d ms; the game's window is %s", a1, ms, GameWindow() == u_GetForegroundWindow() ? "in front" : "NOT in front (the key goes to whatever is)");
    }
    else if (!strcmp(cmd, "focus"))
    {
        HWND win = GameWindow();
        if (!win) { Answer(n, 0, "the game's window was not found"); return; }
        /* Windows gives the front only to the program the person last used. Joining its input queue for a moment
         * (and a tap of Alt, which counts as input) is the usual way a program is let through. */
        HWND fg = u_GetForegroundWindow();
        DWORD them = fg ? u_GetWindowThreadProcessId(fg, NULL) : 0, us = GetCurrentThreadId();
        int joined = them && them != us && u_AttachThreadInput && u_AttachThreadInput(us, them, TRUE);
        KeySend(VK_MENU, 0, 1);
        KeySend(VK_MENU, 0, 0);
        if (u_BringWindowToTop) u_BringWindowToTop(win);
        u_SetForegroundWindow(win);
        if (joined) u_AttachThreadInput(us, them, FALSE);
        int did = u_GetForegroundWindow() == win;
        Answer(n, did, did ? "the game's window is in front" : "Windows refused to bring the game's window to the front (click it once)");
    }
    else if (!strcmp(cmd, "shot"))
    {
        char name[64] = "shot";
        int width = words > 2 ? atoi(a2) : 1280;
        if (!g_shotOk) { Answer(n, 0, "Windows' picture calls were not found"); return; }
        if (g_shot.busy) { Answer(n, 0, "a screenshot is still being taken"); return; }
        if (words > 1) { int k = 0; for (const char* c = a1; *c && k < 40; c++) if ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-') name[k++] = *c; if (k) name[k] = 0; }
        if (width < 320) width = 320;
        if (width > 2560) width = 2560;
        g_shot.n = n;
        g_shot.win = GameWindow();
        g_shot.width = width;
        g_shot.since = g_clock;
        snprintf(g_shot.name, sizeof g_shot.name, "%s", name);
        snprintf(g_shot.file, sizeof g_shot.file, "%s\\shots\\%llu-%s.jpg", g_dir, n, name);
        InterlockedExchange(&g_shot.busy, 1);
        HANDLE th = CreateThread(NULL, 0, ShotThread, NULL, 0, NULL);
        if (!th) { InterlockedExchange(&g_shot.busy, 0); Answer(n, 0, "no screenshot: its thread could not start"); return; }
        CloseHandle(th);   /* answered from the game thread once the picture is saved */
    }
    else if (!strcmp(cmd, "pose") || !strcmp(cmd, "kids"))
    {
        uint32_t unit = !strcmp(a1, "me") ? MyUnit() : (uint32_t)strtoul(a1, NULL, 16);
        if (!kb_offCopyReady) { Answer(n, 0, "the engine's unit calls were not found"); return; }
        if (!KbOffLive(unit)) { Answer(n, 0, "unit %08x is not alive", unit); return; }
        if (cmd[0] == 'p')
        {
            uint32_t name = KbOffName(a2[0] ? a2 : "root");
            int32_t node = a2[0] && (kb_offHas(unit, name) & 1) ? (int32_t)kb_offNode(unit, name) : a2[0] ? -1 : 0;
            const float* m = node >= 0 ? kb_offWorldPose(unit, node) : NULL;
            if (!m) { Answer(n, 0, "unit %08x has no joint %s", unit, a2); return; }
            Answer(n, 1, "unit %08x (resource %016llx) joint %d: x %.3f %.3f %.3f y %.3f %.3f %.3f z %.3f %.3f %.3f at %.3f %.3f %.3f", unit, (unsigned long long)kb_offRes(unit), node,
                   (double)m[0], (double)m[1], (double)m[2], (double)m[4], (double)m[5], (double)m[6], (double)m[8], (double)m[9], (double)m[10], (double)m[12], (double)m[13], (double)m[14]);
        }
        else
        {
            uint32_t kid[16];
            int at[16], count = KbOffKids(unit, kid, at, 16), len = 0;
            char text[700] = "";
            for (int i = 0; i < count && len < 600; i++) len += snprintf(text + len, sizeof text - (size_t)len, " %08x(%016llx)@%d", kid[i], (unsigned long long)kb_offRes(kid[i]), at[i]);
            void* obj = kb_offObj(unit);
            uint32_t parent = 0;
            uintptr_t po = obj ? Pointer((uintptr_t)obj + 0x1D0) : 0;
            if (po) ReadAt(po + 8, &parent, 4);
            Answer(n, 1, "unit %08x (resource %016llx) hangs on %08x; %d hang on it:%s", unit, (unsigned long long)kb_offRes(unit), parent, count, text);
        }
    }
    else if (!strcmp(cmd, "note"))
    {
        const char* rest = strstr(line, "note");
        Answer(n, 1, "noted: %s", rest ? rest + 4 : "");
    }
    else Answer(n, 0, "no such command: %s", cmd);
}

/* ---- the files, read 5 times a second ---------------------------------------------------------------------------- */
static void Alive(void)
{
    char path[MAX_PATH + 16], tmp[MAX_PATH + 24];
    SYSTEMTIME t;
    GetLocalTime(&t);
    snprintf(path, sizeof path, "%s\\alive.txt", g_dir);
    snprintf(tmp, sizeof tmp, "%s.new", path);
    FILE* f = fopen(tmp, "wb");
    if (!f) return;
    fprintf(f, "Game Bridge %s\ntime %04u-%02u-%02u %02u:%02u:%02u\nmission %d\nstate %u\ndone %llu\n", VERSION, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
            g_inMission, State(), g_done);
    fclose(f);
    MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
}
static void Poll(void)
{
    static char buf[16384];
    char path[MAX_PATH + 16];
    snprintf(path, sizeof path, "%s\\cmd.txt", g_dir);
    FILE* f = fopen(path, "rb");
    if (!f) return;
    size_t got = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[got] = 0;
    int ran = 0;
    for (char* line = strtok(buf, "\r\n"); line && ran < 8; line = strtok(NULL, "\r\n"))
    {
        char* end = NULL;
        unsigned long long n = strtoull(line, &end, 10);
        if (!n || end == line || n <= g_done) continue;
        g_done = n;
        while (*end == ' ') end++;
        Do(n, end);
        ran++;
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static double pollAt, aliveAt;
    g_clock += dt > 0 && dt < 1 ? dt : 0;
    KeysFrame();
    ShotFrame();
    if (g_clock >= aliveAt) { aliveAt = g_clock + 2; Alive(); }
    if (g_clock >= pollAt) { pollAt = g_clock + 0.2; Poll(); }
}

static void OnMission(HfMod* mod, const HfStateEvent* e, void* user) { g_inMission = user != NULL; }
static void OnPlayer(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    if (e && e->local && e->entity) InterlockedExchange(&g_me, (LONG)e->entity);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, session) + sizeof api->session || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    game = (uintptr_t)GetModuleHandleA("game.dll");
    exe = (uintptr_t)GetModuleHandleA(NULL);
    char local[MAX_PATH - 64], path[MAX_PATH + 16];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (!len || len >= sizeof local) { Log("Game Bridge " VERSION ": no LOCALAPPDATA: off"); return 0; }
    snprintf(g_dir, sizeof g_dir, "%s\\HellForgeMods", local);
    CreateDirectoryA(g_dir, NULL);
    snprintf(g_dir, sizeof g_dir, "%s\\HellForgeMods\\bridge", local);
    CreateDirectoryA(g_dir, NULL);
    snprintf(path, sizeof path, "%s\\shots", g_dir);
    CreateDirectoryA(path, NULL);
    /* the commands done before this start are not done again */
    snprintf(path, sizeof path, "%s\\out.txt", g_dir);
    FILE* f = fopen(path, "rb");
    if (f)
    {
        char line[1024];
        while (fgets(line, sizeof line, f)) { unsigned long long n = strtoull(line, NULL, 10); if (n > g_done) g_done = n; }
        fclose(f);
    }
    Log("Game Bridge " VERSION ": commands from %s\\cmd.txt (the last one done: %llu)", g_dir, g_done);
    WindowsInstall();
    KbOffInstall();
    hf_on_mission_start(mod, OnMission, (void*)1, 0);
    hf_on_mission_end(mod, OnMission, NULL, 0);
    hf_on_player_spawn(mod, OnPlayer, NULL, 0);
    if (!api->on_game_thread(mod, Tick, NULL)) Log("no game-thread update: the bridge does nothing");
    return 0;
}
