#pragma once

#include <cstdint>
#include <string>

namespace xlinx {

// Draws a BlurHash (https://blurha.sh) as 0xFFRRGGBB. `stride` is in pixels. False if it isn't one.
bool draw_blurhash(const std::string &hash, uint32_t *to, int width, int height, int stride);

} // namespace xlinx
