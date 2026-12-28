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
 * Commands: ping; where; key <name> [ms]; turn <right> <down> (moves the mouse, in counts); focus; shot [name] [width]; pose <unit hex> <joint>; kids <unit hex>;
 * note <text>; trace on|off (logs calls into the game's mission start to trace.txt); mission list|planet|strats|start;
 * foe <resource hex> <m ahead> [m right] (an enemy the mission has loaded, facing you); hits on|off (damage and kills to hits.txt); hp <entity>;
 * aim <entity> [m over its feet] [seconds]; load <resource hex> (an enemy's packages); boom <explosion type> <entity> [m over its feet];
 * mem <name> <size hex> <rva hex> [offset hex ...] (game data to mem\<name>.bin: the address, then for each offset the
 * pointer there plus it); find <value hex> (where memory holds a 64-bit value, to mem\find-<n>.txt); sky (the weather event's state);
 * title (from the title screen to the ship)
 * props [radius] (what stands near you, to props.txt); look (what you look at); place <unit resource> <m ahead> <m right> [up] [degrees];
 * block <m ahead> <m right> <wide> <deep> [degrees] [material] (enemies path round it); unplace (all of them away); track <entity> <seconds> (to track.txt); go <entity> <m ahead> <m right> (sends it there);
 * menu <number> (opens a ship screen: 5 the armory, 8 ship management, 9 acquisitions, 22 weapon customization)
 * (starts a mission without the war table or the Hellpods, alone in the session only). Only these: the file cannot make the game do anything else. Never shipped with a release. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.10.0"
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
static BOOL (WINAPI* u_ShowWindow)(HWND, int);
static HWND (WINAPI* u_WindowFromPoint)(POINT);
static BOOL (WINAPI* u_SetWindowPos)(HWND, HWND, int, int, int, int, UINT);
static BOOL (WINAPI* u_SetCursorPos)(int, int);
static BOOL (WINAPI* u_GetLastInputInfo)(LASTINPUTINFO*);
static BOOL (WINAPI* k_QueryFullProcessImageNameA)(HANDLE, DWORD, char*, DWORD*);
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
    u_ShowWindow = Proc(u, "ShowWindowAsync");
    u_SetWindowPos = Proc(u, "SetWindowPos");
    u_WindowFromPoint = Proc(u, "WindowFromPoint");
    u_SetCursorPos = Proc(u, "SetCursorPos");
    u_GetLastInputInfo = Proc(u, "GetLastInputInfo");
    k_QueryFullProcessImageNameA = Proc(GetModuleHandleA("kernel32.dll"), "QueryFullProcessImageNameA");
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
static int32_t Int(uintptr_t at);
static void Answer(unsigned long long n, int ok, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
static void Answer(unsigned long long n, int ok, const char* fmt, ...)
{
    char text[1500], path[MAX_PATH + 16];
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
        {"ALT", VK_LMENU, 0}, {"UP", VK_UP, 0}, {"DOWN", VK_DOWN, 0}, {"LEFT", VK_LEFT, 0}, {"RIGHT", VK_RIGHT, 0}, {"END", VK_END, 0}, {"CAPS", VK_CAPITAL, 0},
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
#include "rawin.h"
#include "lua.h"
static void KeySendReal(int vk, int mouse, int down);
static void KeySend(int vk, int mouse, int down)
{
    if (g_rawOk) { if (mouse) MsgButton(mouse, down); else MsgKey(vk, down); return; }
    KeySendReal(vk, mouse, down);
}
/* through Windows, to whatever window is in front */
static void KeySendReal(int vk, int mouse, int down)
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
static struct { double at; int slot; } g_click;
static struct { int vk, mouse; double upAt; } g_real[8];
static void KeysFrame(void)
{
    BackFrame();
    LuaFrame();
    for (int i = 0; i < 8; i++) if (g_held[i].vk && g_rawOk) { PretendFor(600); break; }
    for (int i = 0; i < 8; i++) if (g_real[i].vk && g_clock >= g_real[i].upAt) { KeySendReal(g_real[i].vk, g_real[i].mouse, 0); g_real[i].vk = 0; }
    if (g_click.at && g_clock >= g_click.at) { g_click.at = 0; KeySend(VK_LBUTTON, 1, 1); }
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
        *how = RealFront() == win ? "a copy of the screen where the game is" : "a copy of the screen where the game is, but it was NOT in front: another window may cover it";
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
static struct { unsigned long long n; int left, taken, failed, width; double gap, next; char name[48]; } g_burst;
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
        if (!g_shot.n) { if (!g_shot.ok) g_burst.failed++; }   /* one of a burst's */
        else if (g_shot.ok) Answer(g_shot.n, 1, "shots\\%llu-%s.jpg %dx%d (%s)", g_shot.n, g_shot.name, g_shot.w, g_shot.h, g_shot.how);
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

#include "extras.h"
/* ---- commands --------------------------------------------------------------------------------------------------- */
/* ---- the trace: calls into the game's mission start, logged (trace.txt) --------------------------------------------
 * Why: the order the game starts a mission in (the mission chosen, the diver in the Hellpod, the launch, the loadout)
 * cannot be read from the code alone. Each traced function's entry goes through a thunk that saves the argument
 * registers (rcx rdx r8 r9 and xmm0..3), notes the call and jumps on into the function untouched, stack and all, so
 * any argument count or kind passes. Off unless trace = on (the command "trace on"). */
typedef struct { const char* name; uint32_t rva; const char* pin; } TraceFn;
static const TraceFn kTrace[] = {
    {"rpc_from_host_mission_id (handler)", 0xBF1B10, "4c 8b dc 4d 89 43 18 49"},
    {"rpc_mission_started (handler)", 0xBEA8C0, "48 83 ec 38 48 89 54 24"},
    {"rpc_mission_started (sender)", 0x12DCCE0, "48 89 5c 24 08 48 89 7c"},
    {"rpc_set_hellpod_occupied (handler)", 0xBE78F0, "44 88 44 24 18 48 83 ec"},
    {"rpc_exit_ship_hellpod (handler)", 0xBF3EB0, "48 83 ec 38 8b ca e8 85"},
    {"rpc_loadout_set_stratagem_in_slot (handler)", 0xBE0800, "44 89 4c 24 20 44 89 44 24 18 53"},
    {"rpc_loadout_select_stratagem_slot (handler)", 0xBE49E0, "44 89 44 24 18 53 48 83"},
    {"rpc_loadout_set_equipment_in_slot (handler)", 0xBE1AC0, "44 89 4c 24 20 44 89 44 24 18 48 83 ec 68"},
    {"rpc_loadout_select_equipment_slot (handler)", 0xBE6D40, "44 89 44 24 18 48 83 ec 48 8b ca e8 f0"},
    {"rpc_loadout_set_booster_id (handler)", 0xBE5EB0, "44 89 44 24 18 48 83 ec 48 8b ca e8 80"},
    {"rpc_from_client_request_loadout_load (handler)", 0xBE41E0, "88 54 24 10 48 83 ec 38"},
    {"rpc_sync_loadout (handler)", 0xBF13D0, "44 89 4c 24 20 44 89 44 24 18 89 54"},
    {"rpc_load_player_loadout_for_peer (handler)", 0xBECF70, "4c 8b dc 45 89 43 18 49"},
    {"rpc_on_force_to_loadout (handler)", 0xBE4090, "40 53 48 83 ec 30 48 8b"},
    {"on_mission_start (loadout log)", 0xAD4520, "48 89 5c 24 10 48 89 74"},
    {"spawn_mission_select", 0x65DF10, "4c 89 44 24 18 48 89 4c"},
    {"PlayerDeployed (telemetry)", 0xBFBFC0, "48 89 5c 24 08 48 89 6c"},
    {"mission serializer (missionSelected)", 0x1048B50, "48 89 5c 24 08 48 89 74"},
    {"ship_hellpod_launch c", 0x116AD80, "40 53 48 83 ec 20 48 8b"},
    {"ship_hellpod_launch d", 0x116AEF0, "40 53 48 83 ec 20 48 8b"},
    {"ship_hellpod_launch f", 0x116B1A0, "40 53 48 83 ec 20 48 8b"},
    {"ship_hellpod_launch g", 0x116B290, "40 53 48 83 ec 20 48 8b 41 08"},
    {"ship_hellpod_launch h", 0x116B330, "40 53 48 83 ec 20 48 8b 41 08"},
    {"ship_hellpod_launch i", 0x116B3F0, "40 53 48 83 ec 20 4c 8b"},
};
#define TRACE_N (int)(sizeof kTrace / sizeof kTrace[0])
uintptr_t g_traceOrig[32];
static volatile LONG g_traceCount[32];
static volatile LONG g_traceOn;
typedef struct { volatile LONG ready; int fn; uint64_t a[4], ret; DWORD thread; } TraceRec;
static TraceRec g_ring[1024];
static volatile LONG g_ringHead;
static LONG g_ringTail;
void TraceRecord(int fn, const uint64_t* regs)   /* regs: r9 r8 rdx rcx, then the return address */
{
    LONG n = InterlockedIncrement(&g_traceCount[fn]);
    if (!g_traceOn || n > 40) return;
    LONG at = InterlockedIncrement(&g_ringHead) - 1;
    TraceRec* r = &g_ring[at & 1023];
    if (r->ready) return;
    r->fn = fn;
    r->a[0] = regs[3]; r->a[1] = regs[2]; r->a[2] = regs[1]; r->a[3] = regs[0];
    r->ret = regs[4];
    r->thread = GetCurrentThreadId();
    InterlockedExchange(&r->ready, 1);
}
#define TRACE_THUNK(i) \
    __attribute__((naked)) static void TraceThunk##i(void) \
    { \
        __asm__ volatile("push %rcx\n push %rdx\n push %r8\n push %r9\n sub $0x68, %rsp\n" \
                         "movdqu %xmm0, 0x20(%rsp)\n movdqu %xmm1, 0x30(%rsp)\n movdqu %xmm2, 0x40(%rsp)\n movdqu %xmm3, 0x50(%rsp)\n" \
                         "mov $" #i ", %ecx\n lea 0x68(%rsp), %rdx\n call TraceRecord\n" \
                         "movdqu 0x20(%rsp), %xmm0\n movdqu 0x30(%rsp), %xmm1\n movdqu 0x40(%rsp), %xmm2\n movdqu 0x50(%rsp), %xmm3\n" \
                         "add $0x68, %rsp\n pop %r9\n pop %r8\n pop %rdx\n pop %rcx\n" \
                         "jmp *(g_traceOrig+8*" #i ")(%rip)\n"); \
    }
TRACE_THUNK(0) TRACE_THUNK(1) TRACE_THUNK(2) TRACE_THUNK(3) TRACE_THUNK(4) TRACE_THUNK(5) TRACE_THUNK(6) TRACE_THUNK(7)
TRACE_THUNK(8) TRACE_THUNK(9) TRACE_THUNK(10) TRACE_THUNK(11) TRACE_THUNK(12) TRACE_THUNK(13) TRACE_THUNK(14) TRACE_THUNK(15)
TRACE_THUNK(16) TRACE_THUNK(17) TRACE_THUNK(18) TRACE_THUNK(19) TRACE_THUNK(20) TRACE_THUNK(21) TRACE_THUNK(22) TRACE_THUNK(23)
static void (*const kThunk[])(void) = {TraceThunk0, TraceThunk1, TraceThunk2, TraceThunk3, TraceThunk4, TraceThunk5, TraceThunk6, TraceThunk7,
                                       TraceThunk8, TraceThunk9, TraceThunk10, TraceThunk11, TraceThunk12, TraceThunk13, TraceThunk14, TraceThunk15,
                                       TraceThunk16, TraceThunk17, TraceThunk18, TraceThunk19, TraceThunk20, TraceThunk21, TraceThunk22, TraceThunk23};
static int g_traceHooked;
static void TraceInstall(void)
{
    if (g_traceHooked) return;
    g_traceHooked = 1;
    int ok = 0;
    for (int i = 0; i < TRACE_N && i < (int)(sizeof kThunk / sizeof kThunk[0]); i++)
    {
        uintptr_t at = game + kTrace[i].rva;
        if (!hf->code_matches(at, kTrace[i].pin)) { Log("trace: %s (game.dll+0x%X) is not the reviewed code: not traced", kTrace[i].name, kTrace[i].rva); continue; }
        if (hf->hook(self, at, (void*)kThunk[i], (void**)&g_traceOrig[i])) { Log("trace: %s could not be hooked", kTrace[i].name); continue; }
        ok++;
    }
    Log("trace: %d of %d functions traced", ok, TRACE_N);
}
static void TraceDrain(void)
{
    char path[MAX_PATH + 16];
    FILE* f = NULL;
    for (int k = 0; k < 256; k++)
    {
        TraceRec* r = &g_ring[g_ringTail & 1023];
        if (!r->ready) break;
        if (!f)
        {
            snprintf(path, sizeof path, "%s\\trace.txt", g_dir);
            if (!(f = fopen(path, "ab"))) return;
        }
        SYSTEMTIME t;
        GetLocalTime(&t);
        uintptr_t ret = (uintptr_t)r->ret;
        fprintf(f, "%02u:%02u:%02u.%03u\t%s\t#%ld\targs %llx %llx %llx %llx\tfrom %s+0x%llx\tthread %lu\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
                kTrace[r->fn].name, (long)g_traceCount[r->fn], (unsigned long long)r->a[0], (unsigned long long)r->a[1], (unsigned long long)r->a[2],
                (unsigned long long)r->a[3], ret >= game && ret < game + 0x4000000 ? "game.dll" : "?", (unsigned long long)(ret >= game ? ret - game : ret),
                (unsigned long)r->thread);
        InterlockedExchange(&r->ready, 0);
        g_ringTail++;
    }
    if (f) fclose(f);
}

static uint32_t Me(void);
static uint32_t MyUnit(void)
{
    uint8_t d[24];
    uint32_t me = Me();
    /* (the game's own lookup first: HellForge may have moved the records, and the old place can still hold a stale one) */
    return me && (DescriptorAsk(me, d) || Descriptor(me, d)) ? Word(d + 12) : 0;
}
static unsigned State(void) { return hf->size >= offsetof(HfApi, game_state) + sizeof hf->game_state ? (unsigned)hf->game_state(self) : 99u; }
/* ---- starting a mission without the war table or the Hellpods ---------------------------------------------------
 * Why: a test needs a mission, and getting into one took a person with a mouse. The ship's menu can start the
 * tutorial from anywhere on the ship; this takes the same steps with a mission from the war table's own list.
 * Only as the host of a session with nobody else in it (the game's own check for that menu entry). */
#define MIS_SESSION 0x347CEF0u  /* pointer: the session */
#define MIS_WAR 0x347CEE8u      /* pointer: the war (planets, the missions on offer, the one chosen) */
#define MIS_MENUS 0x347CE28u    /* pointer: the menus */
#define MIS_LOADOUTS 0x347CE50u /* pointer: each player's loadout (rows of 0x1690: peer, +0x38 the loadout) */
#define MIS_KINDS 0x3773450u    /* mission types, rows of 0x380 (+4 the kind) */
#define MIS_ROWS 0xF9A10u       /* in the war: missions on offer, rows of 0x4C (+0x2C place, +0x30 type, +0x34 seed, +0x3C difficulty) */
#define MIS_ROW_COUNT 0xFFC08u
static const TraceFn kMission[] = {
    {"alone and hosting on the ship", 0x18FB6D0, "48 8b 0d 19 18 b8 01 48 8b 81 a8 b3 00 00"},
    {"choose a mission", 0x12DB270, "4c 8b dc 53 57 41 57 48 81 ec e0 0c 00 00"},
    {"the mission's text form", 0x12D2CF0, "40 53 55 56 48 81 ec 30 01 00 00 48 8b 05"},
    {"set the session's mission", 0x1350180, "48 89 5c 24 18 57 48 83 ec 30 48 8b 1d 5f"},
    {"set the drop point", 0x1350540, "48 89 5c 24 18 48 89 4c 24 08 56 48 83 ec 40"},
    {"close the menus", 0x14C0160, "48 89 5c 24 18 48 89 74 24 20 57 48 83 ec 20 48 8b f9"},
    {"open a menu", 0x1326290, "48 89 5c 24 08 57 48 83 ec 20 48 8b 3d 87"},
    {"start the transition", 0x1350680, "40 53 48 83 ec 70 48 8b 81 a8 b3 00 00 8b da"},
    {"set a player's loadout", 0x13620A0, "48 8b c4 48 89 58 08 55 56 57 41 54 41 55"},
    {"a stratagem's uses", 0x879550, "40 53 55 56 57 41 56 48 81 ec 40 0a 00 00"},
    {"a stratagem's number", 0x11F2490, "85 c9 74 65 ba 01 00 00 00 4c 8d 0d"},
};
enum { MF_READY, MF_CHOOSE, MF_TEXT, MF_SET, MF_DROP, MF_CLOSE, MF_OPEN, MF_GO, MF_LOADOUT, MF_USES, MF_STRAT };
#define MIS_FN(i) ((void*)(game + kMission[i].rva))
static uint32_t g_strats[4];
static int g_stratCount;

static int MissionCodeOk(unsigned long long n)
{
    for (unsigned i = 0; i < sizeof kMission / sizeof kMission[0]; i++)
        if (!hf->code_matches(game + kMission[i].rva, kMission[i].pin)) { Answer(n, 0, "'%s' (game.dll+0x%X) is not the reviewed code: nothing done", kMission[i].name, kMission[i].rva); return 0; }
    return 1;
}
static int32_t Int(uintptr_t at) { int32_t v = -1; return ReadAt(at, &v, 4) ? v : -1; }
static int KindOf(int32_t type) { uint8_t k = 0; return type >= 0 && type < 0xA2 && ReadAt(game + MIS_KINDS + 4 + (uintptr_t)type * 0x380, &k, 1) ? k : 0; }
static uintptr_t RowOf(uintptr_t war, int32_t place, int32_t difficulty)
{
    int32_t rows = Int(war + MIS_ROW_COUNT);
    for (int32_t i = 0; i < rows && i < 256; i++)
    {
        uintptr_t r = war + MIS_ROWS + (uintptr_t)i * 0x4C;
        if (Int(r + 0x2C) == place && Int(r + 0x3C) == difficulty) return r;
    }
    return 0;
}
static void Choose(uintptr_t war, int32_t planet, int32_t place, int32_t difficulty, float x, float y)
{
    uint64_t peer = 0;
    int32_t fx, fy;
    ReadAt(war + 0x1F8078, &peer, 8);
    memcpy(&fx, &x, 4);
    memcpy(&fy, &y, 4);
    ((void (*)(uintptr_t, uint64_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, uint8_t, int32_t, int32_t))MIS_FN(MF_CHOOSE))(
        war, peer, planet, planet, Int(war + 0x17A2A0), place, difficulty, Int(war + 0x17A2AC), place >= 0, fx, fy);
}
static void MissionStart(unsigned long long n, uintptr_t war, uintptr_t session, int32_t place, int32_t difficulty, float x, float y)
{
    int32_t planet = Int(war + 0x17A298), rows = Int(war + MIS_ROW_COUNT);
    if (planet < 0) { Answer(n, 0, "the ship is at no planet: 'mission planet <number>' first"); return; }
    if (place < 0)
    {
        /* the one chosen at the war table, or else the easiest on offer */
        place = Int(war + 0x17A2A4);
        difficulty = Int(war + 0x17A2A8);
        if (place < 0 || !RowOf(war, place, difficulty))
        {
            place = -1;
            for (int32_t i = 0; i < rows && i < 256; i++)
            {
                uintptr_t r = war + MIS_ROWS + (uintptr_t)i * 0x4C;
                if (Int(r + 0x2C) >= 0 && (place < 0 || Int(r + 0x3C) < difficulty)) { place = Int(r + 0x2C); difficulty = Int(r + 0x3C); }
            }
        }
    }
    if (place < 0 || !RowOf(war, place, difficulty)) { Answer(n, 0, "no such mission on planet %d (%d on offer; 'mission list' shows them)", planet, rows); return; }

    /* this player's loadout, found before anything is changed */
    uint64_t peer = 0, who = 0;
    uintptr_t players = Pointer(game + MIS_LOADOUTS), loadout = 0;
    int32_t count = players ? Int(players + 0x2D200) : 0;
    ReadAt(session + 0xB398, &peer, 8);
    for (int32_t i = 0; i < count && i < 32; i++)
        if (ReadAt(players + (uintptr_t)i * 0x1690, &who, 8) && who == peer) { loadout = players + (uintptr_t)i * 0x1690 + 0x38; break; }
    if (!loadout) { Answer(n, 0, "this player has no loadout yet (%d players known): wait until you stand on the ship", count); return; }

    Choose(war, planet, place, difficulty, x, y);
    uintptr_t row = RowOf(war, place, difficulty);
    struct { uint64_t length; const char* text; } form = {0, NULL};
    if (row) ((void* (*)(uintptr_t, void*, int32_t, int32_t, int32_t))MIS_FN(MF_TEXT))(war, &form, planet, place, difficulty);
    if (!(uint32_t)form.length || !form.text) { Answer(n, 0, "the game made no mission of place %d difficulty %d on planet %d: not started", place, difficulty, planet); return; }
    int32_t type = Int(row + 0x30), seed = Int(row + 0x34);
    float drop[3] = {x, y, 0};
    ((void (*)(uint32_t, const char*))MIS_FN(MF_SET))((uint32_t)form.length, form.text);
    ((void (*)(uint64_t, const float*))MIS_FN(MF_DROP))(0, drop);

    *(volatile uint32_t*)(session + 0x164A0) = 0;
    *(volatile uint32_t*)(session + 0x164A8) = 0;
    *(volatile uint32_t*)(session + 0x159CC) = 0;
    ((void (*)(uintptr_t))MIS_FN(MF_CLOSE))(Pointer(game + MIS_MENUS) + 0x4288);
    ((void (*)(uint64_t, uint32_t))MIS_FN(MF_OPEN))(0, 2);   /* the mission's loading screen */
    ((void (*)(uintptr_t, uint32_t))MIS_FN(MF_GO))(session, 3);

    if (g_stratCount)
    {
        memset((void*)(loadout + 0x188), 0, 0x30 * 16);
        for (int i = 0; i < g_stratCount; i++)
        {
            uintptr_t s = loadout + 0x188 + (uintptr_t)i * 0x30;
            *(uint32_t*)s = g_strats[i];
            *(int32_t*)(s + 4) = ((int32_t (*)(uintptr_t, uint64_t, uint32_t, uint8_t))MIS_FN(MF_USES))(Pointer(game + 0x33264F8), peer, g_strats[i], 0);
            *(uint8_t*)(s + 9) = 1;
        }
        *(uint32_t*)(loadout + 0x788) = (uint32_t)g_stratCount;
    }
    ((void (*)(uint64_t, uint64_t, uintptr_t, uint8_t))MIS_FN(MF_LOADOUT))(0, peer, loadout, 1);
    Answer(n, 1, "starting: planet %d place %d difficulty %d type %d kind %d seed %08x, drop at %.1f %.1f, %d stratagems", planet, place, difficulty, type, KindOf(type), (uint32_t)seed,
           (double)x, (double)y, Int(loadout + 0x788));
}
static void Mission(unsigned long long n, const char* line)
{
    char what[32] = "", a[4][32] = {"", "", "", ""};
    int words = sscanf(line, "%*s %31s %31s %31s %31s %31s", what, a[0], a[1], a[2], a[3]) - 1;
    if (!MissionCodeOk(n)) return;
    uintptr_t session = Pointer(game + MIS_SESSION), war = Pointer(game + MIS_WAR);
    if (!session || !war) { Answer(n, 0, "no session or no war yet"); return; }
    if (!strcmp(what, "list"))
    {
        char text[760];
        int32_t rows = Int(war + MIS_ROW_COUNT);
        int len = snprintf(text, sizeof text, "planet %d; chosen: place %d difficulty %d; %d on offer (place/difficulty/type/kind):", Int(war + 0x17A298), Int(war + 0x17A2A4), Int(war + 0x17A2A8), rows);
        for (int32_t i = 0; i < rows && i < 256 && len < (int)sizeof text - 40; i++)
        {
            uintptr_t r = war + MIS_ROWS + (uintptr_t)i * 0x4C;
            len += snprintf(text + len, sizeof text - (size_t)len, " %d/%d/%d/%d", Int(r + 0x2C), Int(r + 0x3C), Int(r + 0x30), KindOf(Int(r + 0x30)));
        }
        Answer(n, 1, "%s", text);
        return;
    }
    if (!strcmp(what, "strats"))
    {
        uint32_t got[4];
        for (int i = 0; i < words; i++)
        {
            uint32_t v = (uint32_t)strtoul(a[i], NULL, 0);
            if (v >= 0x96) v = ((uint32_t (*)(uint32_t))MIS_FN(MF_STRAT))(v);
            if (!v) { Answer(n, 0, "no such stratagem: %s (its number, or its id as 0x...)", a[i]); return; }
            got[i] = v;
        }
        g_stratCount = words > 0 ? words : 0;
        if (g_stratCount) memcpy(g_strats, got, (size_t)g_stratCount * 4);
        Answer(n, 1, "%d stratagems for the next start%s", g_stratCount, g_stratCount ? "" : ": the loadout's own");
        return;
    }
    if (strcmp(what, "start") && strcmp(what, "planet")) { Answer(n, 0, "mission list | planet <number> | strats [up to 4] | start [place difficulty [x y]]"); return; }
    if (State() != HF_STATE_SHIP) { Answer(n, 0, "not on the ship (game state %u)", State()); return; }
    if (!((uint8_t (*)(void))MIS_FN(MF_READY))()) { Answer(n, 0, "the game would not start one now: only alone in the session, as its host, standing on the ship"); return; }
    if (Int(session + 0x159CC)) { Answer(n, 0, "the session is already on its way somewhere (step %d)", Int(session + 0x159CC)); return; }
    if (!strcmp(what, "planet"))
    {
        int32_t planet = atoi(a[0]);
        if (words < 1 || planet < 0 || planet >= 512) { Answer(n, 0, "mission planet <number>"); return; }
        Choose(war, planet, -1, -1, 0, 0);
        Answer(n, 1, "at planet %d; %d missions on offer", Int(war + 0x17A298), Int(war + MIS_ROW_COUNT));
        return;
    }
    if (words == 1 || words == 3) { Answer(n, 0, "mission start [place difficulty [x y]]"); return; }
    MissionStart(n, war, session, words >= 2 ? atoi(a[0]) : -1, words >= 2 ? atoi(a[1]) : -1, words == 4 ? (float)atof(a[2]) : 0, words == 4 ? (float)atof(a[3]) : 0);
}

/* who is in front (the program's file name only) and how long nobody has touched the PC */
static const char* Front(void)
{
    static char text[160];
    char exe[MAX_PATH] = "";
    DWORD pid = 0, len = sizeof exe;
    HWND w = g_winOk ? RealFront() : NULL;
    if (w) u_GetWindowThreadProcessId(w, &pid);
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
    if (p) { if (!k_QueryFullProcessImageNameA || !k_QueryFullProcessImageNameA(p, 0, exe, &len)) exe[0] = 0; CloseHandle(p); }
    const char* base = strrchr(exe, '\\');
    LASTINPUTINFO li = {sizeof li, 0};
    unsigned idle = u_GetLastInputInfo && u_GetLastInputInfo(&li) ? (GetTickCount() - li.dwTime) / 1000 : 0;
    snprintf(text, sizeof text, "in front: %s; PC untouched for %u s", !w ? "nothing (locked?)" : base ? base + 1 : exe[0] ? exe : "a program that cannot be named", idle);
    return text;
}
/* the game camera's place and forward (her unit's world +0x230920: a 4x4, forward in row 1, place in row 3) */
static int Camera(float pos[3], float fwd[3])
{
    uint32_t unit = MyUnit(), slot = unit & 0x3FFFFF, id = 0;
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects = registry ? Pointer(registry + 0x88) : 0, object = unit && objects ? Pointer(objects + 8u * slot) : 0;
    uintptr_t w = object && ReadAt(object + 8, &id, 4) && id == unit ? Pointer(object + 0x18) : 0;
    float m[16];
    if (!w || !ReadAt(w + 0x230920, m, 64) || fabsf(m[15] - 1) > 1e-3f) return 0;
    float n = sqrtf(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
    if (!(n > 0.5f)) return 0;
    for (int k = 0; k < 3; k++) { fwd[k] = m[4 + k] / n; pos[k] = m[12 + k]; }
    return 1;
}
/* "aim": the mouse moved each frame until the camera looks at an entity, and kept there */
static struct { uint32_t e; float up; double until; } g_aim;
static void AimFrame(void)
{
    uint8_t d[24];
    float at[3], cam[3], fwd[3];
    if (!g_aim.e) return;
    if (g_clock > g_aim.until || (!g_rawOk && GameWindow() != RealFront()) || !(DescriptorAsk(g_aim.e, d) || Descriptor(g_aim.e, d)) || !UnitNode(Word(d + 12), 0, at) || !Camera(cam, fwd)) { g_aim.e = 0; return; }
    float v[3] = {at[0] - cam[0], at[1] - cam[1], at[2] + g_aim.up - cam[2]};
    float yaw = atan2f(v[0], v[1]) - atan2f(fwd[0], fwd[1]), flat = sqrtf(v[0] * v[0] + v[1] * v[1]);
    float pitch = atan2f(v[2], flat) - asinf(fwd[2]);
    if (yaw > 3.14159265f) yaw -= 6.2831853f;
    if (yaw < -3.14159265f) yaw += 6.2831853f;
    BridgeInput in;
    memset(&in, 0, sizeof in);
    in.u.mi.dx = (int)(yaw * 57.29578f * 6);
    in.u.mi.dy = (int)(-pitch * 57.29578f * 6);
    in.u.mi.flags = 1;
    if (g_rawOk) { if (in.u.mi.dx || in.u.mi.dy) RawMouseSend(in.u.mi.dx, in.u.mi.dy, 0, 0, 0); }
    else if (in.u.mi.dx || in.u.mi.dy) u_SendInput(1, &in, sizeof in);
}

/* ---- an enemy in front of you, and what it is dealt --------------------------------------------------------------- */
static volatile LONG g_hitsOn;
static void HitLine(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void HitLine(const char* fmt, ...)   /* (damage comes on the game's threads: one line, one write) */
{
    char text[400], path[MAX_PATH + 16];
    SYSTEMTIME t;
    va_list a;
    GetSystemTime(&t);
    int n = snprintf(text, sizeof text, "%02u:%02u:%02u.%03u\t", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_start(a, fmt);
    vsnprintf(text + n, sizeof text - (size_t)n - 2, fmt, a);
    va_end(a);
    strcat(text, "\n");
    snprintf(path, sizeof path, "%s\\hits.txt", g_dir);
    FILE* f = fopen(path, "ab");
    if (f) { fputs(text, f); fclose(f); }
}
/* An entity's health record (Koleda's: the health manager at game+0x3326688, its open-addressed entity hash, 440-byte
 * records with health at +20 and life at +412, 0 alive): its address, 0 unknown */
static uintptr_t HealthRec(uint32_t entity)
{
    uintptr_t m = Pointer(game + 53634696u);
    uint8_t h[88];
    if (!entity || !m || !ReadAt(m + 4112, h, sizeof h)) return 0;
    uint32_t live = Word(h + 16), cap = Word(h + 40), empty = Word(h + 44), mult = Word(h + 48);
    uintptr_t buckets = (uintptr_t)Quad(h + 32), records = (uintptr_t)Quad(h + 72);
    if (!buckets || !records || !cap || cap > 65536 || (cap & (cap - 1)) || live > 4096) return 0;
    uint32_t start = entity * mult;
    for (uint32_t k = 0; k < cap; k++)
    {
        uint8_t b[8];
        if (!ReadAt(buckets + 8u * ((start + k) & (cap - 1)), b, 8)) return 0;
        uint32_t key = Word(b), index = Word(b + 4);
        if (key == empty) return 0;
        if (key != entity) continue;
        if (index >= live) return 0;
        return records + 440u * index;
    }
    return 0;
}
static int HealthOf(uint32_t entity, int32_t* health, uint32_t* life)
{
    uintptr_t r = HealthRec(entity);
    uint8_t b[416];
    if (!r || !ReadAt(r, b, sizeof b)) return 0;
    *health = (int32_t)Word(b + 20);
    if (life) *life = Word(b + 412);
    return 1;
}
static void OnDamage(HfMod* mod, const HfDamageEvent* d, void* user)
{
    if (!g_hitsOn) return;
    int32_t hp = -1;
    uint32_t life = 0;
    uint8_t id[24];
    int known = HealthOf(d->target, &hp, &life);
    uint64_t res = DescriptorAsk(d->target, id) || Descriptor(d->target, id) ? Quad(id) : 0;
    if (g_hitsOn) HitLine("hit\ttarget %u%s %016llx\thealth before %d%s\tkind %u\telement %u\tamount %d\tdealer %u owner %u\tat %.2f %.2f %.2f", d->target, d->target == (uint32_t)g_me ? " (me)" : "",
                          (unsigned long long)res, known ? (int)hp : -1, known && life ? " (dead)" : "", d->kind, d->element, (int)d->amount, d->dealer, d->owner, (double)d->position[0], (double)d->position[1], (double)d->position[2]);
}
static void OnExplosion(HfMod* mod, const HfExplosionEvent* x, void* user)
{
    if (g_hitsOn) HitLine("blast\ttype %u\tat %.2f %.2f %.2f", x->type, (double)x->position[0], (double)x->position[1], (double)x->position[2]);
}
static void OnKill(HfMod* mod, const HfKillEvent* k, void* user)
{
    if (g_hitsOn) HitLine("kill\tvictim %u\tkind %u\tdealer %u", k->victim, k->kind, k->dealer);
}
/* The two packages the mission's loader asks for an enemy (game.dll+0x4F8AF0's lookup, read here and not called: a
 * table of 316 slots {entity, index} at [[game+0x346BF98]+0xF126E0], its records 0x20 bytes from slot 0x9E on, the
 * packages at +8 and +0x10). 1 when the enemy has a record. */
static int EnemyPackages(uint64_t res, uint64_t pk[2])
{
    uintptr_t em = Pointer(game + 0x346BF98), tab = em ? Pointer(em + 0xF126E0) : 0;
    pk[0] = pk[1] = 0;
    if (!tab || !res) return 0;
    for (uint32_t k = 0, b = (uint32_t)(res % 316); k < 316; k++, b = (b + 1) % 316)
    {
        uint8_t slot[16];
        uint64_t key;
        if (!ReadAt(tab + 16ull * b, slot, 16)) return 0;
        memcpy(&key, slot, 8);
        if (!key) return 0;
        if (key != res) continue;
        uint32_t idx;
        memcpy(&idx, slot + 8, 4);
        if (idx > 4096) return 0;
        return ReadAt(tab + ((uintptr_t)idx + 0x9E) * 0x20 + 8, pk, 16) ? 1 : 0;
    }
    return 0;
}
static void Foe(unsigned long long n, uint64_t res, float ahead, float right)
{
    static uint8_t context[0x8A0];
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    uint32_t unit = MyUnit(), stride = 0, out = 0;
    uint64_t looks = 0;
    const float* me = unit && kb_offCopyReady && KbOffLive(unit) ? kb_offWorldPose(unit, 0) : NULL;
    uintptr_t rec = hf->component_record("UnitComponentData", res, &stride);
    if (!g_inMission || !me) { Answer(n, 0, "not in a mission, or your Helldiver was not found"); return; }
    if (!spawn || !can || !rec || !ReadAt(rec, &looks, 8) || !(can(UINT64_C(0xE0A48D0BE9A7453F), looks) & 1)) { Answer(n, 0, "this mission has not loaded %016llx", (unsigned long long)res); return; }
    float fx = me[4], fy = me[5];   /* the unit's forward: its y axis; aiming, the aim joint's x axis (her body lags behind a turn) */
    const float* aim = (kb_offHas(unit, 0x17CC8A35u) & 1) ? kb_offWorldPose(unit, (int32_t)kb_offNode(unit, 0x17CC8A35u)) : NULL;
    if (aim) { fx = aim[0]; fy = aim[1]; }
    float cam[3], look[3];
    if (Camera(cam, look)) { fx = look[0]; fy = look[1]; }
    float l = sqrtf(fx * fx + fy * fy);
    if (!(l > 0.1f)) { Answer(n, 0, "your heading could not be read"); return; }
    fx /= l; fy /= l;
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    memset(&info, 0, sizeof info);
    memset(context, 0, sizeof context);
    info.one = 1;
    info.network = 0x7FFF;
    float at[3] = {me[12] + fx * ahead + fy * right, me[13] + fy * ahead - fx * right, me[14] + 1};
    float m[16] = {-fy, fx, 0, 0, -fx, -fy, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
    memcpy(info.pose, m, sizeof m);
    info.context = context;
    spawn(&out, res, &info);
    if (!out || out == UINT32_MAX) { Answer(n, 0, "no entity came back"); return; }
    Answer(n, 1, "entity %u at %.1f %.1f %.1f; you at %.1f %.1f %.1f facing %.2f %.2f", out, (double)at[0], (double)at[1], (double)at[2], (double)me[12], (double)me[13], (double)me[14], (double)fx, (double)fy);
}

/* "mem": game data by a chain of offsets, for reading tables that exist only in the running game */
static void Mem(unsigned long long n, const char* line)
{
    char name[64], path[MAX_PATH + 80], clean[64];
    unsigned long long size, at0;
    int used = 0, k = 0;
    if (sscanf(line, "%*s %63s %llx %llx%n", name, &size, &at0, &used) != 3 || !size || size > 0x8000000) { Answer(n, 0, "mem <name> <size hex> <rva hex> [offset hex ...]"); return; }
    for (const char* c = name; *c && k < 60; c++) if ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-') clean[k++] = *c;
    clean[k] = 0;
    uintptr_t at = at0 >= 0x100000000ull ? (uintptr_t)at0 : game + (uintptr_t)at0;   /* (a larger number is an address from "find") */
    const char* p = line + used;
    unsigned long long off;
    int step;
    while (sscanf(p, " %llx%n", &off, &step) == 1)
    {
        uintptr_t to = Pointer(at);
        if (!to) { Answer(n, 0, "nothing at %llx", (unsigned long long)at); return; }
        at = to + (uintptr_t)off;
        p += step;
    }
    snprintf(path, sizeof path, "%s\\mem\\%s.bin", g_dir, clean);
    FILE* f = k ? fopen(path, "wb") : NULL;
    if (!f) { Answer(n, 0, "could not write mem\\%s.bin", clean); return; }
    static uint8_t page[4096];
    unsigned long long done = 0, bad = 0;
    while (done < size)
    {
        size_t part = 4096 - (size_t)((at + done) & 4095);
        if (part > size - done) part = (size_t)(size - done);
        if (!ReadAt(at + (uintptr_t)done, page, part)) { memset(page, 0, part); bad += part; }
        fwrite(page, 1, part, f);
        done += part;
    }
    fclose(f);
    Answer(n, 1, "%llx bytes from %llx (game+%llx), %llx unreadable", size, (unsigned long long)at, (unsigned long long)(at - game), bad);
}
/* "find": every place in this process's own memory holding a 64-bit value on a 4-byte boundary, on a thread */
static struct { volatile LONG state; unsigned long long n; uint64_t want; int hits; } g_find;
static DWORD WINAPI FindThread(LPVOID unused)
{
    char path[MAX_PATH + 80];
    MEMORY_BASIC_INFORMATION m;
    static uint8_t buf[1 << 20];
    uint32_t low = (uint32_t)g_find.want;
    snprintf(path, sizeof path, "%s\\mem\\find-%llu.txt", g_dir, g_find.n);
    FILE* f = fopen(path, "wb");
    g_find.hits = 0;
    for (uintptr_t at = 0x10000; f && VirtualQuery((void*)at, &m, sizeof m); at = (uintptr_t)m.BaseAddress + m.RegionSize)
    {
        if (m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_WRITECOMBINE)) || m.RegionSize > 0x40000000u) continue;
        for (size_t o = 0; o < m.RegionSize && g_find.hits < 400; o += sizeof buf)
        {
            size_t part = m.RegionSize - o < sizeof buf ? m.RegionSize - o : sizeof buf;
            uintptr_t base = (uintptr_t)m.BaseAddress + o;
            if (!ReadAt(base, buf, part)) continue;
            for (size_t i = 0; i + 8 <= part && g_find.hits < 400; i += 4)
            {
                uint64_t v;
                if (*(uint32_t*)(buf + i) != low) continue;
                memcpy(&v, buf + i, 8);
                if (v != g_find.want || base + i == (uintptr_t)&g_find.want) continue;
                g_find.hits++;
                fprintf(f, "%llx", (unsigned long long)(base + i));
                size_t from = i >= 32 ? i - 32 : 0;
                for (size_t j = from; j + 4 <= part && j < i + 64; j += 4) fprintf(f, "%s%08x", j == i ? " | " : " ", *(uint32_t*)(buf + j));
                fprintf(f, "\n");
            }
        }
    }
    if (f) fclose(f);
    InterlockedExchange(&g_find.state, 2);
    return 0;
}
static void FindFrame(void)
{
    if (g_find.state != 2) return;
    Answer(g_find.n, 1, "%d places hold %016llx: mem\\find-%llu.txt", g_find.hits, (unsigned long long)g_find.want, g_find.n);
    InterlockedExchange(&g_find.state, 0);
}
/* "menu": a ship screen, as the ship's terminals open theirs (0x14C0350: the presenter manager, the screen's number, its
 * argument: none here, so zeros). */
static void Menu(unsigned long long n, int which)
{
    typedef void (*OpenFn)(uintptr_t manager, int32_t presenter, void* arg);
    static uint64_t none[16];
    uintptr_t ui = 0;
    if (State() != HF_STATE_SHIP) { Answer(n, 0, "not on the ship (game state %u)", State()); return; }
    if (which != 5 && which != 8 && which != 9 && which != 22) { Answer(n, 0, "menu 5 (armory), 8 (ship management), 9 (acquisitions) or 22 (weapon customization)"); return; }
    if (hf->read(game + 0x347CE28, &ui, 8) || !ui || !hf->code_matches(game + 0x14C0350, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 8b 41 28 49 8b f0 83 e8 01")) { Answer(n, 0, "the ship's screens were not found"); return; }
    memset(none, 0, sizeof none);
    ((OpenFn)(game + 0x14C0350))(ui + 0x4288, which, none);
    Answer(n, 1, "screen %d asked for", which);
}
/* "title": on to the ship with no key pressed: what the title screen's update (0xAD7CB0) does itself at a key press
 * (0xAD6A90, for the first controller), called from inside that update */
static volatile LONG g_title;
static void (*g_titleOrig)(uint8_t* screen, float dt);
static void TitleUpdate(uint8_t* screen, float dt)
{
    g_titleOrig(screen, dt);
    if (!g_title || screen[0x11] || !screen[0x144]) return;
    InterlockedExchange(&g_title, 0);
    if (*(int32_t*)(screen + 0x140) == -1) *(int32_t*)(screen + 0x140) = 0;
    ((void (*)(uint8_t*))(game + 0xAD6A90))(screen);
}
/* "sky": the native weather event running now (the game keeps at most one) */
static void Sky(unsigned long long n)
{
    uintptr_t wc = Pointer(game + 0x33267D8), d = wc ? Pointer(wc + 0x38) : 0;
    uint8_t id[24] = {0};
    uint32_t v[7] = {0};
    float p[2];
    if (!wc || !ReadAt(wc + 0x40, v, sizeof v)) { Answer(n, 0, "no weather control"); return; }
    if (d) ReadAt(d, id, sizeof id);
    memcpy(p, &v[2], 4);
    memcpy(p + 1, &v[5], 4);
    Answer(n, 1, "weather events %d (host %d); entity %u resource %016llx; active %u progress %.3f last %u state %u time %.3f", Int(wc + 8), Int(wc + 0xC), d ? Word(id + 8) : 0,
           (unsigned long long)Quad(id), v[1] & 255, (double)p[0], v[3], v[4], (double)p[1]);
}

#include "map.h"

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
        Answer(n, 1, "Game Bridge %s; game build %s; %s; game state %u; session role %u; the game's window %s; %s", VERSION, hf->build_id(),
               g_inMission ? "in a mission" : "not in a mission", State(), (unsigned)s.role, !win ? "not found" : win == RealFront() ? "in front" : "not in front", Front());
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
        if (!vk) { Answer(n, 0, "no such key: %s (a letter, a digit, F1 to F12, SPACE TAB ESC ENTER SHIFT CTRL ALT UP DOWN LEFT RIGHT END CAPS LMB RMB MMB)", a1); return; }
        if (ms < 20) ms = 20;
        if (ms > 10000) ms = 10000;
        for (int i = 0; i < 8; i++) if (!g_held[i].vk) { slot = i; break; }
        if (slot < 0) { Answer(n, 0, "8 keys are held already"); return; }
        KeySend(vk, mouse, 1);
        g_held[slot].vk = vk;
        g_held[slot].mouse = mouse;
        g_held[slot].upAt = g_clock + ms / 1000.0;
        Answer(n, 1, "%s down for %d ms; %s", a1, ms, g_rawOk ? "given to the game itself (its window need not be in front)" : GameWindow() == RealFront() ? "the game's window is in front" : "the game's window is NOT in front (the key goes to whatever is)");
    }
    else if (!strcmp(cmd, "turn"))
    {
        int dx = atoi(a1), dy = atoi(a2);
        BridgeInput in;
        if (!g_winOk) { Answer(n, 0, "Windows' input calls were not found"); return; }
        if (words < 3 || dx < -5000 || dx > 5000 || dy < -5000 || dy > 5000) { Answer(n, 0, "turn <right> <down>, each -5000 to 5000"); return; }
        if (g_rawOk) RawMouseSend(dx, dy, 0, 0, 0);
        else
        {
            if (GameWindow() != RealFront()) { Answer(n, 0, "the game's window is not in front: not moved"); return; }
            memset(&in, 0, sizeof in);
            in.type = 0;
            in.u.mi.dx = dx;
            in.u.mi.dy = dy;
            in.u.mi.flags = 1;
            u_SendInput(1, &in, sizeof in);
        }
        Answer(n, 1, "mouse moved %d right, %d down", dx, dy);
    }
    else if (!strcmp(cmd, "raw"))
    {
        Answer(n, g_rawOk, "input in the background %s: the game read %ld batches (%ld asks for size), %ld single inputs (%ld ours); Windows' own keys %ld, mouse %ld (single: mouse %ld, keys %ld, other %ld); ours put in %ld, waiting %d, lost %ld; told it is in front: %s (%s now); the game asked: front %ld, active %ld, focus %ld, catch pointer %ld, move pointer %ld, where pointer %ld; the person's input blanked %ld; keys asked of Windows: %ld now (%ld for mouse buttons), %ld held; Windows' own raw mouse inputs with a button: %ld",
               g_rawOk ? "on" : "OFF", g_rawCalls, g_rawAsks, g_rawOnes, g_rawOnesOurs, g_rawRealKeys, g_rawRealMouse, g_rawOneType[0], g_rawOneType[1], g_rawOneType[2], g_rawPut, g_rawCount, g_rawLost, g_bgOn ? "when input of ours is under way" : "never", Pretending() ? "yes" : "no", g_seenFg, g_seenActive, g_seenFocus, g_seenClip, g_seenSetPos, g_seenGetPos, g_blanked, g_seenAsync, g_seenAsyncMouse, g_seenKeyState, g_rawRealButtons);
    }
    else if (!strcmp(cmd, "cursor") || !strcmp(cmd, "click") || !strcmp(cmd, "wheel"))
    {
        /* cursor <x> <y>: the menus' pointer to that place in the game's picture, 0..1 across and down (0.5 0.5 the middle);
         * click <x> <y>: there, and the left button; wheel <notches>: the wheel, up positive */
        HWND win = GameWindow();
        RECT r;
        if (!strcmp(cmd, "wheel"))
        {
            if (!g_rawOk) { Answer(n, 0, "input in the background is off"); return; }
            MsgWheel(atoi(a1));
            Answer(n, 1, "wheel %d", atoi(a1));
            return;
        }
        double fx = atof(a1), fy = atof(a2);
        if (words < 3 || fx < 0 || fx > 1 || fy < 0 || fy > 1) { Answer(n, 0, "%s <x> <y>, each 0 to 1 across and down the game's picture", cmd); return; }
        if (!win || !u_PostMessageA || !u_GetClientRect(win, &r)) { Answer(n, 0, "the game's window was not found"); return; }
        int x = (int)(fx * (r.right - 1)), y = (int)(fy * (r.bottom - 1));
        g_pointer.x = x;
        g_pointer.y = y;
        g_rawWin = win;
        PretendFor(1500);
        u_PostMessageA(win, 0x0200, MsgHeld(), (LPARAM)((y << 16) | (x & 0xFFFF)));
        if (!strcmp(cmd, "click"))
        {
            int slot = -1;
            for (int i = 0; i < 8; i++) if (!g_held[i].vk) { slot = i; break; }
            if (slot < 0) { Answer(n, 0, "8 keys are held already"); return; }
            g_click.at = g_clock + 0.10;   /* the pointer first, the button a few frames later */
            g_click.slot = slot;
            g_held[slot].vk = VK_LBUTTON;
            g_held[slot].mouse = 1;
            g_held[slot].upAt = g_clock + 0.22;
        }
        Answer(n, 1, "pointer to %d %d of %ld x %ld%s", x, y, r.right, r.bottom, !strcmp(cmd, "click") ? ", and the left button" : "");
    }
    else if (!strcmp(cmd, "post"))
    {
        /* post <message hex> <wparam hex> [lparam hex]: a window message to the game's window (to learn what it listens to) */
        char a3[32] = "0";
        sscanf(line, "%*s %*s %*s %31s", a3);
        HWND win = GameWindow();
        if (!win || !u_PostMessageA || words < 3) { Answer(n, 0, "post <message> <wparam> [lparam], in hex"); return; }
        g_rawWin = win;
        u_PostMessageA(win, (UINT)strtoul(a1, NULL, 16), (WPARAM)strtoull(a2, NULL, 16), (LPARAM)strtoull(a3, NULL, 16));
        Answer(n, 1, "posted %s %s %s", a1, a2, a3);
    }
    else if (!strcmp(cmd, "pretend"))
    {
        /* pretend <ms>: the game is told its window is in front for that long (0: stop now) */
        if (!g_rawWin) g_rawWin = GameWindow();
        if (atoi(a1) <= 0) InterlockedExchange64(&g_bgUntil, 0); else PretendFor(atoi(a1));
        Answer(n, 1, "the game is told it is in front: %s", Pretending() ? "yes" : "no (or it really is)");
    }
    else if (!strcmp(cmd, "unfocus"))
    {
        /* the front given to the desktop, so the game is in the background (to test input there, or to hand the screen back) */
        HWND (WINAPI* shell)(void) = Proc(LoadLibraryA("user32.dll"), "GetShellWindow");
        HWND to = shell ? shell() : NULL;
        if (!to || RealFront() != GameWindow()) { Answer(n, RealFront() != GameWindow(), "%s (%s)", to ? "the game's window is not in front already" : "the desktop was not found", Front()); return; }
        u_SetForegroundWindow(to);
        Answer(n, 1, "the front given to the desktop (%s)", Front());
    }
    else if (!strcmp(cmd, "via"))
    {
        g_via = atoi(a1) & 7;
        Answer(n, 1, "mouse buttons given by: %s%s%s", g_via & 1 ? "the window's message " : "", g_via & 2 ? "the raw input " : "", g_via & 4 ? "Windows asked directly" : "");
    }
    else if (!strcmp(cmd, "keyreal"))
    {
        /* keyreal <key> [ms]: through Windows itself, as a person's key: only with the game's window really in front */
        int mouse = 0, vk = KeyOf(a1, &mouse), ms = words > 2 ? atoi(a2) : 80, slot = -1;
        if (!vk || GameWindow() != RealFront()) { Answer(n, 0, "%s", vk ? "the game's window is not in front: not sent" : "no such key"); return; }
        for (int i = 0; i < 8; i++) if (!g_real[i].vk) { slot = i; break; }
        if (slot < 0) { Answer(n, 0, "8 keys are held already"); return; }
        KeySendReal(vk, mouse, 1);
        g_real[slot].vk = vk;
        g_real[slot].mouse = mouse;
        g_real[slot].upAt = g_clock + (ms < 20 ? 20 : ms > 10000 ? 10000 : ms) / 1000.0;
        Answer(n, 1, "%s down for %d ms, through Windows", a1, ms);
    }
    else if (!strcmp(cmd, "lua"))
    {
        const char* code = strstr(line, "lua");
        code = code ? code + 3 : "";
        while (*code == ' ' || *code == '\t') code++;
        size_t size = strlen(code);
        while (size && (code[size - 1] == '\r' || code[size - 1] == '\n' || code[size - 1] == ' ')) size--;
        if (!size) { Answer(n, 0, "lua <code>"); return; }
        LuaAsk(n, code, size);
    }
    else if (!strcmp(cmd, "luafile"))
    {
        char path[MAX_PATH];
        static char code[262144];
        for (const char* c = a1; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) { Answer(n, 0, "a name of letters, digits, _ and - (the file is bridge\\lua\\<name>.lua)"); return; }
        if (words < 2) { Answer(n, 0, "luafile <name>"); return; }
        snprintf(path, sizeof path, "%s\\lua\\%s.lua", g_dir, a1);
        FILE* f = fopen(path, "rb");
        if (!f) { Answer(n, 0, "no such file: lua\\%s.lua", a1); return; }
        size_t size = fread(code, 1, sizeof code, f);
        fclose(f);
        if (!size || size == sizeof code) { Answer(n, 0, "%s", size ? "the file is too large (256 KB at most)" : "the file is empty"); return; }
        LuaAsk(n, code, size);
    }
    else if (!strcmp(cmd, "run")) RunSnippet(n, a1);
    else if (!strcmp(cmd, "me"))
    {
        uint32_t me = Me(), unit = MyUnit(), life = 0;
        int32_t hp = 0;
        float p[3] = {0, 0, 0};
        if (!me || !unit) { Answer(n, 0, "no Helldiver yet"); return; }
        UnitNode(unit, 0, p);
        int has = HealthOf(me, &hp, &life);
        Answer(n, 1, "entity %u; health %d%s; life state %u (0 alive); at %.2f %.2f %.2f; in hand: entity %u resource %016llx; %s; safe %s (%ld hits kept off)",
               me, has ? (int)hp : -1, has ? "" : " (no record)", life, (double)p[0], (double)p[1], (double)p[2], g_inHand.avatar == me ? g_inHand.entity : 0,
               (unsigned long long)(g_inHand.avatar == me ? g_inHand.resource : 0), g_inMission ? "in a mission" : "not in a mission", g_safe ? "on" : "off", g_safeHits);
    }
    else if (!strcmp(cmd, "safe"))
    {
        if (words > 1) InterlockedExchange(&g_safe, !strcmp(a1, "on"));
        Answer(n, 1, "safe %s: %s (%ld hits kept off so far)", g_safe ? "on" : "off", g_safe ? "every hit on the Helldiver is cancelled" : "the Helldiver is hurt as usual", g_safeHits);
    }
    else if (!strcmp(cmd, "frames"))
    {
        double secs = words > 1 ? atof(a1) : 5;
        if (g_frames.n) { Answer(n, 0, "frames are being counted already"); return; }
        memset(&g_frames, 0, sizeof g_frames);
        g_frames.n = n;
        g_frames.until = g_clock + (secs < 1 ? 1 : secs > 120 ? 120 : secs);
    }
    else if (!strcmp(cmd, "burst"))
    {
        char a3[32] = "", a4[32] = "";
        int k = 0;
        sscanf(line, "%*s %*s %31s %31s %31s", a2, a3, a4);
        if (!g_shotOk) { Answer(n, 0, "Windows' picture calls were not found"); return; }
        if (g_burst.n || g_shot.busy) { Answer(n, 0, "a screenshot is still being taken"); return; }
        if (words < 2) { Answer(n, 0, "burst <name> [count] [ms between] [width]"); return; }
        memset(&g_burst, 0, sizeof g_burst);
        for (const char* c = a1; *c && k < 40; c++) if ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-') g_burst.name[k++] = *c;
        if (!k) strcpy(g_burst.name, "burst");
        g_burst.left = a2[0] ? atoi(a2) : 8;
        g_burst.left = g_burst.left < 1 ? 1 : g_burst.left > 40 ? 40 : g_burst.left;
        g_burst.gap = (a3[0] ? atoi(a3) : 150) / 1000.0;
        g_burst.width = a4[0] ? atoi(a4) : 640;
        g_burst.width = g_burst.width < 320 ? 320 : g_burst.width > 1920 ? 1920 : g_burst.width;
        g_burst.n = n;
    }
    else if (!strcmp(cmd, "focus"))
    {
        HWND win = GameWindow();
        if (!win) { Answer(n, 0, "the game's window was not found"); return; }
        /* Windows gives the front only to the program the person last used. Joining its input queue for a moment
         * (and a tap of Alt, which counts as input) is the usual way a program is let through. */
        HWND fg = RealFront();
        DWORD them = fg ? u_GetWindowThreadProcessId(fg, NULL) : 0, us = GetCurrentThreadId();
        int joined = them && them != us && u_AttachThreadInput && u_AttachThreadInput(us, them, TRUE);
        KeySendReal(VK_MENU, 0, 1);
        KeySendReal(VK_MENU, 0, 0);
        if (u_BringWindowToTop) u_BringWindowToTop(win);
        u_SetForegroundWindow(win);
        if (joined) u_AttachThreadInput(us, them, FALSE);
        int did = RealFront() == win;
        if (did && u_SetWindowPos) u_SetWindowPos(win, HWND_NOTOPMOST, 0, 0, 0, 0, 0x4013);
        /* refused: the window laid over the others (asked, not waited for) and clicked, as a person would */
        RECT r;
        if (!did && u_SetWindowPos) u_SetWindowPos(win, HWND_TOPMOST, 0, 0, 0, 0, 0x4013);
        if (!did && u_WindowFromPoint && u_SetCursorPos && u_ClientToScreen && u_GetClientRect(win, &r))
            for (int i = 0; i < 63; i++)
            {
                POINT at = {r.right * (1 + i % 9) / 10, r.bottom * (1 + i / 9) / 8};
                if (!u_ClientToScreen(win, &at) || u_WindowFromPoint(at) != win) continue;
                u_SetCursorPos(at.x, at.y);
                KeySendReal(VK_LBUTTON, 1, 1);
                KeySendReal(VK_LBUTTON, 1, 0);
                Answer(n, 1, "clicked the game's window at %ld %ld; ask again (%s)", at.x, at.y, Front());
                return;
            }
        Answer(n, did, "%s (%s)", did ? "the game's window is in front" : "Windows refused to bring the game's window to the front", Front());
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
    else if (!strcmp(cmd, "trace"))
    {
        const char* what = a1;
        if (!strcmp(what, "on")) { TraceInstall(); InterlockedExchange(&g_traceOn, 1); }
        else if (!strcmp(what, "off")) InterlockedExchange(&g_traceOn, 0);
        char counts[1600];
        int len = 0;
        for (int i = 0; i < TRACE_N && len < (int)sizeof counts - 80; i++)
            if (g_traceCount[i]) len += snprintf(counts + len, sizeof counts - len, "%s%s %ld", len ? "; " : "", kTrace[i].name, (long)g_traceCount[i]);
        Answer(n, 1, "trace %s (%d hooked); calls so far: %s", g_traceOn ? "on" : "off", g_traceHooked, len ? counts : "none");
    }
    else if (MapDo(n, cmd, a1, a2, line)) ;
    else if (!strcmp(cmd, "mission")) Mission(n, line);
    else if (!strcmp(cmd, "mem")) Mem(n, line);
    else if (!strcmp(cmd, "sky")) Sky(n);
    else if (!strcmp(cmd, "menu")) Menu(n, atoi(a1));
    else if (!strcmp(cmd, "title"))
    {
        if (State() != HF_STATE_TITLE) { Answer(n, 0, "not on the title screen (game state %u)", State()); return; }
        if (!g_titleOrig && hf->hook(self, game + 0xAD7CB0, (void*)TitleUpdate, (void**)&g_titleOrig)) { Answer(n, 0, "the title screen could not be hooked"); return; }
        InterlockedExchange(&g_title, 1);
        Answer(n, 1, "going on to the ship");
    }
    else if (!strcmp(cmd, "find"))
    {
        g_find.want = strtoull(a1, NULL, 16);
        if (!g_find.want || InterlockedCompareExchange(&g_find.state, 1, 0)) { Answer(n, 0, "find <value hex>, one at a time"); return; }
        g_find.n = n;
        HANDLE th = CreateThread(NULL, 0, FindThread, NULL, 0, NULL);
        if (!th) { InterlockedExchange(&g_find.state, 0); Answer(n, 0, "its thread could not start"); return; }
        CloseHandle(th);
    }
    else if (!strcmp(cmd, "foe"))
    {
        float right = 0;
        sscanf(line, "%*s %*s %*s %f", &right);
        if (words < 3) { Answer(n, 0, "foe <resource hex> <m ahead> [m right]"); return; }
        Foe(n, strtoull(a1, NULL, 16), (float)atof(a2), right);
    }
    else if (!strcmp(cmd, "aim"))
    {
        float secs = 3;
        sscanf(line, "%*s %*s %*s %f", &secs);
        g_aim.e = words > 1 ? (uint32_t)strtoul(a1, NULL, 10) : 0;
        g_aim.up = words > 2 ? (float)atof(a2) : 1;
        g_aim.until = g_clock + (secs > 0 && secs < 60 ? secs : 3);
        Answer(n, 1, "aiming at entity %u, %.1f m over its feet, for %.1f s", g_aim.e, (double)g_aim.up, (double)secs);
    }
    else if (!strcmp(cmd, "load"))
    {
        uint64_t pk[2];
        HfFn_RequestPackages request = hf_fn_RequestPackages(self);
        void* sys = hf_global_PackageSystem(self);
        if (!request || !sys || !EnemyPackages(strtoull(a1, NULL, 16), pk)) { Answer(n, 0, "no packages known for %s", a1); return; }
        for (int k = 0; k < 2; k++) if (pk[k]) request(sys, &pk[k], 1);
        Answer(n, 1, "asked for %016llx %016llx (give it a few seconds)", (unsigned long long)pk[0], (unsigned long long)pk[1]);
    }
    else if (!strcmp(cmd, "boom"))
    {
        uint32_t e = (uint32_t)strtoul(a2, NULL, 10);
        uint8_t id[24];
        float up = 0, at[3];
        sscanf(line, "%*s %*s %*s %f", &up);
        if (words < 3 || !(DescriptorAsk(e, id) || Descriptor(e, id)) || !UnitNode(Word(id + 12), 0, at)) { Answer(n, 0, "boom <explosion type> <entity> [m over its feet]: no such entity"); return; }
        at[2] += up;
        int did = hf->spawn_explosion(self, (uint32_t)strtoul(a1, NULL, 10), at);
        Answer(n, did != 0, "explosion %s at %.1f %.1f %.1f: %d", a1, (double)at[0], (double)at[1], (double)at[2], did);
    }
    else if (!strcmp(cmd, "hp"))
    {
        uint32_t e = (uint32_t)strtoul(a1, NULL, 10), life = 0;
        int32_t hp = 0;
        if (HealthOf(e, &hp, &life)) Answer(n, 1, "entity %u: health %d, life state %u (0 alive)", e, (int)hp, life);
        else Answer(n, 0, "entity %u has no health record", e);
    }
    else if (!strcmp(cmd, "hits"))
    {
        InterlockedExchange(&g_hitsOn, !strcmp(a1, "on"));
        Answer(n, 1, "hits %s", g_hitsOn ? "on" : "off");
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
    AimFrame();
    ShotFrame();
    BurstFrame();
    FramesFrame();
    FindFrame();
    TraceDrain();
    MapFrame();
    MapGoFrame();
    if (g_clock >= aliveAt) { aliveAt = g_clock + 2; Alive(); }
    if (g_clock >= pollAt) { pollAt = g_clock + 0.2; Poll(); }
}

static void OnMission(HfMod* mod, const HfStateEvent* e, void* user) { g_inMission = user != NULL; }
static void OnPlayer(HfMod* mod, const HfPlayerEvent* e, void* user)
{
    if (e && e->local && e->entity) InterlockedExchange(&g_me, (LONG)e->entity);
}

/* the weapon event names the Helldiver itself (the spawn event's entity had no record when a mission was started here) */
static void OnWeapon(HfMod* mod, const HfWeaponEvent* w, void* user)
{
    if (w) { g_inHand.entity = w->entity; g_inHand.resource = w->resource; g_inHand.avatar = w->avatar; }
    if (w && w->avatar) InterlockedExchange(&g_me, (LONG)w->avatar);
}

/* game.dll may load after the mods do */
static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    game = (uintptr_t)GetModuleHandleA("game.dll");
    exe = (uintptr_t)GetModuleHandleA(NULL);
    KbOffInstall();
    MapInstall();
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, session) + sizeof api->session || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    char local[MAX_PATH - 64], path[MAX_PATH + 16];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (!len || len >= sizeof local) { Log("Game Bridge " VERSION ": no LOCALAPPDATA: off"); return 0; }
    snprintf(g_dir, sizeof g_dir, "%s\\HellForgeMods", local);
    CreateDirectoryA(g_dir, NULL);
    snprintf(g_dir, sizeof g_dir, "%s\\HellForgeMods\\bridge", local);
    CreateDirectoryA(g_dir, NULL);
    snprintf(path, sizeof path, "%s\\shots", g_dir);
    CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%s\\mem", g_dir);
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
    RawInstall();
    LuaInstall();
    if (api->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL)) Log("the game's start is not heard: most commands fail");
    hf_on_mission_start(mod, OnMission, (void*)1, 0);
    hf_on_mission_end(mod, OnMission, NULL, 0);
    hf_on_player_spawn(mod, OnPlayer, NULL, 0);
    hf_on_weapon(mod, OnWeapon, NULL, 0);
    hf_on_damage(mod, OnDamage, NULL, 0);
    hf_on_damage_pre(mod, OnDamagePre, NULL, 0);
    hf_on_explosion(mod, OnExplosion, NULL, 0);
    hf_on_kill(mod, OnKill, NULL, 0);
    if (!api->on_game_thread(mod, Tick, NULL)) Log("no game-thread update: the bridge does nothing");
    return 0;
}
