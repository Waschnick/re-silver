#pragma once
// Fades on top of the mixer of anvil (re/mixer.h), which knows none: while a sound fades its volume is set anew every
// millisecond of the output.
#include <cstddef>
#include <cstdint>
#include <map>

#include "re/lock.h"
#include "re/mixer.h"

namespace silver {

class Fades {
public:
    explicit Fades(re::Mixer& mixer) : mixer_(mixer) {}

    // A sound of the mixer and its volume. Sounds that were not reported here do not fade.
    void started(re::SoundHandle h, float volume);
    void set_volume(re::SoundHandle h, float volume);
    // From silence to the volume of the sound, or from there to silence, where the sound ends.
    void fade_in(re::SoundHandle h, float seconds) { start(h, 0.0f, 1.0f, seconds); }
    void fade_out(re::SoundHandle h, float seconds) { start(h, 1.0f, -1.0f, seconds); }
    // While the mixer holds its effects their fades wait too.
    void set_hold(bool hold);

    // re::Mixer::render with the fades.
    void render(int16_t* stereo_out, size_t frames);

private:
    struct Voice {
        float volume = 1, gain = 1;
        float step = 0;  // change of the gain per output frame, 0: no fade
    };
    void start(re::SoundHandle h, float from, float direction, float seconds);
    bool apply();  // gives the mixer the volumes of this moment; false when nothing fades
    void advance(size_t frames);

    re::Mixer& mixer_;
    re::Lock lock_;  // always taken before the lock of the mixer
    std::map<re::SoundHandle, Voice> voices_;
    bool hold_ = false;
};

}  // namespace silver
