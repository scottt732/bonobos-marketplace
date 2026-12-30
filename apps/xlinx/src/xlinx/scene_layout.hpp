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

// The sign that a message waits: a disc where the scene has nothing else. That is up to the left, and above the title
// of a panel.
struct Disc {
    int x, y, radius;
};
Disc bell(int side, bool panel);
// Whether a finger there is meant for it, which is more than what is drawn
bool on_bell(int x, int y, int side, bool panel);

// A panel is a column: title, text, entries
constexpr int PANEL_ENTRIES = 2;        // To see without scrolling, however long the text is
int panel_top(int side);
int panel_gap(int side);
int panel_row(int side);                // The height of an entry

// How an entry is drawn: `Icon` has words as well. `Alone` is only a picture, and those next to each other share a line.
enum class EntryLook { Words, Icon, Alone };
constexpr int ALONE_IN_LINE = 4;
// How many entries each line has, from the top
std::vector<int> panel_line_sizes(const std::vector<EntryLook> &looks);
// How wide and high a button is that shares its line
int panel_button(int side, int in_line);
// How many lines of text there is room for, or 0. `whole`: as many as can be seen, whatever that does to the entries.
int panel_lines(int side, int title_height, int line_height, int entries, bool whole);

// Where a component is drawn between the words of its scene
int components_top(int side);
int components_height(int side);

// "1:05 / 10:00" for seconds, "50 %", or just the number
std::string reading(const Value &value, double shown);
std::string reading(const Range &range, double shown);
// Where it is in its range, 0 .. 1000
int permille(const Value &value, double shown);
int permille(const Range &range, double shown);

} // namespace xlinx
