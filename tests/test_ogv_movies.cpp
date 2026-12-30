// A movie that a copy has only as .ogv, with picture and sound in it (GOG release for the Mac). No game data needed:
// tests/data/colors_and_tone.ogv is three_colors.ogv and tone.ogg in one file, made with
//   ffmpeg -i three_colors.ogv -i tone.ogg -c copy -map 0:v -map 1:a colors_and_tone.ogv
#include <algorithm>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "check.h"
#include "core/file.h"
#include "video/ogv_sound.h"
#include "video/theora_film.h"

using namespace silver;
using silver::test::check;

namespace {

std::vector<int16_t> all_samples(OgvSound& sound) {
    std::vector<int16_t> out;
    double at = 0;
    while (sound.next([&](const PcmBlock& b) {
        check(b.sample_rate == 22050 && b.channels == 2 && b.start_seconds == at, "a block behind the one before");
        out.insert(out.end(), b.samples, b.samples + b.frames * size_t(b.channels));
        at = double(out.size()) / 2 / 22050;
    })) {
    }
    return out;
}

}  // namespace

SILVER_TEST(ogv_sound) {
    const std::vector<uint8_t> file = read_file(path_join(SILVER_SOURCE_DIR, "tests/data/colors_and_tone.ogv"));
    OgvSound sound({file.data(), file.size()});
    const std::vector<int16_t> first = all_samples(sound);
    int peak = 0;
    for (const int16_t s : first) peak = (std::max)(peak, int(s));
    check(first.size() == size_t(2) * 11264 && sound.seconds_done() == sound.seconds() && peak > 2000,
          std::to_string(first.size() / 2) + " samples, peak " + std::to_string(peak));
    sound.rewind();
    check(sound.seconds_done() == 0 && all_samples(sound) == first, "from the start again: the same");
    const TheoraFilm film({file.data(), file.size()});
    check(film.frame_count() == 3 && film.width() == 36, "the picture beside it");

    bool refused = false;
    const std::vector<uint8_t> silent = read_file(path_join(SILVER_SOURCE_DIR, "tests/data/three_colors.ogv"));
    try {
        const OgvSound none({silent.data(), silent.size()});
    } catch (const std::exception&) {
        refused = true;
    }
    check(refused, "a film without sound says so");
}

// Every movie of this copy: sound as long as the picture.
SILVER_TEST_DATA(ogv_movies_with_sound) {
    const GameData data(game_dir);
    for (const char* name : {"info", "intro", "out2", "outcomp"}) {
        const std::string path = data.path("intro/" + std::string(name) + ".ogv");
        if (!file_exists(path)) continue;
        const MappedFile file(path);
        const TheoraFilm film(file.view());
        OgvSound sound(file.view());
        const double picture = double(film.frame_count()) / film.frames_per_second();
        int peak = 0;
        while (sound.next([&](const PcmBlock& b) {
            for (size_t i = 0; i < b.frames * size_t(b.channels); ++i) peak = (std::max)(peak, int(b.samples[i]));
        })) {
        }
        check(peak > 10000 && sound.seconds() > picture - 0.2 && sound.seconds() < picture + 0.2 &&
                  sound.seconds_done() == sound.seconds(),
              std::string(name) + ": " + std::to_string(picture) + " s of picture, " + std::to_string(sound.seconds()) +
                  " s of sound, peak " + std::to_string(peak));
    }
}
