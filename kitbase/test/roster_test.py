"""The characters' list with many kits, old and new together: kb_roster.h built once a kit as a library of its own, with a
made-up Windows under it, beside kits built from the kb_roster.h of before the big list (git: a1f0dc3).
python3 kitbase/test/roster_test.py (needs gcc and git)."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
new = open(os.path.join(ROOT, 'kitbase', 'kb_roster.h')).read()
opt = open(os.path.join(ROOT, 'kitbase', 'kb_options.h')).read()
old = subprocess.check_output(['git', '-C', ROOT, 'show', 'a1f0dc3:kitbase/kb_roster.h']).decode()
WIN = r'''
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdarg.h>
#include <wchar.h>
#define KB_VAR static __attribute__((unused))
#define KB_FN static __attribute__((unused))
typedef void* HANDLE; typedef void* HMODULE; typedef unsigned DWORD;
#define INVALID_HANDLE_VALUE ((void*)-1)
#define PAGE_READWRITE 4
#define FILE_MAP_ALL_ACCESS 0xF001F
#define FALSE 0
#define WAIT_OBJECT_0 0
#define HF_MOD_EXPORT
#define _snwprintf swprintf
#define _stricmp strcasecmp
#include <strings.h>
void* CreateFileMappingW(void*, void*, int, int, DWORD, const wchar_t*); extern int g_locked, g_bad;
static void* CreateMutexW(void* a, int b, const wchar_t* n) { return (void*)1; }
static void* MapViewOfFile(void* m, int a, int b, int c, size_t n) { return m; }
static int WaitForSingleObject(void* h, int ms) { if (g_locked) { g_bad++; printf("locked twice\n"); } g_locked = 1; return 0; }
static void ReleaseMutex(void* h) { g_locked = 0; }
static DWORD GetCurrentProcessId(void) { return 7; } static void* GetCurrentProcess(void) { return 0; }
int K32EnumProcessModules(void*, HMODULE*, DWORD, DWORD*); DWORD K32GetModuleBaseNameA(void*, HMODULE, char*, DWORD); void* GetProcAddress(HMODULE, const char*);
static void* hf = (void*)1; static int kb_kit_on;
static void Log(const char* f, ...) { (void)f; }
'''
KIT = r'''
#include "kb_core.h"
#include "WHICH.h"
void Join(const char* id, const char* name) { static char me[32]; strcpy(me, id); RosterJoin(me, name); }
int Active(void) { return KitActive(); }
'''
def cut(s, a, b): return s[s.index(a):s.index(b)]
OWNER = r'''
#include "kb_core.h"
#include "WHICH.h"
#define KB_OP_OFF_ID "~off"
#define KB_OPHUB_MAGIC 1
typedef struct { char id[32]; const unsigned char* icon; void (*body)(void); } KbOpKit;
typedef struct { uint32_t magic, count; KbOpKit kit[KB_ROSTER_MAX]; } KbOpHub;
static KbOpHub* kb_ophub;
''' + cut(opt, 'KB_FN void RosterAddOff', '/* the render thread') + cut(opt, '#define KB_SHOWN_MAX', 'KB_VAR char g_opPickSaved[32];') + r'''
void Own(void) { KbRoster* r = Roster(); List(); if (!r->magic) r->magic = KB_ROSTER_MAGIC; RosterAddOff(); }
void Look(void) { ListOldKits(); RosterOffLast(); }
int Pick(const char* id) { int ok = RosterPick(id); RosterOffLast(); return ok; }
int Show(void) { OpKitsRead(); return g_opKits.n; }
const char* Shown(int i) { return g_opKits.id[i]; } const char* ShownName(int i) { return g_opKits.name[i]; } int ShownActive(void) { return g_opKits.active; }
int RosterFits(void) { KbRoster* r = Roster(); int off = RosterAt(r, "~off"); if (r->count > 16 || off != (int)r->count - 1) return 0;
    for (uint32_t i = 1; i < r->count; i++) if (strncmp(r->id[i - 1], r->id[i], 31) >= 0) return 0; return 1; }
'''
MAIN = r'''
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
typedef unsigned DWORD; int g_locked, g_bad;
#define MAX 1100
static struct { wchar_t n[64]; void* p; } map_[8];
void* CreateFileMappingW(void* a, void* b, int c, int d, DWORD size, const wchar_t* n) { int i = 0; for (; map_[i].p; i++) if (!wcscmp(map_[i].n, n)) return map_[i].p; wcscpy(map_[i].n, n); return map_[i].p = calloc(1, size); }
static int nk; static char id_[MAX][32]; static int is_old[MAX]; static void* so[MAX];
static void (*join_[MAX])(const char*, const char*); static int (*active_[MAX])(void);
int K32EnumProcessModules(void* p, void** m, DWORD size, DWORD* out) { for (int i = 0; i < nk; i++) m[i] = (void*)(long)(i + 1); *out = nk * sizeof *m; return 1; }
DWORD K32GetModuleBaseNameA(void* p, void* m, char* o, DWORD n) { return snprintf(o, n, "%s.dll", id_[(long)m - 1]); }
void* GetProcAddress(void* m, const char* n) { char w[80]; snprintf(w, 80, "%s_", id_[(long)m - 1]); return !strncmp(n, w, strlen(w)) ? (void*)1 : 0; }
#define C(x) do { checks++; if (!(x)) { g_bad++; if (g_bad < 10) printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
int main(int c, char** v)
{
    int olds = atoi(v[1]), news = atoi(v[2]), mix = atoi(v[3]), checks = 0; char f[300];
    snprintf(f, 300, "%s/owner.so", v[4]); void* o = dlopen(f, RTLD_NOW); if (!o) { puts(dlerror()); return 1; }
#define F(t, n) t n = (t)dlsym(o, #n)
    typedef void (*V)(void); typedef int (*I)(void); typedef int (*P)(const char*); typedef const char* (*S)(int);
    F(V, Own); F(V, Look); F(P, Pick); F(I, Show); F(S, Shown); F(S, ShownName); F(I, ShownActive); F(I, RosterFits);
    Own();
    nk = olds + news;
    for (int i = 0; i < nk; i++)
    {
        is_old[i] = mix ? (i % 2 == 0 && i / 2 < olds) || i >= 2 * news : i < olds;   /* old and new ones in turn, or the old first */
        sprintf(id_[i], "k%04d", i);
        char g[300]; snprintf(f, 300, "%s/%s.so", v[4], is_old[i] ? "old" : "new"); snprintf(g, 300, "%s/x%d.so", v[4], i);
        char cmd[700]; snprintf(cmd, 700, "rm -f %s; cp %s %s", g, f, g); if (system(cmd)) return 1;   /* a copy each: its own statics */
        so[i] = dlopen(g, RTLD_NOW); if (!so[i]) { puts(dlerror()); return 1; }
        join_[i] = dlsym(so[i], "Join"); active_[i] = dlsym(so[i], "Active");
        join_[i](id_[i], id_[i]);
    }
    Look(); Look();
    for (int round = 0; round < 3; round++) for (int p = 0; p <= nk; p += nk > 100 ? 37 : 1)
    {
        int t = (p * 7 + round) % (nk + 1); const char* id = t < nk ? id_[t] : "~off";
        C(Pick(id)); C(RosterFits());
        int on = 0; for (int i = 0; i < nk; i++) { int a = active_[i](); on += a; C(a == (i == t)); } C(on == (t < nk));
        C(Show() == nk + 1); C(!strcmp(Shown(ShownActive()), id)); C(!strcmp(Shown(nk), "~off")); C(!strcmp(ShownName(nk), "Off"));
        for (int i = 0; i < nk; i++) C(!strcmp(Shown(i), id_[i]) && ShownName(i)[1] == id_[i][1]);
    }
    C(!Pick("nobody"));
    printf("%d old and %d new kits%s: %d checks, %d failed\n", olds, news, mix ? " in turn" : "", checks, g_bad); return g_bad != 0;
}
'''.replace('#include <wchar.h>', '#include <wchar.h>\n#include <unistd.h>', 1)
bad = 0
with tempfile.TemporaryDirectory() as t:
    def put(n, s): open(os.path.join(t, n), 'w').write(s)
    put('kb_core.h', '#pragma once\n' + WIN); put('psapi.h', ''); put('new.h', new); put('old.h', old)
    put('new.c', KIT.replace('WHICH.h', 'new.h')); put('old.c', KIT.replace('WHICH.h', 'old.h')); put('owner.c', OWNER.replace('WHICH.h', 'new.h')); put('main.c', MAIN)
    for n in ('new', 'old', 'owner'): subprocess.check_call(['gcc', '-std=gnu11', '-w', '-O1', '-shared', '-fPIC', '-I' + t, '-o', f'{t}/{n}.so', f'{t}/{n}.c'])
    subprocess.check_call(['gcc', '-std=gnu11', '-w', '-rdynamic', '-o', t + '/main', t + '/main.c', '-ldl'])
    for a in ((3, 0, 0), (0, 3, 0), (19, 1, 0), (15, 5, 0), (0, 20, 0), (20, 20, 1), (0, 1000, 0)):
        bad |= subprocess.call([t + '/main', *map(str, a), t])
sys.exit(bad)
