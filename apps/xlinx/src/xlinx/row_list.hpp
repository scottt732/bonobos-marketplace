// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/row_list.hpp
#pragma once

#include <optional>
#include <string>
#include <vector>
#include "xlinx/look.hpp"
#include "xlinx/scene_layout.hpp"

namespace xlinx {

// What can be done, one under the other, on a screen with the width for it: a sign, the name, and how it is now. A range
// has its value in its row, and is changed there.
class RowList {
public:
    RowList(lv_obj_t *parent, Fonts fonts, Colors colors, int side);

    void place(int x, int width, int height);
    // chosen: -1 for none. editing: the dial changes that one, which is at `value` now.
    void show(const std::vector<PanelEntry> &entries, int chosen = -1, bool editing = false, double value = 0);
    // Whether all of the text that some entries need to be read first is there. Those are dim without it.
    void has_text(bool all);
    // What a finger there is meant for. None: not for these. Empty: between two of them, a near miss.
    std::optional<std::string> at(lv_point_t point) const;

private:
    struct Row {
        lv_obj_t *box, *fill, *icon, *label, *says, *dot;
        std::string id;
        bool read_first = false;
        lv_opa_t opa = LV_OPA_COVER;
    };
    Row build(const PanelEntry &entry);

    lv_obj_t *_list;
    Fonts _fonts;
    Colors _colors;
    int _side;
    std::vector<Row> _rows;
};

} // namespace xlinx
