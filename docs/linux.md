# Linux build (native, SDL2)

The engine and its launcher build natively on Linux with clang or gcc and SDL2. Linux uses the same POSIX and SDL2 platform parts as macOS ([macos.md](macos.md)). There is no download yet, you build it yourself.

## Build and start

Requirements: cmake 3.20 or newer, a C++17 compiler, SDL2 with development headers. The list of the CI for Ubuntu 24.04:

```
sudo apt-get install -y cmake clang libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev
```

```
sh tools/build-linux.sh -t                              # builds into .local/bin-linux and runs the tests
SILVER_GAME_DIR=<game folder> sh tools/build-linux.sh -i   # copies game and launcher beside the game data
<game folder>/re-silver-launcher                        # the launcher, Play starts the game
```

The first configure loads anvil (shared code, fixed tag in `CMakeLists.txt`), libogg, libtheora and libvorbis from the net.

Game folder: the files of your own installation (the GOG release, installed on Windows or unpacked), the folder with `silver/`, `fixed.pal` and `options.pal`. Of the GOG release for the Mac this is `Silver.app/Contents/Resources`. Upper and lower case of the file names does not matter. The game is called `re-silver` there, because the data has a folder `silver`. Without `SILVER_GAME_DIR` the script takes `game_dir` of `.local/machine.json`, else `~/Games/silver`.

## Package for other computers

`sh tools/build-package.sh <version>` links SDL2 2.32.10 into the programs and packs game, launcher, LICENSE and NOTICE into `.local/package/re-silver-<version>-linux-<processor>.tar.gz`. It fails if a program needs more than the C library. X11, Wayland and the sound systems are loaded at run time, but only those whose development packages were there during the build, so install them all. The program runs with the glibc of the build computer or a newer one: build in Ubuntu 22.04 (glibc 2.35).

```
sudo apt-get install -y cmake make clang git libasound2-dev libpulse-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev libx11-dev libxcursor-dev libxext-dev libxi-dev libxrandr-dev libxss-dev libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libdrm-dev libgbm-dev libegl1-mesa-dev libgl1-mesa-dev libgles2-mesa-dev
```

## Launcher

`re-silver-launcher` is the launcher of Windows and macOS with the same pages and files ([launcher.md](launcher.md)). It takes the game data beside itself, checks the version and starts `re-silver` from its own folder with the chosen settings. The screen sizes under Resolution come from SDL. Output and Scaling on the Picture page are greyed, they are for the Windows outputs. Browse opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

## Tests

The CI (`.github/workflows/platforms.yml`) builds everything with clang on Ubuntu 24.04, runs the launcher tests with the normal build and all tests without game data with the sanitizers of clang. Left out are the cases for Win32 only: `test_display`, `test_setup`, `test_mem_limit`, `test_menu_window`, `test_unicode_path`.

Tried on Ubuntu 24.04 (x86_64, WSL2, clang 18, software OpenGL, no visible screen), with the GOG release 1.23 German on a file system that tells upper from lower case: the whole test suite passes, the launcher finds the data beside it, and Play starts the game with the chosen settings.

With the GOG release for the Mac on Ubuntu 24.04 (arm64, Docker, clang 18, 2026-12-30, a file system that takes upper and lower case as the same) the whole test suite passes too, and the automated run reaches the credits.

Not tried: a real Linux desktop (window, mouse, keyboard, fullscreen), a graphics card, Wayland, sound output, the folder dialog, Arch Linux and other distributions, gcc.

## Open

- No download, no entry in the menu of the desktop.
