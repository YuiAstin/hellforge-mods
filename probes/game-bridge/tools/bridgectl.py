#!/usr/bin/env python3
"""Game Bridge control: start, drive, stop and soak-test a HellForge session from a shell, with the user's files put
back and checked afterwards. Runs where the HellForge folder is mounted (the device shell): standard library only.

  bridgectl.py play [--mission] [--no-guard]   start a session, to the ship (or into Gehenna's first mission)
  bridgectl.py cmd "<command>" ... [--wait s]  bridge commands, numbered by themselves; prints the answers
  bridgectl.py lua "<code>"                    Lua in the game (the bridge's lua command)
  bridgectl.py stop [--keep]                   stop the session, say how it ended, put the guarded files back
  bridgectl.py guard save|restore|status [--profile]
  bridgectl.py soak begin <label> [--cycles n] [--dwell s] [--mission]
  bridgectl.py soak tick                       one step of at most ~150 s; call again until it says "done"
  bridgectl.py soak report [label]
  bridgectl.py classify [n]                    how the last n sessions ended (crash signatures)
  bridgectl.py wait ship|mission               until the game is there
  bridgectl.py wait "<command>" "<regex>" [--timeout s] [--every s]    until the command's answer matches
  bridgectl.py log <mod> [--mark | --new] [--grep <regex>] [-n lines]  a mod's log in the newest session
  bridgectl.py install <mod folder> <tar or folder under the HellForge root's parent> [--ship | --mission]
  bridgectl.py check begin <file> | tick | report      a file of steps and what is expected (see TOOLS.md)

Every command prints one JSON object. The ideas of the soak run, the crash signatures and the restore-and-verify come
from the Bingus Development Harness (CowboyBingus); the code is our own, for our bridge.
A step never runs longer than the device shell allows (about 170 s), so long jobs are a state file and repeated calls."""
import hashlib, json, os, re, shutil, sys, time

ROOT = os.path.expanduser(os.environ.get('HD2HF', '~/mnt/HD2HF'))
HF = os.path.join(ROOT, 'HellForge')
LOCAL = os.path.join(HF, 'userdata', 'environment', 'Local', 'HellForgeMods')
B = os.path.join(LOCAL, 'bridge')
W = os.path.join(ROOT, 'bridge')
SESS = os.path.join(HF, 'logs', 'sessions')
STORE = os.path.join(ROOT, 'claude-tools', 'bridge-tools', 'state')
CHECKLIST = os.path.join(HF, 'mods', 'test-checklist', 'checklist.txt')
PROFILE = os.path.join(HF, 'profiles', 'default', 'profile.json')
BUDGET = 150


def out(**k):
    print(json.dumps(k, ensure_ascii=False))


def read(path, default=''):
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return f.read()
    except OSError:
        return default


def write_over(path, data):
    """a file replaced whole: written beside it, then moved over it"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    mode = 'wb' if isinstance(data, bytes) else 'w'
    with open(path + '.new', mode, **({} if isinstance(data, bytes) else {'encoding': 'utf-8', 'newline': ''})) as f:
        f.write(data)
    os.replace(path + '.new', path)


def load(name, default):
    try:
        return json.loads(read(os.path.join(STORE, name)))
    except ValueError:
        return default


def save(name, value):
    write_over(os.path.join(STORE, name), json.dumps(value, indent=1))


def numbers(text):
    return [int(m.group(1)) for m in re.finditer(r'^(\d+)[ \t]', text, re.M)]


# ---- the bridge ----
def alive():
    p = os.path.join(B, 'alive.txt')
    a = {'age': 1e9, 'state': 0, 'mission': 0, 'done': 0, 'version': ''}
    try:
        a['age'] = time.time() - os.stat(p).st_mtime
    except OSError:
        return a
    lines = read(p).splitlines()
    a['version'] = lines[0] if lines else ''
    for l in lines[1:]:
        w = l.split()
        if len(w) == 2 and w[0] in ('state', 'mission', 'done') and w[1].isdigit():
            a[w[0]] = int(w[1])
    return a


def running():
    return alive()['age'] < 8


def closed(wait=15):
    """True once the bridge's sign of life has gone stale (it is up to 8 s old right after a stop)"""
    end = time.time() + wait
    while running() and time.time() < end:
        time.sleep(2)
    return not running()


def send(commands):
    """appends bridge commands with numbers of their own; answers the first number"""
    p = os.path.join(B, 'cmd.txt')
    text = read(p)
    first = max([alive()['done']] + numbers(text)) + 1
    lines = ''.join('%d %s\r\n' % (first + i, c) for i, c in enumerate(commands))
    if len(text) > 12000:          # the bridge reads the file's first 16 KB
        with open(p, 'w', newline='') as f:
            f.write(lines)
    else:
        with open(p, 'a', newline='') as f:
            f.write(lines)
    return first


def answers(first, count, wait):
    end = time.time() + wait
    got = {}
    while True:
        for l in read(os.path.join(B, 'out.txt')).splitlines():
            w = l.split('\t', 2)
            if len(w) == 3 and w[0].isdigit() and first <= int(w[0]) < first + count:
                got[int(w[0])] = {'n': int(w[0]), 'ok': w[1] == 'ok', 'text': w[2]}
        if len(got) >= count or time.time() >= end:
            return [got[k] for k in sorted(got)]
        time.sleep(0.4)


def ask(command, wait=6):
    a = answers(send([command]), 1, wait)
    return a[0] if a else {'ok': False, 'text': 'no answer in %d s' % wait}


# ---- sessions ----
def request(word, wait=100):
    """asks the watcher (play, stop, stop-now, status); answers its reply text, or None"""
    req, rep = os.path.join(W, 'request.txt'), os.path.join(W, 'reply.txt')
    n = max([0] + numbers(read(req)) + numbers(read(rep))) + 1
    with open(req, 'a') as f:
        f.write('%d %s\n' % (n, word))
    end = time.time() + wait
    while time.time() < end:
        for l in read(rep).splitlines():
            w = l.split('\t', 2)
            if w[0] == str(n):
                return w[2] if len(w) > 2 else ''
        time.sleep(1)
    return None


def newest():
    try:
        d = [os.path.join(SESS, x) for x in os.listdir(SESS)]
    except OSError:
        return None
    d = [x for x in d if os.path.isdir(x)]
    return max(d, key=lambda x: os.stat(x).st_mtime) if d else None


def result(session):
    try:
        r = json.loads(read(os.path.join(session, 'result.json')))
    except ValueError:
        return None
    return r if r.get('completedUtc') else None


def classify(session):
    """how a session ended: ok, crash (with a signature), early (the game ended without being asked), or running"""
    r = result(session)
    log = read(os.path.join(session, 'modloader.log'))
    c = {'session': os.path.basename(session), 'outcome': 'ok', 'signature': '', 'detail': '', 'seconds': 0}
    if r:
        c['seconds'] = r.get('observedSeconds') or 0
        c['mods'] = (r.get('mods') or {}).get('digest', '')
    m = re.search(r'crash: ([0-9a-f]{8}) on thread \d+ at (\S+?)\+0x([0-9a-f]+)[^,;]*(?:, (reading|writing|executing) (0x[0-9a-f]+))?', log)
    if m:
        c['outcome'] = 'crash'
        c['signature'] = '%s+0x%s %s' % (m.group(2), m.group(3), m.group(1))
        s = re.search(r'crash: by module: at [^;]*; stack outside the game: ([^\r\n]*)', log)
        c['detail'] = ((m.group(4) + ' ' + m.group(5) + '; ') if m.group(4) else '') + ('through ' + ' '.join(s.group(1).split()[:3]) if s else '')
        c['dump'] = bool(re.search(r'crash dump: .*written', log))
    elif re.search(r'crash: fail-fast', log):
        f = re.search(r'crash: fail-fast[^\r\n]*asked from ([^)\s]+)', log)
        c['outcome'], c['signature'] = 'crash', 'fail-fast from ' + (f.group(1) if f else '?')
    elif not r:
        c['outcome'] = 'running' if running() else 'no result'
    elif not r.get('observationStoppedBySignal') or (r.get('gameExitCode') not in (None, '0x00000000')):
        c['outcome'], c['signature'] = 'early', 'the game ended by itself, exit code %s' % r.get('gameExitCode')
    return c


def to_ship(wait):
    """a started session brought to the ship; answers the state reached within the time"""
    end = time.time() + wait
    pressed = 0
    while time.time() < end:
        a = alive()
        if a['age'] < 8 and a['state'] in (3, 4):      # 5 is seen on the way to the ship
            return a['state']
        if a['age'] < 8 and a['state'] == 2 and time.time() - pressed > 6:
            time.sleep(3)
            send(['title'])
            pressed = time.time()
        s = newest()
        if s and result(s) and a['age'] > 8:
            return -1               # ended already
        time.sleep(2)
    a = alive()
    return (a['state'] if a['state'] in (3, 4) else 1) if a['age'] < 8 else 0


def to_mission(wait=70):
    send(['mission planet 264'])
    time.sleep(2)
    send(['mission start 14 1'])
    end = time.time() + wait
    while time.time() < end:
        if alive()['mission'] == 1:
            time.sleep(12)
            return True
        time.sleep(2)
    return False


# ---- the guard: the user's files, put back and checked ----
def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def guarded(profile):
    files = []
    try:
        files = [os.path.join(LOCAL, x) for x in sorted(os.listdir(LOCAL))]
    except OSError:
        pass
    files = [x for x in files if os.path.isfile(x) and not x.endswith('.new')]
    files += [x for x in ([CHECKLIST] + ([PROFILE] if profile else [])) if os.path.isfile(x)]
    return files


def guard_save(profile=False, force=False):
    g = load('guard.json', {})
    if g.get('open') and not force:
        return {'ok': False, 'text': 'a guard is open since %s (%d files): restore it first' % (g.get('at'), len(g.get('files', {})))}
    files = {}
    for p in guarded(profile):
        rel = os.path.relpath(p, ROOT)
        copy = os.path.join(STORE, 'guard-files', rel.replace(os.sep, '__'))
        os.makedirs(os.path.dirname(copy), exist_ok=True)
        shutil.copyfile(p, copy + '.new')
        os.replace(copy + '.new', copy)
        files[rel] = {'sha': sha(p), 'copy': os.path.relpath(copy, ROOT)}
        if sha(copy) != files[rel]['sha']:
            return {'ok': False, 'text': 'the copy of %s does not match: nothing is guarded' % rel}
    save('guard.json', {'open': True, 'at': time.strftime('%Y-%m-%d %H:%M:%S'), 'profile': profile, 'files': files})
    return {'ok': True, 'files': len(files), 'profile': profile}


def guard_restore():
    g = load('guard.json', {})
    if not g.get('open'):
        return {'ok': True, 'text': 'no guard is open', 'restored': [], 'failed': []}
    if not closed():
        return {'ok': False, 'text': 'the game is running: stop it first'}
    same, restored, failed = 0, [], []
    for rel, f in g['files'].items():
        p, copy = os.path.join(ROOT, rel), os.path.join(ROOT, f['copy'])
        if os.path.isfile(p) and sha(p) == f['sha']:
            same += 1
            continue
        try:
            with open(copy, 'rb') as c:
                write_over(p, c.read())
        except OSError as e:
            failed.append('%s (%s)' % (rel, e))
            continue
        (restored if sha(p) == f['sha'] else failed).append(rel)
    new = [os.path.relpath(p, ROOT) for p in guarded(g.get('profile')) if os.path.relpath(p, ROOT) not in g['files']]
    g['open'] = bool(failed)
    g['closed'] = time.strftime('%Y-%m-%d %H:%M:%S')
    save('guard.json', g)
    return {'ok': not failed, 'same': same, 'restored': restored, 'failed': failed, 'new_files_left': new}


# ---- the soak ----
def soak_tick():
    s = load('soak.json', {})
    if not s or s.get('phase') == 'done':
        return {'ok': True, 'phase': 'done', 'text': 'no soak is running'}
    start = time.time()
    left = lambda: BUDGET - (time.time() - start)
    while left() > 5:
        ph = s['phase']
        if ph == 'idle':
            if not closed():
                return {'ok': False, 'text': 'a game is running already: stop it first'}
            reply = request('play', min(100, left()))
            m = re.search(r'"runId":"([0-9a-f]+)"', reply or '')
            if not m:
                s['tries'] = s.get('tries', 0) + 1
                if s['tries'] >= 3:
                    s['phase'] = 'done'
                    save('soak.json', s)
                    return {'ok': False, 'phase': 'done', 'text': 'the watcher did not start a session three times: %s' % (reply or 'no reply')[:300]}
                save('soak.json', s)
                continue
            s.update(phase='starting', run=m.group(1), since=time.time(), reached='start', tries=0)
        elif ph == 'starting':
            st = to_ship(min(left() - 2, 170 - (time.time() - s['since'])))
            if st >= 3:
                s.update(reached='ship')
                if s.get('mission'):
                    if left() < 90:
                        save('soak.json', s)
                        return {'ok': True, 'phase': 'starting', 'cycle': s['cycle'], 'text': 'at the ship; the mission starts on the next step'}
                    if to_mission():
                        s['reached'] = 'mission'
                s.update(phase='dwell', since=time.time())
            elif st == -1 or time.time() - s['since'] > 165:
                s['phase'] = 'stopping'
            else:
                save('soak.json', s)
                return {'ok': True, 'phase': 'starting', 'cycle': s['cycle']}
        elif ph == 'dwell':
            while left() > 5 and time.time() - s['since'] < s['dwell']:
                if not running():
                    time.sleep(6)
                    if not running():
                        break
                time.sleep(3)
            if running() and time.time() - s['since'] < s['dwell']:
                save('soak.json', s)
                return {'ok': True, 'phase': 'dwell', 'cycle': s['cycle'], 'dwelt': int(time.time() - s['since'])}
            s.update(phase='stopping', dwelt=int(time.time() - s['since']), alive_at_stop=running())
        elif ph == 'stopping':
            session = os.path.join(SESS, s['run'])
            if not result(session):
                if not s.get('asked_stop'):
                    request('stop-now', 5)
                    s['asked_stop'] = True
                end = time.time() + max(0, left() - 3)
                while time.time() < end and not result(session):
                    time.sleep(3)
                if not result(session):
                    save('soak.json', s)
                    return {'ok': True, 'phase': 'stopping', 'cycle': s['cycle']}
            c = classify(session)
            if c['outcome'] == 'ok' and not s.get('alive_at_stop', True):
                c['outcome'], c['signature'] = 'early', 'the game was gone before the stop'
            row = [time.strftime('%Y-%m-%d %H:%M:%S'), s['label'], str(s['cycle']), s.get('reached', ''), '%.0f' % c['seconds'], c['outcome'], c['signature'], c['detail'], c['session']]
            os.makedirs(STORE, exist_ok=True)
            with open(os.path.join(STORE, 'soak-runs.tsv'), 'a', encoding='utf-8') as f:
                f.write('\t'.join(row) + '\n')
            s['cycle'] += 1
            s.pop('asked_stop', None)
            last = {'cycle': s['cycle'] - 1, 'reached': s.get('reached'), 'outcome': c['outcome'], 'signature': c['signature']}
            if s['cycle'] >= s['cycles']:
                s['phase'] = 'done'
                save('soak.json', s)
                return {'ok': True, 'phase': 'done', 'last': last, 'guard': guard_restore(), 'report': soak_report(s['label'])}
            s['phase'] = 'idle'
            save('soak.json', s)
            return {'ok': True, 'phase': 'idle', 'last': last, 'next_cycle': s['cycle'], 'of': s['cycles']}
        save('soak.json', s)
    save('soak.json', s)
    return {'ok': True, 'phase': s['phase'], 'cycle': s['cycle']}


def soak_report(label=None):
    rows = [l.split('\t') for l in read(os.path.join(STORE, 'soak-runs.tsv')).splitlines()]
    rows = [r for r in rows if len(r) >= 9 and (not label or r[1] == label)]
    by = {}
    for r in rows:
        g = by.setdefault(r[1], {'runs': 0, 'seconds': 0.0, 'crashes': 0, 'early': 0, 'reached': {}, 'signatures': {}})
        g['runs'] += 1
        g['seconds'] += float(r[4] or 0)
        g['reached'][r[3]] = g['reached'].get(r[3], 0) + 1
        if r[5] in ('crash', 'early'):
            g['crashes' if r[5] == 'crash' else 'early'] += 1
            g['signatures'][r[6]] = g['signatures'].get(r[6], 0) + 1
    for g in by.values():
        hours = g['seconds'] / 3600
        g['hours'] = round(hours, 3)
        g['crashes_per_hour'] = round(g['crashes'] / hours, 2) if hours else None
        del g['seconds']
    return by


# ---- waiting, logs, installing ----
def wait_for(command, pattern, timeout=60, every=1.0):
    end = time.time() + min(timeout, BUDGET)
    last = None
    while True:
        if command in ('ship', 'mission'):
            a = alive()
            hit = a['age'] < 8 and ((command == 'ship' and a['state'] == 3) or (command == 'mission' and a['mission'] == 1))
            last = {'ok': hit, 'text': 'state %d mission %d' % (a['state'], a['mission'])}
        else:
            last = ask(command, 6)
            hit = last.get('ok') and re.search(pattern, last.get('text', '')) is not None
        if hit or time.time() >= end:
            return {'ok': bool(hit), 'waited': round(timeout - (end - time.time()), 1) if timeout <= BUDGET else None, 'last': last}
        time.sleep(every)


def mod_log(session, mod):
    try:
        names = sorted(x for x in os.listdir(session) if x.startswith('mod-') and x.endswith('.log') and mod.lower() in x.lower())
    except OSError:
        return None
    exact = [x for x in names if x.lower() in ('mod-%s.log' % mod.lower(), 'mod-yui.%s.log' % mod.lower())]
    return os.path.join(session, (exact or names)[0]) if names else None


def log_lines(mod, since_mark=False, set_mark=False, grep=None, n=20):
    s = newest()
    f = mod_log(s, mod) if s else None
    if not f:
        return {'ok': False, 'text': 'no log of a mod named like %s in the newest session' % mod}
    marks = load('logmarks.json', {})
    size = os.stat(f).st_size
    start = marks.get(f, 0) if since_mark else 0
    with open(f, 'rb') as h:
        h.seek(min(start, size))
        lines = h.read().decode('utf-8', 'replace').splitlines()
    if grep:
        lines = [l for l in lines if re.search(grep, l)]
    if since_mark or set_mark:
        marks = {k: v for k, v in marks.items() if os.path.dirname(k) == s}     # older sessions' marks dropped
        marks[f] = size
        save('logmarks.json', marks)
    if set_mark and not since_mark:
        return {'ok': True, 'file': os.path.basename(f), 'marked_at': size}
    shown = lines if since_mark else lines[-n:]
    return {'ok': True, 'file': os.path.basename(f), 'lines': len(lines), 'text': [l[:400] for l in shown[-200:]]}


def install(folder, source):
    """a mod's files put into HellForge\\mods\\<folder>, from a tar or a folder; only with the game closed"""
    import tarfile
    if not closed(4):
        return {'ok': False, 'text': 'the game is running: stop it first'}
    if not re.fullmatch(r'[A-Za-z0-9._-]+', folder):
        return {'ok': False, 'text': 'not a mod folder name'}
    src, dest = os.path.join(ROOT, source), os.path.join(HF, 'mods', folder)
    written = 0
    if os.path.isdir(src):
        for base, _, files in os.walk(src):
            for x in files:
                p = os.path.join(base, x)
                rel = os.path.relpath(p, src)
                with open(p, 'rb') as f:
                    write_over(os.path.join(dest, rel), f.read())
                written += 1
    elif os.path.isfile(src):
        with tarfile.open(src) as t:
            for m in t.getmembers():
                rel = os.path.normpath(m.name)
                if not m.isfile() or rel.startswith('..') or os.path.isabs(rel) or rel.split(os.sep)[0] == 'test':
                    continue
                write_over(os.path.join(dest, rel), t.extractfile(m).read())
                written += 1
    else:
        return {'ok': False, 'text': 'no such tar or folder: %s' % source}
    version = re.search(r'"version"\s*:\s*"([^"]+)"', read(os.path.join(dest, 'hellforge-mod.json')))
    return {'ok': written > 0, 'files': written, 'version': version.group(1) if version else None}


# ---- checks: a file of steps and what is expected ----
def set_kit(kit):
    p = os.path.join(LOCAL, 'kits.ini')
    text = open(p, 'rb').read().decode('utf-8', 'replace')
    new, n = re.subn(r'(?m)^(active\s*=\s*)[^\r\n]*', lambda m: m.group(1) + kit, text)
    if not n:
        return False
    write_over(p, new.encode('utf-8'))
    return True


def check_parse(path):
    steps = []
    for i, l in enumerate(read(path).splitlines(), 1):
        l = l.strip()
        if not l or l.startswith('#'):
            continue
        w = l.split(None, 1)
        steps.append({'line': i, 'do': w[0], 'arg': w[1] if len(w) > 1 else ''})
    return steps


def check_step(c, st):
    """one step; answers (passed or None for a step that expects nothing, what was seen)"""
    do, arg = st['do'], st['arg']
    if do == 'cmd':
        c['last'] = ask(arg, 10)
        return None, c['last'].get('text', '')[:300]
    if do == 'lua':
        c['last'] = ask('lua ' + arg, 10)
        return None, c['last'].get('text', '')[:300]
    if do == 'expect':
        last = c.get('last') or {}
        return bool(last.get('ok') and re.search(arg, last.get('text', ''))), last.get('text', 'no answer')[:300]
    if do == 'fails':
        last = c.get('last') or {}
        return bool(not last.get('ok') and re.search(arg or '', last.get('text', ''))), last.get('text', 'no answer')[:300]
    if do == 'sleep':
        time.sleep(min(float(arg or 1), 60))
        return None, ''
    if do == 'until':
        m = re.fullmatch(r'(\d+(?:\.\d+)?)\s+(.*?)\s*=>\s*(.*)', arg)
        if not m:
            return False, 'until <seconds> <command> => <regex>'
        r = wait_for(m.group(2), m.group(3), float(m.group(1)))
        c['last'] = r['last']
        return r['ok'], (r['last'] or {}).get('text', '')[:300]
    if do == 'log':
        w = arg.split(None, 1)
        f = mod_log(newest(), w[0])
        text = ''
        if f:
            with open(f, 'rb') as h:        # (the whole log: the session began with the check)
                text = h.read().decode('utf-8', 'replace')
        m = re.search(w[1] if len(w) > 1 else '.', text)
        return bool(m), (m.group(0) if m else 'not in %s' % (os.path.basename(f) if f else 'any log'))[:300]
    if do == 'shot':
        c['last'] = ask('shot %s 1280' % (arg or 'check'), 12)
        return bool(c['last'].get('ok')), c['last'].get('text', '')[:200]
    return False, 'not a step: %s' % do


def check_begin(path):
    old = load('check.json', {})
    if old and not old.get('done'):
        return {'ok': False, 'text': 'a check is running (%s): finish it with tick' % old.get('file')}
    steps = check_parse(path)
    if not steps:
        return {'ok': False, 'text': 'no steps in %s' % path}
    head = {s['do']: s['arg'] for s in steps if s['do'] in ('kit', 'start', 'profile')}
    steps = [s for s in steps if s['do'] not in ('kit', 'start', 'profile')]
    if not closed(10):
        return {'ok': False, 'text': 'a game is running already: stop it first'}
    g = guard_save(profile='profile' in head)
    if not g['ok']:
        return {'ok': False, 'guard': g}
    if head.get('kit') and not set_kit(head['kit']):
        return {'ok': False, 'text': 'kits.ini has no active line', 'guard': guard_restore()}
    reply = request('play', 100)
    st = to_ship(60) if reply else 0
    c = {'file': path, 'steps': steps, 'at': 0, 'results': [], 'done': False, 'start': head.get('start', 'ship'), 'reached': st, 'logs': {}, 'began': time.strftime('%Y-%m-%d %H:%M:%S')}
    save('check.json', c)
    return {'ok': st >= 3 or st == 1, 'state': st, 'steps': len(steps), 'kit': head.get('kit'), 'next': 'tick'}


def check_tick():
    c = load('check.json', {})
    if not c or c.get('done'):
        return {'ok': True, 'done': True, 'text': 'no check is running'}
    start = time.time()
    left = lambda: BUDGET - (time.time() - start)
    if c['reached'] not in (3, 4):
        c['reached'] = to_ship(max(5, left() - 5))
        if c['reached'] not in (3, 4):
            if c['reached'] in (0, -1):
                c['done'] = True
                save('check.json', c)
                return {'ok': False, 'done': True, 'text': 'the game did not reach the ship', 'ended': classify(newest()), 'guard': guard_restore()}
            save('check.json', c)
            return {'ok': True, 'done': False, 'text': 'still starting'}
    if c['start'] == 'mission' and not c.get('in_mission'):
        if left() < 90:
            save('check.json', c)
            return {'ok': True, 'done': False, 'text': 'at the ship; the mission starts on the next step'}
        c['in_mission'] = to_mission()
        if not c['in_mission']:
            c['results'].append({'line': 0, 'step': 'start mission', 'passed': False, 'saw': 'the mission did not start'})
    while c['at'] < len(c['steps']):
        st = c['steps'][c['at']]
        need = 62 if st['do'] == 'sleep' else (float(st['arg'].split()[0]) + 5 if st['do'] == 'until' and st['arg'][:1].isdigit() else 14)
        if left() < min(need, BUDGET - 10):
            save('check.json', c)
            return {'ok': True, 'done': False, 'at': c['at'], 'of': len(c['steps'])}
        if not running():
            c['results'].append({'line': st['line'], 'step': st['do'] + ' ' + st['arg'], 'passed': False, 'saw': 'the game is gone'})
            break
        passed, saw = check_step(c, st)
        if passed is not None:
            c['results'].append({'line': st['line'], 'step': (st['do'] + ' ' + st['arg'])[:160], 'passed': passed, 'saw': saw})
        c['at'] += 1
        save('check.json', c)
    s = newest()
    request('stop-now', 5)
    end = time.time() + max(10, left() - 20)
    while time.time() < end and s and not result(s):
        time.sleep(3)
    c['done'] = True
    c['ended'] = classify(s) if s else None
    save('check.json', c)
    return dict(check_report(), guard=guard_restore())


def check_report():
    c = load('check.json', {})
    r = c.get('results', [])
    failed = [x for x in r if not x['passed']]
    crashed = (c.get('ended') or {}).get('outcome') == 'crash'
    return {'ok': bool(r) and not failed and not crashed, 'done': bool(c.get('done')), 'file': c.get('file'), 'passed': len(r) - len(failed), 'failed': failed, 'ended': c.get('ended')}


def main(a):
    flag = lambda f: f in a and (a.remove(f) or True)
    def opt(f, d):
        if f in a:
            i = a.index(f)
            v = a[i + 1]
            del a[i:i + 2]
            return v
        return d
    if not a:
        print(__doc__)
        return
    c = a.pop(0)
    if c == 'cmd':
        wait = float(opt('--wait', 6))
        out(answers=answers(send(a), len(a), wait), alive=alive())
    elif c == 'lua':
        out(**ask('lua ' + ' '.join(a), float(opt('--wait', 8))))
    elif c == 'play':
        mission, noguard = flag('--mission'), flag('--no-guard')
        if not closed(10):
            return out(ok=False, text='a game is running already')
        g = None if noguard else guard_save()
        if g and not g['ok'] and 'open since' not in g.get('text', ''):
            return out(ok=False, guard=g)
        reply = request('play', 100)
        st = to_ship(BUDGET - 110 if mission else 60) if reply else 0
        m = to_mission() if mission and st >= 3 else None
        out(ok=st >= 3 and m is not False, state=st, mission=m, guard=g, reply=(reply or 'no reply from the watcher')[:200])
    elif c == 'stop':
        keep = flag('--keep')
        s = newest()
        request('stop-now', 5)
        end = time.time() + 100
        while time.time() < end and s and not result(s):
            time.sleep(3)
        out(ok=bool(s and result(s)), ended=classify(s) if s else None, guard=None if keep else guard_restore())
    elif c == 'guard':
        w = a.pop(0) if a else 'status'
        if w == 'save':
            out(**guard_save(flag('--profile'), flag('--force')))
        elif w == 'restore':
            out(**guard_restore())
        else:
            g = load('guard.json', {})
            out(open=bool(g.get('open')), at=g.get('at'), closed=g.get('closed'), files=len(g.get('files', {})), profile=g.get('profile'))
    elif c == 'soak':
        w = a.pop(0) if a else 'tick'
        if w == 'begin':
            cycles, dwell, mission = int(opt('--cycles', 5)), int(opt('--dwell', 120)), flag('--mission')
            if not a:
                return out(ok=False, text='soak begin <label>')
            old = load('soak.json', {})
            if old and old.get('phase') not in (None, 'done'):
                return out(ok=False, text='a soak is running (%s, cycle %d of %d): finish it with tick' % (old['label'], old['cycle'], old['cycles']))
            g = guard_save()
            save('soak.json', {'label': a[0], 'cycles': cycles, 'dwell': dwell, 'mission': mission, 'cycle': 0, 'phase': 'idle'})
            out(ok=True, label=a[0], cycles=cycles, dwell=dwell, mission=mission, guard=g)
        elif w == 'tick':
            out(**soak_tick())
        else:
            out(report=soak_report(a[0] if a else None))
    elif c == 'classify':
        n = int(a[0]) if a else 5
        d = sorted((os.path.join(SESS, x) for x in os.listdir(SESS)), key=lambda x: os.stat(x).st_mtime)[-n:]
        out(sessions=[classify(x) for x in d if os.path.isdir(x)])
    elif c == 'wait':
        timeout, every = float(opt('--timeout', 60)), float(opt('--every', 1))
        if not a:
            return out(ok=False, text='wait ship | mission | "<command>" "<regex>"')
        out(**wait_for(a[0], a[1] if len(a) > 1 else '.', timeout, every))
    elif c == 'log':
        mark, new, grep, n = flag('--mark'), flag('--new'), opt('--grep', None), int(opt('-n', 20))
        out(**(log_lines(a[0], new, mark, grep, n) if a else {'ok': False, 'text': 'log <mod>'}))
    elif c == 'install':
        ship, mission = flag('--ship'), flag('--mission')
        if len(a) < 2:
            return out(ok=False, text='install <mod folder> <tar or folder>')
        r = install(a[0], a[1])
        if r['ok'] and (ship or mission):
            r['guard'] = guard_save()
            reply = request('play', 100)
            r['state'] = to_ship(BUDGET - 100 if mission else 60) if reply else 0
            if mission and r['state'] == 3:
                r['mission'] = to_mission()
        out(**r)
    elif c == 'check':
        w = a.pop(0) if a else 'report'
        if w == 'begin':
            out(**(check_begin(a[0]) if a else {'ok': False, 'text': 'check begin <file>'}))
        elif w == 'tick':
            out(**check_tick())
        else:
            out(**check_report())
    else:
        print(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
