#pragma once
// A made-up program with the tables of the credits (assets/credits_script.h), built like that of the GOG release for
// the Mac: Mach-O for 32 bit Intel. Two pictures, one line of text.
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace silver::test {

inline std::vector<uint8_t> small_mac_program() {
    constexpr uint32_t kAddress = 0x300000;            // where __data is loaded
    constexpr uint32_t kData = 28 + 24 + 56 + 2 * 68;  // where it is in the file: behind the head and its commands
    constexpr uint32_t kTexts = 0x138 + 12 * 4, kSize = kTexts + 16;
    std::vector<uint8_t> out;
    const auto words = [&](std::initializer_list<uint32_t> values) {
        for (const uint32_t v : values)
            for (int shift = 0; shift < 32; shift += 8) out.push_back(uint8_t(v >> shift));
    };
    const auto text = [&](const std::string& s, size_t size) {
        out.insert(out.end(), s.begin(), s.end());
        out.insert(out.end(), size - s.size(), 0);
    };
    words({0xfeedface, 7, 3, 2, 2, 24 + 56 + 2 * 68, 0});  // two commands
    words({0x1b, 24, 1, 2, 3, 4});                         // LC_UUID, to be skipped
    words({1, 56 + 2 * 68});                               // LC_SEGMENT
    text("__DATA", 16);
    words({kAddress, 0x2000, kData, kSize, 7, 3, 2, 0});
    text("__bss", 16);
    text("__DATA", 16);
    words({0x1000, 0x7000000, 0, 0, 0, 0, 1, 0, 0});  // only in memory, no place in the file
    text("__data", 16);
    text("__DATA", 16);
    words({kAddress, kSize, kData, 2, 0, 0, 0, 0, 0});

    words({1, 1, 2, 2, 2, 0});  // words of each command
    words({kAddress + kTexts, 0, 171, 0, 0, 0, 0});
    words({kAddress + kTexts + 4, 200, 0, 0, 0, 0, 0});
    out.resize(kData + 0x138, 0);
    words({1, 0, 4, 1, kAddress + kTexts + 8, 0, 4, 0xffffffff, 5, 0, 0, 0});
    text("jug", 4);
    text("fug", 4);
    text("Hello", 8);
    return out;
}

}  // namespace silver::test
