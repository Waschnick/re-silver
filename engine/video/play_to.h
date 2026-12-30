#pragma once
// Brings a film to the picture that belongs to a moment of the game.
#include <cstdint>

#include "re/smacker.h"

namespace silver {

// Decodes on from picture `shown` to picture `wanted` and returns the number reached. Both count from 1 through all
// rounds of a looping film. Of many missing rounds only the last is decoded: `wanted` comes from the time in a
// savegame.
inline int64_t play_to(re::SmackerDecoder& film, int64_t shown, int64_t wanted, bool loop) {
    const int64_t round = int64_t(film.frame_count());
    // One round has to be decoded in full, a picture is the difference to the one before.
    if (loop && round > 0 && wanted - shown > 2 * round) shown += ((wanted - shown) / round - 1) * round;
    while (shown < wanted && film.next_frame(loop)) ++shown;
    return shown;
}

}  // namespace silver
