// sdks/esp-idf/xlinx/xlinx_lvgl/src/scene_layout.cpp
#include "xlinx/scene_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace xlinx {

static constexpr int MIDDLE = 84, OTHER = 62;   // Row heights on a screen of 466

std::vector<WheelRow> wheel(const Rows &rows, int shown)
{
    std::vector<WheelRow> out;
    const int count = static_cast<int>(rows.items.size());
    for (int offset = -ROWS_EACH_SIDE; offset <= ROWS_EACH_SIDE; ++offset) {
        const int index = shown + offset;
        const int at = index - rows.window_start;
        std::string label;
        if (count > 0 && index >= 0 && (index <= rows.last_index() || (rows.total < 0 && rows.more))) {
            label = at >= 0 && at < count ? rows.items[static_cast<size_t>(at)].label : "...";
        }
        out.push_back({offset, label});
    }
    return out;
}

int row_y(int offset, int side)
{
    if (offset == 0) {
        return 0;
    }
    const int size = (MIDDLE + OTHER) / 2 + (std::abs(offset) - 1) * OTHER;
    return (offset < 0 ? -size : size) * side / 466;
}

std::optional<int> row_at(int y, int side)
{
    const int from_middle = y - side / 2;
    const int away = std::abs(from_middle) * 466 / side - MIDDLE / 2;
    if (away < 0) {
        return 0;
    }
    const int offset = away / OTHER + 1;
    if (offset > ROWS_EACH_SIDE) {
        return std::nullopt;
    }
    return from_middle < 0 ? -offset : offset;
}

int components_top(int side) { return side * 27 / 100; }
int components_height(int side) { return side * 48 / 100; }

int panel_top(int side)
{
    return side / 8;
}

int panel_gap(int side)
{
    return side / 46;
}

int panel_row(int side)
{
    return side / 7;
}

std::vector<int> panel_line_sizes(const std::vector<EntryLook> &looks)
{
    std::vector<int> sizes;
    for (size_t i = 0; i < looks.size(); ++i) {
        const bool joins = i > 0 && looks[i] == EntryLook::Alone && looks[i - 1] == EntryLook::Alone;
        if (joins && sizes.back() < ALONE_IN_LINE) {
            ++sizes.back();
        } else {
            sizes.push_back(1);
        }
    }
    return sizes;
}

int panel_button(int side, int in_line)
{
    const int width = side * 3 / 4 - (in_line - 1) * 2 * panel_gap(side);
    return std::min(width / in_line, panel_row(side) * 4 / 3);
}

int panel_lines(int side, int title_height, int line_height, int entries, bool whole)
{
    int room = side * 5 / 6 - panel_top(side);      // Below that the glass is too narrow for an entry
    if (title_height > 0) {
        room -= title_height + panel_gap(side);
    }
    if (!whole) {
        room -= std::min(entries, PANEL_ENTRIES) * (panel_row(side) + panel_gap(side));
    }
    return std::max(room, 0) / std::max(line_height, 1);
}

static std::string clock(double seconds)
{
    const long long s = static_cast<long long>(std::clamp(seconds, 0.0, 359999.0));
    char text[64];
    if (s >= 3600) {
        std::snprintf(text, sizeof text, "%lld:%02lld:%02lld", s / 3600, s / 60 % 60, s % 60);
    } else {
        std::snprintf(text, sizeof text, "%lld:%02lld", s / 60, s % 60);
    }
    return text;
}

/** At most three decimals. Made from whole numbers, because not every C library here can print others. */
static std::string number(double shown)
{
    const double most = std::clamp(shown, -1e12, 1e12);
    const long long all = static_cast<long long>(most * 1000 + (most < 0 ? -0.5 : 0.5)), size = all < 0 ? -all : all;
    char made[40];
    std::snprintf(made, sizeof made, "%s%lld.%03lld", all < 0 ? "-" : "", size / 1000, size % 1000);
    std::string text = made;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') {
        text.pop_back();
    }
    return text;
}

template <typename T> static std::string reading_of(const T &value, double shown)
{
    const std::string about = value.assumed ? "~" : "";
    if (value.other_unit && shown != value.value) {
        return about + value.other_unit->words(shown);
    }
    if (!value.says.empty()) {
        return (shown != value.value ? "~" : about) + value.says;   // Ahead of the app, they are still those of the value before
    }
    if (value.unit == "s") {
        return about + clock(shown) + " / " + clock(value.max);
    }
    const std::string text = about + number(shown);
    return value.unit.empty() || value.unit == "%" ? text + value.unit : text + " " + value.unit;
}

std::string reading(const Value &value, double shown) { return reading_of(value, shown); }
std::string reading(const Range &range, double shown) { return reading_of(range, shown); }

template <typename T> static int permille_of(const T &value, double shown)
{
    if (value.max <= value.min) {
        return 0;
    }
    return static_cast<int>(std::lround(std::clamp((shown - value.min) / (value.max - value.min), 0.0, 1.0) * 1000));
}

int permille(const Value &value, double shown) { return permille_of(value, shown); }
int permille(const Range &range, double shown) { return permille_of(range, shown); }

Disc bell(int side, bool panel)
{
    if (panel) {
        return {side / 2, side * 7 / 100, side / 22};
    }
    return {side * 21 / 100, side * 235 / 1000, side / 22};
}

bool on_bell(int x, int y, int side, bool panel)
{
    const Disc at = bell(side, panel);
    const int dx = x - at.x, dy = y - at.y, reach = side / 11;
    return dx * dx + dy * dy <= reach * reach;
}

} // namespace xlinx
