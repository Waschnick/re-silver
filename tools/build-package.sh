#!/bin/sh
# Builds re-silver for other computers than this one: SDL2 is linked in (cmake/StaticSdl.cmake).
#   tools/build-package.sh [version]   .local/package/re-silver-<version>-<system>.tar.gz, version: dev
# macOS: one program for Apple silicon and Intel, macOS 11 or newer, not signed for distribution.
# Linux: for the processor of this computer and its glibc or newer, so build on an old system. Needs the development
# packages of X11, Wayland, PulseAudio and so on: SDL2 loads what it finds there at run time (docs/linux.md).
# In the archive the game is called re-silver, because the data has a folder silver.
# JOBS=<n> limits the build, CMAKE_ARGS adds options.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
version=${1:-dev}
build="$root/.local/build-package"
bin="$root/.local/bin-package"
fail() { echo "build-package.sh: $1" >&2; exit 1; }
if [ "$(uname -s)" = Darwin ]; then
  system=macos-universal
  jobs=${JOBS:-$(sysctl -n hw.ncpu)}
  set -- "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
else
  system=linux-$(uname -m)
  jobs=${JOBS:-$(nproc)}
  set -- "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc"
fi
# CMAKE_ARGS holds several words on purpose.
# shellcheck disable=SC2086
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  -DSILVER_STATIC_SDL=ON -DSILVER_VERSION="$version" "$@" ${CMAKE_ARGS:-}
cmake --build "$build" --parallel "$jobs"

# Only libraries that every system has: anything else would be missing on the computer of a player.
for program in silver re-silver-launcher; do
  if [ "$system" = macos-universal ]; then
    foreign=$(otool -L "$bin/$program" | sed -n 's/^	\([^ ]*\) .*/\1/p' | grep -vE '^(/usr/lib|/System/Library)/' || true)
    for processor in arm64 x86_64; do
      lipo "$bin/$program" -verify_arch $processor || fail "$program is not for $processor"
    done
  else
    foreign=$(readelf -d "$bin/$program" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' |
      grep -vE '^(lib(c|m|dl|rt|pthread)\.so\.[0-9]+|ld-linux.*)$' || true)
    echo "$program needs $(readelf -V "$bin/$program" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -n 1)"
  fi
  [ -z "$foreign" ] || fail "$program needs $foreign"
done

name="re-silver-$version-$system"
folder="$root/.local/package/$name"
rm -rf "$folder"
mkdir -p "$folder"
cp "$bin/silver" "$folder/re-silver"
cp "$bin/re-silver-launcher" "$root/LICENSE" "$root/NOTICE" "$folder/"
cp -R "$bin/routes" "$folder/"
if [ "$system" = macos-universal ]; then  # ad hoc: the linker signs the half for Apple silicon only
  codesign --force --sign - "$folder/re-silver" "$folder/re-silver-launcher"
fi
tar -czf "$folder.tar.gz" -C "$root/.local/package" "$name"
echo "$folder.tar.gz"
