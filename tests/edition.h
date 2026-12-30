#pragma once
// Which release the tests run on. The numbers in the tests are those of the German GOG release for Windows, and every
// other release is held against them too. Only where the data of the GOG release for the Mac (English) really differ, a
// test names both values.
#include <string>

#include "assets/game_data.h"
#include "game_check.h"
#include "ui/own_text.h"
#include "widen.h"

namespace silver::test {

struct Edition {
    bool mac = false;     // GOG release for the Mac: .ogg, .smg and .ogv in place of .wav, .smk and .avi
    bool german = false;  // language of the texts

    std::string by_language(const char* in_german, const char* in_english) const {
        return german ? in_german : in_english;
    }
};

inline Edition edition_of(const std::string& game_dir) {
    Edition e;
    e.mac = setup::check_game_dir(widen(game_dir)).version == L"GOG 1.23 English for the Mac";
    e.german = ui::game_language(GameData(game_dir)) == ui::Lang::German;
    return e;
}

}  // namespace silver::test
