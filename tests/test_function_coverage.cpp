// Which of the 313 script functions does the engine handle, which do the scripts of the game call? What is called and
// not handled has to stand in tests/data/unhandled_functions.tsv with a reason. A call that nobody handles does not
// stop the game, it returns 0: guards stay asleep, doors keep their depth, and no other test notices.
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/game_data.h"
#include "assets/script.h"
#include "check.h"
#include "core/file.h"
#include "gamedata/script_refs.h"

using namespace silver;
using silver::test::check;

namespace {

constexpr uint32_t kFunctions = 313;

struct Entry {
    std::string kind, reason;
};

std::string source(const std::string& rel) {
    const std::vector<uint8_t> bytes = read_file(path_join(SILVER_SOURCE_DIR, rel));
    return std::string(bytes.begin(), bytes.end());
}

// Numbers that stand directly behind `before` in the text, as long as `after` follows.
void numbers(const std::string& text, const std::string& before, char after, std::set<uint32_t>& out) {
    for (size_t at = text.find(before); at != std::string::npos; at = text.find(before, at + 1)) {
        size_t i = at + before.size();
        uint32_t n = 0;
        const size_t first = i;
        while (i < text.size() && i - first < 4 && std::isdigit(static_cast<unsigned char>(text[i])))
            n = n * 10 + uint32_t(text[i++] - '0');
        if (i > first && i < text.size() && text[i] == after && n < kFunctions) out.insert(n);
    }
}

// Body of a function that starts in column 0, up to its closing brace.
std::string body(const std::string& text, const std::string& head) {
    const size_t from = text.find(head);
    return from == std::string::npos ? "" : text.substr(from, text.find("\n}", from) - from);
}

// Read from the source: calling all functions with made-up values would say little, most look at their figure first.
std::set<uint32_t> handled_functions() {
    std::set<uint32_t> out = {211, 213, 297, 298};  // chance and script timer, NullApi answers them for the game too
    for (const DirEntry& e : list_directory(path_join(SILVER_SOURCE_DIR, "engine/game"))) {
        if (e.name.size() < 5 || e.name.substr(e.name.size() - 4) != ".cpp") continue;
        const std::string text = source("engine/game/" + e.name);
        numbers(text, "handled(", ')', out);
        numbers(body(text, "bool CombatSystem::script_call("), "case ", ':', out);
        numbers(body(text, "bool ItemSystem::item_call("), "case ", ':', out);
        const std::string rest = body(text, "int32_t GameApiImpl::unhandled(");
        numbers(rest, "function == ", ' ', out);
        numbers(rest, "function == ", ')', out);
    }
    return out;
}

std::map<uint32_t, Entry> unhandled_list() {
    std::map<uint32_t, Entry> out;
    const std::string text = source("tests/data/unhandled_functions.tsv");
    int64_t last = -1;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
        const int64_t nr = std::strtol(line.c_str(), nullptr, 10);
        const bool whole = b != std::string::npos && line.size() > b + 8;
        if (!whole || nr <= last || nr >= int64_t(kFunctions)) {
            check(false, "number, kind and reason, in order: " + line);
            continue;
        }
        last = nr;
        out[uint32_t(nr)] = {line.substr(a + 1, b - a - 1), line.substr(b + 1)};
    }
    return out;
}

}  // namespace

// No game data needed: the list is well-formed and names nothing that the engine handles by now.
SILVER_TEST(function_coverage_list) {
    const std::set<uint32_t> handled = handled_functions();
    check(handled.size() > 170, std::to_string(handled.size()) + " functions handled");
    for (const uint32_t f : {47u, 67u, 166u, 230u, 263u})  // one from each place that is read
        check(handled.count(f) == 1, "found in the source: " + std::to_string(f));
    std::map<std::string, int> kinds;
    for (const auto& kv : unhandled_list()) {
        ++kinds[kv.second.kind];
        if (handled.count(kv.first))
            check(false, std::to_string(kv.first) + " is handled now, take it out of unhandled_functions.tsv");
    }
    for (const auto& kv : kinds)
        check(kv.first == "nothing" || kv.first == "missing" || kv.first == "open",
              kv.first + ": " + std::to_string(kv.second));
}

// Every function that a script of the game calls is handled or on the list.
SILVER_TEST_DATA(function_coverage_scripts) {
    const GameData data(game_dir);
    std::map<uint32_t, int> calls;
    std::map<uint32_t, std::string> first;
    int files = 0;
    for (const std::string& path : data.find("sct")) {
        const std::vector<uint8_t> bytes = read_file(path);
        const ScriptFile file = parse_script(ByteView{bytes.data(), bytes.size()});
        ++files;
        visit_script_calls(file, [&](const ScriptCallRef& c) {
            ++calls[c.function];
            first.emplace(c.function, path.substr(path.find_last_of("/\\") + 1));
        });
    }
    check(files > 400 && calls.size() > 270,
          std::to_string(files) + " scripts call " + std::to_string(calls.size()) + " functions");
    const std::set<uint32_t> handled = handled_functions();
    const std::map<uint32_t, Entry> list = unhandled_list();
    int all = 0, lost = 0;
    for (const auto& kv : calls) {
        all += kv.second;
        if (handled.count(kv.first)) continue;
        const auto it = list.find(kv.first);
        if (it == list.end())
            check(false, std::to_string(kv.first) + " is not handled (" + std::to_string(kv.second) + " calls, " +
                             first[kv.first] + "): build it or give a reason in unhandled_functions.tsv");
        else if (it->second.kind != "nothing")
            lost += kv.second;
    }
    for (const auto& kv : list)
        if (!calls.count(kv.first)) check(false, std::to_string(kv.first) + " is on the list, no script calls it");
    check(lost < all, std::to_string(lost) + " of " + std::to_string(all) + " calls do nothing yet");
}
