#pragma once
#include <cstdint>
#include <vector>

namespace silver::test {

// A .smg of our own: two pictures of 8 x 4 and the ring frame. Palette and picture hold the same number everywhere, 5
// in the first, 5 + 250 = 255 in the second; the ring frame adds nothing.
inline std::vector<uint8_t> small_smg() {
    std::vector<uint8_t> film;
    const auto number = [&](uint32_t v) {
        for (int shift = 0; shift < 32; shift += 8) film.push_back(uint8_t(v >> shift));
    };
    for (const uint32_t v : {8u, 4u, 2u, 1u}) number(v);  // width, height, pictures, loop
    for (const uint8_t v : {uint8_t(5), uint8_t(250), uint8_t(0)}) {
        // An LZ4 block each: one byte, a copy of it at distance 1 (4 + 15 + the length bytes), then five more bytes.
        number(13);  // 1 + 762 + 5 = 768
        film.insert(film.end(), {0x1f, v, 1, 0, 255, 255, 233, 0x50, v, v, v, v, v});
        number(11);  // 1 + 26 + 5 = 32
        film.insert(film.end(), {0x1f, v, 1, 0, 7, 0x50, v, v, v, v, v});
    }
    return film;
}

}  // namespace silver::test
