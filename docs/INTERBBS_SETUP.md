# Shared scores and live games

ANetGridiron can join other BBSes through the **A-Net Score Hub**,
https://scores.a-net.online, the same hub the other A-Net games use. Your
callers get:

- **Leaderboards** with every BBS beside your own: best season, today's best
  first game, and the Daily Challenge.
- **Play a caller:** live games against coaches on other BBSes.
- **The A-Net lobby:** a chat with callers of all the A-Net games.

The door works fully without it, except for live games: those need it even
between two callers on the same BBS.

## Turn it on

From the door's folder, once:

    ./anetgridiron -hub enroll "Your BBS Name"     (Windows: anetgridiron.exe -hub enroll "Your BBS Name")

Use the same 1-20 character BBS name you use everywhere else. This registers
your BBS with the hub and saves a private credential in `hub/sync.json`
(Linux: readable only by you). Never publish or share that file.

- **Already enrolled for another A-Net game?** The hub won't enroll the same BBS
  name twice. Copy that game's `hub/sync.json` into ANetGridiron's `hub/` folder
  and change `"game"` to `"anetgridiron"`; the same identity works for every game.
- **Turn it off:** delete `hub/sync.json`. Nothing is sent without it.

## Fair for every BBS

Nothing a sysop can set makes a shared score bigger:

- A season counts the first three games of each of a coach's days, whatever
  `games_per_day` says.
- Today's board is the first season game of the day.
- The Daily Challenge is the same drive everywhere, and one try.
- Live games use two equally good teams, and a board of their own.

## How live games work

The door talks to the match server, `https://chat.a-net.online/v1/match`, over
outgoing HTTPS. Nothing has to be opened in your firewall. Both picks stay on the
server until the second one is in, so neither BBS can peek. Both doors have to
report the same final score for a game to count. (To use another server, add
`"match_url"` to `hub/sync.json`. What a hub's sysop needs is in the source, in
`hub/`.)

## How scores travel

A new best season, the first game of the day or a finished Daily Challenge adds a
line to `data/interbbs-outbox.tsv`, and `anetgridiron -hub sync` runs in the
background: it sends anything new, signed with your credential, and downloads
fresh boards. The same happens when a caller enters or leaves the door. A
checkpoint (`data/interbbs-sync.cursor`) only moves on once the hub has answered,
so after a dropped connection the next sync sends the rest, and nothing is counted
twice. A score the hub will never take is left out instead of holding up the others.
You can also run `anetgridiron -hub sync` from cron or the Windows Task Scheduler.

A daily score counts for the day it reaches the hub. If the hub can't be reached
until after midnight UTC, that one is dropped.

**Requirements.** Linux and Raspberry Pi: `curl` (for HTTPS, using the system's
certificate store). FreeBSD: `pkg install curl`, and if you run the sync from
cron, make sure the crontab's `PATH` includes `/usr/local/bin`. macOS and
Windows: nothing extra (Windows 7 needs TLS 1.2 enabled and current root
certificates). The computer's clock has to be right, to the minute.

**Diagnostics:** `anetgridiron -hub sync` prints what happened; `anetgridiron -hub test`
only refreshes the boards (sends nothing). The result of the last background
sync is in `data/interbbs-sync.log`.
