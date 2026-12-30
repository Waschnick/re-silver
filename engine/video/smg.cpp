#include "video/smg.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

namespace silver {
namespace {

constexpr size_t kHeader = 16, kKeyBytes = 1024;
constexpr int32_t kUsualRate = -4166;  // 24 pictures a second, as 144 of the 359 films

struct Lost {
    uint32_t size;
    uint32_t key;
    int32_t rate;
    uint32_t flags;
};
constexpr Lost kLost[] = {
#include "video/smg_rates.inc"
};

uint32_t key_of(ByteView file) {
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < (std::min)(file.size, kKeyBytes); ++i) h = (h ^ file.data[i]) * 0x01000193u;
    return h;
}

// Length of a run: 15 in the token means that more bytes follow, up to one below 255.
size_t run_length(ByteReader& r, size_t nibble) {
    size_t n = nibble;
    if (nibble == 15) {
        uint8_t more = 255;
        while (more == 255) n += more = r.u8();
    }
    return n;
}

void unpack_lz4(ByteView block, std::vector<uint8_t>& out, size_t size) {
    out.resize(size);
    size_t at = 0;
    ByteReader r(block);
    for (;;) {
        const uint8_t token = r.u8();
        const size_t literals = run_length(r, token >> 4);
        if (literals > size - at) throw std::runtime_error("SMG: picture too large");
        if (literals) std::memcpy(out.data() + at, block.sub(r.pos(), literals).data, literals);
        r.skip(literals);
        at += literals;
        if (r.pos() == block.size) break;  // the last sequence has no copy
        size_t distance = r.u8();
        distance |= size_t(r.u8()) << 8;
        const size_t copy = run_length(r, token & 15) + 4;
        if (distance == 0 || distance > at || copy > size - at) throw std::runtime_error("SMG: broken picture");
        for (size_t i = 0; i < copy; ++i, ++at) out[at] = out[at - distance];  // may overlap itself
    }
    if (at != size) throw std::runtime_error("SMG: picture too small");
}

}  // namespace

bool is_smg(ByteView file) {
    if (file.size < kHeader + 4) return false;
    const int32_t w = file.read<int32_t>(0), h = file.read<int32_t>(4), n = file.read<int32_t>(8);
    const int32_t loop = file.read<int32_t>(12);
    return w > 0 && w <= 4096 && h > 0 && h <= 4096 && n > 0 && n <= 100000 && (loop == 0 || loop == 1);
}

SmackerHeader parse_smg_header(ByteView file) {
    if (!is_smg(file)) throw std::runtime_error("SMG: header");
    SmackerHeader h;
    h.version = 0;
    h.width = file.read<uint32_t>(0);
    h.height = file.read<uint32_t>(4);
    h.frames = file.read<uint32_t>(8);
    h.flags = file.read<uint32_t>(12);
    h.frame_rate = kUsualRate;
    const uint32_t key = key_of(file);
    for (const Lost& l : kLost)
        if (l.size == file.size && l.key == key) h.frame_rate = l.rate, h.flags |= l.flags;
    return h;
}

std::vector<SmgBlock> smg_blocks(ByteView file, const SmackerHeader& header) {
    const size_t pictures = 2 * size_t(header.frames), all = pictures + (header.has_ring_frame() ? 2 : 0);
    if (all > file.size / 4) throw std::runtime_error("SMG: file too short");
    std::vector<SmgBlock> out;
    out.reserve(all);
    size_t pos = kHeader;
    while (out.size() < all) {
        if (out.size() == pictures && pos == file.size) break;  // no ring frame
        const uint32_t size = file.read<uint32_t>(pos);
        if (size > file.size - pos - 4) throw std::runtime_error("SMG: picture behind the end of the file");
        out.push_back({uint32_t(pos + 4), size});
        pos += 4 + size_t(size);
    }
    return out;
}

void add_smg_block(ByteView block, uint8_t* out, size_t size, std::vector<uint8_t>& scratch) {
    unpack_lz4(block, scratch, size);
    for (size_t i = 0; i < size; ++i) out[i] = uint8_t(out[i] + scratch[i]);
}

}  // namespace silver
