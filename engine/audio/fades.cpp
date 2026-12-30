#include "audio/fades.h"

#include <algorithm>
#include <iterator>

namespace silver {

void Fades::started(re::SoundHandle h, float volume) {
    if (!h) return;
    re::LockGuard guard(lock_);
    for (auto it = voices_.begin(); it != voices_.end();)
        it = mixer_.playing(it->first) ? std::next(it) : voices_.erase(it);
    voices_[h].volume = volume;
}

void Fades::set_volume(re::SoundHandle h, float volume) {
    re::LockGuard guard(lock_);
    const auto it = voices_.find(h);
    if (it != voices_.end()) it->second.volume = volume;
    mixer_.set_volume(h, it != voices_.end() ? volume * it->second.gain : volume);
}

void Fades::set_hold(bool hold) {
    re::LockGuard guard(lock_);
    hold_ = hold;
    mixer_.set_hold(hold);
}

void Fades::start(re::SoundHandle h, float from, float direction, float seconds) {
    re::LockGuard guard(lock_);
    const auto it = voices_.find(h);
    if (it == voices_.end()) return;
    it->second.gain = from;
    it->second.step = direction / std::max(1.0f, seconds * float(mixer_.rate()));
}

bool Fades::apply() {
    bool fading = false;
    for (auto it = voices_.begin(); it != voices_.end();) {
        Voice& v = it->second;
        if (v.step == 0.0f) {
            ++it;
            continue;
        }
        if (v.gain <= 0.0f && v.step < 0.0f) {
            mixer_.stop(it->first);
            it = voices_.erase(it);
            continue;
        }
        if (v.gain >= 1.0f && v.step > 0.0f) v.gain = 1.0f, v.step = 0.0f;
        mixer_.set_volume(it->first, v.volume * v.gain);
        fading = fading || v.step != 0.0f;
        ++it;
    }
    return fading;
}

void Fades::advance(size_t frames) {
    for (auto& kv : voices_) kv.second.gain += kv.second.step * float(frames);
}

void Fades::render(int16_t* stereo_out, size_t frames) {
    re::LockGuard guard(lock_);
    const size_t part = std::max<size_t>(1, mixer_.rate() / 1000);
    while (frames > 0) {
        const bool moving = apply() && !hold_;
        const size_t n = moving ? std::min(part, frames) : frames;
        mixer_.render(stereo_out, n);
        if (moving) advance(n);
        stereo_out += n * 2;
        frames -= n;
    }
}

}  // namespace silver
