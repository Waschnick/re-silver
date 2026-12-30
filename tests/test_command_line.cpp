// The options another launcher relies on (app/start_options.h): -version, -check, -log, -mods, the exit codes, and that
// nothing is written beside the program when all paths are given. Starts the built game beside the test program, always
// unattended. Not on Windows, where no test starts it (test_quiet).
#ifndef _WIN32
#include <sys/stat.h>

#include <array>
#include <climits>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "check.h"
#include "core/file.h"
#include "game/savegame.h"
#include "game/settings.h"
#include "re/launcher/system.h"

using silver::path_join;
using silver::test::check;

namespace {

using Words = std::vector<std::string>;

constexpr int kOk = 0, kBadOption = 2, kNoGame = 3;

re::launcher::RunResult run_game(const Words& args, const std::string& folder = silver::exe_directory()) {
    re::launcher::Run start;
    start.exe = path_join(folder, "silver");
    start.args = args;
    start.capture = true;
    start.timeout_ms = 300000;  // a loaded machine
    re::launcher::RunResult result = re::launcher::run(start);
    check(result.started && !result.timed_out, "the program starts and ends: " + result.error);
    return result;
}

std::string text_of(const std::string& path) {
    std::string out;
    re::launcher::read_file(path, &out);
    return out;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

// The game runs in its own process, but a relative folder means the same to both.
std::string absolute(const std::string& path) {
    std::array<char, PATH_MAX> full = {};
    return realpath(path.c_str(), full.data()) ? full.data() : path;
}

void remove_tree(const std::string& dir) {
    for (const silver::DirEntry& e : silver::list_directory(dir))
        e.is_directory ? remove_tree(path_join(dir, e.name)) : void(silver::remove_file(path_join(dir, e.name)));
    silver::remove_directory(dir);
}

// An empty folder beside the test program.
struct Folder {
    std::string dir;
    explicit Folder(const char* name) : dir(path_join(silver::exe_directory(), name)) {
        remove_tree(dir);
        silver::make_directory(dir);
    }
    Folder(const Folder&) = delete;
    Folder(Folder&&) = delete;
    Folder& operator=(const Folder&) = delete;
    Folder& operator=(Folder&&) = delete;
    ~Folder() { remove_tree(dir); }
    std::string path(const std::string& name) const { return path_join(dir, name); }
};

// Name, size and time of what lies beside the program, without the files of the tests.
std::map<std::string, std::string> beside_program() {
    std::map<std::string, std::string> out;
    for (const silver::DirEntry& e : silver::list_directory(silver::exe_directory())) {
        struct stat st = {};
        if (e.name.rfind("test", 0) == 0) continue;
        if (stat(path_join(silver::exe_directory(), e.name).c_str(), &st) != 0) continue;
#ifdef __APPLE__
        const timespec time = st.st_mtimespec;
#else
        const timespec time = st.st_mtim;
#endif
        out[e.name] =
            std::to_string(st.st_size) + " " + std::to_string(time.tv_sec) + "." + std::to_string(time.tv_nsec);
    }
    return out;
}

bool one_line(const std::string& text) {
    return text.size() > 1 && text.find('\n') == text.size() - 1;
}

}  // namespace

SILVER_TEST(command_line_version) {
    const auto before = beside_program();
    const re::launcher::RunResult r = run_game({"-version"});
    check(r.exit_code == kOk && one_line(r.output) && r.output.rfind("re-silver ", 0) == 0,
          "one line with name and version: " + r.output);
    check(beside_program() == before, "-version writes nothing");
}

SILVER_TEST(command_line_check_no_game) {
    const Folder empty("test_command_line_empty");
    const auto before = beside_program();
    const re::launcher::RunResult r = run_game({"-check", "-data", empty.dir});
    check(r.exit_code == kNoGame && r.output == "no game data (missing fixed.pal)\n",
          "exit code 3 and what is missing: " + std::to_string(r.exit_code) + " " + r.output);
    // The three files every release has, but nothing else: a copy that was not unpacked to the end.
    for (const char* file : {"fixed.pal", "silver/levels/menu.raw", "silver/levels/global/global/global.eng"}) {
        silver::make_parent_directories(empty.path(file));
        silver::write_file(empty.path(file), {1});
    }
    const re::launcher::RunResult part = run_game({"-check", "-data", empty.dir});
    check(part.exit_code == kNoGame && one_line(part.output) && part.output.rfind("incomplete: ", 0) == 0,
          "exit code 3 for a copy with holes: " + std::to_string(part.exit_code) + " " + part.output);
    check(beside_program() == before, "-check writes nothing");
}

// Without -data: the folder the player chose in the launcher once, unless the game lies beside the program.
SILVER_TEST(command_line_folder_of_the_launcher) {
    const Folder t("test_command_line_stored");
    const std::string program = t.path("app"), game = t.path("game"), exe = path_join(program, "silver");
    silver::make_directory(program);
    silver::make_directory(game);
    silver::write_file(exe, silver::read_file(path_join(silver::exe_directory(), "silver")));
    check(chmod(exe.c_str(), 0755) == 0, "a copy of the program");
    const std::string ini = "[launcher]\r\ngame=" + game + "\r\n";
    silver::write_file(path_join(program, "launcher.ini"), {ini.begin(), ini.end()});
    std::string line = run_game({"-check"}, program).output;
    check(line == "no game data (missing fixed.pal)\n", "a stored folder without the game does not count: " + line);
    silver::write_file(path_join(game, "fixed.pal"), {1});
    line = run_game({"-check"}, program).output;
    check(line == "no game data (missing silver\\levels\\menu.raw)\n", "the stored folder is taken: " + line);
}

SILVER_TEST(command_line_exit_codes) {
    const Folder t("test_command_line_codes");
    const std::string log = t.path("a/b/silver.log");
    check(run_game({"-background", "-log", log, "-no-such-option"}).exit_code == kBadOption, "2 for a wrong option");
    check(contains(text_of(log), "-no-such-option"), "and the log names it: " + text_of(log));
    check(run_game({"-background", "-log", log, "-shell", "-saves"}).exit_code == kBadOption, "2 for a missing value");
    check(run_game({"-background", "-log", log, "-shell", "-data", t.path("none")}).exit_code == kNoGame,
          "3 without a game in the folder");
    check(contains(text_of(log), "no game data (missing fixed.pal)"), "and the log says so: " + text_of(log));
    for (const char* view : {"-menu", "-gamedata", "-room"})
        check(run_game({"-background", "-log", log, view, "x", "-no-such-option"}).exit_code == kBadOption,
              std::string(view) + ": 2 for a wrong option");
}

SILVER_TEST(command_line_makes_parent_folders) {
    const Folder t("test_command_line_folders");
    const std::string file = t.path("a/b/c/x.txt");
    silver::make_parent_directories(file);
    check(silver::directory_exists(t.path("a/b/c")), "all folders above the file");
    silver::make_parent_directories(file);
    silver::write_file(file, {1});
    check(silver::file_exists(file), "the file can be written");
    // The files of -saves and -ini.
    const std::string save = t.path("user/saves/save01.sav"), ini = t.path("settings/of/silver.ini");
    silver::game::write_save_file(save, silver::game::SaveGame());
    silver::game::save_settings(ini, silver::game::Settings());
    check(silver::file_exists(save) && silver::file_exists(ini), "savegame and silver.ini in folders that are new");
}

SILVER_TEST_DATA(command_line_check_game) {
    const auto before = beside_program();
    const re::launcher::RunResult r = run_game({"-check", "-data", absolute(game_dir)});
    check(r.exit_code == kOk && one_line(r.output), "exit code 0 and one line: " + r.output);
    check(beside_program() == before, "-check writes nothing");
}

// What a launcher does whose program folder is signed or read-only.
SILVER_TEST_DATA(command_line_writes_only_where_told) {
    const Folder t("test_command_line_user");
    silver::make_parent_directories(t.path("mods/here/mod.ini"));
    const std::string ini = "name=Lies elsewhere\n", order = "here\n";
    silver::write_file(t.path("mods/here/mod.ini"), {ini.begin(), ini.end()});
    silver::write_file(t.path("mods/load_order.txt"), {order.begin(), order.end()});
    const auto before = beside_program();
    const re::launcher::RunResult r =
        run_game({"-shell", "-data", absolute(game_dir), "-saves", t.path("user/saves"), "-ini",
                  t.path("user/silver.ini"), "-mods", t.path("mods"), "-log", t.path("user/logs/silver.log"),
                  "-skipintro", "-headless", "-quit-tick", "60"});
    check(r.exit_code == kOk, "a normal end: " + std::to_string(r.exit_code));
    const std::string log = text_of(t.path("user/logs/silver.log"));
    check(contains(log, "Edition: ") && contains(log, "Lies elsewhere"), "the log is there and names the mod: " + log);
    check(beside_program() == before, "nothing changes beside the program");
}
#endif  // _WIN32
