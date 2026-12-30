#include "video/ogv_sound.h"

namespace silver {
namespace {

constexpr size_t kBlock = 2048;  // about as long as a block of the AVI, 46 ms at 44,100 Hz

}  // namespace

bool OgvSound::next(const PcmCallback& cb) {
    samples_.resize(kBlock * sound_.channels());
    PcmBlock b;
    b.sample_rate = sound_.rate();
    b.channels = sound_.channels();
    b.start_seconds = seconds_done();
    b.frames = sound_.read(samples_.data(), kBlock);
    b.samples = samples_.data();
    if (b.frames == 0) return false;
    if (cb) cb(b);
    return true;
}

}  // namespace silver
