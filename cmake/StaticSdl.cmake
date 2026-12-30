# -DSILVER_STATIC_SDL=ON (tools/build-package.sh): SDL2 built from source and linked into the programs, so that they run
# on computers without it. find_package(SDL2) in anvil then finds this target. Pinned to the commit of a release.
include(FetchContent)
FetchContent_Declare(sdl2 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG 5d249570393f7a37e037abf22cd6012a4cc56a71)  # release-2.32.10
# In the cache: the CMakeLists.txt of SDL2 is of a time when option() did not look at normal variables.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_SDL2MAIN ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(sdl2)
# Its messages name source files: without this the path of the build computer would be in the program.
target_compile_options(SDL2-static PRIVATE -ffile-prefix-map=${sdl2_SOURCE_DIR}/=SDL2/)

set(SDL2_DIR ${CMAKE_BINARY_DIR}/static-sdl CACHE PATH "Leads to the target of this build" FORCE)
file(WRITE ${SDL2_DIR}/SDL2Config.cmake "# SDL2::SDL2 is a target of this build, cmake/StaticSdl.cmake\n")
file(WRITE ${SDL2_DIR}/SDL2ConfigVersion.cmake
     "set(PACKAGE_VERSION 2.32.10)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\n")
