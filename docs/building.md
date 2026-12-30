# Building

Not needed to play. How the code is put together: [architecture.md](architecture.md).

## Windows

Build on Windows 10 or 11 (not on XP itself) with Visual Studio 2022, the v141 toolset and "C++ Windows XP Support for VS 2017 (v141)".

```
uv run --no-project python -I tools/build.py --game "<path to installed Silver>"
```

This builds `silver.exe`, the launcher, the setup and `silver_test.exe` into `.local/bin` and runs the tests against the game data. Without `--game` it takes `game_dir` from `.local/machine.json` (copy `tools/machine.example.json`). No game files are part of this repository.

```
uv run --no-project python -I tools/slice.py --game "<path to installed Silver>"
```

This checks the whole way of a player, hidden and without sound: it builds the setup, installs it into an empty folder under `.local/slice`, starts the game through the installed launcher and lets the autopilot play the first section.

## macOS

```
brew install cmake sdl2
sh tools/build-mac.sh -t
```

See [macos.md](macos.md) (German).

## Linux

```
sh tools/build-linux.sh -t
```

Packages and how to start it: [linux.md](linux.md).

## Package for other computers

`sh tools/build-package.sh <version>` on macOS and Linux: SDL2 is linked in, the result lies in `.local/package`. See [macos.md](macos.md) and [linux.md](linux.md).

## Checks

| Command | What it does |
|---|---|
| `uv run --no-project python -I tools/check.py` | format, lint of changed files, tests with AddressSanitizer (`sh tools/check.sh` on macOS and Linux) |
| `uv run --no-project python -I tools/sauber.py --gate` | no file gets worse than the code rules allow |
| `uv run --no-project python -I tools/progress.py --run` | full test run, then progress chart and the status block of the README |
| `uv run --no-project --with pillow python -I tools/shots.py` | takes the gallery pictures of the README again (needs a build with tests) |
| `uv run --no-project python -I tools/check_files.py` | no game files or programs in the repository |

GitHub runs the tests without game data on Linux as well, built with clang and `-fsanitize=address,undefined,float-divide-by-zero` (job `sanitizers` in `.github/workflows/platforms.yml`, exceptions for leaks of foreign libraries in `tests/lsan.supp`). `tests/test_broken_files.cpp` damages files with a fixed seed: every reader must end with a message, never with a crash or an allocation of a size it has not checked. With game data it takes the original files too, `SILVER_TEST_BROKEN_ROUNDS=5000 silver_test <game dir> broken_` tries more damage. A new reader belongs in its list `readers()`.

Git hooks run part of this before a push: `git config core.hooksPath "<checkout>/.githooks"`.

## Command line

Never start a built program directly from a script: `tools/hidden.py` starts it without window, focus or sound and with a time limit.

```
uv run --no-project python -I tools/hidden.py --timeout 60 .local/bin/silver.exe -data "<game folder>" -room gno/boilarea -shot E:\room.bmp -shot-at 2 -quit 4
```

To play a build by hand: `uv run --no-project python -I tools/try.py`.

`-room` shows the decoded room data: Page Up and Down step through all rooms, arrow keys scroll, `-overlay` draws the geometry (Tab cycles it). Other views: `-model chars/david/david.chr -anim chars/anims/run.anm`, `-raw levels/menu.raw`, `-sprite sprites/mouse.spr`. Options: `-scale 2`, `-shot out.bmp -shot-at 1 -quit 2`.

### For launchers

A program that starts the game can rely on this (`app/start_options.h`, tests `command_line_*`):

| Call | Result |
|---|---|
| `silver -version` | one line on stdout with name and version |
| `silver -check -data <folder>` | one line on stdout: the release of Silver, or what is missing. Exit code 0 or 3 |
| `silver -shell -data <folder> -saves <folder> -ini <file> -mods <folder> -log <file>` | plays. With all of these given, nothing is written beside the program. Missing folders are created. `-log` works for the viewers too |

Exit codes: 0 ok, 1 failed, 2 wrong option or missing value, 3 no game in the folder. `-version` and `-check` write no file. An unknown release that has all files the start reads counts as playable.

Without `-data` the game takes the folder of the program, then the folder stored in the `launcher.ini` beside it, then (Windows) the GOG installation.

## Folders

| Folder | What is in it |
|---|---|
| `engine/`, `app/` | the engine library and `silver.exe` |
| `launcher/`, `setup/` | launcher and installer |
| `tests/` | all tests, one program |
| `tools/` | scripts |
| `docs/` | documentation, mostly German ([index](README.md)) |
| `progress/` | feature list and recorded results |
| `classes/` | Cheat Engine table and ReClass project with player data found in the memory of the original game |
| `patches/window_mode` | a d3d9 proxy DLL source from 2018 to run the original game in a window |
