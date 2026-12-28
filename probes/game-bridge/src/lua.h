/* ---- Lua in the game -----------------------------------------------------------------------------------------------
 * The engine's scripts run in lua51.dll, which names its functions. A command's Lua code is run in the game's own Lua
 * state: the state is taken from a call the game itself makes (lua_pcall, hooked), on the game's thread, right after
 * the game's outermost call has returned, so nothing of the game's is on the way. The code runs protected: an error is
 * answered, not thrown into the game. The idea of running Lua for tests is the Bingus Development Harness's
 * (CowboyBingus); this is our own code for it.
 *
 *   lua <code>        one line; an expression is answered with its values ("lua stingray.Application.build()")
 *   luafile <name>    the code in bridge\lua\<name>.lua
 * The answer is cut at 900 characters; the whole of it is in bridge\lua-out.txt. */
typedef struct lua_State lua_State;
static int (*l_pcall)(lua_State*, int, int, int);            /* the game's, past our hook */
static int (*l_loadbuffer)(lua_State*, const char*, size_t, const char*);
static const char* (*l_tolstring)(lua_State*, int, size_t*);
static void (*l_settop)(lua_State*, int);
static int (*l_gettop)(lua_State*);
static void (*l_getfield)(lua_State*, int, const char*);
static void (*l_pushvalue)(lua_State*, int);
static int g_luaOk;
static DWORD g_luaThread;                 /* the game's thread (the one our frame runs on) */
static int g_luaDepth;
static volatile LONG g_luaCalls, g_luaOther;
static struct { unsigned long long n; double asked; size_t size; char* code; } g_luaJob;

static void LuaOut(const char* text, size_t size)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\lua-out.txt", g_dir);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fwrite(text, 1, size, f);
    fclose(f);
}
static void LuaRun(lua_State* L)
{
    static char out[65536];
    size_t used = 0;
    unsigned long long n = g_luaJob.n;
    char* code = g_luaJob.code;
    size_t size = g_luaJob.size;
    int base = l_gettop(L), ok = 0;
    g_luaJob.n = 0;
    g_luaJob.code = NULL;
    /* as an expression first, so its values come back; else as statements */
    char* expr = malloc(size + 8);
    int loaded = 1;
    if (expr)
    {
        memcpy(expr, "return ", 7);
        memcpy(expr + 7, code, size);
        loaded = l_loadbuffer(L, expr, size + 7, "=bridge");
        free(expr);
    }
    if (loaded) { l_settop(L, base); loaded = l_loadbuffer(L, code, size, "=bridge"); }
    if (!loaded) ok = l_pcall(L, 0, -1, 0) == 0;
    int top = l_gettop(L);
    for (int i = base + 1; i <= top && used + 2 < sizeof out; i++)
    {
        size_t len = 0;
        const char* s = NULL;
        l_getfield(L, -10002, "tostring");
        l_pushvalue(L, i);
        if (l_pcall(L, 1, 1, 0) == 0) s = l_tolstring(L, -1, &len);
        if (!s) { s = "?"; len = 1; }
        if (i > base + 1) out[used++] = '\t';
        if (len > sizeof out - used - 1) len = sizeof out - used - 1;
        memcpy(out + used, s, len);
        used += len;
        l_settop(L, top);
    }
    out[used] = 0;
    l_settop(L, base);
    free(code);
    LuaOut(out, used);
    for (size_t i = 0; i < used; i++) if (out[i] == '\r' || out[i] == '\n') out[i] = ' ';
    Answer(n, ok, "%s%.900s%s", ok ? (used ? "" : "done (no value)") : loaded ? "does not compile: " : "error: ", out, used > 900 ? " ... (the rest is in lua-out.txt)" : "");
}
static int LuaPcallDetour(lua_State* L, int args, int results, int handler)
{
    if (GetCurrentThreadId() != g_luaThread) { InterlockedIncrement(&g_luaOther); return l_pcall(L, args, results, handler); }
    g_luaCalls++;
    g_luaDepth++;
    int r = l_pcall(L, args, results, handler);
    if (!--g_luaDepth && g_luaJob.code) LuaRun(L);
    return r;
}
/* every frame, on the game's thread */
static void LuaFrame(void)
{
    g_luaThread = GetCurrentThreadId();
    if (g_luaJob.code && g_clock > g_luaJob.asked + 3.0)
    {
        unsigned long long n = g_luaJob.n;
        free(g_luaJob.code);
        g_luaJob.code = NULL;
        g_luaJob.n = 0;
        Answer(n, 0, "not run: the game made no Lua call on its thread for 3 s (calls seen there %ld, on other threads %ld)", g_luaCalls, g_luaOther);
    }
}
static void LuaAsk(unsigned long long n, const char* code, size_t size)
{
    if (!g_luaOk) { Answer(n, 0, "Lua is not reachable (lua51.dll's functions were not found or not hooked)"); return; }
    if (g_luaJob.code) { Answer(n, 0, "the Lua before this one has not run yet"); return; }
    char* copy = malloc(size + 1);
    if (!copy) { Answer(n, 0, "no memory"); return; }
    memcpy(copy, code, size);
    copy[size] = 0;
    g_luaJob.n = n;
    g_luaJob.size = size;
    g_luaJob.asked = g_clock;
    g_luaJob.code = copy;
}
static void LuaInstall(void)
{
    HMODULE lua = GetModuleHandleA("lua51.dll");
    void* pcall = Proc(lua, "lua_pcall");
    l_loadbuffer = Proc(lua, "luaL_loadbuffer");
    l_tolstring = Proc(lua, "lua_tolstring");
    l_settop = Proc(lua, "lua_settop");
    l_gettop = Proc(lua, "lua_gettop");
    l_getfield = Proc(lua, "lua_getfield");
    l_pushvalue = Proc(lua, "lua_pushvalue");
    if (!lua || !pcall || !l_loadbuffer || !l_tolstring || !l_settop || !l_gettop || !l_getfield || !l_pushvalue) { Log("Lua in the game: lua51.dll or one of its functions was not found"); return; }
    if (hf->hook(self, (uintptr_t)pcall, (void*)LuaPcallDetour, (void**)&l_pcall) || !l_pcall) { Log("Lua in the game: lua_pcall could not be hooked"); return; }
    g_luaOk = 1;
    Log("Lua in the game: ready");
}
