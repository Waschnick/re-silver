#include "audio/vorbis.h"

#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>

namespace silver {
namespace {

constexpr int64_t kMaxSeconds = 3600;  // the length is a number in the file: nothing in the game is near an hour

struct Source {
    ByteView file;
    size_t pos = 0;
};

size_t read_source(void* out, size_t size, size_t count, void* user) {
    Source& s = *static_cast<Source*>(user);
    if (size == 0) return 0;
    const size_t items = (std::min)(count, (s.file.size - s.pos) / size);
    if (items) std::memcpy(out, s.file.data + s.pos, items * size);
    s.pos += items * size;
    return items;
}

int seek_source(void* user, ogg_int64_t offset, int whence) {
    Source& s = *static_cast<Source*>(user);
    const int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? int64_t(s.pos) : int64_t(s.file.size);
    if (offset < -base || offset > int64_t(s.file.size) - base) return -1;
    s.pos = size_t(base + offset);
    return 0;
}

long tell_source(void* user) {
    return long(static_cast<const Source*>(user)->pos);
}

}  // namespace

struct VorbisSound::State {
    Source source;
    OggVorbis_File file{};
    bool open = false;

    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    State(State&&) = delete;
    State& operator=(State&&) = delete;
    ~State() {
        if (open) ov_clear(&file);
    }
};

bool VorbisSound::is_ogg(ByteView file) {
    return file.size >= 4 && std::memcmp(file.data, "OggS", 4) == 0;
}

VorbisSound::VorbisSound(ByteView file) : state_(new State) {
    state_->source.file = file;
    const ov_callbacks calls = {read_source, seek_source, nullptr, tell_source};
    const int error = ov_open_callbacks(&state_->source, &state_->file, nullptr, 0, calls);
    if (error != 0) throw std::runtime_error("Ogg: no playable Vorbis stream (" + std::to_string(error) + ")");
    state_->open = true;
    if (ov_streams(&state_->file) != 1) throw std::runtime_error("Ogg: more than one sound in a row");
    const vorbis_info* info = ov_info(&state_->file, -1);
    const int64_t frames = ov_pcm_total(&state_->file, -1);
    if (!info || info->channels < 1 || info->channels > 2 || info->rate < 4000 || info->rate > 96000)
        throw std::runtime_error("Ogg: channels or rate not supported");
    if (frames < 0 || frames > kMaxSeconds * info->rate) throw std::runtime_error("Ogg: implausible length");
    // In a short film with a picture stream vorbisfile starts behind the last sample (tests/data/colors_and_tone.ogv).
    if (ov_pcm_tell(&state_->file) != 0 && ov_pcm_seek(&state_->file, 0) != 0)
        throw std::runtime_error("Ogg: the start cannot be found");
    channels_ = uint16_t(info->channels);
    rate_ = uint32_t(info->rate);
    frames_ = uint32_t(frames);
}

VorbisSound::~VorbisSound() = default;

size_t VorbisSound::read(int16_t* out, size_t frames) {
    frames = (std::min)(frames, size_t(frames_ - pos_));
    size_t done = 0;
    while (done < frames) {
        const int bytes = int((std::min)(frames - done, size_t(4096)) * channels_ * sizeof(int16_t));
        const long got =
            ov_read(&state_->file, reinterpret_cast<char*>(out + done * channels_), bytes, 0, 2, 1, nullptr);
        if (got == OV_HOLE) continue;  // a damaged page: go on behind it
        if (got < 0) throw std::runtime_error("Ogg: broken sound (" + std::to_string(got) + ")");
        if (got == 0) break;
        done += size_t(got) / (channels_ * sizeof(int16_t));
    }
    // Cut off or damaged: silence, so that the length stays what the file says.
    std::fill(out + done * channels_, out + frames * channels_, int16_t(0));
    pos_ += uint32_t(frames);
    return frames;
}

void VorbisSound::seek(uint32_t frame) {
    frame = (std::min)(frame, frames_);
    if (frame == pos_) return;
    if (ov_pcm_seek(&state_->file, frame) != 0) throw std::runtime_error("Ogg: seek failed");
    pos_ = frame;
}

}  // namespace silver
