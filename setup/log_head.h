#pragma once
// The first lines of silver.log, so that a player's report names version, system and release (docs/launcher.md).
// Tests: tests/test_reports.cpp.
#include <string>
#include <vector>

namespace silver::setup {

// "re-silver <version>"
std::string version_line();

struct Edition {
    bool found = false;  // the files that every release has are there
    std::string text;    // the name of the release, its hashes if it is unknown, or what is missing
};
Edition edition_of(const std::string& game_dir);  // UTF-8

// "re-silver <version>", "System: ...", "Edition: ..." for the game folder game_dir (UTF-8).
std::vector<std::string> log_head(const std::string& game_dir);

}  // namespace silver::setup
