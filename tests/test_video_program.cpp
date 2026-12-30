// The built game beside the test program, macOS and Linux (tests/CMakeLists.txt): shows a movie without a window and
// without game data.
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "core/file.h"
#include "re/launcher/system.h"

using namespace silver;
using silver::test::check;

SILVER_TEST(video_program_ogv_without_avi) {
    const std::string root = path_join(exe_directory(), "test_video_program");
    const std::string movie = path_join(root, "silver/intro/info.ogv"), picture = path_join(root, "picture.bmp");
    for (const char* dir : {"", "silver", "silver/intro"}) make_directory(path_join(root, dir));
    write_file(movie, read_file(path_join(SILVER_SOURCE_DIR, "tests/data/colors_and_tone.ogv")));

    re::launcher::Run start;
    start.exe = path_join(exe_directory(), "silver");
    start.args = {"-background", "-data", root,    "-video", "intro/info.avi", "-shot", picture,
                  "-shot-at",    "0.5",   "-quit", "0.6"};
    start.capture = true;
    start.timeout_ms = 300000;  // as in test_launcher_program.cpp
    const re::launcher::RunResult result = re::launcher::run(start);
    check(result.started && !result.timed_out && result.exit_code == 0,
          "the game ends well: " + std::to_string(result.exit_code) + " " + result.output);
    bool blue = false;
    if (file_exists(picture)) {
        // The last of the three pictures is blue. 24 bit, 640 x 480, blue first.
        const std::vector<uint8_t> bmp = read_file(picture);
        const size_t middle = 54 + size_t(240 * 640 + 320) * 3;
        blue = bmp.size() > middle + 2 && bmp[middle] > 200 && bmp[middle + 1] < 50 && bmp[middle + 2] < 50;
    }
    check(blue, "the last picture of the movie");

    for (const std::string& file : {movie, picture}) remove_file(file);
    for (const char* dir : {"silver/intro", "silver", ""}) remove_directory(path_join(root, dir));
}
