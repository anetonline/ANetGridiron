# ANetGridiron 2.0

**Football for BBS systems** - by StingRay, A-Net Online BBS

![The front page](docs/images/title.png)

| | |
|---|---|
| ![A play in HD](docs/images/play.png) | ![The same game in 16 colors](docs/images/play-16.png) |
| On the field in HD (SyncTERM 1.10+, RGTerm) | The same game in 16 colors |
| ![The chalkboard](docs/images/plays.png) | ![Playing another caller](docs/images/versus.png) |
| The chalkboard | Against a caller on another BBS |

- **You're the coach and the players.** Call one of 12 plays from the chalkboard,
  then throw the pass, steer the runner and kick the ball yourself. On defense,
  pick one of 7 and make the tackle. Or let your team play it by itself.
- **Play a caller, live.** Two coaches on any two A-Net BBSes call their plays in
  secret; when both are in, the play runs on both screens. A slow line is no
  handicap, and a dropped one doesn't lose the game. The front page says who else
  is online, and when somebody is waiting for a game.
- **Seasons:** 12 teams, eight games, playoffs and the A-Net Bowl. Practice
  between games makes your team better. Three levels.
- **Daily Challenge:** one last drive, the same for every coach on every BBS.
- **InterBBS leaderboards** through the A-Net Score Hub, made so that no BBS's
  settings can help a score.
- **A computer coach who pays attention:** call the same play all day and it
  stops working.
- **HD pictures, music and sounds** in SyncTERM and RGTerm (HD from
  SyncTERM 1.10, music from 2.0); 24-bit, 256 and 16 colors
  everywhere else. Keys, mouse or gamepad.
- **Every play is saved before you see how it ends.** A dropped call loses nothing.
- One program, nothing else to install. Windows 32- and 64-bit, Linux x86-64,
  Raspberry Pi (ARM64), FreeBSD and macOS. DOOR32.SYS and every other drop file
  [OpenDoors](https://github.com/RealDeuce/OpenDoors) understands.

## What's new in 2.1.3

- **Wildcat! edition**: ANetGridiron can now run on Wildcat! Interactive Net Server
  too, in a terminal and in a web browser. Thanks to Scott Labrecque (Gnickel), Eat
  My Shorts!BBS, who made it. It's `anetgridiron_v2.1.1w_wildcat.zip` on the
  releases page.
- Pass interference with no time left on the clock gives the offense one more play.
- Touchdowns on third down count in the third-down numbers.
- A chat message that didn't get through is sent again.
- The arrow that shows who has the ball is back.
- If the list of players can't be read, the game says so and asks to try again,
  instead of taking the caller for somebody new.
- A file that can't be read for a moment (a backup, a virus scanner, another node)
  is tried again, and never replaced by an empty one. Players, scores and settings
  stay as they were.
- `THIRD-PARTY.txt` now lists everything built into the program.

## What's new in 2.1.2

- HD now works in RGTerm too. In SyncTERM 1.10a you can turn it on yourself; Auto
  stays with 24-bit color there, because moving pictures flicker in HD. SyncTERM 2.0
  is as it was.
- On a slow line a caller no longer misses out on HD, sound and music because the
  terminal's answer came late.

## What's new in 2.1.1

- **Windows:** faster for callers. The game no longer draws everything a second time
  in the window on the BBS computer, so that window stays blank during a call.
- If the BBS gave the caller's speed as 0 in DOOR32.SYS, the game ran on the BBS
  computer's own screen and the caller saw nothing. It now goes to the caller.

## What's new in 2.1.0

- **Gamepads**, in the newest SyncTERM 2.0, for the menus and on the field: the
  stick steers, A snaps and dives, and five buttons throw to the five receivers.
  See [Playing](docs/PLAYING.md). Thanks to Deuce, SyncTERM's author, for the
  suggestion.

## Installing

Get the file for your system from the
[releases](https://github.com/anetonline/ANetGridiron/releases), unpack it into a
folder of its own, and point your BBS at it:

    anetgridiron -D path/to/door32.sys
    anetgridiron -L                             try it in your own terminal
    anetgridiron -hub enroll "Your BBS Name"    join the leaderboards and live games (optional)

| Document | For |
|---|---|
| [Installation](docs/INSTALLATION.md) | sysops |
| [InterBBS](docs/INTERBBS_SETUP.md) | shared scores, live games |
| [Playing](docs/PLAYING.md) | callers |
| [Building](docs/BUILDING.md) | programmers |

Never commit `hub/sync.json`, player data or `data/`.

## License

ANetGridiron is released under the MIT license, copyright (c) 2026 Jerry Reed
(StingRay): see [LICENSE](LICENSE). OpenDoors is under the GNU LGPL 2.1: see
[THIRD-PARTY.txt](THIRD-PARTY.txt). All art, music and sounds were made for
this game.
