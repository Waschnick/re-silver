#include "assets/game_data.h"

#include <algorithm>
#include <cctype>
#include <set>

#include "core/file.h"

namespace silver {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

void walk(const std::string& dir, const std::string& ext, std::vector<std::string>& out) {
    for (const DirEntry& e : list_directory(dir)) {
        const std::string full = path_join(dir, e.name);
        if (e.is_directory) {
            walk(full, ext, out);
        } else {
            size_t dot = e.name.find_last_of('.');
            if (dot != std::string::npos && lower(e.name.substr(dot + 1)) == ext) out.push_back(full);
        }
    }
}

// The GOG release for the Mac has every sound only as .ogg and every Smacker film only as .smg, the ones for Windows
// have both. The readers tell them apart by the content, so the name of the original is enough everywhere else.
const char* other_format(const std::string& extension) {
    return extension == "wav" ? "ogg" : extension == "smk" ? "smg" : nullptr;
}

std::string without_extension(const std::string& path) {
    return path.substr(0, path.find_last_of('.') + 1);
}

std::string or_other_format(std::string path) {
    const size_t dot = path.find_last_of('.');
    const char* other = dot == std::string::npos ? nullptr : other_format(lower(path.substr(dot + 1)));
    if (!other || file_exists(path)) return path;
    const std::string there = without_extension(path) + other;
    return file_exists(there) ? there : path;
}

}  // namespace

std::string overlay_key(const std::string& rel_to_root) {
    std::string key = lower(rel_to_root);
    for (char& c : key)
        if (c == '\\') c = '/';
    return key;
}

GameData::GameData(std::string root) : root_(std::move(root)) {}

std::string GameData::path(const std::string& rel) const {
    if (!overlay_.empty()) {
        const auto it = overlay_.find(overlay_key("silver/" + rel));
        if (it != overlay_.end()) return it->second;
    }
    return or_other_format(path_join(path_join(root_, "silver"), rel));
}

std::string GameData::root_path(const std::string& rel) const {
    if (!overlay_.empty()) {
        const auto it = overlay_.find(overlay_key(rel));
        if (it != overlay_.end()) return it->second;
    }
    return path_join(root_, rel);
}

std::string GameData::room_pak(const std::string& room) const {
    size_t slash = room.find_last_of("/\\");
    std::string name = slash == std::string::npos ? room : room.substr(slash + 1);
    std::string main = path("levels/" + room + "/" + name + ".pak");
    if (file_exists(main)) return main;
    // Ordner ohne <raum>.pak (rain/scaledn1 hat nur rep1.pak): erstes PAK des Ordners nach Namen.
    const std::vector<std::string> all = room_paks(room);
    return all.empty() ? main : all.front();
}

std::string GameData::variant_pak_path(const std::string& room, int variant) const {
    return path("levels/" + room + "/rep" + std::to_string(variant) + ".pak");
}

bool GameData::has_variant(const std::string& room, int variant) const {
    return variant > 0 && file_exists(variant_pak_path(room, variant));
}

std::string GameData::room_variant_pak(const std::string& room, int variant) const {
    return has_variant(room, variant) ? variant_pak_path(room, variant) : room_pak(room);
}

std::vector<std::string> GameData::room_paks(const std::string& room) const {
    std::vector<std::string> out;
    const std::string dir = path("levels/" + room);
    for (const DirEntry& e : list_directory(dir)) {
        const size_t dot = e.name.find_last_of('.');
        // path() statt path_join(dir, ...): eine Mod-Datei gleichen Namens ersetzt das Archiv.
        if (!e.is_directory && dot != std::string::npos && lower(e.name.substr(dot + 1)) == "pak")
            out.push_back(path("levels/" + room + "/" + e.name));
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string GameData::fixed_palette() const {
    return root_path("fixed.pal");
}

std::vector<std::string> GameData::find(const std::string& extension) const {
    std::vector<std::string> out;
    walk(path_join(root_, "silver"), lower(extension), out);
    if (const char* other = other_format(lower(extension))) {
        std::set<std::string> have;
        for (const std::string& p : out) have.insert(lower(without_extension(p)));
        std::vector<std::string> more;
        walk(path_join(root_, "silver"), other, more);
        for (std::string& p : more)
            if (!have.count(lower(without_extension(p)))) out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<std::string> list_rooms(const GameData& data) {
    std::vector<std::string> rooms;
    const std::string base = lower(data.path("levels/"));
    for (const std::string& p : data.find("pak")) {
        std::string rel = lower(p).substr(base.size());
        for (char& c : rel)
            if (c == '\\') c = '/';
        // gebiet/raum/raum.pak → gebiet/raum; mehrere PAK je Ordner (rep1.pak, rep2.pak) ergeben einen Raum.
        size_t last = rel.find_last_of('/');
        if (last != std::string::npos) rooms.push_back(rel.substr(0, last));
    }
    std::sort(rooms.begin(), rooms.end());
    rooms.erase(std::unique(rooms.begin(), rooms.end()), rooms.end());
    return rooms;
}

}  // namespace silver
