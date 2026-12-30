// The check of the game folder that setup and launcher share (setup/game_check.h), on every system. The Windows-only
// parts of the setup are in test_setup.cpp.
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "core/file.h"
#include "game_check.h"
#include "widen.h"

using namespace silver::setup;
using silver::path_join;
using silver::test::check;
using silver::test::widen;

namespace {

void write(const std::string& path, const std::string& text) {
    silver::write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::string hash_of(const std::string& content) {
    const std::string path = path_join(silver::exe_directory(), "test_sha256.bin");
    write(path, content);
    const std::string hash = sha256_file(widen(path));
    silver::remove_file(path);
    return hash;
}

}  // namespace

// Values of FIPS 180-2: a short text, one that needs a second block for its length, and one longer than a read.
SILVER_TEST(setup_sha256) {
    check(hash_of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of abc");
    check(hash_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256 of 56 letters");
    check(hash_of(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
          "SHA-256 of a million letters");
    check(sha256_file(widen(path_join(silver::exe_directory(), "test_sha256.none"))).empty(), "no file: no hash");
}

// A copy of the game may spell its files in any case, and Linux tells them apart.
SILVER_TEST(setup_check_missing_and_any_case) {
    const std::string dir = path_join(silver::exe_directory(), "test_game_check");
    const std::vector<std::string> folders = {"", "Silver", "Silver/Levels", "Silver/Levels/Global",
                                              "Silver/Levels/Global/Global"};
    const std::vector<std::string> files = {"Fixed.pal", "Silver/Levels/Menu.raw",
                                            "Silver/Levels/Global/Global/Global.eng"};
    for (const std::string& folder : folders) silver::make_directory(path_join(dir, folder));
    GameCheck c = check_game_dir(widen(dir));
    check(c.state == GameState::Missing && c.missing == L"fixed.pal", "folder without game data: no fixed.pal");

    for (const std::string& file : files) write(path_join(dir, file), "x");
    c = check_game_dir(widen(dir));
    check(c.state == GameState::Unknown && c.version.empty(), "other files: found, version not known");

    for (const std::string& file : files) silver::remove_file(path_join(dir, file));
    for (size_t i = folders.size(); i > 0; --i) silver::remove_directory(path_join(dir, folders[i - 1]));
}

// The release for the Mac has no silver.exe and no WAV. Only with the texts of the English release at hand.
SILVER_TEST_DATA(setup_mac_release) {
    const std::string text = "silver/levels/global/global/global.eng";
    const std::vector<uint8_t> english = silver::read_file(path_join(game_dir, text));
    const std::string dir = path_join(silver::exe_directory(), "test_mac_release");
    const std::vector<std::string> folders = {
        "", "silver", "silver/sound", "silver/levels", "silver/levels/global", "silver/levels/global/global"};
    const std::vector<std::string> files = {"fixed.pal", "silver/levels/menu.raw", text};
    const std::string wav = path_join(dir, "silver/sound/hoot.wav");
    for (const std::string& folder : folders) silver::make_directory(path_join(dir, folder));
    for (const std::string& file : files) silver::write_file(path_join(dir, file), english);

    GameCheck c = check_game_dir(widen(dir));
    const bool is_english = c.text_sha256 == "265fca763169871fc895d64c7700978d292d60d4327191774da50e33b68cdf6f";
    check((c.state == GameState::Known) == is_english, "no silver.exe, no WAV: known with the English texts only");
    check(c.version == (is_english ? L"GOG 1.23 English for the Mac" : L""), "its name");
    write(wav, "x");
    c = check_game_dir(widen(dir));
    check(c.state == GameState::Unknown && c.version.empty(), "a copy for Windows without its silver.exe is not it");

    silver::remove_file(wav);
    for (const std::string& file : files) silver::remove_file(path_join(dir, file));
    for (size_t i = folders.size(); i > 0; --i) silver::remove_directory(path_join(dir, folders[i - 1]));
}

// Every known version counts (German, English, Russian, English for the Mac), so that the suite runs against all data.
SILVER_TEST_DATA(setup_game_check) {
    const GameCheck c = check_game_dir(widen(game_dir));
    std::printf("   version: %ls\n", c.version.c_str());
    check(c.state == GameState::Known && c.version.rfind(L"GOG 1.23 ", 0) == 0,
          "game folder recognised as GOG 1.23 (silver.exe " + c.exe_sha256 + ", global.eng " + c.text_sha256 + ")");
}
