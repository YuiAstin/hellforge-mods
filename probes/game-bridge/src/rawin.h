/* ---- input with the game's window not in front ------------------------------------------------------------------
 * The game reads its keys and mouse in batches from Windows (GetRawInputBuffer), and Windows only fills those for the
 * window in front. This puts the bridge's own keys, mouse buttons and mouse moves into each batch the game reads, so
 * they arrive whatever window is in front and nothing is sent to the person's other programs.
 * The pointer of the menus is another matter (the game takes it from the window's mouse messages): "cursor" posts one. */
typedef struct { uint32_t type, size; HANDLE device; uintptr_t wparam; } RawHead;                                                  /* 24 bytes */
typedef struct { RawHead h; uint16_t make, flags, reserved, vkey; uint32_t message, extra; } RawKey;                                /* 40 */
typedef struct { RawHead h; uint16_t flags, pad, buttonFlags, buttonData; uint32_t rawButtons; int32_t x, y; uint32_t extra; } RawMouse;   /* 48 */
typedef struct { HANDLE device; uint32_t type; } RawDevice;

#define RAW_OURS(seq) ((uintptr_t)0x47420000 | ((seq) & 0xFFFF))   /* the handle of an input of ours, in the message that announces it */
#define RAW_IS_OURS(h) (((uintptr_t)(h) & ~(uintptr_t)0xFFFF) == 0x47420000)
static UINT (WINAPI* g_rawOrig)(void*, UINT*, UINT);
static UINT (WINAPI* g_rawOneOrig)(HANDLE, UINT, void*, UINT*, UINT);
static volatile LONG g_rawOnes, g_rawOnesOurs, g_rawOneType[3], g_rawRealButtons;
static HWND GameWindow(void);
static UINT (WINAPI* u_GetRawInputDeviceList)(RawDevice*, UINT*, UINT);
static CRITICAL_SECTION g_rawLock;
static int g_rawOk;
/* every reader of the window's messages gets the same input for the same handle (the game is not the only one: an
 * overlay such as ReShade reads them first), so an input stays here until 256 newer ones have come */
static struct { uint32_t seq; int mouse; RawKey k; RawMouse m; } g_rawQ[256];
static uint32_t g_rawSeq;
static int g_rawCount;   /* kept for the batch read, which this game does not use */
static HANDLE g_rawKeyboard, g_rawMouse;
static volatile LONG g_rawCalls, g_rawAsks, g_rawRealKeys, g_rawRealMouse, g_rawPut, g_rawLost;


/* The game takes no input while its window is not the one in front. For as long as input of ours is under way (and a
 * moment after), the game is told that its window is in front, and for that time:
 *   - what the person types and moves in their other programs, which Windows also hands the game, is blanked;
 *   - the game may not catch or move the real mouse pointer; asked where the pointer is, it gets the bridge's own. */
static HWND (WINAPI* g_fgOrig)(void);
static HWND (WINAPI* g_activeOrig)(void);
static HWND (WINAPI* g_focusOrig)(void);
static BOOL (WINAPI* g_clipOrig)(const RECT*);
static BOOL (WINAPI* g_setPosOrig)(int, int);
static BOOL (WINAPI* g_getPosOrig)(POINT*);
static HWND g_rawWin;
static volatile LONGLONG g_bgUntil;          /* GetTickCount64 until which the game is told it is in front */
static volatile LONG g_bgOn = 1, g_seenFg, g_seenActive, g_seenFocus, g_seenClip, g_seenSetPos, g_seenGetPos, g_blanked;
static POINT g_pointer = {-1, -1};           /* the bridge's pointer, in the game's picture */
static HWND RealFront(void) { return g_fgOrig ? g_fgOrig() : u_GetForegroundWindow ? u_GetForegroundWindow() : NULL; }
/* 1 while the game is being told a front it does not have */
static int Pretending(void)
{
    if (!g_bgOn || !g_rawWin || (LONGLONG)GetTickCount64() > g_bgUntil) return 0;
    return RealFront() != g_rawWin;
}
/* In play the game takes the mouse's buttons only while its window counts as the active one, which Windows tells a
 * window by message: told so when input of ours begins, and told the truth again when it ends (BackFrame). */
static BOOL (WINAPI* u_PostMessageA)(HWND, UINT, WPARAM, LPARAM);
static volatile LONG g_actOn;
static void PretendFor(int ms)
{
    LONGLONG t = (LONGLONG)GetTickCount64() + ms;
    if (t > g_bgUntil) InterlockedExchange64(&g_bgUntil, t);
    if (g_bgOn && g_rawWin && u_PostMessageA && RealFront() != g_rawWin && !InterlockedExchange(&g_actOn, 1))
    {
        u_PostMessageA(g_rawWin, 0x001C, 1, 0);   /* the program is the active one */
        u_PostMessageA(g_rawWin, 0x0006, 1, 0);   /* the window is */
        u_PostMessageA(g_rawWin, 0x0007, 0, 0);   /* and has the keyboard */
    }
}
/* every frame: shortly before the pretence ends, the window is told it is not the active one (unless it really is by now) */
static void BackFrame(void)
{
    if (!g_actOn || (LONGLONG)GetTickCount64() < g_bgUntil - 250) return;
    InterlockedExchange(&g_actOn, 0);
    if (!g_rawWin || !u_PostMessageA || RealFront() == g_rawWin) return;
    u_PostMessageA(g_rawWin, 0x0008, 0, 0);
    u_PostMessageA(g_rawWin, 0x0006, 0, 0);
    u_PostMessageA(g_rawWin, 0x001C, 0, 0);
}
static HWND WINAPI FgDetour(void) { InterlockedIncrement(&g_seenFg); return Pretending() ? g_rawWin : g_fgOrig(); }
static HWND WINAPI ActiveDetour(void) { InterlockedIncrement(&g_seenActive); return Pretending() ? g_rawWin : g_activeOrig(); }
static HWND WINAPI FocusDetour(void) { InterlockedIncrement(&g_seenFocus); return Pretending() ? g_rawWin : g_focusOrig(); }
static BOOL WINAPI ClipDetour(const RECT* r) { InterlockedIncrement(&g_seenClip); return Pretending() ? TRUE : g_clipOrig(r); }
static BOOL WINAPI SetPosDetour(int x, int y) { InterlockedIncrement(&g_seenSetPos); return Pretending() ? TRUE : g_setPosOrig(x, y); }
static BOOL WINAPI GetPosDetour(POINT* p)
{
    InterlockedIncrement(&g_seenGetPos);
    if (!p || !Pretending()) return g_getPosOrig(p);
    RECT r;
    POINT at = g_pointer;
    if (at.x < 0 && u_GetClientRect(g_rawWin, &r)) { at.x = r.right / 2; at.y = r.bottom / 2; }
    if (u_ClientToScreen) u_ClientToScreen(g_rawWin, &at);
    *p = at;
    return TRUE;
}
/* what the game may ask Windows about a key or a button directly */
static SHORT (WINAPI* g_asyncOrig)(int);
static SHORT (WINAPI* g_keyStateOrig)(int);
static uint8_t g_vkHeld[256];                /* ours, held now */
static volatile LONG g_seenAsync, g_seenKeyState, g_seenAsyncMouse;
static int VkOurs(int vk)
{
    if (vk < 0 || vk > 255) return 0;
    if (g_vkHeld[vk]) return 1;
    if (vk == VK_SHIFT) return g_vkHeld[VK_LSHIFT];
    if (vk == VK_CONTROL) return g_vkHeld[VK_LCONTROL];
    if (vk == VK_MENU) return g_vkHeld[VK_LMENU];
    return 0;
}
static SHORT WINAPI AsyncDetour(int vk)
{
    InterlockedIncrement(&g_seenAsync);
    if (vk >= 1 && vk <= 6) InterlockedIncrement(&g_seenAsyncMouse);
    if (VkOurs(vk)) return (SHORT)0x8001;
    return Pretending() ? 0 : g_asyncOrig(vk);      /* not the person's own keys, meant for another program */
}
static SHORT WINAPI KeyStateDetour(int vk)
{
    InterlockedIncrement(&g_seenKeyState);
    if (VkOurs(vk)) return (SHORT)0x8000;
    return Pretending() ? 0 : g_keyStateOrig(vk);
}
static void RawDevices(void)
{
    RawDevice list[32];
    UINT n = 32;
    if (!u_GetRawInputDeviceList) return;
    UINT got = u_GetRawInputDeviceList(list, &n, sizeof list[0]);
    if (got == (UINT)-1) return;
    for (UINT i = 0; i < got && i < 32; i++)
    {
        if (list[i].type == 1 && !g_rawKeyboard) g_rawKeyboard = list[i].device;
        if (list[i].type == 0 && !g_rawMouse) g_rawMouse = list[i].device;
    }
}
static void RawPush(int mouse, const RawKey* k, const RawMouse* m)
{
    EnterCriticalSection(&g_rawLock);
    uint32_t seq = ++g_rawSeq;
    int at = (int)(seq % 256);
    g_rawQ[at].seq = seq;
    g_rawQ[at].mouse = mouse;
    if (mouse) { g_rawQ[at].m = *m; g_rawQ[at].m.h.device = g_rawMouse; }
    else { g_rawQ[at].k = *k; g_rawQ[at].k.h.device = g_rawKeyboard; }
    LeaveCriticalSection(&g_rawLock);
    /* the game reads an input when Windows tells its window that one came: told here, as none came from Windows */
    if (!g_rawWin) g_rawWin = GameWindow();
    PretendFor(1500);
    if (g_rawWin && u_PostMessageA) u_PostMessageA(g_rawWin, 0x00FF, 0, (LPARAM)RAW_OURS(seq));
}
static void RawKeySend(int vk, int down)
{
    RawKey k;
    memset(&k, 0, sizeof k);
    k.h.type = 1;
    k.h.size = sizeof k;
    k.make = (uint16_t)u_MapVirtualKeyA((UINT)vk, 0);
    k.flags = (uint16_t)((down ? 0 : 1) | (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_END ? 2 : 0));
    k.vkey = (uint16_t)(vk == VK_LSHIFT ? VK_SHIFT : vk == VK_LCONTROL ? VK_CONTROL : vk == VK_LMENU ? VK_MENU : vk);
    k.message = down ? 0x100 : 0x101;
    RawPush(0, &k, NULL);
}
/* button: 1 left, 2 right, 3 middle (0: none); wheel in notches */
static void RawMouseSend(int dx, int dy, int button, int down, int wheel)
{
    static const uint16_t flag[4][2] = {{0, 0}, {0x0002, 0x0001}, {0x0008, 0x0004}, {0x0020, 0x0010}};   /* up, down */
    RawMouse m;
    memset(&m, 0, sizeof m);
    m.h.type = 0;
    m.h.size = sizeof m;
    m.x = dx;
    m.y = dy;
    if (button >= 1 && button <= 3) m.buttonFlags = flag[button][down ? 1 : 0];
    if (wheel) { m.buttonFlags |= 0x0400; m.buttonData = (uint16_t)(int16_t)(wheel * 120); }
    RawPush(1, NULL, &m);
}
static UINT WINAPI RawBufferDetour(void* data, UINT* size, UINT header)
{
    if (data) InterlockedIncrement(&g_rawCalls); else InterlockedIncrement(&g_rawAsks);
    return g_rawOrig(data, size, header);   /* counted only: this game reads its input one at a time */
}
/* the game may also read the one input a message announces: ours is given whole from the queue */
static void RawWho(const char* tag, void* ret, UINT what, void* data, UINT* size, UINT header)
{
    static volatile LONG said[2];
    int ours = tag[0] == 'o';
    if (InterlockedIncrement(&said[ours]) > 10) return;
    HMODULE m = NULL;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(4 | 2, ret, &m) && m) GetModuleFileNameA(m, name, sizeof name);
    const char* base = strrchr(name, '\\');
    Log("raw read (%s): from %s+0x%llX, what %X, data %s, size %u, header %u", tag, base ? base + 1 : name, (unsigned long long)((uintptr_t)ret - (uintptr_t)m), what, data ? "yes" : "no", size ? *size : 0, header);
}
static UINT WINAPI RawOneDetour(HANDLE input, UINT what, void* data, UINT* size, UINT header)
{
    InterlockedIncrement(&g_rawOnes);
    RawWho(RAW_IS_OURS(input) ? "ours" : "Windows'", __builtin_return_address(0), what, data, size, header);
    if (!RAW_IS_OURS(input))
    {
        UINT got = g_rawOneOrig(input, what, data, size, header);
        if (data && what == 0x10000003 && got != (UINT)-1 && got >= sizeof(RawHead)) { uint32_t t = ((RawHead*)data)->type; InterlockedIncrement(&g_rawOneType[t < 3 ? t : 2]); if (t == 1) g_rawKeyboard = ((RawHead*)data)->device; if (t == 0) { g_rawMouse = ((RawHead*)data)->device; if (got >= sizeof(RawMouse) && ((RawMouse*)data)->buttonFlags) InterlockedIncrement(&g_rawRealButtons); } }
        if (data && what == 0x10000003 && got != (UINT)-1 && got >= sizeof(RawHead) && Pretending())
        {
            /* the person's own typing or mouse, meant for another program: a key that is no key, a mouse that did not move */
            RawHead* h = data;
            if (h->type == 1 && got >= sizeof(RawKey)) { RawKey* k = data; k->make = 0; k->vkey = 0xFF; k->flags = 1; k->message = 0x101; }
            else if (h->type == 0 && got >= sizeof(RawMouse)) { RawMouse* m = data; m->flags = 0; m->buttonFlags = 0; m->buttonData = 0; m->rawButtons = 0; m->x = 0; m->y = 0; }
            InterlockedIncrement(&g_blanked);
        }
        return got;
    }
    InterlockedIncrement(&g_rawOnesOurs);
    UINT out = (UINT)-1;
    EnterCriticalSection(&g_rawLock);
    int at = -1;
    for (int i = 0; i < 256; i++) if (g_rawQ[i].seq && RAW_OURS(g_rawQ[i].seq) == (uintptr_t)input && g_rawSeq - g_rawQ[i].seq < 256) { at = i; break; }
    if (at >= 0 && size && header == sizeof(RawHead))
    {
        RawHead* h = g_rawQ[at].mouse ? &g_rawQ[at].m.h : &g_rawQ[at].k.h;
        UINT need = what == 0x10000005 ? sizeof(RawHead) : h->size;
        if (!data) { *size = need; out = 0; }
        else if (*size >= need) { memcpy(data, h, need); out = need; InterlockedIncrement(&g_rawPut); }
        else *size = need;
    }
    LeaveCriticalSection(&g_rawLock);
    return out;
}
/* ---- keys, buttons, the wheel and the menus' pointer: the window's own messages --------------------------------------
 * The game takes these from the messages Windows sends its window (only the mouse's movement comes the other way), so
 * they are posted to the window, in front or not. */
static int g_via = 7;      /* test switch: which ways a mouse button is given (1 message, 2 raw, 4 asked of Windows) */
static int g_msgButtons;   /* held now: 1 left, 2 right, 0x10 middle (as Windows names them in a mouse message) */
static WPARAM MsgHeld(void) { return (WPARAM)g_msgButtons; }
static LPARAM MsgAt(void)
{
    RECT r;
    POINT at = g_pointer;
    if (at.x < 0 && g_rawWin && u_GetClientRect(g_rawWin, &r)) { at.x = r.right / 2; at.y = r.bottom / 2; }
    return (LPARAM)(((at.y & 0xFFFF) << 16) | (at.x & 0xFFFF));
}
static void MsgKey(int vk, int down)
{
    int ext = vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_END;
    uint32_t scan = u_MapVirtualKeyA((UINT)vk, 0) & 0xFF;
    WPARAM key = (WPARAM)(vk == VK_LSHIFT ? VK_SHIFT : vk == VK_LCONTROL ? VK_CONTROL : vk == VK_LMENU ? VK_MENU : vk);
    if (!g_rawWin) g_rawWin = GameWindow();
    PretendFor(1500);
    if (vk > 0 && vk < 256) g_vkHeld[vk] = (uint8_t)(down != 0);
    if (g_rawWin) u_PostMessageA(g_rawWin, down ? 0x0100 : 0x0101, key, (LPARAM)(1u | (scan << 16) | (ext ? 1u << 24 : 0) | (down ? 0 : 0xC0000000u)));
}
static void MsgButton(int button, int down)
{
    static const struct { UINT down, up; int held; } k[4] = {{0, 0, 0}, {0x0201, 0x0202, 1}, {0x0204, 0x0205, 2}, {0x0207, 0x0208, 0x10}};
    if (button < 1 || button > 3) return;
    if (!g_rawWin) g_rawWin = GameWindow();
    PretendFor(1500);
    if (down) g_msgButtons |= k[button].held; else g_msgButtons &= ~k[button].held;
    /* given every way the game may take a button: its window's message, Windows asked directly, and with the mouse's movement */
    if (g_via & 4) g_vkHeld[button == 1 ? VK_LBUTTON : button == 2 ? VK_RBUTTON : VK_MBUTTON] = (uint8_t)(down != 0);
    if (g_via & 2) RawMouseSend(0, 0, button, down, 0);
    if ((g_via & 1) && g_rawWin) u_PostMessageA(g_rawWin, down ? k[button].down : k[button].up, MsgHeld(), MsgAt());
}
static void MsgWheel(int notches)
{
    POINT at = g_pointer;
    RECT r;
    if (!g_rawWin) g_rawWin = GameWindow();
    if (!g_rawWin) return;
    if (at.x < 0 && u_GetClientRect(g_rawWin, &r)) { at.x = r.right / 2; at.y = r.bottom / 2; }
    if (u_ClientToScreen) u_ClientToScreen(g_rawWin, &at);
    PretendFor(1500);
    u_PostMessageA(g_rawWin, 0x020A, (WPARAM)(((uint32_t)(uint16_t)(int16_t)(notches * 120) << 16) | (uint32_t)g_msgButtons), (LPARAM)(((at.y & 0xFFFF) << 16) | (at.x & 0xFFFF)));
}
static void RawInstall(void)
{
    HMODULE u = LoadLibraryA("user32.dll");
    uintptr_t at = (uintptr_t)Proc(u, "GetRawInputBuffer");
    u_GetRawInputDeviceList = Proc(u, "GetRawInputDeviceList");
    u_PostMessageA = Proc(u, "PostMessageA");
    InitializeCriticalSection(&g_rawLock);
    RawDevices();
    if (!at || !u_MapVirtualKeyA) { Log("input in the background: Windows' batch read was not found; keys go through the window in front"); return; }
    if (hf->hook(self, at, (void*)RawBufferDetour, (void**)&g_rawOrig)) { Log("input in the background: the batch read could not be hooked; keys go through the window in front"); return; }
    uintptr_t one = (uintptr_t)Proc(u, "GetRawInputData");
    if (!one || hf->hook(self, one, (void*)RawOneDetour, (void**)&g_rawOneOrig)) Log("input in the background: the single read could not be hooked");
    static const struct { const char* name; void* detour; void** orig; } k[] = {
        {"GetForegroundWindow", (void*)FgDetour, (void**)&g_fgOrig}, {"GetActiveWindow", (void*)ActiveDetour, (void**)&g_activeOrig}, {"GetFocus", (void*)FocusDetour, (void**)&g_focusOrig},
        {"GetAsyncKeyState", (void*)AsyncDetour, (void**)&g_asyncOrig}, {"GetKeyState", (void*)KeyStateDetour, (void**)&g_keyStateOrig},
        {"ClipCursor", (void*)ClipDetour, (void**)&g_clipOrig}, {"SetCursorPos", (void*)SetPosDetour, (void**)&g_setPosOrig}, {"GetCursorPos", (void*)GetPosDetour, (void**)&g_getPosOrig},
    };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
    {
        uintptr_t f = (uintptr_t)Proc(u, k[i].name);
        if (!f || hf->hook(self, f, k[i].detour, k[i].orig)) { *k[i].orig = NULL; Log("input in the background: %s could not be hooked", k[i].name); }
    }
    if (!g_clipOrig || !g_setPosOrig) { InterlockedExchange(&g_bgOn, 0); Log("input in the background: the game is not told it is in front (it could take the real mouse)"); }
    g_rawOk = 1;
    Log("input in the background: ready (keyboard %p, mouse %p)", (void*)g_rawKeyboard, (void*)g_rawMouse);
}
