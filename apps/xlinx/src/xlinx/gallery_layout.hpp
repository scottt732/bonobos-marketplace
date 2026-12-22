// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/gallery_layout.hpp
#pragma once

#include <optional>
#include <vector>
#include "xlinx/model.hpp"

namespace xlinx {

struct Layout {
    int center = -1;                // Index into Gallery::items, or -1
    std::vector<int> keep;          // Items whose pictures stay loaded, nearest first
};

// Where a mark of `size` stands on a track, both in 0..1. Nothing if there is nowhere to go, or the end isn't known.
struct Place {
    double at, size;
};
std::optional<Place> place(const Gallery &gallery, int shown);

Layout layout(const Gallery &gallery, int shown, int keep_each_side = 2);

} // namespace xlinx
