# Installing ANetGridiron

## 1. Copy the files

Unpack the archive for your system into a folder of its own, for example
`/sbbs/xtrn/anetgridiron/` (Linux, FreeBSD, macOS) or `C:\sbbs\xtrn\anetgridiron\` (Windows).

| Archive | Use on |
|---|---|
| `anetgridiron_v2.0.2_linux-x64-static.tar.gz` | 64-bit Linux (any distribution - no libraries needed) |
| `anetgridiron_v2.0.2_linux-arm64-pi.tar.gz` | Raspberry Pi 3 or newer running 64-bit Raspberry Pi OS, other ARM64 Linux |
| `anetgridiron_v2.0.2_win64.zip` | 64-bit Windows |
| `anetgridiron_v2.0.2_win32.zip` | 32-bit Windows, or if the 64-bit one won't start |
| `anetgridiron_v2.0.2_freebsd-x64.tar.gz` | 64-bit FreeBSD 14 or newer (no libraries needed) |
| `anetgridiron_v2.0.2_macos.tar.gz` | macOS 11 or newer, Apple silicon or Intel |

On Linux, make sure the program is executable: `chmod +x anetgridiron`.

The macOS program isn't signed with an Apple developer certificate. If macOS
refuses to open it after a download, run this once in its folder:
`xattr -d com.apple.quarantine anetgridiron`.

The door is best started **in its own folder** (the "start-up directory").
It creates `data/` and `bulletins/` folders there; the BBS user the door
runs as needs write access to it.

## 2. Add it to your BBS

ANetGridiron reads a **DOOR32.SYS** drop file and talks to the caller's socket
through it. Pass the drop file with `-D`.

### Synchronet

**The quick way:** put the files in `xtrn/anetgridiron`, go to Synchronet's `exec`
directory and run (`./jsexec` on Linux and other Unix systems)

    jsexec install-xtrn.js ../xtrn/anetgridiron

or, as sysop while online, `;exec ?install-xtrn ../xtrn/anetgridiron`. It reads the
door's `install-xtrn.ini`, asks which section you want it in, and adds it with
the settings below. If ANetGridiron is already on your menu you don't need this:
just replace the program.

**By hand**, in SCFG > External Programs > Online Programs:

| Setting | Value |
|---|---|
| Name | `ANetGridiron` |
| Internal Code | `AGRID` |
| Start-up Directory | `../xtrn/anetgridiron` |
| Command Line | `anetgridiron%. -D %f` |
| Multiple Concurrent Users | Yes |
| Native Executable/Script | Yes |
| BBS Drop File Type | DOOR32.SYS |
| Place Drop File In | Node Directory |

Synchronet turns `%.` into `.exe` on Windows and into nothing elsewhere.

Either way Synchronet runs a native door works: with the caller's socket
named in DOOR32.SYS, or with the door's standard input/output connected to
the caller (DOOR32.SYS then says comm type 0, handle -1, and ANetGridiron uses
stdio). Leave "Pause After Execution" off.

### Mystic

Menu command `D3` (DOOR32 door), data:
`/mystic/doors/anetgridiron/anetgridiron -D %Pdoor32.sys` (Windows: `anetgridiron.exe -D %Pdoor32.sys`)
with the door's folder as the working directory. On Linux some Mystic versions
only work with DOOR.SYS: use a `DD` command and `-D %Pdoor.sys` if DOOR32.SYS
gives a black screen.

### ENiGMA 1/2

```
anetgridiron: {
    module: abracadabra
    config: {
        name: ANetGridiron
        dropFileType: DOOR32
        cmd: /path/to/anetgridiron/anetgridiron
        args: [ "-D", "{dropFilePath}" ]
        cwd: /path/to/anetgridiron
        io: stdio
    }
}
```

It has to be `io: stdio`: with `io: socket`, callers see a blank screen.

### Other BBS software

Anything that writes DOOR32.SYS (or another drop file OpenDoors reads:
DOOR.SYS, DORINFO1.DEF, CHAIN.TXT, SFDOORS.DAT, ...) will work. Point `-D`
at the drop file. Some systems write DOOR32.SYS with comm type 2 and
handle -1 to mean "use standard input/output"; ANetGridiron recognizes that and
uses stdio instead of a socket.

## 3. Try it locally

    ./anetgridiron -L          (Windows: anetgridiron.exe -L)

starts a local session in your own terminal (an 80x24 or larger window).

## 4. Settings (optional)

Copy `anetgridiron.cfg.example` to `anetgridiron.cfg` in the same folder and change
what you like. Without the file you get the values shown in it.

| Setting | Default | What |
|---|---|---|
| `bbs_name` | | your BBS's name, shown in the bulletins |
| `games_per_day` | 3 | season games a caller may start a day (1 to 50) |

A higher `games_per_day` can't help a score that's shared with other BBSes: see
[INTERBBS_SETUP.md](INTERBBS_SETUP.md).

## Several nodes

Nothing to set up. Every node shares the same folder. Set "Multiple Concurrent
Users" (or whatever your BBS calls it) to Yes. If a caller is on two nodes at
once, the second one can't write over the first one's season.

## Bulletins

Whenever a player leaves, the door writes two ANSI screens your BBS can show:
`bulletins/ANETGRID.ANS` (the best seasons) and `bulletins/GRIDDAY.ANS` (today's
Daily Challenge).

## Files

| File | What |
|---|---|
| `anetgridiron.cfg` | your settings |
| `data/coaches/` | every caller's season, games under way, trophies and records |
| `data/names.dat` | alias or real name; delete a caller's line and they're asked again |
| `data/players/` | each caller's display, sound and mouse settings |
| `hub/sync.json` | your private InterBBS credential, if you use score sharing |

Back up the folder and you have everything.

## Coming from 1.x

Install 2.0 in a new folder. It's a new game, and everybody starts a new season;
records of the test versions aren't carried over. If you had a `hub/sync.json`,
copy it along.

## InterBBS leaderboards and live games (optional)

    ./anetgridiron -hub enroll "Your BBS Name"     (Windows: anetgridiron.exe -hub enroll "Your BBS Name")

See [INTERBBS_SETUP.md](INTERBBS_SETUP.md).

## Requirements and notes

- Callers need an ANSI terminal of at least 80x24 with the CP437 character set.
- **HD** needs SyncTERM 1.10 or newer, or RGTerm, in an 80-column screen mode with
  8- or 9-pixel wide characters. Music needs SyncTERM 2.0 or RGTerm. Options says so when only the mode is wrong.
- Only what changes is sent, so a game is comfortable on a slow line.
- The caller's time limit is enforced by OpenDoors, and a caller who does
  nothing for ten minutes is sent back to the BBS. Every play is already saved.
