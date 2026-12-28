#!/usr/bin/env python3
"""Adds the A-Net match server (live games between BBSes) to the A-Net hub.

    sudo python3 install.py            look, show what would change, ask, then do it
    sudo python3 install.py --look     look and show only; changes nothing
    sudo python3 install.py --undo     take it out again (finished games are kept)

It learns the account and the files from the running lobby (anet-chat).  The score
hub, the lobby, their settings and the BBSes' keys are not touched.  The one file
of yours it changes is the nginx one with chat.a-net.online: backed up first,
tested, and put back by itself if nginx doesn't like it.  Safe to run again.
"""
import argparse, difflib, json, os, pwd, grp, re, shlex, shutil, subprocess, sys, tempfile, time, urllib.error, urllib.request, socket
from pathlib import Path

HERE = Path(__file__).resolve().parent
SITE, PORTS = 'chat.a-net.online', [3022] + list(range(3032, 3100))
PROGRAM, SETTINGS = Path('/opt/anet-match/match_hub.py'), Path('/etc/anet-match/match-hub.json')
UNIT, BACKUPS = Path('/etc/systemd/system/anet-match.service'), Path('/var/backups/anet-match')
BEGIN, END = '# A-Net match server: begin', '# A-Net match server: end'


def stop(why):
    sys.exit('\nSTOPPED: ' + why)


def run(*cmd, check=True):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    if check and r.returncode:
        stop(' '.join(cmd) + '\n' + (r.stderr or r.stdout).strip())
    return r


def show(unit, what):
    return run('systemctl', 'show', unit, '-p', what, '--value').stdout.strip()


def put(path, text, mode, owner=(0, 0)):
    """a whole new file or the old one, never half of it"""
    fd, tmp = tempfile.mkstemp(prefix='.anet-', dir=str(path.parent))
    with os.fdopen(fd, 'w') as f:
        f.write(text); f.flush(); os.fsync(f.fileno())
    os.chmod(tmp, mode); os.chown(tmp, *owner); os.replace(tmp, str(path))


# ---- nginx -----------------------------------------------------------------

def tokens(text):
    """(start, end, word) with comments skipped and quotes kept together"""
    for m in re.finditer(r'''\s+|\#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[{};]|(?:\\.|\$\{[^}]*\}|[^\s{};"'\\])+''', text):
        w = m.group()
        if not w[0].isspace() and w[0] != '#':
            yield m.start(), m.end(), w


def servers(text):
    """every server { }: where it closes, its own directives, its locations"""
    found, stack, words = [], [], []
    for a, b, w in tokens(text):
        if w == '{':
            stack.append({'head': words, 'has': [], 'inner': []}); words = []
        elif w == '}':
            if not stack:
                stop('unbalanced } in an nginx file')
            s = stack.pop(); s['close'] = a; words = []
            if s['head'] == ['server']:
                found.append(s)
            elif stack:
                stack[-1]['inner'].append(s)
        elif w == ';':
            if stack:
                stack[-1]['has'].append(words)
            words = []
        else:
            words.append(w)
    return found


def ours(s):
    names = [n for d in s['has'] if d and d[0] == 'server_name' for n in d[1:]]
    tls = any(d and (d[0] == 'listen' and 'ssl' in d) or d[:2] == ['ssl', 'on'] for d in s['has'])
    return SITE in names and tls


def nginx_file():
    """the file, its text, and the one server { } the games talk to"""
    dump = run('nginx', '-T').stdout
    hits = []
    for name in dict.fromkeys(re.findall(r'^# configuration file (.*):$', dump, re.M)):
        p = Path(name).resolve()
        if p.is_file() and p not in [h[0] for h in hits]:
            text = p.read_text()
            hits += [(p, text, s) for s in servers(text) if ours(s)]
    if len(hits) != 1:
        stop('expected one HTTPS server { } for %s in nginx, found %d%s' % (SITE, len(hits), ''.join('\n  ' + str(h[0]) for h in hits)))
    return hits[0]


def without(text):
    return re.sub(r'\n?[ \t]*' + re.escape(BEGIN) + r'.*?' + re.escape(END) + r'[ \t]*\n', '', text, flags=re.S)


def with_ours(text, s, port):
    limit = ''
    for l in s['inner']:                                     # the lobby's own rate limit, if it has one
        if l['head'][-1:] == ['/v1/chat']:
            limit = ''.join('        %s;\n' % ' '.join(d) for d in l['has'] if d and d[0] == 'limit_req')
    block = ('\n    %s\n    location = /v1/match {\n%s        client_max_body_size 128k;\n        proxy_pass http://127.0.0.1:%d;\n'
             '        proxy_set_header Host $host;\n        proxy_connect_timeout 2s;\n        proxy_read_timeout 15s;\n    }\n    %s\n') % (BEGIN, limit, port, END)
    at = s['close']; line = text.rfind('\n', 0, at) + 1
    at = line if not text[line:at].strip() else at
    return text[:at].rstrip('\n') + '\n' + block + text[at:]


def swap_nginx(path, old, new):
    BACKUPS.mkdir(parents=True, exist_ok=True); os.chmod(str(BACKUPS), 0o700)
    keep = BACKUPS / (path.name + time.strftime('.%Y%m%d-%H%M%S'))
    shutil.copy2(str(path), str(keep)); st = path.stat()
    put(path, new, st.st_mode & 0o777, (st.st_uid, st.st_gid))
    r = run('nginx', '-t', check=False)
    if not r.returncode:
        r = run('systemctl', 'reload', 'nginx', check=False)
    if r.returncode:
        put(path, old, st.st_mode & 0o777, (st.st_uid, st.st_gid))
        run('systemctl', 'reload', 'nginx', check=False)
        stop('nginx did not accept the change; %s is back as it was.\n%s' % (path, r.stderr.strip()))
    print('  nginx changed; the old file is kept as', keep)


# ---- checks ----------------------------------------------------------------

def ask(url, body=None):
    """(status, answer) of a web request; (0, why) when nobody answers"""
    try:
        with urllib.request.urlopen(urllib.request.Request(url, body), timeout=10) as r:
            return r.status, r.read(300).decode('ascii', 'replace')
    except urllib.error.HTTPError as e:
        return e.code, e.read(300).decode('ascii', 'replace')
    except (OSError, ValueError) as e:
        return 0, str(e)


def free_port():
    """one nobody listens on, and nginx doesn't send anything to (its program may just be off right now)"""
    dump = run('nginx', '-T').stdout
    for port in PORTS:
        if re.search(r':%d\b' % port, dump):
            continue
        with socket.socket() as k:
            k.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            try:
                k.bind(('', port)); return port
            except OSError:
                pass
    stop('no free port found')


def stranger():
    """a request from a BBS that doesn't exist: 403 means the server is up AND could read the hub's list"""
    return json.dumps({'bbs': 'No Such BBS (install check)', 'game': 'anetgridiron', 'session': '0' * 32, 'op': 'board', 'seq': 1, 'timestamp': int(time.time())}).encode()


def answers(url, tries=15):
    a = (0, '')
    for _ in range(tries):
        a = ask(url, stranger())
        if a[0] == 403 and 'BBS denied' in a[1]:
            return True, a
        time.sleep(1)
    return False, a


def look():
    """what the running lobby uses"""
    if show('anet-chat', 'LoadState') != 'loaded' or show('anet-chat', 'ActiveState') != 'active':
        stop('the lobby (anet-chat) is not running on this machine. Is this the hub?')
    user = show('anet-chat', 'User')
    if not user or user == 'root':
        stop('the lobby runs as root; I expected an account of its own. Nothing was changed.')
    account = pwd.getpwnam(user)
    group = show('anet-chat', 'Group') or grp.getgrgid(account.pw_gid).gr_name
    m = re.search(r'argv\[\]=(.*?) ;', show('anet-chat', 'ExecStart'))
    argv = shlex.split(m.group(1)) if m else []
    if '--config' not in argv[:-1]:
        stop("can't tell which settings file the lobby uses")
    chat = Path(argv[argv.index('--config') + 1])
    if not chat.is_absolute():
        chat = Path(show('anet-chat', 'WorkingDirectory').lstrip('!-') or '/') / chat
    chat = chat.resolve()
    scores = Path(json.loads(chat.read_text())['score_config'])
    scores = scores if scores.is_absolute() else chat.parent / scores
    more = show('anet-chat', 'SupplementaryGroups')
    return user, group, (account.pw_uid, grp.getgrnam(group).gr_gid), scores, more


def unit(user, group, more):
    t = (HERE / 'anet-match.service').read_text()
    t = re.sub(r'(?m)^User=.*$', lambda m: 'User=' + user, t)
    return re.sub(r'(?m)^Group=.*$', lambda m: 'Group=' + group + ('\nSupplementaryGroups=' + more if more else ''), t)


def sees(user, group, owner, scores, more):
    """run its own check as the lobby's account, from a throw-away folder"""
    with tempfile.TemporaryDirectory(prefix='anet-match-') as d:
        os.chmod(d, 0o755)
        shutil.copy(str(HERE / 'match_hub.py'), d + '/match_hub.py'); os.chmod(d + '/match_hub.py', 0o644)
        put(Path(d) / 'c.json', json.dumps({'database': '/nonexistent', 'score_config': str(scores)}), 0o644)
        cmd = ['setpriv', '--reuid', str(owner[0]), '--regid', str(owner[1])]
        ids = [str(grp.getgrnam(g).gr_gid) for g in more.split()]
        cmd += ['--groups', ','.join(ids)] if ids else ['--init-groups']
        r = run(*cmd, '/usr/bin/python3', '-B', d + '/match_hub.py', '--config', d + '/c.json', '--check', check=False)
    if r.returncode:
        stop("the account %s can't read the hub's BBS list:\n%s" % (user, r.stderr.strip().splitlines()[-1:]))
    n = int(r.stdout)
    if not n:
        stop('no BBSes found through %s. Nothing was changed.' % scores)
    return n


def undo():
    path, text, s = nginx_file(); new = without(text)
    if new != text:
        swap_nginx(path, text, new)
    if UNIT.exists():
        run('systemctl', 'disable', '--now', 'anet-match'); UNIT.unlink(); run('systemctl', 'daemon-reload')
    print('The match server is out. Finished games are still in /var/lib/anet-match.')


def main():
    p = argparse.ArgumentParser(); p.add_argument('--look', action='store_true'); p.add_argument('--undo', action='store_true')
    args = p.parse_args()
    if os.geteuid():
        stop('run it with sudo')
    os.umask(0o022)
    if args.undo:
        return undo()

    print('Looking at the hub...')
    user, group, owner, scores, more = look()
    n = sees(user, group, owner, scores, more)
    path, text, s = nginx_file()
    base = without(text)
    s = next(x for x in servers(base) if ours(x))
    if any(l['head'][-1:] == ['/v1/match'] for l in s['inner']):
        stop('%s already has a /v1/match I did not put there' % path)
    active = show('anet-match', 'ActiveState') == 'active'
    cfg = json.loads((SETTINGS if SETTINGS.exists() else HERE / 'match-hub.example.json').read_text())
    if not (active and SETTINGS.exists()):
        cfg['port'] = free_port()
    port = cfg['port']; cfg['score_config'] = str(scores)
    new = with_ours(base, s, port)

    print('\n  account        %s (the same as the lobby)\n  score hub      %s\n  BBSes it sees  %d\n  port           %d (inside the hub only)\n' % (user, scores, n, port))
    print('It will write:\n  %s\n  %s\n  %s' % (PROGRAM, SETTINGS, UNIT))
    print('and change this in nginx:' if new != text else 'nginx already has its part.')
    sys.stdout.writelines('  ' + l for l in difflib.unified_diff(text.splitlines(True), new.splitlines(True), str(path), str(path) + ' (new)'))
    if active:
        print('\nIt is running already: this restarts it, and games being played right now end.')
    if args.look:
        return print('\nOnly looked. Nothing was changed.')
    try:
        yes = input('\nGo ahead? (y/n) ').strip().lower() in ('y', 'yes')
    except EOFError:
        yes = False
    if not yes:
        return print('Nothing was changed.')

    print('\nInstalling...')
    for d in (PROGRAM.parent, SETTINGS.parent):
        d.mkdir(parents=True, exist_ok=True); os.chmod(str(d), 0o755)
    put(PROGRAM, (HERE / 'match_hub.py').read_text(), 0o644)
    put(SETTINGS, json.dumps(cfg, indent=2) + '\n', 0o600, owner)
    put(UNIT, unit(user, group, more), 0o644)
    run('systemctl', 'daemon-reload'); run('systemctl', 'enable', 'anet-match'); run('systemctl', 'restart', 'anet-match')
    good, a = answers('http://127.0.0.1:%d/v1/match' % port)
    if not good:
        log = run('journalctl', '-u', 'anet-match', '-n', '15', '--no-pager', check=False).stdout
        run('systemctl', 'disable', '--now', 'anet-match', check=False)
        stop('the match server did not start right, so it is off again and nginx was not changed.\n%s\n%s' % (a, log))
    print('  match server running, and it can read the BBS list')
    if new != text:
        swap_nginx(path, text, new)
    good, a = answers('https://%s/v1/match' % SITE, 5)
    if not good:
        stop('it runs here, but https://%s/v1/match did not answer as it should: %s\nTo take it out: sudo python3 %s --undo' % (SITE, a, Path(__file__).resolve()))
    print('  https://%s/v1/match answers' % SITE)
    c = ask('https://%s/health' % SITE)
    print('  the lobby still answers' if c[0] == 200 else '  WARNING: the lobby gave %s' % (c,))
    print('\nDONE: the match server is live.')


if __name__ == '__main__':
    main()
