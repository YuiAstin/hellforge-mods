"""The screen's list with more kits than the shared roster holds: the shipped functions from kb_options.h and kb_roster.h on a
made-up set of 20 kits. python3 more_kits_test.py (needs gcc)."""
import os, re, subprocess, tempfile
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'kitbase')
o, r = (open(os.path.join(D, f)).read() for f in ('kb_options.h', 'kb_roster.h'))
def fn(s, name):
    i = s.index(name); i = s.rindex('\nKB_FN', 0, i) + 1
    return s[i:s.index('\n}\n', i) + 3]
struct = r[r.index('#define KB_ROSTER_MAX'):r.index('KB_VAR KbRoster* kb_roster;')]
part = o[o.index('#define KB_ALL_MAX'):o.index('KB_FN void OpFindKits')]
code = '''#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#define KB_VAR static
#define KB_FN static
#define KB_OP_OFF_ID "~off"
#define KB_OPHUB_MAGIC 1
typedef struct { char id[32]; } KbOpKit;
static void Log(const char* f, ...) { (void)f; }
static int RosterLock(void) { return 1; } static void RosterUnlock(void) {}
''' + struct + '''typedef struct { uint32_t magic, count; KbOpKit kit[KB_ROSTER_MAX]; } KbOpHub;
static KbRoster R, *kb_roster = &R; static KbRoster* Roster(void) { return &R; } static KbOpHub H, *kb_ophub = &H; static const char* kb_my_id;
''' + part + fn(o, 'OpMakeRoom(') + re.search(r'#define KB_SHOWN_MAX.*?\} g_opKits;\n', o, re.S).group(0) + fn(o, 'OpKitsRead(') + fn(o, 'RosterOffLast(') + fn(r, 'KitActive(') + '''
static const char* K[20] = {"alva","ascalon","blaze","destroyer","executor","exusiai","faelynn","hina","hoshino","koleda","lappland","lemuen","lenna","leva","loreley","macchiato","mostima","vector","voymastina","w"};
int main(void)
{
    int bad = 0;
#define C(x) do { if (!(x)) { bad++; printf("FAILED line %d: %s\\n", __LINE__, #x); } } while (0)
    R.magic = KB_ROSTER_MAGIC; H.magic = 1;
    for (int i = 0; i < 15; i++) strcpy(R.id[i], K[i]), strcpy(R.name[i], K[i]);
    strcpy(R.id[15], "~off"); strcpy(R.name[15], "Off"); R.count = 16; strcpy(R.active, "alva");
    for (int i = 0; i < 20; i++) strcpy(g_opAll[i].id, K[i]), strcpy(g_opAll[i].name, K[i]);
    g_opAllN = 20;
    for (int round = 0; round < 3; round++) for (int p = 0; p <= 20; p++)
    {
        const char* id = p < 20 ? K[(p * 7 + round) % 20] : "~off";
        OpMakeRoom(id);
        C(RosterAt(&R, id) >= 0); strcpy(R.active, id); RosterOffLast();
        C(R.count == 16); C(!strcmp(R.id[15], "~off"));
        for (int i = 1; i < 16; i++) C(strcmp(R.id[i - 1], R.id[i]) < 0);
        int on = 0; for (int i = 0; i < 20; i++) { kb_my_id = K[i]; int a = KitActive(); on += a; C(a == !strcmp(K[i], id)); }
        C(on == (p < 20));
        OpKitsRead(); C(g_opKits.n == 21); C(!strcmp(g_opKits.id[g_opKits.active], id));
        for (int i = 0; i < 20; i++) C(!strcmp(g_opKits.id[i], K[i]) && !strcmp(g_opKits.name[i], K[i])); C(!strcmp(g_opKits.id[20], "~off"));
    }
    printf("63 picks, %d failed checks\\n", bad); return bad != 0;
}
'''
with tempfile.TemporaryDirectory() as t:
    open(t + '/t.c', 'w').write(code)
    subprocess.check_call(['gcc', '-std=gnu11', '-w', '-g', '-fsanitize=address,undefined', '-o', t + '/t', t + '/t.c'])
    raise SystemExit(subprocess.call([t + '/t']))
