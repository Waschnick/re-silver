#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>

#include "core/bytes.h"

namespace silver {

// Ogg Vorbis sound. The GOG release for the Mac has no WAV files, every sound is there as .ogg only (3,231 files); the
// Windows releases ship the same .ogg beside each WAV. Reads with vorbisfile of libvorbis (NOTICE). A file with other
// streams beside the sound works too: the first Vorbis stream is taken.
class VorbisSound {
public:
    // Throws std::runtime_error if there is no playable sound in it. The data must outlive the object.
    explicit VorbisSound(ByteView file);
    ~VorbisSound();
    VorbisSound(const VorbisSound&) = delete;
    VorbisSound& operator=(const VorbisSound&) = delete;
    VorbisSound(VorbisSound&&) = delete;
    VorbisSound& operator=(VorbisSound&&) = delete;

    static bool is_ogg(ByteView file);

    uint16_t channels() const { return channels_; }
    uint32_t rate() const { return rate_; }
    uint32_t frames() const { return frames_; }
    uint32_t position() const { return pos_; }
    // Up to `frames` sample frames, 16 bit interleaved. Fewer only at the end.
    size_t read(int16_t* out, size_t frames);
    void seek(uint32_t frame);

private:
    struct State;
    std::unique_ptr<State> state_;
    uint16_t channels_ = 0;
    uint32_t rate_ = 0, frames_ = 0, pos_ = 0;
};

}  // namespace silver
