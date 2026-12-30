#pragma once
#include <cstdint>
#include <vector>

#include "audio/vorbis.h"
#include "core/bytes.h"
#include "video/pcm.h"

namespace silver {

// Vorbis sound of an .ogv movie, for the GOG release for the Mac: it has the four movies only as .ogv, without the AVI
// whose sound the engine takes otherwise.
class OgvSound : public FilmSound {
public:
    // Throws std::runtime_error if there is no playable sound in it. The data must outlive the object.
    explicit OgvSound(ByteView file) : sound_(file) {}

    bool next(const PcmCallback& cb) override;
    void rewind() override { sound_.seek(0); }
    double seconds_done() const override { return double(sound_.position()) / sound_.rate(); }
    double seconds() const { return double(sound_.frames()) / sound_.rate(); }

private:
    VorbisSound sound_;
    std::vector<int16_t> samples_;
};

}  // namespace silver
