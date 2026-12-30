// The sounds of the room scripts, from the script function (236, 89, 127, 159, 251, 281, 282) to the mixer. What the
// functions do is known from the Mac program 1.23 of GOG, see docs/module-ton.md.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "assets/game_data.h"
#include "assets/script.h"
#include "audio/fades.h"
#include "audio/sound_output.h"
#include "audio/sound_table.h"
#include "check.h"
#include "coop/protocol.h"
#include "coop/sound_tap.h"
#include "core/file.h"
#include "game/game_api_impl.h"
#include "game/game_audio.h"
#include "game/game_session.h"
#include "game/savegame.h"
#include "gamedata/script_refs.h"

using namespace silver;
using namespace silver::game;
using silver::test::check;

namespace {

std::string number(double v) {
    return std::to_string(v);
}

std::shared_ptr<const re::SoundClip> steady(size_t frames, int16_t value) {
    re::SoundClip c;
    c.rate = 1000;
    c.channels = 1;
    c.samples.assign(frames, value);
    return std::make_shared<const re::SoundClip>(std::move(c));
}

// Left and right of one moment.
struct Heard {
    int left = 0, right = 0;
};

// Lets the mixer (1000 Hz) run and returns the last moment.
template <class Output>
Heard after(Output& m, size_t frames) {
    std::vector<int16_t> out(frames * 2);
    m.render(out.data(), frames);
    return {out[frames * 2 - 2], out[frames * 2 - 1]};
}

// A sound output that only writes down what it is told.
struct Written : SoundOutput {
    std::vector<std::string> calls;
    re::SoundHandle play(const std::string& path, const re::SoundParams&) override {
        calls.push_back("play " + path);
        return re::SoundHandle(calls.size());
    }
    re::SoundHandle play_music(const std::string&, float, bool) override { return 0; }
    void stop_music() override {}
    void stop(re::SoundHandle h) override { put("stop", h, 0); }
    void set_volume(re::SoundHandle h, float v) override { put("volume", h, v); }
    void set_pan(re::SoundHandle h, float pan) override { put("pan", h, pan); }
    void set_frequency(re::SoundHandle h, int32_t hz) override { put("frequency", h, hz); }
    void fade_in(re::SoundHandle h, float s) override { put("fade in", h, s); }
    void fade_out(re::SoundHandle h, float s) override { put("fade out", h, s); }
    void stop_all() override {}
    void set_hold(bool) override {}

private:
    void put(const char* what, re::SoundHandle h, double value) {
        calls.push_back(what + (" " + std::to_string(h)) + " " + number(value));
    }
};

using Kind = coop::SoundEvent::Kind;

// A session whose sound calls are written down.
struct SoundRoom {
    GameData data;
    coop::SoundTap tap{nullptr};
    GameSession s;
    GameApiImpl api;  // the script functions on this session, as a room script calls them

    SoundRoom(const std::string& game_dir, const std::string& name) : data(game_dir), s(data, sinks()), api(s) {
        tap.record(true);
        s.start_in(name);
    }
    GameSession::Sinks sinks() {
        GameSession::Sinks k;
        k.audio = &tap;
        return k;
    }
    coop::SoundEvent last() {
        const std::vector<coop::SoundEvent> all = tap.take();
        return all.empty() ? coop::SoundEvent() : all.back();
    }
};

}  // namespace

SILVER_TEST(script_sounds_fades) {
    re::MixerConfig config;
    config.rate = 1000;
    re::Mixer m(config);
    Fades fades(m);
    re::SoundParams loop;
    loop.loop = true;
    const auto play = [&] {
        const re::SoundHandle h = m.play(steady(10, 10000), loop);
        fades.started(h, 1.0f);
        return h;
    };
    const re::SoundHandle h = play();
    fades.fade_in(h, 1.0f);
    const Heard early = after(fades, 1), half = after(fades, 500), full = after(fades, 600);
    check(early.left == 0 && std::abs(half.left - 5000) < 50 && full.left == 10000,
          "fade in over 1 s: " + number(early.left) + " " + number(half.left) + " " + number(full.left));
    fades.set_volume(h, 0.5f);
    fades.fade_out(h, 1.0f);
    const Heard quarter = after(fades, 500);
    check(std::abs(quarter.left - 2500) < 50, "the fade works on top of the volume: " + number(quarter.left));
    fades.set_volume(h, 1.0f);
    const Heard louder = after(fades, 1);
    check(std::abs(louder.left - 5000) < 50, "and goes on when the volume changes: " + number(louder.left));
    fades.set_hold(true);
    after(fades, 5000);
    fades.set_hold(false);
    const Heard held = after(fades, 1);
    check(std::abs(held.left - 5000) < 50, "a menu pauses it: " + number(held.left));
    after(fades, 600);
    check(!m.playing(h) && m.voice_count() == 0, "a faded out loop has ended");
    const re::SoundHandle now = play();
    fades.fade_out(now, 0.0f);
    after(fades, 2);
    check(!m.playing(now), "fade out over 0 s ends at once");
}

SILVER_TEST(script_sounds_reach_the_output) {
    const GameData data("nowhere");  // no sound table: the test plays by file name
    Written out;
    GameAudio audio(out, data);
    audio.play_file(77, "bell", false, Vec3());
    out.calls.clear();
    audio.fade_in(77, 300);
    audio.fade_out(77, 60);
    audio.set_frequency(77, 22050);
    for (const int pan : {0, 64, 128}) audio.set_pan(77, pan);
    const std::vector<std::string> want = {"fade in 1 " + number(3),       "fade out 1 " + number(0.6f),
                                           "frequency 1 " + number(22050), "pan 1 " + number(-1),
                                           "pan 1 " + number(0),           "pan 1 " + number(1)};
    check(out.calls == want, "hundredths become seconds, 64 is the middle");
    for (const std::string& c : out.calls) std::printf("     %s\n", c.c_str());

    re::MixerConfig config;
    config.rate = 1000;
    re::Mixer m(config);
    const re::SoundHandle h = m.play(steady(100, 1000));
    m.set_pan(h, (10000.0f - 64.0f) / 64.0f);
    const Heard right = after(m, 1);
    m.set_pan(h, (-10000.0f - 64.0f) / 64.0f);
    const Heard left = after(m, 1);
    check(right.left == 0 && right.right == 1000 && left.left == 1000 && left.right == 0,
          "10000 and -10000 (chains/hall, monarea/gallery1) are all the way to the side");
}

// Co-op: the guest hears the same.
SILVER_TEST(script_sounds_reach_the_guest) {
    coop::SoundTap host(nullptr);
    host.record(true);
    host.fade_in(5, 100);
    host.fade_out(5, 60);
    host.set_frequency(5, 22050);
    host.set_pan(5, 128);
    const coop::Bytes b = coop::pack_sounds(host.take());
    ByteReader r({b.data(), b.size()});
    r.skip(1);
    coop::SoundTap guest(nullptr);
    guest.record(true);
    for (const coop::SoundEvent& e : coop::read_sounds(r)) play_event(guest, e);
    const std::vector<coop::SoundEvent> got = guest.take();
    const Kind kinds[] = {Kind::FadeIn, Kind::FadeOut, Kind::Frequency, Kind::Pan};
    const int numbers[] = {100, 60, 22050, 128};
    check(got.size() == 4, "four calls arrive");
    for (size_t i = 0; i < got.size() && i < 4; ++i)
        check(got[i].kind == kinds[i] && got[i].handle == 5 && got[i].number == numbers[i],
              "call " + std::to_string(i) + " as sent");
}

// What the scripts of the rooms call by themselves.
SILVER_TEST_DATA(script_sounds_rooms) {
    {
        SoundRoom r(game_dir, "haven/fountain");
        r.s.tick();
        bool found = false;
        for (const coop::SoundEvent& e : r.tap.take())
            found = found || (e.kind == Kind::Set && e.set == 37 && e.number == 1 && e.loop && e.has_pos);
        check(found, "haven/fountain: 236 plays sound 1 of set 37 in a loop, at a place");
    }
    // Runs a room until a call of this kind and returns it with the sound it belongs to.
    const auto wait = [&](const char* name, Kind kind) {
        SoundRoom r(game_dir, name);
        std::vector<coop::SoundEvent> started;
        for (int i = 0; i < 4000; ++i) {
            r.s.tick();
            for (const coop::SoundEvent& e : r.tap.take()) {
                if (e.kind == Kind::Set) started.push_back(e);
                if (e.kind != kind) continue;
                for (const coop::SoundEvent& s : started)
                    if (s.handle == e.handle) return std::make_pair(s, e);
            }
        }
        return std::make_pair(coop::SoundEvent(), coop::SoundEvent());
    };
    const auto drip = wait("gno/screen1", Kind::Frequency);
    check(drip.first.set == 64 && drip.first.number == 5 && drip.second.number == 22050,
          "gno/screen1: 251 sets the rate of the drop of water");
    const auto thunder = wait("monarea/gallery1", Kind::Pan);
    check(thunder.first.set == 25 && thunder.first.number == 4 && std::abs(thunder.second.number) <= 10000,
          "monarea/gallery1: 282 moves the thunder, to " + std::to_string(thunder.second.number));
}

SILVER_TEST_DATA(script_sounds_calls) {
    SoundRoom r(game_dir, "gno/boilarea");
    const int32_t once = r.api.fn_236(1, 0, 24, 0);
    const coop::SoundEvent played = r.last();
    check(played.kind == Kind::Set && played.handle == once && played.set == 24 && played.number == 1 && !played.loop &&
              !played.has_pos,
          "236 plays once");
    const auto loop = [&] { return r.api.fn_236(1, -1, 43, 0); };
    int32_t h = loop();
    check(r.last().loop && h != once, "236 with -1 plays a loop under a handle of its own");

    r.api.fn_127(h, 300);
    coop::SoundEvent e = r.last();
    check(e.kind == Kind::FadeIn && e.handle == h && e.number == 300, "127 fades in");
    r.api.fn_159(h, 100);
    e = r.last();
    check(e.kind == Kind::FadeOut && e.handle == h && e.number == 100, "159 fades out");
    h = loop();
    r.api.fn_89(h);
    e = r.last();
    check(e.kind == Kind::FadeOut && e.handle == h && e.number == 60, "89 fades out in 0.6 s");
    h = loop();
    r.s.vars().set_global(GameVars::kPlayOutro, 1);
    r.api.fn_89(h);
    e = r.last();
    check(e.kind == Kind::Stop && e.handle == h, "89 stops at once in the end sequence");

    r.api.fn_251(once, 22050);
    e = r.last();
    check(e.kind == Kind::Frequency && e.handle == once && e.number == 22050, "251 sets the frequency");
    for (const int function : {281, 282}) {
        if (function == 281)
            r.api.fn_281(once, 32);
        else
            r.api.fn_282(once, 32);
        e = r.last();
        check(e.kind == Kind::Pan && e.handle == once && e.number == 32, std::to_string(function) + " sets the pan");
    }
}

// A saved game starts the loops of 236 again, but none that has been ended.
SILVER_TEST_DATA(script_sounds_saved) {
    SoundRoom r(game_dir, "gno/boilarea");
    const int32_t runs = r.api.fn_236(1, -1, 43, 0);
    const int32_t stopped = r.api.fn_236(2, -1, 43, 0), faded = r.api.fn_236(3, -1, 43, 0);
    r.api.fn_89(stopped);
    r.api.fn_159(faded, 100);
    const std::vector<uint8_t> state = save_session(r.s);
    r.tap.take();
    load_session(r.s, {state.data(), state.size()});
    size_t again = 0, ended = 0;
    for (const coop::SoundEvent& e : r.tap.take()) {
        if (e.kind != Kind::Set) continue;
        again += e.handle == runs && e.loop && e.set == 43 && e.number == 1;
        ended += e.handle == stopped || e.handle == faded;
    }
    check(again == 1, "the running loop starts again under its handle");
    check(ended == 0, "a stopped or faded out loop stays silent");
}

// Every sound that a script names in 236 is in sound/sfxdefs.sct, numbered as for 162.
SILVER_TEST_DATA(script_sounds_table) {
    const GameData data(game_dir);
    const SoundTable table = load_sound_table(data);
    size_t calls = 0, fixed = 0, bad = 0;
    for (const std::string& path : data.find("sct")) {
        const std::vector<uint8_t> bytes = read_file(path);
        visit_script_calls(parse_script({bytes.data(), bytes.size()}), [&](const ScriptCallRef& c) {
            if (c.function != 236 || c.args.size() != 4) return;
            ++calls;
            if (c.args[0].kind != ScriptArg::Int || c.args[2].kind != ScriptArg::Int) return;
            ++fixed;
            const SoundEntry* e = table.entry(c.args[2].value, c.args[0].value);
            if (!e || e->variants.empty() || e->variants[0].name.empty()) ++bad;
        });
    }
    check(fixed > 40 && bad == 0, std::to_string(calls) + " calls of 236, " + std::to_string(fixed) +
                                      " with fixed numbers, without a sound: " + std::to_string(bad));
}
