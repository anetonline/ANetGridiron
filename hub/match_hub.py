#!/usr/bin/env python3
"""A-Net match server: two callers, on any two BBSes, play each other live.

It knows nothing about the games.  It introduces two coaches, keeps both picks
secret until both are in, passes each finished play from the home door to the
other one, remembers the last one for a caller who lost the line, and keeps the
record of who beat whom.  Same signed requests and enrollment as the lobby
(chat_hub.py); standard library only; HTTPS reverse proxy required.

  POST /v1/match  {"bbs","game","session","op","seq","timestamp", ...}
    enter  player caller team ver   -> waiting, match
    offer  on(0/1) team             -> waiting, match
    join   with(id) team            -> match
    poll   match turn need said     -> picks, in, play, says, idle, state   (answers when there is news)
    pick   match turn pick
    play   match turn data          (home only)
    say    match text
    result match score[2]           -> counted
    leave  [match]                  (in the middle of a match: it's lost)
    board                           -> board
"""
import argparse, hashlib, hmac, ipaddress, json, re, secrets, sqlite3, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Condition

GAMES = ('anetgridiron',)
OPS = ('enter', 'offer', 'join', 'poll', 'pick', 'play', 'say', 'result', 'leave', 'board')


def enrollment(cfg):
    """(enrolled BBSes, score hub settings): the list is found the way the score hub finds it, beside its database, else beside its settings"""
    path = Path(cfg['score_config']).resolve(); scores = json.loads(path.read_text())
    near = lambda p: Path(p) if Path(p).is_absolute() else path.parent / p
    if scores.get('enrollment_database'):
        places = [near(scores['enrollment_database'])]
    else:
        places = [near(scores.get('database', 'scores.sqlite')).with_name('enrolled-peers.json'), path.parent / 'enrolled-peers.json']
    for p in places:
        try:
            return json.loads(p.read_text()), scores
        except FileNotFoundError:
            pass
    return {}, scores


def known(cfg):
    """how many BBSes could play: says whether the settings point at the right files, and shows no secret"""
    enrolled, scores = enrollment(cfg)
    names = set(enrolled) | set(scores.get('peers', {}))
    for g in scores.get('games', {}).values():
        if g.get('sharing'):
            names |= set(g.get('peers', {}))
    return len(names)


def make_server(cfg):
    db = sqlite3.connect(cfg.get('database', 'match.sqlite'), check_same_thread=False)
    db.execute('''CREATE TABLE IF NOT EXISTS results (id TEXT PRIMARY KEY, game TEXT, ended INTEGER, forfeit INTEGER,
      bbs0 TEXT, player0 TEXT, bbs1 TEXT, player1 TEXT, score0 INTEGER, score1 INTEGER, won INTEGER)''')
    db.commit()
    news = Condition()
    people, matches = {}, {}                                 # session -> person, id -> match
    HOLD, GONE = float(cfg.get('hold', 2)), int(cfg.get('gone_seconds', 120))
    STALL, OFFER = int(cfg.get('stall_seconds', 90)), 20
    PAIR = int(cfg.get('counted_per_pair_per_day', 3))

    def peer(bbs):
        enrolled, scores = enrollment(cfg)
        p = enrolled.get(bbs) or scores.get('peers', {}).get(bbs)
        if p:
            return p
        for g in scores.get('games', {}).values():
            if g.get('sharing') and bbs in g.get('peers', {}):
                return g['peers'][bbs]
        return None

    def printable(v, most):
        return isinstance(v, str) and 1 <= len(v) <= most and all(32 <= ord(c) < 127 and c != '`' for c in v)

    def whole(v, lo, hi):
        return type(v) is int and lo <= v <= hi

    def finish(m, won, score, forfeit):
        """won: 0, 1 or -1; a pair's games count a few times a day, so nobody farms wins"""
        if m['state'] != 'on':
            return
        now = int(time.time()); a, b = m['who']; m['state'] = 'forfeit' if forfeit else 'over'; m['won'] = won; m['ended'] = now
        n = db.execute('''SELECT COUNT(*) FROM results WHERE game=? AND ended>? AND ((bbs0=? AND player0=? AND bbs1=? AND player1=?)
          OR (bbs0=? AND player0=? AND bbs1=? AND player1=?))''', (m['game'], now - now % 86400 - 1, a['bbs'], a['player'], b['bbs'], b['player'],
                                                                     b['bbs'], b['player'], a['bbs'], a['player'])).fetchone()[0]
        m['counted'] = n < PAIR and (m['plays'] >= 5 or not forfeit)
        if m['counted']:
            db.execute('INSERT OR IGNORE INTO results VALUES(?,?,?,?,?,?,?,?,?,?,?)', (m['id'], m['game'], now, int(forfeit), a['bbs'], a['player'], b['bbs'], b['player'], score[0], score[1], won)); db.commit()

    def tidy():
        now = time.time()
        for m in list(matches.values()):
            if m['state'] == 'on':
                late = [now - w['seen'] > GONE for w in m['who']]
                p = m['picks'].get(m['turn'], {})
                if len(p) == 1 and now - m['first'] > STALL:
                    late[1 - next(iter(p))] = True
                if all(late):
                    m['state'] = 'lost'; m['ended'] = now; m['won'] = -1; m['counted'] = False
                elif any(late):
                    finish(m, 0 if late[1] else 1, m['score'], True)
            elif now - m['ended'] > 600:
                del matches[m['id']]
        for sid, p in list(people.items()):
            if now - p['seen'] > GONE + 30:
                del people[sid]

    def waiting(me):                                         # flat: w0id, w0player, ... : the doors read them with a tiny parser
        now = time.time()
        l = [{'id': p['id'], 'player': p['player'], 'bbs': p['bbs'], 'team': p['team']} for p in people.values()
                if p['offer'] and p['game'] == me['game'] and p['ver'] == me['ver'] and now - p['seen'] < OFFER and (p['bbs'], p['caller']) != (me['bbs'], me['caller'])][:12]
        return {'waiting': len(l), **{f'w{i}{k}': v for i, x in enumerate(l) for k, v in x.items()}}

    def current(me):
        for m in matches.values():
            if m['state'] == 'on' and m['game'] == me['game']:
                for s in (0, 1):
                    if (m['who'][s]['bbs'], m['who'][s]['caller']) == (me['bbs'], me['caller']):
                        return m, s
        return None, 0

    def about(m, s):
        o = m['who'][1 - s]
        return {'match': m['id'], 'side': s, 'player': o['player'], 'bbs': o['bbs'], 'team0': m['teams'][0], 'team1': m['teams'][1], 'turn': m['turn'], 'seed': m['seed']}

    def board(game):
        t = {}
        for b0, p0, b1, p1, won in db.execute('SELECT bbs0,player0,bbs1,player1,won FROM results WHERE game=?', (game,)):
            for i, k in enumerate(((b0, p0), (b1, p1))):
                r = t.setdefault(k, [0, 0, 0]); r[2 if won < 0 else 0 if won == i else 1] += 1
        rows = sorted(t.items(), key=lambda x: (-(3 * x[1][0] + x[1][2]), x[1][1], x[0]))[:13]
        return {'board': len(rows), **{f'b{i}{k}': v for i, ((b, p), (w, l, d)) in enumerate(rows) for k, v in (('won', w), ('lost', l), ('tied', d), ('player', p), ('bbs', b))}}

    class Handler(BaseHTTPRequestHandler):
        protocol_version = 'HTTP/1.1'

        def setup(self):
            super().setup(); self.connection.settimeout(15)

        def respond(self, status, obj):
            body = json.dumps(obj, separators=(',', ':')).encode()
            self.send_response(status)
            for k, v in (('Content-Type', 'application/json'), ('Content-Length', str(len(body))), ('Cache-Control', 'no-store'), ('X-Content-Type-Options', 'nosniff'), ('Connection', 'close')):
                self.send_header(k, v)
            self.end_headers(); self.wfile.write(body); self.close_connection = True

        def do_GET(self):
            return self.respond(200, {'ok': True, 'service': 'a-net-match'}) if self.path == '/health' else self.respond(404, {'error': 'not found'})

        def do_POST(self):
            if self.path != '/v1/match':
                return self.respond(404, {'error': 'not found'})
            try:
                n = int(self.headers.get('Content-Length', '0'))
                if not 2 <= n <= 131072:
                    return self.respond(413, {'error': 'payload size'})
                raw = self.rfile.read(n); d = json.loads(raw); bbs, op = d['bbs'], d['op']
                if not printable(bbs, 64) or d['game'] not in GAMES or op not in OPS or not re.fullmatch('[0-9a-f]{32}', d['session']):
                    raise ValueError()
                if not whole(d['seq'], 1, 2**53) or not whole(d['timestamp'], 0, 2**53) or abs(time.time() - d['timestamp']) > 60:
                    raise ValueError()
                if op == 'enter' and not (printable(d['player'], 32) and re.fullmatch('[0-9a-f]{64}', d['caller']) and whole(d['ver'], 1, 999)):
                    raise ValueError()
                if op in ('enter', 'offer', 'join') and not whole(d['team'], 0, 63):
                    raise ValueError()
                if not isinstance(d.get('match', ''), str) or not isinstance(d.get('with', ''), str):
                    raise ValueError()
                if op in ('poll', 'pick', 'play') and not whole(d['turn'], 0, 9999):
                    raise ValueError()
                if op == 'pick' and not whole(d['pick'], 0, 255):
                    raise ValueError()
                if op == 'play' and not re.fullmatch('[A-Za-z0-9+/=]{4,98304}', d['data']):
                    raise ValueError()
                if op == 'say' and not printable(d['text'], 70):
                    raise ValueError()
                if op in ('result', 'play') and not (len(d['score']) == 2 and all(whole(x, 0, 999) for x in d['score'])):
                    raise ValueError()
            except (KeyError, ValueError, TypeError, RecursionError):
                return self.respond(400, {'error': 'invalid request'})
            try:
                p = peer(bbs)
            except (OSError, ValueError):
                return self.respond(503, {'error': 'credential store unavailable'})
            address = ipaddress.ip_address(self.client_address[0])
            inside = lambda key: any(address in ipaddress.ip_network(c, strict=False) for c in p.get(key, []))
            if not p or p.get('match_disabled') or inside('blocked_ips') or (p.get('allowed_ips') and not inside('allowed_ips')):
                return self.respond(403, {'error': 'BBS denied'})
            secret = p.get('secret', '')
            if len(secret) < 32 or secret.startswith('REPLACE'):
                return self.respond(503, {'error': 'credential unavailable'})
            if not hmac.compare_digest(hmac.new(secret.encode(), raw, hashlib.sha256).hexdigest(), self.headers.get('X-A-Net-Signature', '')):
                return self.respond(401, {'error': 'signature'})
            with news:
                status, answer = self.serve(op, d, bbs)
            return self.respond(status, answer)

        def serve(self, op, d, bbs):
            now = time.time(); tidy(); me = people.get(d['session'])
            if me and (me['bbs'] != bbs or me['game'] != d['game'] or d['seq'] <= me['seq']):
                return 409, {'error': 'session conflict or replay'}
            if op == 'enter':
                if not me and sum(x['bbs'] == bbs for x in people.values()) >= 64:
                    return 429, {'error': 'session limit'}
                me = people[d['session']] = {'id': secrets.token_hex(8), 'bbs': bbs, 'game': d['game'], 'player': d['player'], 'caller': d['caller'], 'team': d['team'], 'ver': d['ver'], 'offer': False, 'seen': now, 'seq': d['seq']}
                m, s = current(me)
                if m:
                    m['who'][s] = me                         # back after a lost line
            if not me:
                return 409, {'error': 'enter first'}
            me['seen'], me['seq'] = now, d['seq']
            if op == 'board':
                return 200, {'ok': True, **board(me['game'])}
            if op in ('enter', 'offer', 'join'):
                m, s = current(me); me['team'] = d['team']
                if op == 'offer' and not m:
                    me['offer'] = bool(d.get('on')); news.notify_all()
                    if me['offer']:                          # wait a moment for somebody
                        end = now + HOLD
                        while not m and time.time() < end:
                            news.wait(end - time.time()); m, s = current(me)
                        me['seen'] = time.time()
                if op == 'join' and not m:
                    o = next((x for x in people.values() if x['id'] == d.get('with') and x['offer'] and x['game'] == me['game'] and x['ver'] == me['ver'] and now - x['seen'] < OFFER), None)
                    if not o or (o['bbs'], o['caller']) == (me['bbs'], me['caller']) or current(o)[0]:
                        return 200, {'ok': True, 'taken': 1, **waiting(me)}
                    s = 1; me['offer'] = o['offer'] = False
                    m = {'id': secrets.token_hex(16), 'game': me['game'], 'who': [o, me], 'teams': [o['team'], me['team']], 'turn': 0, 'seed': secrets.randbelow(2**30) + 1, 'picks': {}, 'first': 0,
                         'play': None, 'plays': 0, 'score': [0, 0], 'says': [], 'result': {}, 'state': 'on', 'won': -1, 'counted': False, 'ended': 0}
                    matches[m['id']] = m; news.notify_all()
                return 200, {'ok': True, **waiting(me), **(about(m, s) if m else {})}
            if op == 'leave' and not d.get('match'):
                people.pop(d['session'], None); return 200, {'ok': True}
            m = matches.get(d.get('match')); s = 0 if m and m['who'][0] is me else 1
            if not m or m['who'][s] is not me:
                return 410, {'error': 'no such match'}
            if op == 'leave':
                finish(m, 1 - s, m['score'], True); news.notify_all(); return 200, {'ok': True}
            if op == 'pick' and m['state'] == 'on' and d['turn'] == m['turn']:
                p = m['picks'].setdefault(m['turn'], {})
                if not p:
                    m['first'] = now
                p.setdefault(s, d['pick']); news.notify_all()             # no second thoughts
            elif op == 'play' and s == 0 and m['state'] == 'on' and d['turn'] == m['turn']:
                m['play'] = (m['turn'], d['data']); m['score'] = d['score']; m['turn'] += 1; m['plays'] += 1; m['picks'].pop(m['turn'] - 1, None); news.notify_all()
            elif op == 'say':
                m['says'].append((s, d['text'])); news.notify_all()
            elif op == 'result':
                m['result'][s] = d['score']
                if len(m['result']) == 2:
                    if m['result'][0] == m['result'][1]:
                        a, b = d['score']; finish(m, 0 if a > b else 1 if b > a else -1, d['score'], False)
                    elif m['state'] == 'on':
                        m['state'] = 'lost'; m['ended'] = now
                    news.notify_all()
            elif op == 'poll':
                said, need, end = d.get('said', 0), d.get('need'), now + HOLD
                other = lambda: (1 - s) in m['picks'].get(d['turn'], {})
                was = other()
                while time.time() < end and m['state'] == 'on' and len(m['says']) <= said and other() == was and not (need == 'picks' and len(m['picks'].get(d['turn'], {})) == 2) and not (need == 'play' and m['play'] and m['play'][0] >= d['turn']):
                    news.wait(max(.01, end - time.time()))
                me['seen'] = time.time()
            t, p = d.get('turn', m['turn']), m['picks'].get(d.get('turn', m['turn']), {})
            said = d.get('said', 0) if whole(d.get('said', 0), 0, 1 << 20) else 0
            a = {'ok': True, 'state': m['state'], 'turn': m['turn'], 'in': int((1 - s) in p), 'mine': int(s in p), 'idle': int(time.time() - m['who'][1 - s]['seen']), 'won': m['won'], 'counted': int(m['counted']),
                 'said': len(m['says'])}
            for i, (w, x) in enumerate(m['says'][said:][-6:]):
                a[f'say{i}'] = ('*' if w == s else ' ') + x
            if len(p) == 2:
                a['pick0'], a['pick1'] = p[0], p[1]
            if op == 'poll' and d.get('need') == 'play' and m['play'] and m['play'][0] >= d['turn']:
                a['playturn'], a['play'] = m['play']
            return 200, a

        def log_message(self, fmt, *args):
            pass

    class Server(ThreadingHTTPServer):
        daemon_threads = True
        request_queue_size = 64

    return Server((cfg.get('listen', '127.0.0.1'), int(cfg.get('port', 3022))), Handler)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(); parser.add_argument('--config', default='match-hub.json')
    parser.add_argument('--check', action='store_true', help='print how many BBSes it can see, and stop')
    args = parser.parse_args(); path = Path(args.config).resolve()
    config = json.loads(path.read_text())
    for key in ('database', 'score_config'):
        if not Path(config[key]).is_absolute():
            config[key] = str(path.parent / config[key])
    if args.check:
        print(known(config)); raise SystemExit(0)
    server = make_server(config); print('A-Net match server listening on', server.server_address, flush=True); server.serve_forever()
