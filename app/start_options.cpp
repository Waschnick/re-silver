#include "start_options.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "assets/game_data.h"
#include "core/file.h"
#include "core/log.h"
#include "game_shell.h"
#include "gamedata/game_database.h"
#include "log_head.h"
#include "ui/ui_assets.h"

namespace silver {

StartOptions read_start_options(const std::vector<std::string>& args) {
    StartOptions o;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-version")
            o.version = true;
        else if (a == "-check")
            o.check = true;
        else if (a == "-log" || a == "-data") {
            if (i + 1 >= args.size()) throw BadOption("Wert fehlt nach " + a);
            (a == "-log" ? o.log : o.data) = args[++i];
        }
    }
    return o;
}

bool only_answers(const std::vector<std::string>& args) {
    return std::any_of(args.begin(), args.end(), [](const std::string& a) { return a == "-check" || a == "-version"; });
}

bool skip_start_option(const std::string& option, const std::function<std::string()>& next) {
    if (option == "-log") {
        next();
        return true;
    }
    return option == "-background";  // SILVER_BACKGROUND, set by app/main.cpp
}

void open_start_log(const std::string& path) {
    const std::string file = path.empty() ? path_join(exe_directory(), "silver.log") : path;
    make_parent_directories(file);
    log_open(file);
    if (!file_exists(file)) log_line("The log cannot be written: %s", file.c_str());
}

int check_game(const std::string& game_dir) {
    const setup::Edition edition = setup::edition_of(game_dir);
    std::string line = edition.text;
    bool playable = edition.found;
    if (playable) {
        // What every start reads: a copy that was unpacked only in part fails here, with the name of the file.
        try {
            const GameData data(game_dir);
            const ui::UiAssets assets(data);
            assets.sprites("mouse");
            load_game_database(data);
            if (list_rooms(data).empty()) throw std::runtime_error("silver/levels has no rooms");
        } catch (const std::exception& e) {
            line = std::string("incomplete: ") + e.what();
            playable = false;
        }
    }
    std::printf("%s\n", line.c_str());
    return playable ? kExitOk : kExitNoGame;
}

}  // namespace silver
