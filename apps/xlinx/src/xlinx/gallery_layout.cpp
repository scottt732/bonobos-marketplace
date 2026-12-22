// sdks/esp-idf/xlinx/xlinx_lvgl/src/gallery_layout.cpp
#include "xlinx/gallery_layout.hpp"

#include <algorithm>

namespace xlinx {

std::optional<Place> place(const Gallery &gallery, int shown)
{
    if (gallery.total < 2 || gallery.more || shown < 0) {
        return std::nullopt;
    }
    const double size = std::max(0.12, 1.0 / gallery.total);
    const double way = std::min(1.0, static_cast<double>(shown) / (gallery.total - 1));
    return Place{way * (1 - size), size};
}

Layout layout(const Gallery &gallery, int shown, int keep_each_side)
{
    Layout out;
    const int count = static_cast<int>(gallery.items.size());
    if (gallery.last_index() < 0 && count == 0) {
        return out;
    }
    const int index = shown - gallery.window_start;
    if (index < 0 || index >= count) {
        return out;
    }
    out.center = index;
    out.keep.push_back(index);
    for (int d = 1; d <= keep_each_side; ++d) {
        if (index - d >= 0) {
            out.keep.push_back(index - d);
        }
        if (index + d < count) {
            out.keep.push_back(index + d);
        }
    }
    return out;
}

} // namespace xlinx
