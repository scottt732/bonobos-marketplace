// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/look.hpp
#pragma once

#include <cstdint>
#include "lvgl.h"

namespace xlinx {

// The fonts to draw with. NULL: the theme's.
struct Fonts {
    const lv_font_t *small = nullptr;       // About 18
    const lv_font_t *normal = nullptr;      // About 24
    const lv_font_t *large = nullptr;       // About 34
    // Pictures, for a device that says "icons": true, such as those of xlinx_icons. NULL: words only
    const lv_font_t *icons = nullptr;       // About 32
    const lv_font_t *icons_large = nullptr; // About 44
    bool (*icon)(const char *name, char text[4]) = nullptr;     // What to write in them, or false if there is none
};

// What to draw in, as 0xRRGGBB
struct Colors {
    uint32_t text = 0xFFFFFF;
    uint32_t quiet = 0xC4C8D2;              // What matters less. Also read over a dimmed picture, so not too dark.
    uint32_t accent = 0x3D9BFF;
    uint32_t surface = 0x1C1D24;            // Under a row or a notice
    uint32_t idle = 0x2B2D35;               // Around the black logo of waiting()
    uint32_t danger = 0xFF5A5F;
};

} // namespace xlinx
