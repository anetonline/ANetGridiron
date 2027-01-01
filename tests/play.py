#!/usr/bin/env python3
"""Calls the door over a socket, the way a BBS does, and plays it.

    tests/play.py anetgridiron          the real program: every page, hang-ups, HD in
                                        every cell size, a screen mode without HD, two
                                        nodes, a broken save, bulletins
    tests/play.py --fast anetgridiron-fast      a build that doesn't wait (-DGRID_FAST):
                                        the Daily Challenge and a season game to the end

Anything before the program is run as a prefix: tests/play.py arch -x86_64 ./anetgridiron"""
import atexit, glob, os, re, shutil, socket, subprocess, sys, tempfile, time
sys.dont_write_bytecode = True
from caller import Call, VER

cmd = sys.argv[1:]
fast = cmd[:1] == ["--fast"]
cmd = cmd[fast:]
if not cmd:
    sys.exit(__doc__)
home = tempfile.mkdtemp(prefix="grid-home-")           # the door keeps its data beside the program
atexit.register(shutil.rmtree, home, ignore_errors=True)
cmd[-1] = shutil.copy2(cmd[-1], home)
print(subprocess.run(cmd + ["--version"], check=True, capture_output=True, text=True).stdout.strip(), flush=True)
saves = lambda: sorted(glob.glob(home + "/data/coaches/*.dat"))


def page(c, key, want, back="Trophy case"):
    c.key(key); c.until(want, 20, want)
    c.key(b"q"); c.until(back, 20, "back")


if fast:
    print("the Daily Challenge, by the computer's advice")
    c = Call(cmd); c.front()
    c.key(b"D"); c.until("THE TWO-MINUTE DRILL", 20, "the challenge")
    c.key(b"P"); c.until("points\\.", 240, "played to the end", press=b"A")
    if "You did it!" not in c.text() and "So close." not in c.text():
        c.fail("no verdict")
    c.walk("Trophy case", 60, "the front page")
    c.key(b"D"); c.until("You made \\d+ points today", 20, "only one try a day")
    c.key(b"\r"); c.until("Trophy case", 20, "the front page")
    print("a season game")
    c.key(b"S"); c.until("CHOOSE YOUR TEAM", 20, "a team to pick"); c.key(b"\r")
    c.until("HOW HARD", 20, "how hard"); c.key(b"\r")
    c.until("THE SEASON", 20, "the season"); c.key(b"\r")
    c.until("FINAL", 400, "a whole game", press=b"A")
    c.walk("Trophy case", 60, "and back on the front page", b"B")
    c.key(b"S"); c.until("Season points \\d+.*(Next: the|Practice)", 20, "it's in the standings")
    c.hang_up()
    print("a game cut off again and again still ends")
    for n in range(12):
        c = Call(cmd, name="Clumsy"); c.front(); c.key(b"S")
        if n == 0:
            c.until("CHOOSE YOUR TEAM", 20, "a team"); c.key(b"\r"); c.until("HOW HARD", 20, "how hard"); c.key(b"\r")
        c.until("THE SEASON", 20, "the season"); c.key(b"P")
        end = time.time() + 1 + n * .37
        while time.time() < end:
            c.read(.05); c.s.sendall(b"\r")
        c.hang_up()
    print("all passed"); sys.exit()

print("plain ANSI: every page")
c = Call(cmd); c.front()
page(c, b"L", "LEADERS"); page(c, b"T", "TROPHY CASE"); page(c, b"O", "OPTIONS"); page(c, b"H", "HOW TO PLAY"); page(c, b"D", "THE TWO-MINUTE DRILL")
c.key(b"P"); c.until("need the A-Net hub", 20, "Play a caller without a hub: a word about it"); c.key(b"\r"); c.until("Trophy case", 20, "back")
c.key(b"\x1b[C\x1b[B"); time.sleep(.5); c.key(b"\r"); c.until("HOW TO PLAY", 20, "arrows and Enter"); c.key(b"q"); c.walk("Trophy case", 20, "back")
c.key(b"S"); c.until("CHOOSE YOUR TEAM", 20, "a team to pick"); c.key(b"\r"); c.until("HOW HARD", 20, "how hard"); c.key(b"\r")
c.until("THE SEASON", 20, "the season"); page(c, b"S", "SCHEDULE", "Standings")
c.key(b"P"); c.until("Quick slants|Cover 2", 90, "the playbook", press=b" ")
if b"\x1b_" in c.raw:
    c.fail("sent SyncTERM codes to a plain terminal")
c.key(b"\r"); time.sleep(1); c.read(); c.hang_up()
if len(saves()) != 1:
    sys.exit("FAILED: no save")
c = Call(cmd); c.front(); c.key(b"S"); c.until("Under way:", 20, "the game goes on after a hang-up"); c.key(b"q"); c.until("Trophy case", 20, "back")
c.key(b"Q"); c.until("Thanks for playing", 20, "goodbye"); c.p.wait(20)
for b in ("ANETGRID.ANS", "GRIDDAY.ANS"):
    if not os.path.getsize(os.path.join(home, "bulletins", b)):
        sys.exit("FAILED: no " + b)
print("  ok: the bulletins")

print("the kicking needle: Enter or Space")
for key in (b"\r", b" "):
    for n in range(12):                                # until it's our kick-off
        c = Call(cmd, name="Kicker"); c.front(); c.key(b"E")
        c.until("YOUR TEAM", 20, "teams"); c.key(b"\r"); c.until("OTHER TEAM", 20, "another"); c.key(b"\r"); c.until("HOW HARD", 20, "how hard"); c.key(b"\r")
        c.until("Power|steer your returner", 30, "kick-off")
        if "Power" in c.text():
            break
        c.hang_up()
    time.sleep(1); c.read(); c.key(key); c.until("Aim", 3, "one press stops the power")
    c.key(key); c.until("Auto", 5, "one more, and it's away"); c.hang_up()

print("the same coach on two nodes")
a, b = Call(cmd), Call(cmd); a.front(); b.front()
a.key(b"S"); a.until("Under way:", 20, "node 1 looks at the game"); b.key(b"S"); b.until("Under way:", 20, "node 2, too")
a.key(b"P"); a.until("Quick slants|Cover 2", 60, "node 1 plays on", press=b" "); a.key(b"\r"); a.until("yard|gain|Incomplete|for|stop", 60, "a play", press=b"A")
b.key(b"P"); b.until("NOT SAVED", 90, "node 2 is told, and writes nothing", press=b"A")
a.hang_up(); b.hang_up()

print("a broken save")
f = saves()[0]
for x in glob.glob(home + "/data/coaches/*.bak"):
    os.remove(x)
d = bytearray(open(f, "rb").read()); d[200] ^= 255; open(f, "wb").write(d)
c = Call(cmd); c.front(); c.key(b"S"); c.until("CHOOSE YOUR TEAM", 20, "starts over"); c.hang_up()
if open(f + ".bad", "rb").read() != d:
    sys.exit("FAILED: the broken save wasn't put aside")
print("  ok: and the old one is kept, as .bad")

for cell in () if VER == b"SyncTERM 1.10a" else ((8, 16), (9, 16), (8, 14), (8, 8)):      # there HD is only for who picks it
    print("HD, %dx%d characters" % cell)
    c = Call(cmd, hd=cell, name="Hd%d%d" % cell); c.front()
    if VER == b"SyncTERM 1.10a":                       # it has no MIDI
        c.until(lambda: time.sleep(3) or True, 9, "no music, and none sent")
        if b"QueueMIDI" in c.raw: sys.exit("FAILED: music sent to a SyncTERM 1.10")
    else:
        c.until(lambda: b"QueueMIDI;" in c.raw, 60, "with music")
    c.key(b"E"); c.until("YOUR TEAM", 30, "an exhibition"); c.until("Cover 2|Quick slants|HOW HARD", 90, "on to the game", press=b"\r")
    c.until("Cover 2|Quick slants", 90, "the playbook", press=b"\r"); c.key(b"\r")
    c.until(lambda: c.new.count(b"SyncTERM:P;Paste") > 60 or c.new.count(b"*z") > 60, 60, "the players run", press=b" ")
    if b"LoadPBM" not in c.raw:
        c.fail("no mask sent: SyncTERM ignores a JXL's alpha")
    c.hang_up()
print("a screen mode without HD")
c = Call(cmd, hd=(16, 16), name="Big"); c.front()
if b"SyncTERM:P;" in c.raw:
    c.fail("sent HD pictures anyway")
c.hang_up()
print("all passed")
