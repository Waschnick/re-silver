// Script functions that turn a figure: 23 towards another figure, 54 towards coordinates (docs/module-spiel.md).
#include <cmath>
#include <string>

#include "assets/game_data.h"
#include "check.h"
#include "core/angles.h"
#include "game/game_api_impl.h"
#include "game/game_session.h"

using namespace silver;
using namespace silver::game;
using silver::test::check;

namespace {

// Degrees between the way a figure faces and the way to `target`.
float off_by(const Actor& a, const Vec3& target) {
    return std::fabs(wrap180(yaw_to(a.position, target, a.yaw + 180.0f) - a.yaw));
}

}  // namespace

SILVER_TEST_DATA(script_turning_calls) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("rain/ray_sec", -1, 1);
    const int32_t from = s.primary_actor()->handle;
    int32_t to = 0;
    for (const auto& kv : s.actors())
        if (kv.first != from) to = kv.first;
    check(to != 0, "somebody else is in the room");
    if (!to) return;
    const float other = s.actor(to)->yaw;
    GameApiImpl api(s);

    api.fn_23(from, to);
    check(off_by(*s.actor(from), s.actor(to)->position) < 0.1f, "23 turns the first figure to the second");
    check(s.actor(to)->yaw == other, "and leaves the second as it is");

    const Vec3 point = s.actor(from)->position + Vec3{500, 1200, -20};
    api.fn_54(from, int32_t(point.x), int32_t(point.y), int32_t(point.z));
    check(off_by(*s.actor(from), point) < 0.5f, "54 turns to coordinates, whatever their height");

    const float before = s.actor(from)->yaw;
    api.fn_23(from, 0);
    api.fn_23(0, to);
    api.fn_54(0, 1, 2, 3);
    check(s.actor(from)->yaw == before, "a figure that does not exist changes nothing");
}

// rain/ray_sec places three foes and turns each of them to the hero (23).
SILVER_TEST_DATA(script_turning_ray_sec) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("rain/ray_sec", -1, 1);
    int foes = 0;
    for (const auto& kv : s.actors()) {
        if (!kv.second.enemy) continue;
        ++foes;
        const float off = off_by(kv.second, s.primary_actor()->position);
        check(off < 1.0f, kv.second.id + " faces the hero, off by " + std::to_string(off));
    }
    check(foes == 3, "three foes: " + std::to_string(foes));
}

// monarea/gallery1 turns the hero to a spot in the sixth tick (54).
SILVER_TEST_DATA(script_turning_gallery) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("monarea/gallery1", -1, 1);
    const Vec3 spot{-3863, -1078, 542};
    const float before = off_by(*s.primary_actor(), spot);
    for (int i = 0; i < 12; ++i) s.tick();
    const float after = off_by(*s.primary_actor(), spot);
    check(before > 5.0f && after < 1.0f,
          "the hero turns, off by " + std::to_string(before) + " before, " + std::to_string(after) + " after");
}
