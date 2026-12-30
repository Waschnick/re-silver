// Abspann-Bildschirm: Programm aus der silver.exe (nur Anzahlen, keine Texte), Ablauf und Bildpunkte kopflos.
// Filter: silver_test.exe <spiel> credits
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "assets/credits_script.h"
#include "assets/game_data.h"
#include "assets/image.h"
#include "check.h"
#include "core/file.h"
#include "edition.h"
#include "gfx/surface.h"
#include "mac_program.h"
#include "ui/credits.h"

using namespace silver;
using silver::test::check;

namespace {

std::vector<uint32_t> drawn(const ui::Credits& c) {
    Surface s(640, 480);
    c.draw(s);
    return std::vector<uint32_t>(s.pixels(), s.pixels() + 640 * 480);
}

}  // namespace

// The program of the GOG release for the Mac, made up (tests/mac_program.h).
SILVER_TEST(credits_mac_program) {
    const std::vector<uint8_t> program = silver::test::small_mac_program();
    const CreditsScript script = parse_exe_credits({program.data(), program.size()});
    check(script.pictures.size() == 2 && script.pictures[0].file == "jug" && script.pictures[0].y == 171 &&
              script.pictures[1].file == "fug" && script.pictures[1].x == 200,
          "both pictures with their place");
    using Kind = CreditsOp::Kind;
    std::vector<Kind> kinds;
    kinds.reserve(script.ops.size());
    for (const CreditsOp& op : script.ops) kinds.push_back(op.kind);
    check(kinds == std::vector<Kind>({Kind::Centre, Kind::NewLine, Kind::Picture, Kind::Text, Kind::NewLine,
                                      Kind::Picture, Kind::End}) &&
              script.ops[3].text == "Hello",
          "the commands and the text");
}

// Where it is: beside the data folder of Silver.app.
SILVER_TEST(credits_program_place) {
    const std::string top = path_join(exe_directory(), "test_credits_program");
    const std::string root = path_join(top, "Resources"), mac = path_join(top, "MacOS/Silver");
    const std::string exe = path_join(root, "silver.exe");
    for (const char* dir : {"", "Resources", "MacOS"}) make_directory(path_join(top, dir));
    const GameData data(root);
    check(ui::original_program(data) == exe, "neither: silver.exe is named as missing");
    write_file(mac, {1, 2, 3});
    check(read_file(ui::original_program(data)).size() == 3, "that of the Mac");
    write_file(exe, {1, 2});
    check(read_file(ui::original_program(data)).size() == 2, "silver.exe goes first");
    for (const std::string& file : {mac, exe}) remove_file(file);
    for (const char* dir : {"MacOS", "Resources", ""}) remove_directory(path_join(top, dir));
}

SILVER_TEST_DATA(credits_screen) {
    GameData data(game_dir);
    if (silver::test::edition_of(game_dir).mac && !file_exists(ui::original_program(data))) {
        // Only the data folder of Silver.app: its program with the texts is not here.
        ui::Credits pictures(data);
        std::vector<int> shown;
        while (!pictures.done() && pictures.ticks() < 20000) {
            pictures.tick();
            if (pictures.picture() >= 0 && (shown.empty() || shown.back() != pictures.picture()))
                shown.push_back(pictures.picture());
        }
        check(!pictures.has_text() && pictures.done() && shown == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7, 8}),
              "release for the Mac without its program: the nine pictures, no text");
        return;
    }
    // Programm aus der Exe der GOG-Fassung: neun Bilder in dieser Folge, 88 Textzeilen, 172 Zeilen.
    // The program of the GOG release for the Mac has one blank line less before the first picture.
    const int lines = file_exists(data.root_path("silver.exe")) ? 172 : 171;
    const std::vector<uint8_t> exe = read_file(ui::original_program(data));
    const CreditsScript script = parse_exe_credits({exe.data(), exe.size()});
    const CreditsScript fallback = pictures_only_credits();
    bool same = script.pictures.size() == 9 && fallback.pictures.size() == 9;
    for (size_t i = 0; same && i < 9; ++i)
        same = script.pictures[i].file == fallback.pictures[i].file && script.pictures[i].x == fallback.pictures[i].x &&
               script.pictures[i].y == fallback.pictures[i].y;
    check(same, "Bildtabelle der Exe: neun Einträge wie im Ersatz");
    int texts = 0, newlines = 0;
    std::vector<int> marks;
    for (const CreditsOp& op : script.ops) {
        texts += op.kind == CreditsOp::Kind::Text;
        newlines += op.kind == CreditsOp::Kind::NewLine;
        if (op.kind == CreditsOp::Kind::Picture) marks.push_back(op.arg);
    }
    check(texts == 88 && newlines == lines, "Programm: 88 Textzeilen, " + std::to_string(lines) + " Zeilen");
    check(marks == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7, 8, -1}), "Bildmarken 0 bis 8, dann alles ausblenden");

    ui::Credits credits(data);
    check(credits.has_text() && credits.line_height() == 33, "Texte aus der Exe, Zeilenabstand 33");
    std::vector<uint32_t> px = drawn(credits);
    check(std::count(px.begin(), px.end(), 0u) == 640 * 480, "Anfang: schwarz");

    // Die erste Marke (17. Zeile) erscheint nach 32 Bildern, dann 128 Bilder Ausblenden und 128 Einblenden. In line 16
    // (Mac) it is on the screen from the start.
    const int appears = lines == 172 ? 32 : 0;
    while ((credits.picture() != 0 || credits.fading()) && credits.ticks() < 400) credits.tick();
    check(credits.picture() == 0 && !credits.fading() && credits.ticks() >= appears + 256 &&
              credits.ticks() <= appears + 264,
          "erstes Bild eingeblendet nach " + std::to_string(credits.ticks()) + " Bildern");
    const std::vector<uint8_t> file = read_file(data.path("levels/credit/david"));
    const RawImage david = parse_raw({file.data(), file.size()});
    px = drawn(credits);
    // Alle Punkte sind das Bild in seiner Palette, außer dort, wo Schrift liegt.
    int equal = 0, text = 0;
    for (int i = 0; i < 640 * 480; ++i) {
        if (px[size_t(i)] == david.palette.color(david.image.pixels[size_t(i)])) {
            ++equal;
            continue;
        }
        bool font_colour = false;  // Schriftfarben sind die ersten 32 Plätze
        for (int c = 0; c < 32 && !font_colour; ++c) font_colour = px[size_t(i)] == david.palette.color(uint8_t(c));
        text += font_colour;
    }
    check(equal > 640 * 480 * 9 / 10, "Bild und Palette: " + std::to_string(equal) + " Punkte gleich");
    check(text > 500 && equal + text == 640 * 480, "Rest ist Schrift in den Schriftfarben: " + std::to_string(text));

    // Ende, wenn die letzte Zeile oben hinaus ist: 33 Pixel je Zeile zu je zwei Bildern.
    const int end = lines * 33 * 2;
    // Jede Marke kommt einmal und in Reihenfolge, am Ende ist alles schwarz.
    std::vector<int> order{credits.picture()};
    std::vector<uint32_t> last;
    while (!credits.done() && credits.ticks() < 20000) {
        credits.tick();
        if (credits.picture() != order.back()) order.push_back(credits.picture());
        if (credits.ticks() == end - 52) last = drawn(credits);
    }
    check(order == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7, 8}), "neun Bilder nacheinander");
    check(credits.done() && credits.ticks() == end, "Ende nach " + std::to_string(credits.ticks()) + " Bildern");
    check(!last.empty() && std::count(last.begin(), last.end(), 0u) == 640 * 480, "vor dem Ende alles ausgeblendet");

    // Ohne lesbare Exe: nur Bilder, derselbe Ablauf.
    bool refused = false;
    try {
        const uint8_t junk[64] = {'M', 'Z'};
        parse_exe_credits({junk, sizeof junk});
    } catch (const std::exception&) {
        refused = true;
    }
    check(refused, "fremde Datei wird abgelehnt");
    int fallback_texts = 0;
    for (const CreditsOp& op : fallback.ops) fallback_texts += op.kind == CreditsOp::Kind::Text;
    check(fallback_texts == 0 && fallback.ops.back().kind == CreditsOp::Kind::End, "Ersatz ohne Text, mit Ende");
}
