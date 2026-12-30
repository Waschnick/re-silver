// A savegame or the host of a co-op game says what time it is. Time that never passed in a game must not freeze the
// program: whatever is walked through step by step takes the short way.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "check.h"
#include "core/angles.h"
#include "game/game_session.h"
#include "game/magic.h"
#include "game/mirror.h"
#include "game/savegame.h"
#include "game/state_bytes.h"
#include "scene/effects_sprite.h"
#include "ui/sprite_anim.h"
#include "video/play_to.h"

using namespace silver;
using namespace silver::game;
using silver::test::check;

namespace {

using Bytes = std::vector<uint8_t>;

constexpr int64_t kNever = int64_t(1) << 60;

bool refused(const std::function<void()>& read) {
    try {
        read();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

// The state starts with version, name of the room and variant, then comes the tick.
Bytes with_tick(Bytes state, int64_t tick, size_t start = 0) {
    uint32_t name = 0;
    std::memcpy(&name, state.data() + start + 4, sizeof(name));
    std::memcpy(state.data() + start + 4 + 4 + name + 4, &tick, sizeof(tick));
    return state;
}

// Film of 4 x 4 without trees, so every picture is empty. With a ring frame it does not decode picture 0 again.
Bytes film(uint32_t pictures, bool ring) {
    constexpr uint32_t kSize = 4, kFrameBytes = 8;
    const uint32_t frames = pictures + (ring ? 1 : 0);
    StateWriter w;
    for (const char c : {'S', 'M', 'K', '2'}) w.u8(uint8_t(c));
    for (const uint32_t v : {kSize, kSize, pictures, 100u, ring ? 1u : 0u}) w.u32(v);
    for (int i = 0; i < 7; ++i) w.u32(0);  // no sound
    w.u32(4);                              // size of the trees
    for (int i = 0; i < 4 + 7 + 1; ++i) w.u32(0);
    for (uint32_t i = 0; i < frames; ++i) w.u32(kFrameBytes);
    for (uint32_t i = 0; i < frames; ++i) w.u8(0);
    w.bytes().resize(w.bytes().size() + 4 + size_t(frames) * kFrameBytes);
    return w.bytes();
}

}  // namespace

// Two pictures before the loop of three, as glass.spr has its -7 before the loop.
SILVER_TEST(long_times_sprite_loop) {
    SpriteAnim anim;
    anim.delay = 4;
    anim.indices = {-7, 9, 8, 1, 2, 3, -1, 5 + 3};
    constexpr size_t kFrames = 10;
    constexpr int64_t kStart = 2 * 4, kRound = 3 * 4;
    ui::SpriteAnimPlayer walked(anim, kFrames);
    bool same = true;
    for (int64_t t = 0; t < 40 * kRound; ++t) {
        same = same && sprite_anim_frame(anim, kFrames, t) == walked.frame();
        walked.advance_ticks(1);
    }
    check(same, "in one go the same pictures as tick by tick");
    for (int64_t t = 0; t < kRound; ++t) {
        const int64_t late = kStart + kNever / kRound * kRound + t;
        same = same && sprite_anim_frame(anim, kFrames, late) == sprite_anim_frame(anim, kFrames, kStart + t);
    }
    check(same, "after a very long time the picture the loop has there");
    anim.indices = {4, 5, -4};
    check(sprite_anim_frame(anim, kFrames, kNever) == 5, "a program that halts keeps its last picture");
}

SILVER_TEST(long_times_room_film) {
    constexpr int64_t kPictures = 5;
    for (const bool ring : {false, true}) {
        const Bytes file = film(uint32_t(kPictures), ring);
        const std::string kind = ring ? "with a ring frame" : "without a ring frame";
        re::SmackerDecoder walked({file.data(), file.size()});
        bool same = true;
        for (int64_t wanted = 1; wanted < 8 * kPictures; ++wanted) {
            re::SmackerDecoder film({file.data(), file.size()});
            same = same && walked.next_frame(true) && play_to(film, 0, wanted, true) == wanted &&
                   film.current_frame() == walked.current_frame();
        }
        check(same, "a looping film " + kind + " in one go as picture by picture");
        re::SmackerDecoder late({file.data(), file.size()}), once({file.data(), file.size()});
        const int64_t wanted = kNever / kPictures * kPictures + 3;
        check(play_to(late, 0, wanted, true) == wanted && late.current_frame() == 2, "after a very long time " + kind);
        check(play_to(once, 0, kNever, false) == kPictures && once.current_frame() == kPictures - 1,
              "a film without a loop ends " + kind);
    }
}

SILVER_TEST(long_times_angles) {
    check(wrap180(190.0f) == -170.0f && wrap180(-190.0f) == 170.0f && wrap180(540.0f) == 180.0f, "angles of the game");
    for (const float turn : {1e9f, -1e9f, 1e30f, std::numeric_limits<float>::max()})
        check(std::fabs(wrap180(turn)) <= 180.0f, "a huge angle comes back into the circle");
}

SILVER_TEST(long_times_are_refused) {
    const auto read = [](int64_t ticks) {
        StateWriter w;
        w.i64(ticks);
        return StateReader({w.bytes().data(), w.bytes().size()}).ticks();
    };
    const int64_t longest_wait = int64_t(1) << 32;  // a tick and the delay a script gave, 31 bits each
    check(read(-1) == -1 && read(longest_wait) == longest_wait, "times of a game");
    for (const int64_t t : {kNever, -kNever, std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::max()})
        check(refused([&] { read(t); }), "no time of a game: " + std::to_string(t));
}

SILVER_TEST_DATA(long_times_in_states) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("gno/boilarea", 0);
    SpriteLook look;
    look.sheet = "twinkle", look.anim = 0;
    s.magic().add_sprite(look, s.primary_actor()->position, 0, true, "test");
    for (int i = 0; i < 5; ++i) s.tick();
    const Bytes save = save_session(s), mirror = mirror_session(s);
    GameSession shown(data);
    const auto load = [&](const Bytes& b) { load_session(shown, {b.data(), b.size()}); };
    const auto show = [&](const Bytes& b) { show_mirror(shown, {b.data(), b.size()}, 1); };
    const size_t behind_size = 4;
    for (const int64_t t : {int64_t(-1), kNever, std::numeric_limits<int64_t>::max()}) {
        check(refused([&] { load(with_tick(save, t)); }), "savegame with tick " + std::to_string(t));
        check(refused([&] { show(with_tick(mirror, t, behind_size)); }), "host with tick " + std::to_string(t));
    }
    // A year of play is allowed, and the sprite is drawn from its age.
    constexpr int64_t kYear = int64_t(365) * 24 * 3600 * 30;
    load(with_tick(save, kYear));
    check(shown.ticks() == kYear && shown.magic().effects().size() == s.magic().effects().size(), "a year of play");
    const Effect& e = shown.magic().effects().back();
    check(shown.magic().look_frame(e.look, shown.ticks() - e.start) >= 0, "with a picture");
}
