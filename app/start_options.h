#pragma once
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace silver {

// The part of the command line that does not depend on what silver.exe starts, a fixed interface for launchers
// (docs/building.md, "For launchers"). app/main.cpp reads it before the game or a viewer reads its own options.
//   -version           one line with name and version, nothing else happens
//   -check -data <dir> one line that names the edition or what is missing, nothing else happens
//   -log <file>        this file instead of silver.log beside the program
enum ExitCode : int {
    kExitOk = 0,
    kExitFailed = 1,
    kExitBadOption = 2,
    kExitNoGame = 3,  // no game in the folder, or not all of it (the launcher of anvil has the same four)
};

// An option that does not exist or lacks its value.
struct BadOption : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct StartOptions {
    bool version = false;
    bool check = false;
    std::string log;
    std::string data;
};

// `args` is the command line without the program name.
StartOptions read_start_options(const std::vector<std::string>& args);

// -check or -version: the answer goes to another program, which would wait behind a message box.
bool only_answers(const std::vector<std::string>& args);

// For the parsers of the game and the viewers: whether app/main.cpp has already used `option`. Takes its value.
bool skip_start_option(const std::string& option, const std::function<std::string()>& next);

// Opens the log, with the folders it needs. Without -log it lies beside the program.
void open_start_log(const std::string& path);

// The work of -check: prints the line, returns the exit code.
int check_game(const std::string& game_dir);

}  // namespace silver
