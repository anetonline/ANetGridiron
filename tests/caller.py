"""A caller for the tests: runs the door over a socket, the way a BBS does, and
answers the way SyncTERM 2.0 (hd) or a plain ANSI terminal would."""
import os, re, select, shutil, socket, subprocess, sys, tempfile, time

APC, ST = b"\x1b_SyncTERM:", b"\x1b\\"
REV, VER = (b"1;333", b"RGTERM v1.17 (Linux)") if os.environ.get("PLAY_AS") == "rgterm" else (b"1;332", b"SyncTERM 1.10a") if os.environ.get("PLAY_AS") == "1.10" else (b"2;0", b"SyncTERM 2.0")      # who answers


class Call:
    def __init__(self, cmd, hd=None, name="Tester", env=None):
        self.dir = tempfile.mkdtemp(prefix="grid-play-")
        self.cwd = self.dir
        if hd:                                        # and from a long path: OpenDoors has room for 59 characters
            self.cwd = os.path.join(self.dir, "a-folder-with-a-long-name-" * 3)
            os.mkdir(self.cwd)
        self.name, self.also = name, []               # also: other calls to read while this one waits
        self.hd, self.raw, self.new, self.held, self.files = hd, b"", b"", b"", set()
        lis = socket.create_server(("127.0.0.1", 0))
        env = dict(os.environ, **(env or {}))
        if cmd[0] == "wine":                          # tests/wine_caller.c in the program makes the call itself
            lis.settimeout(60)
            env.update(T_PORT=str(lis.getsockname()[1]), T_NAME=name)
            self.p = subprocess.Popen(cmd + ["-D", "door32.sys"], cwd=self.cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.s, _ = lis.accept()
            lis.close()
            return
        self.s = socket.create_connection(lis.getsockname())
        door, _ = lis.accept()
        lis.close()
        with open(os.path.join(self.cwd, "door32.sys"), "w") as f:
            f.write("2\n%d\n38400\nTEST\n1\n%s\n%s\n100\n120\n1\n1\n" % (door.fileno(), name, name))
        self.p = subprocess.Popen(cmd + ["-D", "door32.sys"], cwd=self.cwd, pass_fds=(door.fileno(),), env=env)
        door.close()

    def answer(self, d):
        """what SyncTERM 2.0 (or, without hd, a plain ANSI terminal) replies"""
        self.held += d
        out = b""
        while True:
            m = re.search(rb"\x1b\[([<>=?]?)([0-9;]*)([a-zA-Z])|\x1b_(.*?)\x1b\\", self.held, re.S)
            a = self.held.find(b"\x1b_")
            if a >= 0 and (not m or a < m.start()):
                self.held = self.held[a:]             # an APC still arriving
                break
            if not m:
                self.held = self.held[-40:]
                break
            pre, arg, end, apc = m.groups()
            self.held = self.held[m.end():]
            if end == b"n" and arg == b"6":
                out += b"\x1b[1;1R"
            elif end == b"n" and arg == b"5":
                out += b"\x1b[0n"
            elif not self.hd:
                continue
            elif end == b"c" and pre == b"":
                out += b"\x1b[=67;84;101;114;109;%sc" % REV
            elif end == b"c" and pre == b"<":
                out += b"\x1b[<0;1;2;3;4;6;7c"
            elif end == b"n" and pre == b"=" and arg == b"3":
                out += b"\x1b[=3;%d;%dn" % (self.hd[1], self.hd[0])
            elif end == b"t" and arg == b"16":
                if VER != b"SyncTERM 1.10a":               # it has no answer to this one
                    out += b"\x1b[6;%d;%dt" % (self.hd[1], self.hd[0])
            elif apc and apc.startswith(b"SyncTERM:"):
                part = apc.split(b";")
                if apc == b"SyncTERM:VER":
                    out += APC + b"VER;" + VER + ST
                elif apc == b"SyncTERM:Q;JXL":
                    out += b"\x1b[=1;1-n"
                elif apc == b"SyncTERM:Q;midi":
                    out += b"\x1b[=7;102;1n"
                elif apc == b"SyncTERM:Q;libsndfile":
                    out += b"\x1b[=7;100;1n"
                elif part[0] == b"SyncTERM:C" and part[1] == b"L":
                    have = [n for n in self.files if n == part[2]]
                    out += APC + b"C;L\n" + b"".join(n + b"\tx\n" for n in have) + ST
                elif part[0] == b"SyncTERM:C" and part[1] == b"S":
                    self.files.add(part[2])
        if out:
            self.s.sendall(out)

    def read(self, secs=0.0):
        """what's there; False once the door has hung up"""
        while select.select([self.s], [], [], secs)[0]:
            try:
                d = self.s.recv(65536)
            except OSError:
                d = b""
            if not d:
                return False
            self.raw += d
            assert not VER.startswith(b"RGTERM") or b"\x1bP" not in self.raw[-len(d) - 1:], "RGTerm runs a macro by itself: half a command spills on the screen"
            self.new = (self.new + d)[-400000:]
            self.answer(d)
            secs = 0
        return True

    def until(self, want, secs, what, press=None):
        """read until want (a regex on the text, or a function) is there; press: a key to repeat meanwhile"""
        end, last = time.time() + secs, 0
        while time.time() < end:
            if not self.read(0.1):
                self.fail("%s: the door hung up" % what)
            for o in self.also:                       # a door nobody reads from stands still
                o.read()
            if want() if callable(want) else re.search(want, self.text()):
                print("  ok:", what, flush=True)
                return
            if press and time.time() - last > .15:
                last = time.time()
                self.s.sendall(press)
        self.fail("%s: not within %d seconds" % (what, secs))

    def walk(self, want, secs, what, key=b"\r", after=None):
        """through the pages to want: look first, then one key, and only when the page is all there.
        A key too many would be taken by the page after it.  after: what came before that isn't news"""
        end = time.time() + secs
        while time.time() < end:
            t = time.time()
            while not self.new and time.time() - t < 10:
                if not self.read(0.1):
                    self.fail("%s: the door hung up" % what)
            t, n = time.time(), -1
            while len(self.new) != n and time.time() - t < 5:
                n = len(self.new)
                self.read(0.5)
                for o in self.also:
                    o.read()
            t = self.text()
            if after:
                t, after = t[max([m.start() for m in re.finditer(after, t)], default=0):], None
            if re.search(want, t):
                print("  ok:", what, flush=True)
                return
            self.key(key)
        self.fail("%s: not within %d seconds" % (what, secs))

    def text(self):
        t = re.sub(rb"\x1b_.*?\x1b\\", b"", self.new, flags=re.S)
        return re.sub(r"[\s▀]+", " ", re.sub(rb"\x1b\[[0-9;?=<>]*[A-Za-z]", b" ", re.sub(rb"\x1b\[[0-9;]*m", b"", t)).decode("cp437"))

    def key(self, k):
        self.new = b""
        self.s.sendall(k)

    def fail(self, why):
        print("FAILED:", why, "| program:", self.p.poll(), "\n last text:", self.text()[-1500:], flush=True)
        self.p.kill()
        sys.exit(1)

    def hang_up(self):
        self.s.close()
        try:
            rc = self.p.wait(40)
        except subprocess.TimeoutExpired:
            self.fail("still running 40 seconds after the caller hung up")
        if rc < 0:
            self.fail("killed by signal %d after the caller hung up" % -rc)
        print("  ok: ends after a hang-up, exit code", rc, flush=True)
        shutil.rmtree(self.dir, ignore_errors=True)

    def front(self):
        self.until("Alias|alias|Daily Challenge", 60, "the name question or the front page")
        if "Daily Challenge" not in self.text():
            self.key(b"\r")
            self.until("Daily Challenge", 60, "the front page")
