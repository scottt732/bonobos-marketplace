// sdks/esp-idf/xlinx/xlinx_lvgl/src/row_list.cpp
#include "xlinx/row_list.hpp"

#include <algorithm>

namespace xlinx {
namespace {

lv_obj_t *box(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

// One line, that ends in dots
lv_obj_t *words(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    if (font) {
        lv_obj_set_style_text_font(l, font, 0);
    }
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, "");
    lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN)));
    return l;
}

void hide(lv_obj_t *obj, bool hidden)
{
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace

RowList::RowList(lv_obj_t *parent, Fonts fonts, Colors colors, int side)
    : _list(box(parent)), _fonts(fonts), _colors(colors), _side(side)
{
    lv_obj_add_flag(_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(_list, LV_OBJ_FLAG_CLICKABLE);      // Else a finger can't scroll it
    lv_obj_add_flag(_list, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_scroll_dir(_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(_list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(_list, panel_gap(side), 0);
    lv_obj_set_style_pad_ver(_list, 2 * panel_gap(side), 0);
    lv_obj_set_style_pad_hor(_list, side / 100, 0);     // For the edge around the chosen one
}

void RowList::place(int x, int width, int height)
{
    lv_obj_set_pos(_list, x, 0);
    lv_obj_set_size(_list, width, height);
}

int RowList::room() const
{
    return lv_obj_get_style_width(_list, LV_PART_MAIN) - 2 * (_side / 100);
}

RowList::Row RowList::build(const PanelEntry &entry)
{
    const int high = panel_row(_side), pad = _side / 24;
    Row row;
    row.id = entry.id;
    row.box = box(_list);
    lv_obj_set_size(row.box, LV_PCT(100), high);
    lv_obj_set_style_bg_color(row.box, lv_color_hex(_colors.surface), 0);
    lv_obj_set_style_bg_opa(row.box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row.box, high / 4, 0);
    lv_obj_set_style_clip_corner(row.box, entry.range.has_value(), 0);
    lv_obj_set_style_outline_color(row.box, lv_color_hex(_colors.text), 0);
    if (!entry.id.empty() && entry.id.front() == '@' && !_rows.empty()) {   // The engine's own, not the page's: set apart
        lv_obj_set_style_margin_top(row.box, panel_gap(_side), 0);
    }
    row.fill = box(row.box);
    lv_obj_set_style_bg_color(row.fill, lv_color_hex(_colors.accent), 0);
    lv_obj_set_size(row.fill, 0, high);

    lv_obj_t *line = box(row.box);
    lv_obj_set_size(line, LV_PCT(100), high);
    lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(line, pad, 0);
    row.icon = words(line, _fonts.icons, _colors.text);
    lv_obj_set_width(row.icon, _side / 14);
    lv_obj_set_style_margin_right(row.icon, pad / 2, 0);
    row.label = words(line, _fonts.normal, _colors.text);
    lv_obj_set_flex_grow(row.label, 1);
    row.says = words(line, _fonts.small, _colors.quiet);
    lv_obj_set_width(row.says, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(row.says, LV_PCT(55), 0);
    lv_obj_set_style_margin_left(row.says, pad / 2, 0);
    row.dot = box(line);
    lv_obj_set_size(row.dot, _side / 24, _side / 24);
    lv_obj_set_style_radius(row.dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(row.dot, 2, 0);
    lv_obj_set_style_margin_left(row.dot, pad / 2, 0);
    return row;
}

int top_of(const lv_obj_t *obj)
{
    lv_area_t at = {};
    lv_obj_get_coords(obj, &at);
    return at.y1;
}

int scroll_back(lv_obj_t *page, const lv_obj_t *obj, int top)
{
    lv_obj_update_layout(page);
    const int moved = top_of(obj) - top;
    if (moved != 0) {
        lv_obj_scroll_by(page, 0, -moved, LV_ANIM_OFF);     // Also past its end: the finger is what counts
    }
    return moved;
}

void RowList::show(const std::vector<PanelEntry> &entries, int chosen, bool editing, double value, const std::vector<lv_obj_t *> &instead, bool held)
{
    const auto other = [&](size_t i) { return i < instead.size() ? instead[i] : nullptr; };
    bool same = entries.size() == _rows.size();
    for (size_t i = 0; same && i < entries.size(); ++i) {
        if (other(i) || !_rows[i].is_row) {
            same = _rows[i].id == entries[i].id && other(i) == _rows[i].box;
            continue;
        }
        const bool ranged = lv_obj_get_style_clip_corner(_rows[i].box, LV_PART_MAIN);
        same = _rows[i].id == entries[i].id && ranged == entries[i].range.has_value();
    }
    if (!same) {
        for (const Row &row : _rows) {
            if (row.is_row) {
                lv_obj_delete(row.box);
            }
        }
        _rows.clear();
        for (size_t i = 0; i < entries.size(); ++i) {
            lv_obj_t *box = other(i);
            if (!box) {
                _rows.push_back(build(entries[i]));
                continue;
            }
            // The rows are new and stand behind it. For several entries it is one thing, where the first of them is
            if (std::none_of(_rows.begin(), _rows.end(), [&](const Row &row) { return row.box == box; })) {
                lv_obj_move_to_index(box, -1);
            }
            Row row = {};
            row.box = box, row.id = entries[i].id, row.is_row = false;
            _rows.push_back(row);
        }
        lv_obj_update_layout(_list);
        if (!held) {
            lv_obj_scroll_to_y(_list, 0, LV_ANIM_OFF);
        }
    }
    char sign[4];
    const auto has_sign = [&](const PanelEntry &e) { return !e.icon.empty() && _fonts.icon && _fonts.icon(e.icon.c_str(), sign); };
    const bool signs = std::any_of(entries.begin(), entries.end(), has_sign);   // Then the names stand under each other
    for (size_t i = 0; i < entries.size(); ++i) {
        const PanelEntry &entry = entries[i];
        Row &row = _rows[i];
        if (!row.is_row) {
            continue;
        }
        const bool is_chosen = static_cast<int>(i) == chosen, edited = is_chosen && editing;
        hide(row.icon, !signs);
        lv_label_set_text(row.icon, has_sign(entry) ? sign : "");
        lv_label_set_text(row.label, entry.label.c_str());

        std::string says = entry.says;
        if (entry.range) {
            const Range &range = *entry.range;
            const double shown = edited ? value : range.value;
            says = reading(range, shown);
            lv_obj_set_width(row.fill, lv_obj_get_content_width(_list) * permille(range, shown) / 1000);
            lv_obj_set_style_bg_opa(row.fill, edited ? LV_OPA_80 : LV_OPA_30, 0);
        } else if (entry.on && *entry.on && entry.assumed) {
            says = "~";                     // Only believed to be on
        }
        hide(row.says, says.empty());
        lv_label_set_text(row.says, says.c_str());
        lv_obj_set_style_text_color(row.says, lv_color_hex(edited ? _colors.text : _colors.quiet), 0);

        const bool on = entry.on.value_or(false);
        hide(row.dot, !entry.on);
        lv_obj_set_style_border_color(row.dot, lv_color_hex(on ? _colors.accent : _colors.quiet), 0);
        lv_obj_set_style_bg_color(row.dot, lv_color_hex(_colors.accent), 0);
        lv_obj_set_style_bg_opa(row.dot, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);

        lv_obj_set_style_outline_width(row.box, is_chosen ? _side / 130 : 0, 0);
        row.read_first = entry.read_first;
        row.opa = !entry.enabled ? LV_OPA_40 : editing && !edited ? LV_OPA_50 : LV_OPA_COVER;
        lv_obj_set_style_opa(row.box, row.opa, 0);
    }
    if (!held) {                            // One thing that is all there is stands in the middle, as what it is about does
        const bool alone = !_rows.empty() && std::all_of(_rows.begin(), _rows.end(), [&](const Row &row) { return !row.is_row && row.box == _rows.front().box; });
        const int least = 2 * panel_gap(_side);
        int above = least;
        if (alone) {
            lv_obj_update_layout(_list);
            above = std::max(least, static_cast<int>(lv_obj_get_height(_list) - lv_obj_get_height(_rows.front().box)) / 2);
        }
        lv_obj_set_style_pad_top(_list, above, 0);
    }
    const bool any = chosen >= 0 && static_cast<size_t>(chosen) < _rows.size();
    const std::string on = any ? entries[static_cast<size_t>(chosen)].id + (editing ? " " + std::to_string(value) : "") : "";
    const bool by_finger = same && lv_obj_get_scroll_y(_list) != _at;      // It stays where that has left it, until the dial goes on
    if (any && !held && (!by_finger || on != _on)) {
        lv_obj_update_layout(_list);
        lv_obj_scroll_to_view(_rows[static_cast<size_t>(chosen)].box, LV_ANIM_OFF);
        _at = lv_obj_get_scroll_y(_list);
    } else if (!same && !held) {
        _at = 0;
    }
    _on = on;
}

void RowList::keep_at(const lv_obj_t *obj, int top)
{
    _at += scroll_back(_list, obj, top);
}

void RowList::forget(const lv_obj_t *box)
{
    _rows.erase(std::remove_if(_rows.begin(), _rows.end(), [&](const Row &row) { return row.box == box; }), _rows.end());
}

void RowList::has_text(bool all)
{
    for (const Row &row : _rows) {
        if (!row.is_row) {
            continue;
        }
        lv_obj_set_style_opa(row.box, row.read_first && !all ? lv_opa_t{LV_OPA_40} : row.opa, 0);
    }
}

std::optional<std::string> RowList::at(lv_point_t point) const
{
    if (_rows.empty() || lv_obj_has_flag(_list, LV_OBJ_FLAG_HIDDEN)) {
        return std::nullopt;
    }
    lv_area_t first = {}, last = {};
    lv_obj_get_coords(_rows.front().box, &first);
    lv_obj_get_coords(_rows.back().box, &last);
    if (point.x < first.x1 || point.x > first.x2 || point.y < first.y1 || point.y > last.y2) {
        return std::nullopt;
    }
    for (const Row &row : _rows) {
        lv_area_t area;
        lv_obj_get_coords(row.box, &area);
        if (point.y >= area.y1 && point.y <= area.y2) {
            return row.is_row ? row.id : "";        // Also a dim one: the engine says why nothing happens
        }
    }
    return "";
}

} // namespace xlinx
