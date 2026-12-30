// Gegnergeneratoren (game/generators.*, docs/module-kampf.md, Karte 3293) ohne Fenster.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

#include "assets/game_data.h"
#include "check.h"
#include "game/game_session.h"
#include "game/generators.h"
#include "game/state_bytes.h"

using namespace silver;
using namespace silver::game;
using silver::test::check;

namespace {
std::string fmt(const char* f, double a = 0, double b = 0) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), f, a, b);
    return buf;
}
}  // namespace

// rain/adesew02: der Raum startet mit run_enemy_generator (zwei Wellen zu vier Skaven an den Türen A, B, A, Pause
// 50 bis 150 Takte, neue Welle bei weniger als 4 Gegnern). Die Gegner erscheinen über Zeit, nie mehr als acht auf
// einmal.
SILVER_TEST_DATA(generators_enemy_waves) {
    GameData data(game_dir);
    GameSession s(data);
    s.start_in("rain/adesew02", -1, 1);
    check(s.handled_counts().count(164) == 1, "run_enemy_generator (164) bedient");
    std::set<int32_t> seen;
    int peak = 0;
    for (int i = 0; i < 1800; ++i) {
        s.tick();
        int n = 0;
        for (const auto& kv : s.actors())
            if (kv.second.enemy && !kv.second.dead) {
                ++n;
                seen.insert(kv.second.handle);
            }
        peak = std::max(peak, n);
    }
    check(seen.size() >= 4, fmt("Gegner erscheinen über Zeit: %.0f verschiedene", double(seen.size())));
    check(peak <= 8, fmt("höchstens acht Gegner gleichzeitig (Spitze %.0f)", peak));
    check(s.generators().count() == 1, "ein Generator läuft");
}

// Spielstand mitten im Lauf: der Generator wird mit gespeichert (Version 8); nach dem Laden läuft der Raum gleich
// weiter.
SILVER_TEST_DATA(generators_savegame_roundtrip) {
    GameData data(game_dir);
    GameSession a(data);
    a.start_in("rain/adesew02", -1, 1);
    for (int i = 0; i < 300; ++i) a.tick();
    std::vector<uint8_t> blob;
    a.generators().write_state(blob);
    GameSession b(data);
    b.start_in("rain/adesew02", -1, 1);
    b.generators().read_state(ByteView(blob.data(), blob.size()), true);
    std::vector<uint8_t> again;
    b.generators().write_state(again);
    check(blob == again && !blob.empty(),
          fmt("Generatorzustand hin und zurück gleich (%.0f Byte)", double(blob.size())));
    bool threw = false;
    try {
        b.generators().read_state(ByteView(blob.data(), blob.size() / 2), false);
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "abgeschnittene Daten werfen");
}

// A state may hold any number. With a slot of -1 or without types the next tick would read outside of a list or divide
// by 0. A generator whose script had no types is finished from the start and stays readable.
SILVER_TEST_DATA(generators_broken_state) {
    const GameData data(game_dir);
    GameSession s(data);
    s.start_in("rain/adesew02", -1, 1);
    struct Numbers {
        int32_t state = 1, types = 1, per_wave = 4, slot = 0, cursor = 0, target_cursor = 0, condition_words = 1;
    };
    const auto refused = [&](const Numbers& n) {
        StateWriter w;
        for (const int32_t v : {2, 1, 0, 1, n.state}) w.i32(v);  // next number, one generator: enemies, number, state
        w.i64(0);
        for (const int32_t v : {1, 0, 0, 0, 0, 1, 1}) w.i32(v);  // places, no doors, no points, ring, order, waves
        w.i32(n.types);
        for (int32_t i = 0; i < n.types; ++i) w.i32(156);
        w.i32(n.per_wave);
        for (int i = 0; i < 3 + 4 + 4 + 3; ++i) w.i32(0);  // start and target, pauses, trigger, number of wanderers
        w.i32(1), w.i32(n.condition_words);
        for (int32_t i = 0; i < n.condition_words; ++i) w.i32(3);
        for (const int32_t v : {0, 0, n.slot, 0, n.cursor, n.target_cursor, 1, 0, 0, 0}) w.i32(v);
        try {
            s.generators().read_state({w.bytes().data(), w.bytes().size()}, false);
        } catch (const std::exception& e) {
            return std::string(e.what()).find("unplausibel") != std::string::npos;
        }
        return false;
    };
    const auto with = [](int32_t Numbers::* field, int32_t value) {
        Numbers n;
        n.*field = value;
        return n;
    };
    check(!refused({}), "a running generator");
    check(refused(with(&Numbers::types, 0)), "none without types");
    for (int32_t Numbers::* field : {&Numbers::per_wave, &Numbers::slot, &Numbers::cursor, &Numbers::target_cursor})
        check(refused(with(field, -1)) && refused(with(field, 0x7fffffff)) && !refused(with(field, 1000)),
              "counters of a game");
    check(refused(with(&Numbers::condition_words, 0)), "no empty condition");
    Numbers finished = with(&Numbers::types, 0);
    finished.state = 5;
    check(!refused(finished), "finished and without types");
}

// Version 23 adds the loot (rain/btmstair: three items). A state from before ends each generator at its members and
// still loads, without loot.
SILVER_TEST_DATA(generators_savegame_loot) {
    GameData data(game_dir);
    GameSession a(data);
    a.start_in("rain/btmstair", -1, 1);
    a.tick();
    a.tick();
    std::vector<uint8_t> blob, again, old;
    a.generators().write_state(blob);
    GameSession b(data);
    b.start_in("rain/btmstair", -1, 1);
    b.generators().read_state(ByteView(blob.data(), blob.size()), true);
    b.generators().write_state(again);
    check(a.generators().count() == 1 && blob == again, "loot survives the round trip");
    const size_t loot_bytes = 4 * (1 + 3 + 1);  // count, three items, mask
    old.assign(blob.begin(), blob.end() - std::ptrdiff_t(loot_bytes));
    b.generators().read_state(ByteView(old.data(), old.size()), true, false);
    again.clear();
    b.generators().write_state(again);
    check(again.size() == old.size() + 8 && std::equal(old.begin(), old.end(), again.begin()),
          "a state of version 22 loads without loot");
}

// haven/pathend: run_wandering_generator stellt eine Gruppe an Lagen auf, die erst angreift, wenn ein Held in die Nähe
// kommt (oder sofort ohne Bedingung); is_wandering_generator_finished (10) ist erst 1, wenn alle tot sind.
SILVER_TEST_DATA(generators_wandering) {
    GameData data(game_dir);
    GameSession s(data);
    s.start_in("haven/pathend", -1, 1);
    for (int i = 0; i < 120; ++i) s.tick();
    check(s.handled_counts().count(165) == 1, "run_wandering_generator (165) bedient");
    int enemies = 0;
    for (const auto& kv : s.actors())
        if (kv.second.enemy && !kv.second.dead) ++enemies;
    check(s.generators().count() >= 1 && enemies >= 1,
          fmt("Wanderer aufgestellt: %.0f Gegner, %.0f Generatoren", enemies, double(s.generators().count())));
    check(!s.generators().finished(Generators::kBase + 16), "nicht fertig, solange Gegner leben");
}
