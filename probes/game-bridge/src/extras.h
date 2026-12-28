/* ---- 0.10.0: C snippets, the Helldiver's state, a safe Helldiver, frame times, screenshot bursts -------------------- */

/* -- run <name>: a small DLL's function run in the game (bridge\run\<name>.dll), to try a call without a restart.
 * The DLL exports
 *     int bridge_run(const HfApi* hf, HfMod* mod, uintptr_t game, char* out, int room);
 * (hf and mod are the bridge's own, so everything a mod may call is there; game is game.dll's base; out is its answer,
 * a C string of at most room bytes; the return value is answered too). It is loaded, called once on the game's thread
 * and unloaded. A fault inside it (a bad pointer, a bad instruction, a division by zero) is caught: the call is left
 * and the fault answered. That cannot undo what the code did before the fault, and a hook the snippet set would point
 * at unloaded code: a snippet calls and reads, it does not hook. */
typedef int (*BridgeRun)(const HfApi*, HfMod*, uintptr_t, char*, int);
/* Leaving a faulted call: the thread's registers as they were just before the call (RtlCaptureContext) are put back by
 * the fault handler, so the thread goes on from there a second time, with g_runFaulted set. (Not the compiler's
 * setjmp: built in, it keeps too few registers; this keeps them all. The debug registers are left alone: HellForge's
 * hooks live there.) */
static CONTEXT g_runBack;
static volatile LONG g_runOn, g_runFaulted;
static DWORD g_runThread, g_runCode;
static uintptr_t g_runAt, g_runTouched;
static LONG CALLBACK RunFault(EXCEPTION_POINTERS* x)
{
    DWORD c = x->ExceptionRecord->ExceptionCode;
    CONTEXT* k = x->ContextRecord;
    if (!g_runOn || GetCurrentThreadId() != g_runThread) return EXCEPTION_CONTINUE_SEARCH;
    if (c != 0xC0000005 && c != 0xC000001D && c != 0xC0000094 && c != 0xC0000096 && c != 0xC0000095 && c != 0x80000003 && c != 0xC000008E) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedExchange(&g_runOn, 0);
    g_runCode = c;
    g_runAt = (uintptr_t)x->ExceptionRecord->ExceptionAddress;
    g_runTouched = c == 0xC0000005 && x->ExceptionRecord->NumberParameters > 1 ? (uintptr_t)x->ExceptionRecord->ExceptionInformation[1] : 0;
    InterlockedExchange(&g_runFaulted, 1);
    k->Rax = g_runBack.Rax; k->Rcx = g_runBack.Rcx; k->Rdx = g_runBack.Rdx; k->Rbx = g_runBack.Rbx;
    k->Rsp = g_runBack.Rsp; k->Rbp = g_runBack.Rbp; k->Rsi = g_runBack.Rsi; k->Rdi = g_runBack.Rdi;
    k->R8 = g_runBack.R8; k->R9 = g_runBack.R9; k->R10 = g_runBack.R10; k->R11 = g_runBack.R11;
    k->R12 = g_runBack.R12; k->R13 = g_runBack.R13; k->R14 = g_runBack.R14; k->R15 = g_runBack.R15;
    k->Rip = g_runBack.Rip;
    k->EFlags = g_runBack.EFlags;
    k->MxCsr = g_runBack.MxCsr;
    k->FltSave.MxCsr = g_runBack.FltSave.MxCsr;
    k->FltSave.ControlWord = g_runBack.FltSave.ControlWord;
    memcpy(&k->Xmm6, &g_runBack.Xmm6, 10 * sizeof k->Xmm6);
    return EXCEPTION_CONTINUE_EXECUTION;
}
static void Where(uintptr_t at, char* out, size_t room)
{
    HMODULE m = NULL;
    char name[MAX_PATH] = "";
    if (GetModuleHandleExA(4 | 2, (LPCSTR)at, &m) && m && GetModuleFileNameA(m, name, sizeof name))
    {
        const char* base = strrchr(name, '\\');
        snprintf(out, room, "%s+0x%llX", base ? base + 1 : name, (unsigned long long)(at - (uintptr_t)m));
    }
    else snprintf(out, room, "0x%llX", (unsigned long long)at);
}
static void RunSnippet(unsigned long long asked, const char* named)
{
    /* (statics: after a fault the call is left by a jump, and only memory is as it was) */
    static char out[4096], path[MAX_PATH], at[160], name[64];
    static PVOID handler;
    static unsigned long long n;
    static HMODULE m;
    static volatile int result;
    static BridgeRun fn;
    n = asked;
    result = 0;
    snprintf(name, sizeof name, "%s", named);
    for (const char* c = name; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) { Answer(n, 0, "a name of letters, digits, _ and - (the file is bridge\\run\\<name>.dll)"); return; }
    if (!*name) { Answer(n, 0, "run <name>"); return; }
    snprintf(path, sizeof path, "%s\\run\\%s.dll", g_dir, name);
    m = LoadLibraryA(path);
    if (!m) { Answer(n, 0, "run\\%s.dll could not be loaded (Windows error %lu)", name, GetLastError()); return; }
    fn = (BridgeRun)(void*)GetProcAddress(m, "bridge_run");
    if (!fn) { FreeLibrary(m); Answer(n, 0, "run\\%s.dll has no bridge_run", name); return; }
    if (!handler) handler = AddVectoredExceptionHandler(1, RunFault);
    out[0] = 0;
    g_runThread = GetCurrentThreadId();
    InterlockedExchange(&g_runFaulted, 0);
    RtlCaptureContext(&g_runBack);      /* after a fault the thread is here again */
    if (!g_runFaulted)
    {
        InterlockedExchange(&g_runOn, 1);
        result = fn(hf, self, game, out, (int)sizeof out - 1);
    }
    InterlockedExchange(&g_runOn, 0);
    out[sizeof out - 1] = 0;
    for (char* c = out; *c; c++) if (*c == '\r' || *c == '\n' || *c == '\t') *c = ' ';
    if (g_runFaulted)
    {
        Where(g_runAt, at, sizeof at);
        Answer(n, 0, "fault %08lX at %s%s%llX; left there (the game goes on; what the code did before the fault stands). Its answer so far: %.700s", g_runCode, at, g_runTouched ? ", touching 0x" : " ", (unsigned long long)g_runTouched, out);
        Log("run %s: fault %08lX at %s", name, g_runCode, at);
        return;                         /* not unloaded: something of it may still be in use */
    }
    FreeLibrary(m);
    Answer(n, 1, "%d: %.1200s", (int)result, out);
}

/* -- the Helldiver: found when the events have not told (on the ship with the window in the background the weapon
 * event does not come, and the spawn event's entity is the player's, not the Helldiver's) */
static uint32_t Me(void)
{
    uint8_t d[24];
    uint32_t me = (uint32_t)g_me;
    static double looked;
    if (me && (DescriptorAsk(me, d) || Descriptor(me, d)) && Quad(d) == AVATAR) return me;
    if (g_clock - looked < 0.5 && looked) return 0;
    looked = g_clock;
    for (uint32_t e = 1; e < 4096; e++)
        if (Descriptor(e, d) && Quad(d) == AVATAR) { InterlockedExchange(&g_me, (LONG)e); return e; }
    return 0;
}

/* -- safe on|off: nothing hurts the Helldiver (every hit on it is cancelled before it lands) */
static volatile LONG g_safe, g_safeHits;
static struct { uint32_t entity, avatar; uint64_t resource; } g_inHand;
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    if (!g_safe || e->cancel || !e->damage.target || e->damage.target != (uint32_t)g_me) return;
    e->cancel = 1;
    InterlockedIncrement(&g_safeHits);
}

/* -- frames <seconds>: how smoothly the game ran for that long */
static struct { unsigned long long n; double until, last, sum, worst; unsigned count, over33, over100; float ms[8192]; } g_frames;
static int FrameCmp(const void* a, const void* b) { float x = *(const float*)a, y = *(const float*)b; return x < y ? 1 : x > y ? -1 : 0; }
static void FramesFrame(void)
{
    LARGE_INTEGER t, f;
    if (!g_frames.n) return;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    double now = (double)t.QuadPart / (double)f.QuadPart;
    if (g_frames.last > 0)
    {
        double ms = (now - g_frames.last) * 1000.0;
        if (g_frames.count < 8192) g_frames.ms[g_frames.count] = (float)ms;
        g_frames.count++;
        g_frames.sum += ms;
        if (ms > g_frames.worst) g_frames.worst = ms;
        g_frames.over33 += ms > 33.4;
        g_frames.over100 += ms > 100.0;
    }
    g_frames.last = now;
    if (g_clock < g_frames.until || !g_frames.count) return;
    unsigned kept = g_frames.count < 8192 ? g_frames.count : 8192, low = kept / 100 ? kept / 100 : 1;
    double lowSum = 0;
    qsort(g_frames.ms, kept, sizeof g_frames.ms[0], FrameCmp);
    for (unsigned i = 0; i < low; i++) lowSum += g_frames.ms[i];
    Answer(g_frames.n, 1, "%u frames in %.1f s: %.1f fps on average (%.2f ms), 1%% low %.1f fps, worst frame %.1f ms, over 33 ms: %u, over 100 ms: %u",
           g_frames.count, g_frames.sum / 1000.0, 1000.0 * g_frames.count / g_frames.sum, g_frames.sum / g_frames.count, 1000.0 / (lowSum / low), g_frames.worst, g_frames.over33, g_frames.over100);
    g_frames.n = 0;
}

/* -- burst <name> <count> <ms> [width]: screenshots one after another, for an effect or an animation */
static void BurstFrame(void)
{
    if (!g_burst.n || g_shot.busy || g_clock < g_burst.next) return;
    if (!g_burst.left)
    {
        Answer(g_burst.n, g_burst.taken > 0, "%d pictures, shots\\%llu-%s-01.jpg to -%02d.jpg%s", g_burst.taken, g_burst.n, g_burst.name, g_burst.taken, g_burst.failed ? " (some failed)" : "");
        g_burst.n = 0;
        return;
    }
    g_burst.left--;
    g_burst.taken++;
    g_burst.next = g_clock + g_burst.gap;
    g_shot.n = 0;                       /* not answered one by one */
    g_shot.win = GameWindow();
    g_shot.width = g_burst.width;
    g_shot.since = g_clock;
    snprintf(g_shot.file, sizeof g_shot.file, "%s\\shots\\%llu-%s-%02d.jpg", g_dir, g_burst.n, g_burst.name, g_burst.taken);
    InterlockedExchange(&g_shot.busy, 1);
    HANDLE th = CreateThread(NULL, 0, ShotThread, NULL, 0, NULL);
    if (!th) { InterlockedExchange(&g_shot.busy, 0); g_burst.failed++; g_burst.taken--; g_burst.left = 0; return; }
    CloseHandle(th);
}
