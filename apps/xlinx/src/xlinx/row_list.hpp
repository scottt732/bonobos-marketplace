// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/row_list.hpp
#pragma once

#include <optional>
#include <string>
#include <vector>
#include "xlinx/look.hpp"
#include "xlinx/scene_layout.hpp"

namespace xlinx {

int top_of(const lv_obj_t *obj);            // On the glass
// Scrolls a page until `obj`, which is in it, is at `top` again. How far that was
int scroll_back(lv_obj_t *page, const lv_obj_t *obj, int top);

// What can be done, one under the other, on a screen with the width for it: a sign, the name, and how it is now. A range
// has its value in its row, and is changed there.
class RowList {
public:
    RowList(lv_obj_t *parent, Fonts fonts, Colors colors, int side);

    void place(int x, int width, int height);
    // chosen: -1 for none. editing: the dial changes that one, which is at `value` now.
    // instead: for each entry what stands there and not a row, or null. It is a child of root(), belongs to whoever made it, and may
    // be there for several, where the first of them is. held: a finger is on one, so nothing goes anywhere.
    void show(const std::vector<PanelEntry> &entries, int chosen = -1, bool editing = false, double value = 0, const std::vector<lv_obj_t *> &instead = {},
              bool held = false);
    // One of `instead`, or what is in it, is back at this height of the glass, whatever came or went above it
    void keep_at(const lv_obj_t *obj, int top);
    void forget(const lv_obj_t *box);       // One of `instead`, before it is deleted
    lv_obj_t *root() const { return _list; }
    int room() const;                       // The width that a row has
    // Whether all of the text that some entries need to be read first is there. Those are dim without it.
    void has_text(bool all);
    // What a finger there is meant for. None: not for these. Empty: between two of them, a near miss.
    std::optional<std::string> at(lv_point_t point) const;

private:
    struct Row {
        lv_obj_t *box, *fill, *icon, *label, *says, *dot;
        std::string id;
        bool is_row = true;                 // Else only `box`, and that isn't ours
        bool read_first = false;
        lv_opa_t opa = LV_OPA_COVER;
    };
    Row build(const PanelEntry &entry);

    lv_obj_t *_list;
    Fonts _fonts;
    Colors _colors;
    int _side;
    std::vector<Row> _rows;
    std::string _on;                        // What the dial was on, and its value while it is being changed
    int _at = 0;                            // Where the list was scrolled to for that. Elsewhere: by a finger
};

} // namespace xlinx
