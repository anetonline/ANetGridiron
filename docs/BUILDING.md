# Building ANetGridiron

ANetGridiron is C99 with CMake. OpenDoors is vendored in `third_party/OpenDoors`
(a copy of https://github.com/RealDeuce/OpenDoors, commit `2325949`,
December 2026) and built as part of the project. The copy carries two fixes:
`patches/opendoors-telnet-cr.patch`, so Enter works with one press over a telnet
socket, and `patches/opendoors-send-stall.patch`, so a line that pauses for a
second doesn't lose output. Apply both with `git apply` if you swap in a fresh
OpenDoors.

## Everything at once (from Linux)

    util/build_all.sh
    util/make_release.sh 2.1.2

`build_all.sh` builds the four release targets below (skipping any whose
compiler isn't installed); `make_release.sh` strips and packages them, with
the docs, into `releases/anetgridiron_v2.0.2/`, plus a source archive.

Compilers used: `gcc`, `aarch64-linux-gnu-gcc`, `x86_64-w64-mingw32-gcc`,
`i686-w64-mingw32-gcc` (Debian/Ubuntu packages `gcc`,
`gcc-aarch64-linux-gnu`, `gcc-mingw-w64`).

The FreeBSD and macOS programs are built and played by GitHub
(`.github/workflows/build.yml`), which keeps them as `anetgridiron-freebsd` and
`anetgridiron-macos`. To package them too, before `make_release.sh`:

    gh run download RUN_ID -n anetgridiron-freebsd -D build-freebsd
    gh run download RUN_ID -n anetgridiron-macos -D build-macos
    chmod +x build-freebsd/anetgridiron build-macos/anetgridiron

## One target at a time

| Target | Commands |
|---|---|
| Native (development) | `cmake -S . -B build && cmake --build build` |
| Linux x86-64, static | `cmake -S . -B build-static -DCMAKE_EXE_LINKER_FLAGS=-static && cmake --build build-static` |
| Raspberry Pi / ARM64, static | `cmake -S . -B build-pi -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-toolchain.cmake -DCMAKE_EXE_LINKER_FLAGS=-static && cmake --build build-pi` |
| Windows 64-bit | `cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-toolchain.cmake && cmake --build build-win` |
| Windows 32-bit | `cmake -S . -B build-win32 -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686-toolchain.cmake && cmake --build build-win32` |

The static Linux builds print a linker warning about `getpwuid` from inside
OpenDoors. It is harmless: OpenDoors only uses it to look up the local user
name in local mode.

## Things that matter

- **Windows must link `OpenDoors::StaticConsole`** (CMakeLists.txt does this).
  With plain `OpenDoors::Static` the program links but OpenDoors refuses to
  start in a console.
- **CP437 glyphs are written as `\xNN` escapes**, never typed as Unicode, so
  the binary sends single CP437 bytes. Every source file is plain ASCII.
- **Input is read with `GETIN_RAW`** and arrow-key escape sequences are
  decoded in `src/term.c`. OpenDoors' own translation mode copies every byte
  that arrives within 250 ms of an ESC into a 10-byte static buffer without a
  bounds check (`ODGetIn.c`, `szCurrentSequence`), which an ESC followed by a
  burst of keys overflows. ANetGridiron never uses that path.
- All screen output goes through one function (`scr_flush` in `src/term.c`),
  which never sends a bare line feed and never writes the bottom-right cell.

## Tests

    tests/play.py build-static/anetgridiron     calls it over a socket like a BBS: every page,
                                                hang-ups, HD in every cell size, two nodes,
                                                a broken save
    cmake -S . -B build-test -DAG_TESTING=ON -DAG_SANITIZE=ON && cmake --build build-test
    ctest --test-dir build-test --output-on-failure

| `ctest` | What |
|---|---|
| `game` | the rules over hundreds of games, three seasons saved and read back, trophies, the Daily Challenge, what other BBSes get to see |
| `text` | the help pages fit their frame |
| `tape` | 1,600 plays recorded, packed, unpacked and turned around; 5,000 damaged ones |
| `match-hub` | the match server: signatures, replays, rubbish, secret picks, forfeits, the board |
| `season` | the door, built not to wait for the eye: a Daily Challenge and a season game, a caller who keeps hanging up |
| `versus` | two doors on two BBSes and a match server: a whole game, lost lines, quitting, forfeits, the server going down, the pick clock |

They need Python 3 and `curl`; on FreeBSD also Python's sqlite3 (`py312-sqlite3` for Python 3.12). `AG_SANITIZE` runs them all with the address and
undefined-behavior sanitizers.

## Art and sound

Everything is drawn or synthesized by the programs in `tools/`, and the results
are in `src/`, so a normal build doesn't need them. To change something:
`tools/make_art.py`, `tools/make_sounds.py`, `tools/make_music.py` (Python 3
with NumPy and Pillow; the art also needs a C compiler and `cjxl` from libjxl).

## Source layout

| File | What |
|---|---|
| `src/main.c` | OpenDoors set-up, the front page, options, bulletins |
| `src/game.c` | the rules, the clock, the teams, what the computer calls |
| `src/sim.c` | the 22 men on the field |
| `src/match.c`, `field.c` | a game as the caller plays it; the field on the screen |
| `src/league.c`, `office.c` | seasons, saves, trophies, boards; their pages |
| `src/versus.c`, `tape.c` | games between two callers; a recorded play |
| `hub/match_hub.py` | the server between them, for the hub only |
| `src/stage.c`, `ui.c`, `hot.c` | pictures, pages, mouse areas |
| `src/term.c`, `caps.c` | changed-cells-only output, keys and mouse; what the terminal can do |
| `src/nodelay.c` | sends every frame at once instead of waiting for the one before to be confirmed |
| `src/snd.c` | sounds and music |
| `src/prefs.c`, `names.c`, `files.c` | settings, names, safe file writes |
| `src/scorehub.c`, `chat.c` | InterBBS score sharing; the lobby |
| `src/hd_data.c`, `sound_data.c`, `music_data.c` | generated by `tools/` |
