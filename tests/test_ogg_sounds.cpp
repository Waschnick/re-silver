// The .ogg sounds of the GOG release for the Mac, which has no WAV: found under the name of the WAV, decoded and
// played. Needs no game data: tests/data/tone.ogg is a tone of our own, made with
//   ffmpeg -f lavfi -i sine=frequency=440:sample_rate=22050:duration=0.5 -ac 2 -c:a vorbis -strict -2 tone.ogg
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "audio/audio_device.h"
#include "audio/wave.h"
#include "check.h"
#include "core/file.h"

using namespace silver;
using silver::test::check;

namespace {

std::vector<uint8_t> tone() {
    return read_file(path_join(SILVER_SOURCE_DIR, "tests/data/tone.ogg"));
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

// A game folder with three sounds: "both" as .wav and .ogg, "mac" only as .ogg, "wav" only as .wav.
class SoundFolder {
public:
    SoundFolder() {
        for (const char* dir : {"", "silver", "silver/sound"}) make_directory(path_join(root, dir));
        const std::vector<int16_t> silence(100);
        const std::vector<uint8_t> wav = encode_wav(silence.data(), silence.size(), 1, 22050);
        for (const char* name : {"both.wav", "wav.wav"}) write_file(sound(name), wav);
        for (const char* name : {"both.ogg", "mac.ogg"}) write_file(sound(name), tone());
    }
    ~SoundFolder() {
        for (const char* name : {"both.wav", "wav.wav", "both.ogg", "mac.ogg"}) remove_file(sound(name));
        for (const char* dir : {"silver/sound", "silver", ""}) remove_directory(path_join(root, dir));
    }
    SoundFolder(const SoundFolder&) = delete;
    SoundFolder& operator=(const SoundFolder&) = delete;
    SoundFolder(SoundFolder&&) = delete;
    SoundFolder& operator=(SoundFolder&&) = delete;

    std::string sound(const std::string& name) const { return slashes(path_join(root, "silver/sound/" + name)); }

    const std::string root = path_join(exe_directory(), "test_ogg_sounds");
};

}  // namespace

SILVER_TEST(ogg_stands_in_for_wav) {
    const SoundFolder folder;
    GameData data(folder.root);
    check(slashes(data.path("sound/mac.wav")) == folder.sound("mac.ogg"),
          "no .wav: the .ogg, " + data.path("sound/mac.wav"));
    check(slashes(data.path("sound/both.wav")) == folder.sound("both.wav"), "both: the .wav as before");
    check(slashes(data.path("sound/none.wav")) == folder.sound("none.wav"), "neither: the name that was asked for");
    const std::vector<std::string> all = slashes(data.find("wav"));
    check(all == std::vector<std::string>({folder.sound("both.wav"), folder.sound("mac.ogg"), folder.sound("wav.wav")}),
          "all sounds, each once: " + std::to_string(all.size()));

    data.set_overlay({{overlay_key("silver/sound/mac.wav"), "mod.wav"}});
    check(data.path("sound/mac.wav") == "mod.wav", "the .wav of a mod goes first");
}

SILVER_TEST(ogg_decoded) {
    const std::vector<uint8_t> file = tone();
    const ByteView view{file.data(), file.size()};
    const auto clip = decode_wave(view);
    // ffmpeg wrote 47 frames of silence behind the 11,025 of the tone, ffprobe reads the same length.
    check(clip->channels == 2 && clip->rate == 22050 && clip->frames() == 11072,
          "half a second of stereo at 22050 Hz: " + std::to_string(clip->frames()) + " frames");
    // 440 Hz go through zero 880 times a second.
    int crossings = 0, peak = 0;
    for (size_t i = 2; i < clip->samples.size(); i += 2) {
        crossings += (clip->samples[i] < 0) != (clip->samples[i - 2] < 0);
        peak = (std::max)(peak, std::abs(int(clip->samples[i])));
    }
    check(crossings > 430 && crossings < 450 && peak > 2000,
          "a tone of 440 Hz: " + std::to_string(crossings) + " zero crossings, peak " + std::to_string(peak));

    // Music and speech are read in pieces and start again from the middle.
    WaveDecoder decoder(WaveInfo::parse(view));
    std::vector<int16_t> part(clip->samples.size());
    size_t at = 0;
    while (const size_t n = decoder.read(part.data() + at * 2, 777)) at += n;
    check(at == clip->frames() && part == clip->samples, "read in pieces: the same samples");
    decoder.seek(5000);
    const size_t n = decoder.read(part.data(), 100);
    check(n == 100 && std::equal(part.begin(), part.begin() + 200, clip->samples.begin() + 10000),
          "read from the middle: the same samples");
}

SILVER_TEST(ogg_played) {
    const SoundFolder folder;
    const GameData data(folder.root);
    AudioDevice device(nullptr, data, Mixer::kDefaultRate, AudioTarget::Offline);
    // Effects are decoded at once, speech is read from the file while it plays.
    for (const SoundCategory category : {SoundCategory::Effects, SoundCategory::Speech}) {
        SoundParams params;
        params.category = category;
        std::vector<int16_t> out(size_t(2) * 4410);
        const bool started = device.play("sound/mac.wav", params) != 0;
        device.mixer().render(out.data(), out.size() / 2);
        check(started && std::any_of(out.begin(), out.end(), [](int16_t s) { return s != 0; }),
              category == SoundCategory::Effects ? "effect to be heard" : "speech to be heard");
    }
}
