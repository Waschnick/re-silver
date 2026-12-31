// The .smg films of the GOG releases (engine/video/smg.h): read like the .smk they were made from, and taken where a
// copy has no .smk, as the GOG release for the Mac.
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "check.h"
#include "core/file.h"
#include "core/fnv.h"
#include "smg_film.h"
#include "video/smacker.h"

using namespace silver;
using silver::test::check;
using silver::test::small_smg;

namespace {

ByteView view(const std::vector<uint8_t>& v) {
    return {v.data(), v.size()};
}

// Windows writes some separators with a backslash, and which ones depends on the function. The file is the same.
std::string slashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

std::vector<std::string> slashes(std::vector<std::string> paths) {
    for (std::string& p : paths) p = slashes(p);
    return paths;
}

uint64_t frames_hash(SmackerDecoder& film) {
    uint64_t h = 14695981039346656037ull;
    while (film.next_frame(false)) {
        fnv(h, film.palette().rgb, sizeof film.palette().rgb);
        fnv(h, film.image().pixels.data(), film.image().pixels.size());
    }
    return h;
}

std::string as_text(const SmackerHeader& h) {
    return std::to_string(h.width) + "x" + std::to_string(h.height) + ", " + std::to_string(h.frames) +
           " frames, rate " + std::to_string(h.frame_rate) + ", flags " + std::to_string(h.flags);
}

}  // namespace

SILVER_TEST(smg_stands_in_for_smk) {
    const std::string root = path_join(exe_directory(), "test_smg_films");
    const std::string film = slashes(path_join(root, "silver/film.smg")),
                      other = slashes(path_join(root, "silver/film.smk"));
    for (const char* dir : {"", "silver"}) make_directory(path_join(root, dir));
    write_file(film, small_smg());
    const GameData data(root);
    check(slashes(data.path("film.smk")) == film && slashes(data.find("smk")) == std::vector<std::string>{film},
          "no .smk: the .smg");
    write_file(other, {0});
    check(slashes(data.path("film.smk")) == other && slashes(data.find("smk")) == std::vector<std::string>{other},
          "both: the .smk");
    for (const std::string& f : {film, other}) remove_file(f);
    for (const char* dir : {"silver", ""}) remove_directory(path_join(root, dir));
}

SILVER_TEST(smg_decoded) {
    const std::vector<uint8_t> file = small_smg();
    SmackerDecoder film(view(file));
    check(film.width() == 8 && film.display_height() == 4 && film.frame_count() == 2 && film.header().has_ring_frame(),
          "head: " + as_text(film.header()));
    check(film.frame_ms() > 41.6 && film.frame_ms() < 41.7, "a film nobody measured: 24 pictures a second");
    const auto all = [&](uint8_t v) {
        const std::vector<uint8_t>& p = film.image().pixels;
        const uint8_t* rgb = film.palette().rgb;
        return std::all_of(p.begin(), p.end(), [&](uint8_t x) { return x == v; }) &&
               std::all_of(rgb, rgb + 768, [&](uint8_t x) { return x == v; });
    };
    check(film.next_frame(true) && all(5), "first picture");
    check(film.next_frame(true) && film.current_frame() == 1 && all(255), "second picture, added to the first");
    check(film.next_frame(true) && film.current_frame() == 0, "ring frame: again picture 0");
    check(film.next_frame(true) && film.current_frame() == 1 && all(255),
          "the next round starts from the first picture");
}

// chains/cells/dooropen says that it loops, but the ring frame is not in the file.
SILVER_TEST(smg_loop_without_ring_frame) {
    std::vector<uint8_t> file = small_smg();
    file.resize(file.size() - (4 + 13 + 4 + 11));
    SmackerDecoder film(view(file));
    bool good = film.header().has_ring_frame();
    for (const int frame : {0, 1, 0, 1, 0}) good = good && film.next_frame(true) && film.current_frame() == frame;
    check(good && film.image().pixels[0] == 5, "runs on with the first picture");
}

// A copy that has both, as the GOG releases for Windows: proves the format and every row of smg_rates.inc.
SILVER_TEST_DATA(smg_same_as_smk) {
    const GameData data(game_dir);
    size_t compared = 0;
    for (const std::string& smg : data.find("smg")) {
        const std::string smk = smg.substr(0, smg.size() - 1) + "k";
        if (!file_exists(smk)) continue;
        ++compared;
        const MappedFile a(smk), b(smg);
        SmackerDecoder original(a.view()), copy(b.view());
        const std::string want = as_text(original.header()), got = as_text(copy.header());
        check(want == got, smg + ": " + got + ", the .smk: " + want);
        check(frames_hash(original) == frames_hash(copy), smg + ": the same pictures");
    }
    std::printf("     %zu films with both files\n", compared);
}

// How many films run at which rate, counted in the .SMK of the discs. A film that the table did not know would count as
// 24 pictures a second.
SILVER_TEST_DATA(smg_rates) {
    const GameData data(game_dir);
    const std::vector<std::string> files = data.find("smg");
    if (files.empty()) {
        std::printf("     note: no .smg in this copy\n");
        return;
    }
    std::map<int, int> rates;
    int doubled = 0;
    for (const std::string& f : files) {
        const MappedFile file(f);
        const SmackerHeader h = parse_smacker_header(file.view());
        ++rates[h.frame_rate];
        doubled += (h.flags & 4) != 0;
    }
    const std::map<int, int> discs = {{-14285, 1}, {-11111, 1},  {-9090, 1},  {-8333, 4}, {-7692, 1},
                                      {-7142, 11}, {-7100, 132}, {-6666, 11}, {-6250, 3}, {-5882, 2},
                                      {-5555, 19}, {-5263, 5},   {-5000, 4},  {-4200, 1}, {-4166, 144},
                                      {-4000, 4},  {-3333, 9},   {-1666, 1},  {100, 5}};
    check(files.size() == 359 && rates == discs, std::to_string(files.size()) + " films, rates as on the discs");
    check(doubled == 2, "lines doubled in " + std::to_string(doubled) + " films (chains/bigroom8 torch1, torch2)");
}
