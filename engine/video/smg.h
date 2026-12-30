#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"
#include "video/smacker.h"

namespace silver {

// .smg: the Smacker films as the GOG releases ship them a second time; the release for the Mac has only these (359
// files). Layout found by comparing all 359 with the .SMK of the same path on the discs of 2000 (docs/module-video.md,
// "SMG"), little-endian:
//   i32 width, height, frames, loop (1: one more picture at the end, the ring frame)
//   per frame: i32 size, LZ4 block of 768 bytes palette; i32 size, LZ4 block of width x height bytes
// Each block is added byte by byte (mod 256) to the one before, the first to zeros. LZ4 block format after its public
// description (github.com/lz4/lz4, doc/lz4_Block_format.md).
// Rate and "lines doubled" of the Smacker header are not in the file: smg_rates.inc knows them for the files of the
// game.
struct SmgBlock {
    uint32_t offset = 0, size = 0;
};

bool is_smg(ByteView file);
SmackerHeader parse_smg_header(ByteView file);
// Two blocks for each picture and for the ring frame. chains/cells/dooropen has the loop flag but no ring frame, then
// the list ends before it. Throws if the file ends anywhere else.
std::vector<SmgBlock> smg_blocks(ByteView file, const SmackerHeader& header);
// Unpacks an LZ4 block and adds it to `out`. Throws if it does not give exactly `size` bytes. `scratch` saves
// allocations.
void add_smg_block(ByteView block, uint8_t* out, size_t size, std::vector<uint8_t>& scratch);

}  // namespace silver
