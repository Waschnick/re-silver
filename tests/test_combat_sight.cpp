// What a figure notices and whether it fights (engine/game/combat_sight.cpp): script functions 135, 136 and 208, and
// the room scripts that wait for them.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "check.h"
#include "game/combat.h"
#include "game/game_api_impl.h"
#include "game/game_session.h"
#include "game/magic.h"
#include "game/savegame.h"
#include "gamedata/game_database.h"

using namespace silver;
using namespace silver::game;
using silver::test::check;

namespace {

std::string fmt(const char* f, double a = 0, double b = 0) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), f, a, b);
    return buf;
}

void run(GameSession& s, int ticks) {
    for (int i = 0; i < ticks; ++i) s.tick();
}

int count(const GameSession& s, const std::string& id) {
    int n = 0;
    for (const auto& kv : s.actors()) n += kv.second.id == id ? 1 : 0;
    return n;
}

const Actor* by_number(const GameSession& s, int32_t handle_id) {
    for (const auto& kv : s.actors())
        if (kv.second.handle_id == handle_id) return &kv.second;
    return nullptr;
}

constexpr int32_t kGrunt = 156;

}  // namespace

// Near: all around. Farther: only in front, up to the sight of the figure, and not through a wall.
SILVER_TEST_DATA(sight_near_far_angle_wall) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("gno/boilarea", -1, 2);
    run(s, 5);
    GameApiImpl api(s);
    const int32_t david = s.primary_actor()->handle;
    const int32_t foe = s.combat()->spawn_enemy(kGrunt, 0, s.primary_actor()->position, 0);
    check(foe != 0, "enemy created");
    if (!foe) return;
    const auto stat = [&](uint32_t offset, int32_t v) {
        s.vars().set_object_field(foe, GameVars::kCharacterStats, offset, v);
    };
    const auto noticed = [&](float distance, float turn) {
        // Both stay where they are: the enemy is put back in every tick, its own behaviour would walk to David.
        const Vec3 at = s.primary_actor()->position;
        const float r = 30.0f * 3.14159265f / 180.0f;
        for (int i = 0; i < 12; ++i) {
            Actor& a = *s.actor_mut(foe);
            a.position = at + Vec3{std::sin(r) * distance, 0, std::cos(r) * distance};
            a.yaw = 30.0f + 180.0f + turn;  // turn 0: it looks at David
            a.path.clear();
            s.tick();
            s.actor_mut(david)->hp = s.primary_actor()->hp_max;
        }
        return api.fn_136(foe) != 0;
    };
    stat(60, 700), stat(64, 200), stat(144, 50);
    check(noticed(150, 180), "near: also behind its back");
    check(!noticed(400, 180), "farther away: not behind its back");
    check(!noticed(400, 60) && noticed(400, 40), "farther away: 50 degrees to each side");
    check(!noticed(750, 0), "out of sight");
    check(noticed(400, 0), "in front again");
    GameSession loaded(data);
    const std::vector<uint8_t> state = save_session(s);
    load_session(loaded, {state.data(), state.size()});
    check(GameApiImpl(loaded).fn_136(foe) == 1, "it still knows after loading");
    int32_t result = 0;
    const int32_t off[] = {foe};
    s.combat()->script_call(72, off, 1, result);  // freeze_enemy
    check(!noticed(150, 0), "frozen: it notices nobody");
    check(api.fn_136(0) == 0, "no such figure");

    // The wall between two rooms, from the walk mesh out into the solid part of the room.
    const Vec3 inside = s.primary_actor()->position + Vec3{0, 200, 0};
    const RoomGeometry& g = s.room().data.geometry;
    const Vec3 outside{g.min[0] - 100, inside.y, inside.z};
    check(s.first_face(inside, outside).hit && !s.first_face(inside, inside + Vec3{0, 1, 0}).hit,
          "a wall is in the way, thin air is not");
}

// The values of the original for a figure whose script says nothing, those of the script (also 0) and the angle from
// the enemy table.
SILVER_TEST_DATA(sight_values) {
    const GameData data(game_dir);
    const GameDatabase db = load_game_database(data);
    const CharacterInfo* imp = db.character("imp");
    const CharacterInfo* golem = db.character("golem");
    const CharacterInfo* mimic = db.character("mimic");
    check(imp && imp->stats.sight_far == 2000 && imp->stats.sight_near == 50, "imp: 2000 in front, 50 around");
    check(golem && golem->stats.sight_near == 0, "golem: its script sets 0");
    check(mimic && mimic->stats.sight_angle == 360, "mimic: all around");
    int all_around = 0, half = 0;
    for (const EnemyType& e : db.enemies) all_around += e.view_angle == 360, half += e.view_angle == 180;
    check(all_around > 30 && half > 0, fmt("enemy table: %.0f with 360 degrees, %.0f with 180", all_around, half));
}

// rain/adesew01: the third guard notices David, two more come in. winter/palace22: a shot is enough for the vikings.
SILVER_TEST_DATA(sight_guard_calls_others) {
    const GameData data(game_dir);
    {
        GameSession s(data);
        s.start_in("rain/adesew01", 0, 1);  // far below the guard
        const Actor* guard = by_number(s, 10551298);
        check(guard != nullptr, "adesew01: the guard is there");
        if (!guard) return;
        const std::string more = s.combat()->enemy_character(182);
        const int before = count(s, more);
        run(s, 60);
        check(count(s, more) == before, "adesew01: nobody comes while he sees nothing");
        s.actor_mut(s.primary_actor()->handle)->position = by_number(s, 10551298)->position + Vec3{100, 0, 0};
        run(s, 12);
        check(count(s, more) == before + 2,
              fmt("adesew01: %.0f more after he has noticed David", double(count(s, more) - before)));
        check(s.unhandled_counts().count(136) == 0, "136 is handled");
    }
    GameSession s(data);
    s.start_in("winter/palace22", -1, 1);
    const Actor* viking = by_number(s, 8454144);
    check(viking != nullptr, "palace22: the viking is there");
    if (!viking) return;
    GameApiImpl api(s);
    check(api.fn_208() == 0, "no shot under way");
    // He looks away and notices nobody by himself.
    s.vars().set_object_field(viking->handle, GameVars::kCharacterStats, 60, 0);
    s.vars().set_object_field(viking->handle, GameVars::kCharacterStats, 64, 0);
    run(s, 40);
    check(!by_number(s, 8454144)->running, "palace22: he stays");
    s.magic().cast_scripted(s.primary_actor()->handle, by_number(s, 8454144)->handle, 0, 0);
    int most = 0;
    for (int i = 0; i < 90 && !by_number(s, 8454144)->running; ++i) {
        s.tick();
        most = std::max(most, int(api.fn_208()));
        if (!by_number(s, 8454144)) break;
    }
    const Actor* after = by_number(s, 8454144);
    check(most > 0, fmt("%.0f spell under way", most));
    check(!after || after->running, "palace22: now he runs for help");
}

// 135: char_attack puts a figure into a fight at once, 214 or the death of the target takes it out. winter/pass2 lets
// three leopards kill a wamper and gives the player the lead again when 135 says that they are done.
SILVER_TEST_DATA(sight_fight_finished) {
    const GameData data(game_dir);
    {
        GameSession s(data);
        s.start_in("gno/boilarea", -1, 2);
        run(s, 5);
        GameApiImpl api(s);
        const Vec3 at = s.primary_actor()->position;
        const int32_t a = s.combat()->spawn_enemy(kGrunt, 0, at + Vec3{300, 0, 0}, 0);
        const int32_t b = s.combat()->spawn_enemy(kGrunt, 1, at + Vec3{0, 0, 300}, 0);
        int32_t result = 0;
        for (const int32_t h : {a, b}) s.combat()->script_call(72, &h, 1, result);
        run(s, 5);
        check(api.fn_135(a) == 1 && api.fn_135(b) == 1, "nobody fights");
        api.char_attack(a, b);
        check(api.fn_135(a) == 0 && api.fn_135(b) == 1, "after char_attack: he fights, the other does not");
        s.combat()->script_call(214, &a, 1, result);
        check(api.fn_135(a) == 1, "214 ends it");
        api.char_attack(a, b);
        api.kill_char(b);
        check(api.fn_135(a) == 1, "the death of the target ends it");
        check(api.fn_135(0) == 1, "no such figure: not in a fight");
    }
    GameSession s(data);
    s.start_in("winter/pass2", -1, 1);
    run(s, 205);
    const Actor* wamper = nullptr;
    for (const auto& kv : s.actors())
        if (kv.second.id == "fwamper") wamper = &kv.second;
    check(wamper && s.input_system() == 2, "pass2: the scene with the leopards runs");
    if (!wamper) return;
    GameApiImpl(s).kill_char(wamper->handle);
    run(s, 20);
    check(s.input_system() == 1, "pass2: the wamper is dead, the player leads again");
}
