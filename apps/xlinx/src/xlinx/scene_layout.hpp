// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/scene_layout.hpp
#pragma once

// What the scenes look like in numbers and words, without LVGL
#include <optional>
#include <string>
#include <vector>
#include "xlinx/model.hpp"

namespace xlinx {

constexpr int ROWS_EACH_SIDE = 2;

struct WheelRow {
    int offset = 0;                 // From the selected row: -2 .. 2
    std::string label;              // "..." when it is there but not in the window yet; empty when there is none
};

// The rows to draw around `shown`, top to bottom
std::vector<WheelRow> wheel(const Rows &rows, int shown);

// The offset of the row at `y`, on a screen `side` high. None above and below the rows, where the prompt is.
std::optional<int> row_at(int y, int side);
// The middle of the row `offset` from the selected one, from the middle of the screen
int row_y(int offset, int side);

// "1:05 / 10:00" for seconds, "50 %", or just the number
std::string reading(const Value &value, double shown);
// Where it is in its range, 0 .. 1000
int permille(const Value &value, double shown);

} // namespace xlinx
