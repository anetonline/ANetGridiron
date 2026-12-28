#!/usr/bin/env python3
"""The match server by itself: who gets in, secret picks, replays, forfeits, the board."""
import hashlib, hmac, http.client, json, os, sys, tempfile, threading, time, unittest, urllib.error, urllib.request
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "hub"))
import match_hub

SECRET = {"One": "a" * 40, "Two": "b" * 40, "Short": "c" * 10, "Banned": "d" * 40, "Blocked": "e" * 40}


class Hub:
    def __init__(self, **cfg):
        self.dir = tempfile.TemporaryDirectory()
        peers = {b: {"secret": s} for b, s in SECRET.items()}
        peers["Banned"]["match_disabled"] = True
        peers["Blocked"]["blocked_ips"] = ["127.0.0.0/8"]
        with open(self.dir.name + "/scores.json", "w") as f:
            json.dump({"peers": peers}, f)
        self.cfg = {"port": 0, "database": self.dir.name + "/m.sqlite", "score_config": self.dir.name + "/scores.json", "hold": .3, **cfg}
        self.start()

    def start(self):
        self.srv = match_hub.make_server(self.cfg)
        self.port = self.srv.server_address[1]
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def stop(self):
        self.srv.shutdown(); self.srv.server_close()

    def raw(self, body, sig, path="/v1/match"):
        try:
            with urllib.request.urlopen(urllib.request.Request(f"http://127.0.0.1:{self.port}{path}", body, {"X-A-Net-Signature": sig}), timeout=20) as r:
                return r.status, json.loads(r.read())
        except urllib.error.HTTPError as e:
            return e.code, json.loads(e.read())


class Coach:
    count = 0

    def __init__(self, hub, bbs, player, team=1, ver=1):
        Coach.count += 1
        self.hub, self.bbs, self.player, self.team, self.ver, self.seq = hub, bbs, player, team, ver, 0
        self.session = "%032x" % Coach.count
        self.caller = hashlib.sha256((bbs + player).encode()).hexdigest()

    def body(self, op, **more):
        self.seq += 1
        d = dict(bbs=self.bbs, game="anetgridiron", session=self.session, op=op, seq=self.seq, timestamp=int(time.time()))
        if op == "enter":
            d.update(player=self.player, caller=self.caller, team=self.team, ver=self.ver)
        if op in ("offer", "join"):
            d["team"] = self.team
        d.update(more)
        return json.dumps(d).encode()

    def ask(self, op, **more):
        b = self.body(op, **more)
        return self.hub.raw(b, hmac.new(SECRET.get(self.bbs, "z" * 40).encode(), b, hashlib.sha256).hexdigest())

    def ok(self, op, **more):
        st, a = self.ask(op, **more)
        assert st == 200, (op, st, a)
        return a


class Case(unittest.TestCase):
    cfg = {}

    def setUp(self):
        self.hub = Hub(**self.cfg)

    def tearDown(self):
        self.hub.stop(); self.hub.dir.cleanup()

    def pair(self, a=("One", "Ann"), b=("Two", "Bob")):
        a, b = Coach(self.hub, *a), Coach(self.hub, *b, team=2)
        a.ok("enter"); b.ok("enter")
        a.ok("offer", on=1)
        w = b.ok("offer", on=0)
        self.assertEqual((w["waiting"], w["w0player"], w["w0bbs"]), (1, a.player, a.bbs))
        self.m = b.ok("join", **{"with": w["w0id"]})
        self.id = self.m["match"]
        n = a.ok("offer", on=1)
        self.assertEqual((n["match"], n["side"], self.m["side"], n["seed"]), (self.id, 0, 1, self.m["seed"]))
        return a, b

    def play(self, a, b, turn, score=(0, 0)):
        a.ok("pick", match=self.id, turn=turn, pick=3); b.ok("pick", match=self.id, turn=turn, pick=1)
        return a.ok("play", match=self.id, turn=turn, score=list(score), data="AAAA")


class Doorman(Case):
    def test_who_gets_in(self):
        self.assertEqual(Coach(self.hub, "One", "Ann").ask("enter")[0], 200)
        self.assertEqual(Coach(self.hub, "Nobody", "Ann").ask("enter")[0], 403)
        self.assertEqual(Coach(self.hub, "Banned", "Ann").ask("enter")[0], 403)
        self.assertEqual(Coach(self.hub, "Blocked", "Ann").ask("enter")[0], 403)
        self.assertEqual(Coach(self.hub, "Short", "Ann").ask("enter")[0], 503)

    def test_where_the_list_is(self):
        """the score hub keeps its list beside its database, wherever its settings are"""
        d = self.hub.dir.name
        for sub in ("etc", "var", "own"):
            os.mkdir(f"{d}/{sub}")
        def put(name, what):
            with open(f"{d}/{name}", "w") as f:
                json.dump(what, f)
        cfg = {"score_config": d + "/etc/hub.json"}
        see = lambda: set(match_hub.enrollment(cfg)[0])
        put("etc/hub.json", {"database": d + "/var/scores.sqlite", "peers": {"Old": {}}, "games": {"x": {"sharing": True, "peers": {"Older": {}}}}})
        self.assertEqual(see(), set()); self.assertEqual(match_hub.known(cfg), 2)
        put("etc/enrolled-peers.json", {"A": {}}); self.assertEqual(see(), {"A"})
        put("var/enrolled-peers.json", {"B": {}, "C": {}}); self.assertEqual(see(), {"B", "C"}); self.assertEqual(match_hub.known(cfg), 4)
        put("own/list.json", {"D": {}}); put("etc/hub.json", {"database": "../var/s.sqlite"}); self.assertEqual(see(), {"B", "C"})
        put("etc/hub.json", {"enrollment_database": "../own/list.json"}); self.assertEqual(see(), {"D"})

    def test_signatures(self):
        c = Coach(self.hub, "One", "Ann"); b = c.body("enter")
        self.assertEqual(self.hub.raw(b, "0" * 64)[0], 401)
        self.assertEqual(self.hub.raw(b, "")[0], 401)
        self.assertEqual(self.hub.raw(b, hmac.new(SECRET["Two"].encode(), b, hashlib.sha256).hexdigest())[0], 401)       # another BBS's
        sig = hmac.new(SECRET["One"].encode(), b, hashlib.sha256).hexdigest()
        self.assertEqual(self.hub.raw(b.replace(b"Ann", b"Eve"), sig)[0], 401)                                             # changed on the way

    def test_replay_and_old_news(self):
        c = Coach(self.hub, "One", "Ann"); b = c.body("enter"); sig = hmac.new(SECRET["One"].encode(), b, hashlib.sha256).hexdigest()
        self.assertEqual(self.hub.raw(b, sig)[0], 200)
        self.assertEqual(self.hub.raw(b, sig)[0], 409)
        self.assertEqual(c.ask("offer", on=1, timestamp=int(time.time()) - 300)[0], 400)

    def test_rubbish(self):
        c = Coach(self.hub, "One", "Ann"); c.ok("enter")
        self.assertEqual(c.ask("nothing")[0], 400)
        for more in (dict(game="chess"), dict(session="x"), dict(team=99), dict(team=True), dict(team="1"), dict(seq=0), dict(timestamp="now"), dict(bbs="\x1b[2J"), dict(bbs=5)):
            self.assertEqual(c.ask("offer", **more)[0], 400, more)
        for more in (dict(turn=-1, pick=1), dict(turn=0, pick=300), dict(turn=0, pick=None), dict(pick=1)):
            self.assertEqual(c.ask("pick", match="x", **more)[0], 400, more)
        for t in ("", "a" * 71, "bell\x07", "back`tick", "caf\u00e9", 7):
            self.assertEqual(c.ask("say", match="x", text=t)[0], 400, t)
        for b in (b"{}", b"[]", b"no", b"[1,2]", b"null", b"\xff\xfe", b'{"bbs":"One"}', b"[" * 50000):
            self.assertEqual(self.hub.raw(b, "0" * 64)[0], 400, b[:20])
        for m in ([], {}, 5, None):
            self.assertEqual(c.ask("poll", match=m, turn=0)[0], 400, m)
        big = http.client.HTTPConnection("127.0.0.1", self.hub.port, timeout=20)        # refused by its size alone, so none of it is sent:
        big.putrequest("POST", "/v1/match"); big.putheader("Content-Length", "140000"); big.endheaders()    # it may hang up on the rest
        self.assertEqual(big.getresponse().status, 413); big.close()
        self.assertEqual(self.hub.raw(b"{}", "", "/v1/other")[0], 404)
        self.assertEqual(Coach(self.hub, "One", "Eve`").ask("enter")[0], 400)
        self.assertEqual(c.ok("offer", on=0)["waiting"], 0)                    # and it's still on its feet

    def test_enter_first(self):
        self.assertEqual(Coach(self.hub, "One", "Ann").ask("offer", on=1)[0], 409)


class Lobby(Case):
    def test_versions_dont_mix(self):
        a, b = Coach(self.hub, "One", "Ann"), Coach(self.hub, "Two", "Bob", ver=2)
        a.ok("enter"); b.ok("enter"); a.ok("offer", on=1)
        self.assertEqual(b.ok("offer", on=0)["waiting"], 0)

    def test_not_yourself(self):
        a, b = Coach(self.hub, "One", "Ann"), Coach(self.hub, "One", "Ann")
        a.ok("enter"); b.ok("enter"); a.ok("offer", on=1)
        self.assertEqual(b.ok("offer", on=0)["waiting"], 0)

    def test_same_bbs(self):
        self.pair(("One", "Ann"), ("One", "Bob"))

    def test_only_one_gets_them(self):
        a, b, c = Coach(self.hub, "One", "Ann"), Coach(self.hub, "Two", "Bob"), Coach(self.hub, "Two", "Cy")
        for x in (a, b, c):
            x.ok("enter")
        a.ok("offer", on=1); who = b.ok("offer", on=0)["w0id"]
        out = []
        t = [threading.Thread(target=lambda x=x: out.append(x.ok("join", **{"with": who}))) for x in (b, c)]
        [x.start() for x in t]; [x.join() for x in t]
        self.assertEqual(sorted("match" in o for o in out), [False, True])
        self.assertEqual([o.get("taken") for o in out if "match" not in o], [1])

    def test_leaving_the_list(self):
        a, b = Coach(self.hub, "One", "Ann"), Coach(self.hub, "Two", "Bob")
        a.ok("enter"); b.ok("enter"); a.ok("offer", on=1); a.ok("leave")
        self.assertEqual(b.ok("offer", on=0)["waiting"], 0)


class Match(Case):
    def test_secret_picks(self):
        a, b = self.pair()
        n = a.ok("pick", match=self.id, turn=0, pick=7)
        self.assertNotIn("pick0", n)
        n = b.ok("poll", match=self.id, turn=0)
        self.assertEqual(n["in"], 1)
        self.assertNotIn("7", json.dumps({k: v for k, v in n.items() if k.startswith("pick")}))
        self.assertNotIn("pick0", n)
        a.ok("pick", match=self.id, turn=0, pick=9)                            # no second thoughts
        n = b.ok("pick", match=self.id, turn=0, pick=2)
        self.assertEqual((n["pick0"], n["pick1"]), (7, 2))

    def test_a_play_goes_across(self):
        a, b = self.pair()
        a.ok("pick", match=self.id, turn=0, pick=7); b.ok("pick", match=self.id, turn=0, pick=2)
        self.assertEqual(a.ok("poll", match=self.id, turn=0, need="picks")["pick1"], 2)
        b.ok("play", match=self.id, turn=0, score=[0, 99], data="BBBB")        # only the home door may
        self.assertNotIn("play", b.ok("poll", match=self.id, turn=0, need="play"))
        a.ok("play", match=self.id, turn=0, score=[7, 0], data="AAAA")
        n = b.ok("poll", match=self.id, turn=0, need="play")
        self.assertEqual((n["play"], n["playturn"], n["turn"]), ("AAAA", 0, 1))
        a.ok("play", match=self.id, turn=0, score=[14, 0], data="CCCC")        # sent twice: once is enough
        self.assertEqual(b.ok("poll", match=self.id, turn=0, need="play")["play"], "AAAA")

    def test_news_comes_at_once(self):
        a, b = self.pair(); self.hub.srv  # hold is short here: what counts is that it's cut short
        a.ok("pick", match=self.id, turn=0, pick=7)
        t = threading.Timer(.05, lambda: b.ok("pick", match=self.id, turn=0, pick=2)); t.start()
        t0 = time.time(); n = a.ok("poll", match=self.id, turn=0, need="picks"); t.join()
        self.assertEqual(n["pick1"], 2); self.assertLess(time.time() - t0, .25)

    def test_yelling(self):
        a, b = self.pair()
        a.ok("say", match=self.id, text="Nice hat")
        self.assertEqual(b.ok("poll", match=self.id, turn=0, said=0)["say0"], " Nice hat")
        self.assertNotIn("say0", b.ok("poll", match=self.id, turn=0, said=1))

    def test_a_stranger(self):
        self.pair(); c = Coach(self.hub, "Two", "Eve"); c.ok("enter")
        for op, more in (("poll", dict(turn=0)), ("pick", dict(turn=0, pick=1)), ("play", dict(turn=0, score=[0, 0], data="AAAA")), ("say", dict(text="hi")), ("result", dict(score=[0, 50])), ("leave", {})):
            self.assertEqual(c.ask(op, match=self.id, **more)[0], 410, op)

    def test_result_needs_both(self):
        a, b = self.pair(); self.play(a, b, 0, (7, 0))
        self.assertEqual(a.ok("result", match=self.id, score=[7, 0])["state"], "on")
        n = b.ok("result", match=self.id, score=[7, 0])
        self.assertEqual((n["state"], n["won"], n["counted"]), ("over", 0, 1))
        n = a.ok("board")
        self.assertEqual((n["board"], n["b0player"], n["b0won"], n["b1player"], n["b1lost"]), (2, "Ann", 1, "Bob", 1))

    def test_no_agreement(self):
        a, b = self.pair()
        a.ok("result", match=self.id, score=[7, 0])
        self.assertEqual(b.ok("result", match=self.id, score=[0, 7])["state"], "lost")
        self.assertEqual(a.ok("board")["board"], 0)

    def test_three_a_day(self):
        for i in range(5):
            a, b = self.pair()
            a.ok("result", match=self.id, score=[7, 0]); n = b.ok("result", match=self.id, score=[7, 0])
            self.assertEqual(n["counted"], int(i < 3), i)
        self.assertEqual(a.ok("board")["b0won"], 3)

    def test_quitting(self):
        a, b = self.pair(); b.ok("leave", match=self.id)                       # right away: nobody's record
        n = a.ok("poll", match=self.id, turn=0)
        self.assertEqual((n["state"], n["won"], n["counted"]), ("forfeit", 0, 0))
        a, b = self.pair()
        for t in range(5):
            self.play(a, b, t, (0, 21))
        b.ok("leave", match=self.id); n = a.ok("poll", match=self.id, turn=5)
        self.assertEqual((n["state"], n["won"], n["counted"]), ("forfeit", 0, 1))

    def test_back_after_a_lost_line(self):
        a, b = self.pair(); self.play(a, b, 0)
        b2 = Coach(self.hub, "Two", "Bob"); n = b2.ok("enter")
        self.assertEqual((n["match"], n["side"], n["turn"]), (self.id, 1, 1))
        self.assertEqual(b2.ok("poll", match=self.id, turn=0, need="play")["play"], "AAAA")
        self.assertEqual(b.ask("poll", match=self.id, turn=0)[0], 410)         # the old session is out

    def test_board_survives_a_restart(self):
        a, b = self.pair()
        a.ok("result", match=self.id, score=[3, 3]); self.assertEqual(b.ok("result", match=self.id, score=[3, 3])["won"], -1)
        self.hub.stop(); self.hub.start()
        c = Coach(self.hub, "One", "Cy"); c.ok("enter"); n = c.ok("board")
        self.assertEqual((n["board"], n["b0tied"]), (2, 1))
        self.assertEqual(a.ask("poll", match=self.id, turn=0)[0], 409)         # the door hears that the game is gone


class Clocks(Case):
    cfg = dict(gone_seconds=1, stall_seconds=2)

    def test_gone_for_good(self):
        a, b = self.pair()
        for _ in range(8):
            n = a.ok("poll", match=self.id, turn=0)
        self.assertEqual((n["state"], n["won"]), ("forfeit", 0))

    def test_stalling(self):
        a, b = self.pair(); a.ok("pick", match=self.id, turn=0, pick=1); end = time.time() + 6
        while time.time() < end:                                               # there, but never calls a play
            b.ok("poll", match=self.id, turn=0); n = a.ok("poll", match=self.id, turn=0)
            if n["state"] != "on":
                break
        self.assertEqual((n["state"], n["won"]), ("forfeit", 0))


if __name__ == "__main__":
    unittest.main()
