#!/usr/bin/env python3
"""Coach against coach: two doors on two BBSes and a match server, all on this computer.

    tests/versus.py anetgridiron-fast [--other PROGRAM] [full back quit gone restart clock menu]

full: a whole game, one in HD and one in plain ANSI; back: each side loses the line
and calls back; quit; gone: hangs up for good; restart: the match server goes down
in the middle; clock: nobody picks, the coach does; menu: the front page says who wants a game.  --other: Bob's program, when
it's a different one; a .exe runs under Wine (see tests/wine_caller.c)."""
import atexit, json, os, random, re, shutil, sqlite3, sys, tempfile, time
sys.dont_write_bytecode = True
import test_match_hub
from caller import Call
from test_match_hub import Hub, SECRET

args = sys.argv[1:]
other = None
if "--other" in args:
    i = args.index("--other"); other = args[i + 1]; del args[i:i + 2]
n = next((i for i, a in enumerate(args) if a in ("full", "back", "quit", "gone", "restart", "clock", "menu")), len(args))
cmd, which = args[:n], args[n:] or ["full", "back", "quit", "gone", "restart", "clock", "menu"]
if not cmd:
    sys.exit(__doc__)
top = tempfile.mkdtemp(prefix="grid-versus-")
atexit.register(shutil.rmtree, top, ignore_errors=True)
R = random.Random(7)
FINAL = r"([A-Z][A-Za-z ]+?) (\d+), ([A-Z][A-Za-z ]+?) (\d+)(\. It's in the books)?"
OVER = r"YOU WIN!|They got you|left the game|You were away|You left|lost this game"


class Side:
    def __init__(self, hub, bbs, name, hd=None):
        mine = [other] if other and name == "Bob" else cmd
        if mine[-1].endswith(".exe") and mine[0] != "wine":
            mine = ["wine"] + mine
        self.dir = os.path.join(top, "%s-%d" % (bbs, R.randrange(10 ** 9))); os.makedirs(self.dir + "/hub")
        self.cmd = mine[:-1] + [shutil.copy2(mine[-1], self.dir)]
        url = "http://127.0.0.1:%d" % hub.port
        json.dump({"url": url, "bbs": bbs, "secret": SECRET[bbs], "game": "anetgridiron"}, open(self.dir + "/hub/sync.json", "w"))
        self.name, self.hd, self.seen, self.last = name, hd, "", 0
        self.call()

    def call(self, key=b"P"):
        self.c = Call(self.cmd, hd=self.hd, name=self.name); self.c.front()
        if key:
            self.c.key(key)

    def press(self, keys):
        """read what came, and press one of keys (if any) now and then"""
        if not self.c.read():
            self.c.fail(self.name + "'s door hung up")
        if keys and time.time() - self.last > .15:
            self.last = time.time()
            self.c.s.sendall(R.choice(keys))


PICKS = [b"\r"] * 9 + [b"\x1b[C", b"\x1b[B", b"\x1b[A", b"C", b"F", b"T", b" "]


def kickoff(hub, hd=None):
    a, b = Side(hub, "One", "Ann", hd), Side(hub, "Two", "Bob")
    for x in (a, b):
        x.c.until("Nobody right now|Waiting for a game", 60, x.name + " in the lobby")
    a.c.key(b"W"); a.c.until("on the list", 20, "Ann waits")
    b.c.until("Ann", 20, "Bob sees Ann"); b.c.key(b"\r")
    a.c.also, b.c.also = [b.c], [a.c]
    for x in (a, b):
        x.c.until("KICKOFF", 30, x.name + " kicks off")
    return a, b


def on(a, b, stop, secs, keys=(PICKS, PICKS)):
    end = time.time() + secs
    while time.time() < end:
        for x, k in zip((a, b), keys):
            if not re.search(OVER, x.c.text()):
                x.press(k)
            else:
                x.c.read()
        if stop():
            return
        time.sleep(.01)
    a.c.fail("not within %d seconds | Bob: %s" % (secs, b.c.text()[-900:]))


def finals(a, b):
    on(a, b, lambda: all(re.search(FINAL, x.c.text()) and re.search(OVER, x.c.text()) for x in (a, b)), 600)
    time.sleep(.5); f = []
    for x in (a, b):
        x.c.read(); f.append(re.search(FINAL, x.c.text()[re.search(OVER, x.c.text()).start():]).groups())
    if (f[0][1], f[0][3]) != (f[1][3], f[1][1]):
        a.c.fail("two different scores: %s" % f)
    return int(f[0][1]), int(f[0][3])


def record(hub):
    return sqlite3.connect(hub.cfg["database"]).execute("SELECT player0, player1, score0, score1, won, forfeit FROM results").fetchall()


def bye(*sides):
    for x in sides:
        x.c.hang_up()


def check(ok, what):
    if not ok:
        sys.exit("FAILED: " + what)
    print("  ok:", what, flush=True)


def full():
    hub = Hub(); a, b = kickoff(hub, (8, 16)); t = time.time()
    b.c.s.sendall(b"")
    s = finals(a, b); r = record(hub)
    check(r == [("Ann", "Bob", s[0], s[1], 0 if s[0] > s[1] else 1 if s[1] > s[0] else -1, 0)], "both doors and the server say %d - %d, after %d seconds" % (*s, time.time() - t))
    if b"SyncTERM:P;" not in a.c.raw or b"\x1b_" in b.c.raw:
        a.c.fail("Ann should have HD, Bob not")
    for x in (a, b):
        x.c.walk("Waiting for a game", 60, x.name + " back in the lobby", after=OVER)
    a.c.key(b"B"); a.c.until("Won Lost Tied.*Bob", 20, "on the board")
    bye(a, b); hub.stop()


def back():
    for who in (0, 1):
        hub = Hub(); p = kickoff(hub); x, o = p[who], p[1 - who]
        on(*p, lambda: re.search("(1st|2nd|3rd) . ", x.c.text()) and re.search("READY|thinking", x.c.text()), 120)
        x.c.hang_up(); t = time.time()
        while time.time() - t < 3:
            o.press(PICKS)
        x.call(); x.c.also, o.c.also = [o.c], [x.c]; x.c.until("Picking up where you left off", 60, x.name + " called back"); s = finals(*p)
        check([(q[2], q[3]) for q in record(hub)] == [s], "and it ended %d - %d for both" % s)
        bye(*p); hub.stop()


def quit():
    hub = Hub(); a, b = kickoff(hub); time.sleep(5)
    a.c.until("Leave\\?", 60, "are you sure", press=b"Q"); a.c.key(b"Y"); a.c.until("You left the game", 30, "Ann left")
    b.c.until("YOU WIN|left the game", 60, "Bob hears it"); bye(a, b); hub.stop()


def gone():
    hub = Hub(gone_seconds=8); a, b = kickoff(hub); on(a, b, lambda: "thinking" in b.c.text() or "READY" in b.c.text(), 60)
    b.c.hang_up(); a.c.also = []; a.c.until("left the game. You win", 60, "Ann wins when Bob stays away", press=b"\r"); bye(a); hub.stop()


def restart():
    hub = Hub(); a, b = kickoff(hub); on(a, b, lambda: "thinking" in a.c.text() or "READY" in a.c.text(), 60)
    hub.stop(); hub.cfg["port"] = hub.port; time.sleep(2); hub.start()
    on(a, b, lambda: all("lost this game" in x.c.text() for x in (a, b)), 90)
    check(record(hub) == [], "both are told, and it counts for nobody"); bye(a, b); hub.stop()


def clock():
    hub = Hub(); a, b = kickoff(hub)                                            # both are read all the time: a door nobody reads from
    on(a, b, lambda: all("You called" in x.c.text() for x in (a, b)), 60, ("", ""))     # stands still, and the other one says so instead
    print("  ok: both coaches pick when time's up", flush=True)
    bye(a, b); hub.stop()


def menu():
    hub = Hub(); a, b = Side(hub, "One", "Ann"), Side(hub, "Two", "Bob")
    a.c.until("Nobody right now", 60, "Ann in the lobby"); a.c.key(b"W"); a.c.until("on the list", 20, "Ann waits")
    b.c.until("Ann", 20, "Bob's list has Ann"); b.c.key(b"Q")
    b.c.until("Ann of One wants a game! Press P", 30, "Bob's front page, too"); b.c.key(b"P")
    b.c.until("Waiting for a game.*Ann", 20, "and P goes there"); b.c.key(b"\r")
    for x in (a, b):
        x.c.until("KICKOFF", 30, x.name + " kicks off")
    b.c.hang_up(); b.call(None); b.c.also = [a.c]
    b.c.until("Your game against Ann is still on", 30, "Bob called back, and is told"); b.c.key(b"P")
    b.c.until("KICKOFF|Picking up where", 30, "back in it"); bye(a, b); hub.stop()


for w in which:
    print(w, flush=True); globals()[w]()
print("all passed")
