// sdks/esp-idf/xlinx/xlinx_lvgl/src/scene_view.cpp
#include "xlinx/scene_view.hpp"
#include "xlinx/mark.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>

extern "C" void lv_image_cache_drop(const void *src);      // lvgl.h leaves it out

namespace xlinx {
namespace {

constexpr uint32_t NOTICE_MS = 2500;
constexpr uint32_t NOTICE_OPENS_MS = 5000;      // One to press stays as long as the engine keeps it, and no longer

lv_obj_t *plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int width)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    if (font) {
        lv_obj_set_style_text_font(l, font, 0);
    }
    lv_obj_set_width(l, width);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, "");
    return l;
}

int line_height(lv_obj_t *l)
{
    return lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN));
}

// LONG_DOT cuts at the object's height, so give it one
// On one line, whole
int text_width(lv_obj_t *l)
{
    lv_point_t size;
    lv_text_get_size(&size, lv_label_get_text(l), lv_obj_get_style_text_font(l, LV_PART_MAIN), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

void lines(lv_obj_t *l, int count)
{
    lv_obj_set_height(l, count * line_height(l));
}

void cut(lv_obj_t *l, int count)
{
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lines(l, count);
}

// As high as its text
void uncut(lv_obj_t *l)
{
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(l, LV_SIZE_CONTENT);
}

lv_draw_buf_t *unpack_mark()
{
    lv_draw_buf_t *to = lv_draw_buf_create(MARK_SIDE, MARK_SIDE, LV_COLOR_FORMAT_A8, 0);
    if (!to) {
        return nullptr;
    }
    int at = 0;
    for (int i = 0; i + 1 < MARK_BYTES; i += 2) {
        for (int n = 0; n < MARK[i + 1] && at < MARK_SIDE * MARK_SIDE; ++n, ++at) {
            to->data[at / MARK_SIDE * to->header.stride + at % MARK_SIDE] = MARK[i];
        }
    }
    return to;
}

void set_hidden(lv_obj_t *obj, bool hidden)
{
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace

SceneView::SceneView(lv_obj_t *screen, Pictures pictures, Fonts fonts, Input input, int side, Colors colors, int width)
    : _screen(screen), _pictures(pictures), _fonts(fonts), _input(input), _side(side), _width(width > 0 ? width : side),
      _colors(colors), _wide(_width * 4 >= _side * 5)
{
    width = _width;
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    _idle = plain(screen);
    lv_obj_set_size(_idle, width, side);
    lv_obj_set_style_bg_color(_idle, lv_color_hex(_colors.idle), 0);
    lv_obj_set_style_bg_opa(_idle, LV_OPA_COVER, 0);
    if ((_mark = unpack_mark())) {
        lv_obj_t *mark = lv_image_create(_idle);
        lv_image_set_src(mark, _mark);      // Only opacity, which LVGL draws in black
        lv_image_set_scale(mark, LV_SCALE_NONE * side / 2 / MARK_SIDE);
        lv_obj_center(mark);
    }
    lv_obj_t **pages[] = {&_gallery_page, &_rows_page, &_panel_page, &_value_page, &_message_page};
    for (lv_obj_t **page : pages) {
        *page = plain(screen);
        lv_obj_set_size(*page, width, side);
        lv_obj_add_flag(*page, LV_OBJ_FLAG_HIDDEN);
    }
    _gallery = std::make_unique<GalleryView>(_gallery_page, pictures, side, colors.text, Marks{colors.accent, fonts.icons, fonts.icon}, width);

    // A list: the selected row is in the middle, on a band
    _band = plain(_rows_page);
    lv_obj_set_size(_band, width - side / 10, 2 * (row_y(1, side) - row_y(2, side) / 4) - side / 40);
    lv_obj_set_style_bg_color(_band, lv_color_hex(_colors.surface), 0);
    lv_obj_set_style_bg_opa(_band, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(_band, LV_RADIUS_CIRCLE, 0);
    lv_obj_center(_band);
    _prompt = label(_rows_page, fonts.small, _colors.accent, width / 2);
    lines(_prompt, 1);
    lv_obj_align(_prompt, LV_ALIGN_TOP_MID, 0, side / 14);
    for (int i = 0; i < 2 * ROWS_EACH_SIDE + 1; ++i) {
        const int offset = i - ROWS_EACH_SIDE, away = std::abs(offset);
        const int room = away == 0 ? width * 4 / 5 : away == 1 ? width * 7 / 10 : width / 2;
        _rows[i] = label(_rows_page, away == 0 ? fonts.large : away == 1 ? fonts.normal : fonts.small, away ? _colors.quiet : _colors.text, room);
        lines(_rows[i], 1);
        lv_obj_align(_rows[i], LV_ALIGN_CENTER, 0, row_y(offset, side));
    }
    _empty = label(_rows_page, fonts.normal, _colors.quiet, width * 2 / 3);
    lines(_empty, 1);
    lv_obj_center(_empty);

    // The panel: a column to scroll
    lv_obj_add_flag(_panel_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(_panel_page, LV_OBJ_FLAG_CLICKABLE);    // Else a finger can't scroll it
    lv_obj_add_flag(_panel_page, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_scroll_dir(_panel_page, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(_panel_page, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(_panel_page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(_panel_page, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(_panel_page, panel_gap(side), 0);
    _panel_title = label(_panel_page, fonts.normal, _colors.text, width * 3 / 5);
    _panel_text = label(_panel_page, fonts.small, _colors.quiet, width * 3 / 4);

    if (_wide) {
        _about = plain(_panel_page);
        lv_obj_add_flag(_about, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_pos(_about, 0, 0);
        lv_obj_set_flex_flow(_about, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(_about, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_all(_about, side / 16, 0);
        lv_obj_set_style_pad_row(_about, panel_gap(side), 0);
        _about_picture = lv_image_create(_about);
        lv_image_set_inner_align(_about_picture, LV_IMAGE_ALIGN_CONTAIN);
        _about_title = label(_about, fonts.normal, _colors.text, LV_PCT(100));
        _about_text = label(_about, fonts.small, _colors.quiet, LV_PCT(100));
        _about_why = label(_about, fonts.small, _colors.text, LV_PCT(100));
        lv_label_set_text(_about_why, "Too long to answer here");
        for (lv_obj_t *l : {_about_title, _about_text, _about_why}) {
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_LEFT, 0);
        }
        set_hidden(_panel_title, true);
        set_hidden(_panel_text, true);
        lv_obj_remove_flag(_panel_page, LV_OBJ_FLAG_SCROLLABLE);
        _column = std::make_unique<RowList>(screen, fonts, colors, side);
    }

    // A value: an arc around the edge over the dimmed picture
    _backdrop = lv_image_create(_value_page);
    lv_obj_set_size(_backdrop, width, side);
    lv_image_set_inner_align(_backdrop, LV_IMAGE_ALIGN_CONTAIN);
    lv_obj_set_style_image_opa(_backdrop, LV_OPA_40, 0);
    lv_obj_center(_backdrop);
    _arc = lv_arc_create(_value_page);
    lv_obj_remove_style(_arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(_arc, side - side / 23, side - side / 23);
    lv_obj_center(_arc);
    lv_arc_set_rotation(_arc, 135);
    lv_arc_set_bg_angles(_arc, 0, 270);
    lv_arc_set_range(_arc, 0, 1000);
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_arc_width(_arc, side / 33, part);
        lv_obj_set_style_arc_color(_arc, lv_color_hex(part == LV_PART_MAIN ? 0x2A2C36 : _colors.accent), part);
    }
    _value_title = label(_value_page, fonts.normal, _colors.text, side * 2 / 3);
    _reading = label(_value_page, fonts.large, _colors.text, side * 3 / 4);
    lines(_reading, 1);
    _value_caption = label(_value_page, fonts.small, _colors.quiet, side * 3 / 5);
    cut(_value_caption, 1);
    lv_obj_align(_value_caption, LV_ALIGN_CENTER, 0, -side / 11);
    _tap_icon = label(_value_page, fonts.icons ? fonts.icons : fonts.normal, _colors.text, LV_SIZE_CONTENT);
    lv_obj_align(_tap_icon, LV_ALIGN_CENTER, 0, side * 2 / 9);
    lv_obj_align(_reading, LV_ALIGN_CENTER, 0, side / 12);

    _message_title = label(_message_page, fonts.normal, _colors.text, width * 3 / 4);
    lines(_message_title, 1);
    _message_text = label(_message_page, fonts.small, _colors.quiet, width * 2 / 3);
    lines(_message_text, 2);

    _bell = plain(screen);
    lv_obj_set_size(_bell, 2 * bell(side, false).radius, 2 * bell(side, false).radius);
    lv_obj_set_style_radius(_bell, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(_bell, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(_bell, 2, 0);
    lv_obj_set_style_border_color(_bell, lv_color_black(), 0);      // Also seen on a picture of its color
    _bell_icon = label(_bell, fonts.icons, 0x000000, LV_SIZE_CONTENT);
    lv_obj_center(_bell_icon);
    lv_obj_add_flag(_bell, LV_OBJ_FLAG_HIDDEN);

    _notice = plain(screen);
    lv_obj_set_flex_flow(_notice, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(_notice, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(_notice, side / 46, 0);
    lv_obj_set_size(_notice, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(_notice, lv_color_hex(_colors.surface), 0);
    lv_obj_set_style_bg_opa(_notice, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(_notice, 2, 0);
    lv_obj_set_style_radius(_notice, side / 16, 0);
    lv_obj_set_style_pad_left(_notice, side / 20, 0);
    lv_obj_set_style_pad_right(_notice, side / 20, 0);
    lv_obj_set_style_pad_top(_notice, side / 40, 0);
    lv_obj_set_style_pad_bottom(_notice, side / 40, 0);
    lv_obj_align(_notice, LV_ALIGN_BOTTOM_MID, 0, -side * 2 / 9);  // Above a gallery's title
    _notice_icon = label(_notice, fonts.icons, _colors.text, LV_SIZE_CONTENT);
    _notice_text = label(_notice, fonts.small, _colors.text, LV_SIZE_CONTENT);
    lv_label_set_long_mode(_notice_text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_max_width(_notice_text, side * 3 / 5, 0);
    lv_obj_add_flag(_notice, LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(screen, on_event, LV_EVENT_ALL, this);
}

SceneView::~SceneView()
{
    lv_obj_remove_event_cb_with_user_data(_screen, on_event, this);
    picture("");
    drop_idle();
}

// --- touches -----------------------------------------------------------------------------------------

// Whether `obj` is somewhere on `place`
static bool inside(const lv_obj_t *obj, const lv_obj_t *place)
{
    for (; obj && obj != place; obj = lv_obj_get_parent(obj)) {
    }
    return obj;
}

// Something that a library of components has drawn
bool SceneView::is_drawn(const lv_obj_t *obj) const
{
    return obj && ((_place && inside(obj, _place)) ||
                   (_page == _panel_page && std::any_of(_wholes.begin(), _wholes.end(), [&](const Whole &one) { return inside(obj, one.place); })));
}

void SceneView::on_event(lv_event_t *event)
{
    auto *self = static_cast<SceneView *>(lv_event_get_user_data(event));
    const lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) {
        return;
    }
    if (code == LV_EVENT_SHORT_CLICKED) {
        lv_point_t point = {};
        lv_indev_get_point(indev, &point);
        self->tapped(point);
    } else if (code == LV_EVENT_LONG_PRESSED) {
        self->_input.gesture("long_press", "");
        lv_indev_wait_release(indev);       // Moving on afterwards is not also a swipe
    } else if (code == LV_EVENT_GESTURE) {
        if (lv_obj_t *on = lv_indev_get_active_obj(); self->is_drawn(on)) {
            if (!lv_obj_has_flag(on, LV_OBJ_FLAG_SCROLL_CHAIN_VER)) {
                return;                     // It is being dragged, such as a fader
            }
            lv_obj_send_event(on, LV_EVENT_PRESS_LOST, indev);
        }
        const lv_dir_t dir = lv_indev_get_gesture_dir(indev);
        const bool upright = dir == LV_DIR_TOP || dir == LV_DIR_BOTTOM;
        lv_indev_wait_release(indev);       // A swipe is not also a tap
        if (upright && self->_page == self->_panel_page && !self->_wide) {
            return;                         // That was meant to scroll, but there is nothing more to see
        }
        const char *name = dir == LV_DIR_RIGHT ? "swipe_right" : dir == LV_DIR_LEFT ? "swipe_left"
                         : dir == LV_DIR_TOP ? "swipe_up" : dir == LV_DIR_BOTTOM ? "swipe_down" : nullptr;
        if (name) {
            self->_input.gesture(name, "");
        }
    }
}

// On what lies over the scene: then it isn't for the scene
bool SceneView::tapped_over(lv_point_t point)
{
    if (!lv_obj_has_flag(_notice, LV_OBJ_FLAG_HIDDEN)) {
        lv_area_t at;
        lv_obj_get_coords(_notice, &at);
        const int more = _notice_opens.empty() ? 0 : _side / 30;
        if (point.x >= at.x1 - more && point.x <= at.x2 + more && point.y >= at.y1 - more && point.y <= at.y2 + more) {
            if (!_notice_opens.empty()) {
                const std::string target = _notice_opens;
                hide_notice();              // Pressed, and said so at once
                _input.gesture("tap", target.c_str());
            }
            return true;
        }
    }
    if (!lv_obj_has_flag(_bell, LV_OBJ_FLAG_HIDDEN) && !_bell_opens.empty()) {
        lv_area_t at;
        lv_obj_get_coords(_screen, &at);
        const Disc sign = bell_at();
        const int dx = point.x - at.x1 - sign.x, dy = point.y - at.y1 - sign.y, reach = _side / 11;
        if (dx * dx + dy * dy <= reach * reach) {
            _input.gesture("tap", _bell_opens.c_str());
            return true;
        }
    }
    return false;
}

// Something to say may lie over a question. Then a tap on its answer only takes that away: nobody can have read what is behind
bool SceneView::uncovered()
{
    if (!is_covered()) {
        return true;
    }
    hide_notice();
    return false;
}

// A notice lies over words that have to be read
bool SceneView::is_covered() const
{
    if (_page != _panel_page || !_has_to_be_read || lv_obj_has_flag(_notice, LV_OBJ_FLAG_HIDDEN)) {
        return false;
    }
    lv_obj_update_layout(_screen);          // The notice or the words may just have come
    lv_area_t over;
    lv_obj_get_coords(_notice, &over);
    for (lv_obj_t *words : {_wide ? _about_title : _panel_title, _wide ? _about_text : _panel_text}) {
        lv_area_t at;
        lv_obj_get_coords(words, &at);
        if (!lv_obj_has_flag(words, LV_OBJ_FLAG_HIDDEN) && at.x1 <= over.x2 && at.x2 >= over.x1 && at.y1 <= over.y2 && at.y2 >= over.y1) {
            return true;
        }
    }
    return false;
}

bool SceneView::shows_all_text() const
{
    return _page == _panel_page && _has_to_be_read && !_is_cut && !_is_cut_by_engine && !is_covered();
}

void SceneView::tapped(lv_point_t point)
{
    if (tapped_over(point)) {
        return;
    }
    if (_column) {
        if (const std::optional<std::string> entry = _column->at(point)) {
            if (!entry->empty() && uncovered()) {
                _input.gesture("tap", entry->c_str());
            }
            return;
        }
    }
    if (_page == _rows_page && _place) {
        return;                             // Beside what is drawn there
    }
    if (_page == _rows_page) {
        // Only the row in the middle is chosen; a tap on another brings it there
        lv_area_t at;                       // The view may be a part of the screen, such as a menu's page
        lv_obj_get_coords(_screen, &at);
        const std::optional<int> offset = row_at(point.y - at.y1, _side);
        if (!offset) {
            return;
        }
        if (*offset == 0) {
            if (_can_choose) {
                _input.gesture("tap", "");
            }
        } else if (lv_label_get_text(_rows[*offset + ROWS_EACH_SIDE])[0]) {
            _input.turn(*offset);
        }
        return;
    }
    if (_page == _panel_page && !_wide) {
        lv_area_t around = {LV_COORD_MAX, LV_COORD_MAX, LV_COORD_MIN, LV_COORD_MIN};
        for (const Entry &e : _entries) {
            lv_area_t area;
            lv_obj_get_coords(e.row, &area);
            around = {std::min(around.x1, area.x1), std::min(around.y1, area.y1), std::max(around.x2, area.x2),
                      std::max(around.y2, area.y2)};
            if (point.x >= area.x1 && point.x <= area.x2 && point.y >= area.y1 && point.y <= area.y2) {
                if (e.whole < 0 && uncovered()) {               // Beside what can be touched of a whole there is nothing
                    _input.gesture("tap", e.is.id.c_str());     // Also a dim one: the engine says why nothing happens
                }
                return;
            }
        }
        // Between two entries is a near miss. Closing there would put the next tap on the page behind.
        if (point.x >= around.x1 && point.x <= around.x2 && point.y >= around.y1 && point.y <= around.y2) {
            return;
        }
    }
    _input.gesture("tap", "");
}

// --- scenes --------------------------------------------------------------------------------------------

void SceneView::only(lv_obj_t *page)
{
    if (page != _page && _wide) {
        picture("");                        // Two pages have one, each in its place
    }
    _page = page;
    if (_place && lv_obj_get_parent(_place) != page) {
        place_on(page, Components::Room::None, "");
    }
    if (_idle) {
        set_hidden(_idle, true);
    }
    for (lv_obj_t *p : {_gallery_page, _rows_page, _panel_page, _value_page, _message_page}) {
        set_hidden(p, p != page);
    }
    if (page != _panel_page) {
        _panel_about.clear();               // Opened again, it starts at the top
    }
    if (page != _value_page && !(_wide && page == _panel_page)) {
        picture("");
    }
    if (_column && page != _panel_page) {
        drop_wholes(true);
    }
    if (_column && page == _message_page) {
        _column->show({});
    }
}

void SceneView::drop_idle()
{
    if (_idle) {
        lv_obj_delete(_idle);               // Before what its image shows
        _idle = nullptr;
    }
    if (_mark) {
        lv_image_cache_drop(_mark);
        lv_draw_buf_destroy(_mark);
        _mark = nullptr;
    }
}

void SceneView::see_through()
{
    drop_idle();
    lv_obj_set_style_bg_opa(_screen, LV_OPA_TRANSP, 0);
}

// The entries beside a scene, on a screen that has the width for them. They are to be tapped: the dial moves the scene.
void SceneView::show_column(const std::vector<PanelEntry> *entries)
{
    if (!_wide) {
        return;
    }
    const bool any = entries && !entries->empty();
    const int column = any ? _width * 38 / 100 : 0, left = _width - column;
    if (any) {
        _column->place(left, column - _side / 40, _side);
        _column->show(*entries);
    } else {
        _column->show({});
    }
    if (left == _scene_width) {
        return;
    }
    _scene_width = left;
    _gallery.reset();
    lv_obj_clean(_gallery_page);
    for (lv_obj_t *page : {_gallery_page, _rows_page, _value_page}) {
        lv_obj_set_width(page, left);
    }
    _gallery = std::make_unique<GalleryView>(_gallery_page, _pictures, _side, _colors.text, Marks{_colors.accent, _fonts.icons, _fonts.icon}, left);
    lv_obj_set_width(_band, left - _side / 10);
    lv_obj_set_width(_prompt, left / 2);
    for (int i = 0; i < 2 * ROWS_EACH_SIDE + 1; ++i) {
        const int away = std::abs(i - ROWS_EACH_SIDE);
        lv_obj_set_width(_rows[i], away == 0 ? left * 4 / 5 : away == 1 ? left * 7 / 10 : left / 2);
    }
    lv_obj_set_width(_backdrop, left);
}

void SceneView::show(const Scene &scene)
{
    if (scene.gallery) {
        only(_gallery_page);
        show_column(&scene.gallery->entries);
        _gallery->show(*scene.gallery, scene.shown);
    } else if (scene.rows) {
        only(_rows_page);
        show_column(&scene.rows->entries);
        show_rows(*scene.rows, scene.shown);
    } else if (scene.panel) {
        only(_panel_page);
        const auto &entries = scene.panel->entries;
        const bool has_to_be_read = std::any_of(entries.begin(), entries.end(), [](const PanelEntry &e) { return e.read_first; });
        if (has_to_be_read != _has_to_be_read) {
            _has_to_be_read = has_to_be_read;
            _panel_about.clear();           // It is laid out in another way
        }
        _is_cut_by_engine = scene.panel->cut;
        if (_wide) {
            show_beside(*scene.panel, scene.shown, scene.shown_value, scene.view);
        } else {
            show_panel(*scene.panel, scene.shown, scene.shown_value, scene.view);
        }
    } else if (scene.value) {
        only(_value_page);
        show_column(&scene.value->entries);
        show_value(*scene.value, scene.shown_value, scene.view);
    } else if (scene.unreadable) {
        message("Can't show this", "It came damaged or too long");
    }
    const bool away = (scene.rows && scene.rows->app_away) || (scene.panel && scene.panel->app_away) ||
                      (scene.value && scene.value->app_away);
    lv_obj_set_style_opa(_page ? _page : _gallery_page, away ? LV_OPA_40 : LV_OPA_COVER, 0);
    const auto opens_it = [&](const PanelEntry &entry) { return scene.waiting && entry.id == scene.waiting->opens; };
    const bool has_entry = scene.panel && std::any_of(scene.panel->entries.begin(), scene.panel->entries.end(), opens_it);
    show_waiting(has_entry ? std::nullopt : scene.waiting);     // One way in is enough
    show_notice(scene.notice);
}

void SceneView::waiting(const char *title, const char *text)
{
    message(title, text);
    if (_idle) {
        set_hidden(_idle, false);
    }
}

void SceneView::trouble(const char *title, const char *help)
{
    message(title, help);
    uncut(_message_title);
    uncut(_message_text);
    // From the middle up and down, however many lines there are
    lv_obj_align(_message_title, LV_ALIGN_BOTTOM_MID, 0, -_side * 60 / 100);
    lv_obj_align(_message_text, LV_ALIGN_TOP_MID, 0, _side * 44 / 100);
}

void SceneView::message(const char *title, const char *text, const char *address)
{
    only(_message_page);
    cut(_message_title, 1);
    cut(_message_text, 2);
    const bool coded = code(address);
    lv_obj_align(_message_title, LV_ALIGN_CENTER, 0, coded ? -_side * 34 / 100 : -_side / 24);
    lv_obj_align(_message_text, LV_ALIGN_CENTER, 0, coded ? _side * 34 / 100 : _side / 14);
    lv_label_set_text(_message_title, title);
    lv_label_set_text(_message_text, text);
    hide_notice();
    show_waiting(std::nullopt);
}

// True if the message page now has a code of this address
bool SceneView::code(const char *address)
{
#if LV_USE_QRCODE
    if (address && !_code) {
        _code = lv_qrcode_create(_message_page);
        lv_qrcode_set_size(_code, _side * 2 / 5);
        lv_qrcode_set_dark_color(_code, lv_color_black());
        lv_qrcode_set_light_color(_code, lv_color_white());
        // Readers need a light margin of about four of its squares
        lv_obj_set_style_bg_color(_code, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(_code, LV_OPA_COVER, 0);        // Under the corners too
        lv_obj_set_style_border_color(_code, lv_color_white(), 0);
        lv_obj_set_style_border_width(_code, _side / 18, 0);
        lv_obj_set_style_radius(_code, _side / 30, 0);
        lv_obj_center(_code);
    }
    const bool shown = address && lv_qrcode_update(_code, address, std::strlen(address)) == LV_RESULT_OK;
    if (_code) {
        set_hidden(_code, !shown);
    }
    return shown;
#else
    (void)address;
    return false;
#endif
}

// `there`: there is something to draw
Components::Room SceneView::room_for(const std::optional<ShownAs> &shown_as, bool there)
{
    const bool fits = !_wide || _scene_width >= _side;       // It gets a square, and entries may stand beside it
    return shown_as && there && _components && fits ? _components->room_for(*shown_as) : Components::Room::None;
}

// An empty place for something else than was there, or none
lv_obj_t *SceneView::place_on(lv_obj_t *page, Components::Room room, const std::string &what)
{
    if (_place && (room == Components::Room::None || lv_obj_get_parent(_place) != page || _placed != what)) {
        lv_obj_delete(_place);
        _place = nullptr;
    }
    if (!_place && room != Components::Room::None) {
        _place = plain(page);
        _placed = what;
        const bool whole = room == Components::Room::Whole;
        lv_obj_set_size(_place, _side, whole ? _side : components_height(_side));
        lv_obj_align(_place, LV_ALIGN_TOP_MID, 0, whole ? 0 : components_top(_side));
    }
    return _place;
}

void SceneView::show_rows(const Rows &rows, int shown)
{
    lv_label_set_text(_prompt, rows.prompt.c_str());
    const bool empty = rows.items.empty() || rows.loading;
    const Components::Room room = room_for(rows.shown_as, !empty);
    if (lv_obj_t *place = place_on(_rows_page, room, room == Components::Room::None ? "" : rows.affordance + '\n' + rows.shown_as->component)) {
        _can_choose = false;                // Here: what is drawn there says so itself
        set_hidden(_empty, true);
        set_hidden(_band, true);
        const int at = shown - rows.window_start;
        for (int i = 0; i < 2 * ROWS_EACH_SIDE + 1; ++i) {
            const bool says = i == 2 * ROWS_EACH_SIDE && at >= 0 && at < static_cast<int>(rows.items.size());
            lv_label_set_text(_rows[i], says ? rows.items[static_cast<size_t>(at)].label.c_str() : "");
        }
        _components->rows(place, rows, shown);
        return;
    }
    _can_choose = !empty;
    set_hidden(_empty, !empty);
    set_hidden(_band, empty);
    lv_label_set_text(_empty, rows.loading ? "Loading..." : "Nothing here");
    const std::vector<WheelRow> visible = wheel(rows, shown);
    for (size_t i = 0; i < visible.size(); ++i) {
        lv_label_set_text(_rows[i], empty ? "" : visible[i].label.c_str());
    }
}

EntryLook SceneView::look_of(const PanelEntry &entry) const
{
    char text[4];
    if (entry.icon.empty() || !_fonts.icon || !_fonts.icon(entry.icon.c_str(), text)) {
        return EntryLook::Words;
    }
    return entry.icon_alone ? EntryLook::Alone : EntryLook::Icon;
}

bool SceneView::reads_only(const Entry &e)
{
    return e.is.reads && e.look == EntryLook::Words && !e.is.on;
}

// What is only read says its value last, so that must not be what is cut off: it may have two lines
bool SceneView::fit_reading(Entry &e)
{
    const int before = lv_obj_get_height(e.label);
    uncut(e.label);
    lv_obj_update_layout(e.label);
    const int one = line_height(e.label), count = lv_obj_get_height(e.label) > one * 3 / 2 ? 2 : 1;
    cut(e.label, count);
    lv_obj_set_height(e.row, panel_row(_side) + (count - 1) * one);
    lv_obj_set_style_radius(e.row, panel_row(_side) / 2, 0);
    lv_obj_update_layout(e.row);
    return lv_obj_get_height(e.label) != before;
}

// Its name at the left, and how it is at the right, or below it where both don't fit. The name of a range gives way
// instead: its value changes under a hand, and the row must not grow and shrink.
bool SceneView::lay_out_row(Entry &e)
{
    const int width = _side * 3 / 4, pad = _side / 20, gap = _side / 58;
    const int from = e.look == EntryLook::Icon ? _side / 24 + _side / 14 + gap : pad;
    int until = width - pad;
    if (!lv_obj_has_flag(e.dot, LV_OBJ_FLAG_HIDDEN)) {
        until -= _side / 26 + gap;
    }
    if (!lv_obj_has_flag(e.about, LV_OBJ_FLAG_HIDDEN)) {
        until -= _side / 26 + gap;
    }
    int down = 0;
    if (!lv_obj_has_flag(e.says, LV_OBJ_FLAG_HIDDEN)) {
        const int says = text_width(e.says) + 1;
        if (!e.is.range && text_width(e.label) + gap + says > until - from) {
            down = line_height(e.says) / 2;
            lv_obj_set_width(e.says, until - from);
            lv_obj_set_style_text_align(e.says, LV_TEXT_ALIGN_LEFT, 0);
            lv_obj_align(e.says, LV_ALIGN_LEFT_MID, from, line_height(e.label) / 2);
        } else {
            lv_obj_set_width(e.says, says);
            lv_obj_align(e.says, LV_ALIGN_LEFT_MID, until - says, 0);
            until -= says + gap;
        }
    }
    lv_obj_set_width(e.label, until - from);
    lv_obj_set_style_text_align(e.label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(e.label, LV_ALIGN_LEFT_MID, from, -down);
    const int before = lv_obj_get_style_height(e.row, LV_PART_MAIN), height = panel_row(_side) + down;
    lv_obj_set_height(e.row, height);
    lv_obj_set_style_radius(e.row, panel_row(_side) / 2, 0);
    return height != before;
}

void SceneView::build_entries(const Panel &panel)
{
    std::vector<lv_obj_t *> gone;           // Each once. The parts of a whole needn't follow one another
    for (const Entry &e : _entries) {
        if (e.whole < 0 && std::find(gone.begin(), gone.end(), e.line) == gone.end()) {
            gone.push_back(e.line);
            lv_obj_delete(e.line);
        }
    }
    _entries.clear();
    for (Whole &one : _wholes) {            // They stay while they are there: a finger may be on one, and what it does brings a row more
        one.which = -1;
    }
    std::vector<EntryLook> looks;
    for (const PanelEntry &is : panel.entries) {
        looks.push_back(look_of(is));
    }
    std::vector<int> sizes;                 // 0: a part of a whole
    for (size_t from = 0; from < looks.size();) {
        if (whole_of(panel, panel.entries[from]) >= 0) {
            sizes.push_back(0);
            ++from;
            continue;
        }
        size_t to = from;
        while (to < looks.size() && whole_of(panel, panel.entries[to]) < 0) {
            ++to;
        }
        for (const int size : panel_line_sizes({looks.begin() + static_cast<std::ptrdiff_t>(from), looks.begin() + static_cast<std::ptrdiff_t>(to)})) {
            sizes.push_back(size);
        }
        from = to;
    }
    size_t at = 0;
    for (const int size : sizes) {
        if (size == 0) {
            Entry e = {};
            e.is = panel.entries[at];
            e.look = looks[at++];
            e.whole = whole_of(panel, e.is);
            e.line = e.row = build_whole(panel, e.whole, _panel_page, _side);
            _entries.push_back(e);
            continue;
        }
        lv_obj_t *line = nullptr;
        if (size > 1) {
            line = plain(_panel_page);
            lv_obj_set_size(line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
            lv_obj_set_style_pad_all(line, _side / 130, 0);     // Room for the edge of the chosen one: a line cuts off what is outside
            lv_obj_set_style_pad_column(line, 2 * panel_gap(_side), 0);
        }
        for (int i = 0; i < size; ++i, ++at) {
            Entry e;
            e.is = panel.entries[at];
            e.look = looks[at];
            e.row = plain(line ? line : _panel_page);
            e.line = line ? line : e.row;
            const int button = panel_button(_side, size);
            lv_obj_set_size(e.row, line ? button : _side * 3 / 4, line ? button : panel_row(_side));
            lv_obj_set_style_bg_opa(e.row, LV_OPA_COVER, 0);
            lv_obj_set_style_radius(e.row, LV_RADIUS_CIRCLE, 0);
            if (!e.is.id.empty() && e.is.id.front() == '@') {   // The engine's own, not the page's: set apart
                lv_obj_set_style_margin_top(e.row, _entries.empty() ? 0 : 2 * panel_gap(_side), 0);
                lv_obj_set_style_border_width(e.row, 2, 0);
                lv_obj_set_style_border_color(e.row, lv_color_hex(_colors.quiet), 0);
                lv_obj_set_style_border_opa(e.row, LV_OPA_50, 0);
            }
            lv_obj_set_style_outline_color(e.row, lv_color_hex(_colors.text), 0);
            if (e.is.range) {
                lv_obj_set_style_clip_corner(e.row, true, 0);
                e.fill = plain(e.row);      // Under the words
                lv_obj_set_size(e.fill, 0, panel_row(_side));
                lv_obj_align(e.fill, LV_ALIGN_LEFT_MID, 0, 0);
                lv_obj_set_style_bg_color(e.fill, lv_color_hex(_colors.accent), 0);
            }
            e.label = label(e.row, _fonts.normal, _colors.text, reads_only(e) ? _side * 2 / 3 : _side / 2);
            lines(e.label, 1);
            lv_obj_center(e.label);
            set_hidden(e.label, e.look == EntryLook::Alone);
            e.icon = label(e.row, e.look == EntryLook::Alone ? _fonts.icons_large : _fonts.icons, _colors.text, LV_SIZE_CONTENT);
            if (e.look == EntryLook::Alone) {
                lv_obj_center(e.icon);
            } else {
                lv_obj_align(e.icon, LV_ALIGN_LEFT_MID, _side / 24, 0);
            }
            e.dot = plain(e.row);
            lv_obj_set_size(e.dot, _side / 26, _side / 26);
            lv_obj_set_style_radius(e.dot, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(e.dot, 2, 0);
            lv_obj_align(e.dot, LV_ALIGN_RIGHT_MID, -_side / 20, 0);
            e.about = label(e.row, _fonts.small, _colors.text, LV_SIZE_CONTENT);
            lv_label_set_text(e.about, "~");
            lv_obj_align(e.about, LV_ALIGN_RIGHT_MID, -_side / 20 - _side / 26 - _side / 116, 0);
            e.says = label(e.row, _fonts.small, _colors.quiet, LV_SIZE_CONTENT);
            lines(e.says, 1);
            _entries.push_back(e);
        }
    }
    drop_wholes(false);
}

void SceneView::drop_wholes(bool all)
{
    const auto goes = [&](const Whole &one) { return all || one.which < 0; };
    for (const Whole &one : _wholes) {
        if (goes(one)) {
            if (_column) {
                _column->forget(one.box);
            }
            lv_obj_delete(one.box);
        }
    }
    _wholes.erase(std::remove_if(_wholes.begin(), _wholes.end(), goes), _wholes.end());
}

// Which of the panel's `together` this entry is drawn in, or -1: it is a row
int SceneView::whole_of(const Panel &panel, const PanelEntry &entry) const
{
    if (entry.together.empty() || !_components || _has_to_be_read) {
        return -1;
    }
    const auto at = std::find_if(panel.together.begin(), panel.together.end(), [&](const Together &one) { return one.id == entry.together; });
    const bool draws = at != panel.together.end() && (entry.options.empty() ? _components->draws(*at) : _components->draws_choice(entry, _wide ? std::min(_column->room(), _side) : _side));
    return draws ? static_cast<int>(at - panel.together.begin()) : -1;
}

// It stands where the first of its parts is
lv_obj_t *SceneView::build_whole(const Panel &panel, int which, lv_obj_t *page, int width)
{
    const auto at = std::find_if(_wholes.begin(), _wholes.end(), [&](const Whole &one) { return one.which == which; });
    if (at != _wholes.end()) {
        return at->box;
    }
    const std::string &id = panel.together[static_cast<size_t>(which)].id;
    const auto before = std::find_if(_wholes.begin(), _wholes.end(), [&](const Whole &one) { return one.which < 0 && one.id == id; });
    if (before != _wholes.end()) {
        before->which = which;
        if (page == _panel_page) {
            lv_obj_move_to_index(before->box, -1);      // After what has been built by now. A RowList does that itself
        }
        return before->box;
    }
    Whole one;
    one.id = id;
    one.which = which;
    one.box = plain(page);
    lv_obj_set_size(one.box, width, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(one.box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(one.box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(one.box, panel_gap(_side), 0);
    lv_obj_set_style_pad_bottom(one.box, 2 * panel_gap(_side), 0);
    one.name = label(one.box, _fonts.small, _colors.quiet, _side * 2 / 3);
    cut(one.name, 1);
    one.place = plain(one.box);
    lv_obj_set_size(one.place, _side, 1);
    one.part = label(one.box, _fonts.small, _colors.text, _side * 2 / 3);
    cut(one.part, 1);
    _wholes.push_back(one);
    return one.box;
}

const SceneView::Whole *SceneView::under_finger() const
{
    for (const Whole &one : _wholes) {
        bool pressed = false;
        lv_obj_tree_walk(one.place, [](lv_obj_t *obj, void *to) {
            *static_cast<bool *>(to) |= lv_obj_has_state(obj, LV_STATE_PRESSED);
            return LV_OBJ_TREE_WALK_NEXT;
        }, &pressed);
        if (pressed) {
            return &one;
        }
    }
    return nullptr;
}

bool SceneView::is_whole(const lv_obj_t *place) const
{
    return std::any_of(_wholes.begin(), _wholes.end(), [&](const Whole &one) { return one.place == place; });
}

// Below it stands which part the dial is on, and how that is if it isn't written there. True if it is as high as it wasn't
bool SceneView::show_whole(const Whole &one, const Panel &panel, int shown, double value, const std::string &view)
{
    const Together &together = panel.together[static_cast<size_t>(one.which)];
    std::vector<Components::Part> parts;
    std::string on, says;
    bool any = false, edited = false;
    for (size_t i = 0; i < panel.entries.size(); ++i) {
        const PanelEntry &is = panel.entries[i];
        if (whole_of(panel, is) != one.which) {
            continue;
        }
        const bool is_shown = static_cast<int>(i) == shown, changes = is_shown && panel.editing;
        const double now = !is.range ? 0 : changes ? value : is.range->shown();
        parts.push_back({&is, now, is_shown, changes});
        any = any || is.enabled;
        edited = edited || changes;
        if (is_shown) {
            on = is.label;
            says = is.range ? reading(*is.range, now) : is.says;
        }
    }
    const Components::Whole drawn = _components->whole(one.place, together, parts, view);
    const int before = lv_obj_get_style_height(one.place, LV_PART_MAIN);
    lv_obj_set_height(one.place, drawn.height);
    set_hidden(one.name, drawn.says_name || together.label.empty());
    lv_label_set_text(one.name, together.label.c_str());
    std::string below = drawn.says_part ? "" : on;
    if (!drawn.says_value && !says.empty()) {
        below += (below.empty() ? "" : "  ") + says;
    }
    lv_label_set_text(one.part, below.c_str());
    set_hidden(one.part, parts.size() == 1);                // Of a choice nothing ever stands there
    lv_obj_set_style_text_color(one.part, lv_color_hex(edited ? _colors.accent : _colors.text), 0);
    lv_obj_set_style_opa(one.box, !any ? LV_OPA_40 : panel.editing && !edited ? LV_OPA_50 : LV_OPA_COVER, 0);
    return drawn.height != before;
}

// The title gets one line or two. What is short stands in the middle; what isn't starts near the top, and
// its last entry can come up from the narrow part of the glass.
void SceneView::lay_out_panel()
{
    uncut(_panel_title);
    lv_obj_set_style_pad_top(_panel_page, panel_top(_side), 0);
    lv_obj_set_style_pad_bottom(_panel_page, 0, 0);
    lv_obj_update_layout(_panel_page);
    if (!_has_to_be_read && lv_obj_get_height(_panel_title) > 2 * line_height(_panel_title)) {
        cut(_panel_title, 2);
    }
    lay_out_text();
    lv_obj_update_layout(_panel_page);
    int top = 0, bottom = 0;
    bool any = false;
    const auto measure = [&](lv_obj_t *obj) {
        if (!lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) {
            lv_area_t area;
            lv_obj_get_coords(obj, &area);
            top = any ? top : area.y1;
            bottom = area.y2;
            any = true;
        }
    };
    measure(_panel_title);
    measure(_panel_text);
    for (const Entry &e : _entries) {
        measure(e.row);
    }
    const int height = bottom - top;
    const bool fits = height <= _side * 3 / 4;
    lv_obj_set_style_pad_top(_panel_page, fits ? (_side - height) / 2 : panel_top(_side), 0);
    lv_obj_set_style_pad_bottom(_panel_page, fits ? 0 : _side / 4, 0);
    lv_obj_update_layout(_panel_page);
}

// The text leaves room for the first entries. Once someone has scrolled to the rest and back, it gets as much as can be
// seen at once.
void SceneView::lay_out_text()
{
    uncut(_panel_text);
    if (_has_to_be_read || lv_obj_has_flag(_panel_text, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    lv_obj_update_layout(_panel_page);
    int count_lines = 0, taller = 0;
    for (size_t i = 0; i < _entries.size(); ++i) {
        if (i == 0 || _entries[i].line != _entries[i - 1].line) {
            taller += count_lines < PANEL_ENTRIES ? static_cast<int>(lv_obj_get_height(_entries[i].line)) - panel_row(_side) : 0;
            ++count_lines;
        }
    }
    const auto room = [&] {
        const bool title = !lv_obj_has_flag(_panel_title, LV_OBJ_FLAG_HIDDEN);
        return panel_lines(_side, (title ? lv_obj_get_height(_panel_title) : 0) + taller, line_height(_panel_text),
                           count_lines, _panel_whole);
    };
    int count = room();
    if (count == 0 && lv_obj_get_height(_panel_title) > line_height(_panel_title)) {
        cut(_panel_title, 1);               // On a small screen both give way
        lv_obj_update_layout(_panel_page);
        count = room();
    }
    count = std::max(count, 1);
    if (!_entries.empty() && lv_obj_get_height(_panel_text) > count * line_height(_panel_text)) {
        cut(_panel_text, count);
    }
}

void SceneView::show_panel(const Panel &panel, int shown, double value, const std::string &view)
{
    const Whole *under = under_finger();    // That stays under it: elsewhere, the finger would say another value
    const lv_obj_t *held = under ? under->place : nullptr;
    const int held_at = held ? top_of(held) : 0;
    const auto says_how = [&](const PanelEntry &is) { return whole_of(panel, is) < 0 && (is.range || !is.says.empty()); };
    const bool values = std::any_of(panel.entries.begin(), panel.entries.end(), says_how);
    set_hidden(_panel_title, panel.title.empty());
    set_hidden(_panel_text, panel.text.empty());
    lv_label_set_text(_panel_title, panel.title.c_str());
    lv_label_set_text(_panel_text, panel.text.c_str());

    bool same = panel.entries.size() == _entries.size() && values == _panel_values;
    for (size_t i = 0; same && i < _entries.size(); ++i) {
        const PanelEntry &is = panel.entries[i];
        same = _entries[i].is.id == is.id && _entries[i].look == look_of(is) && _entries[i].is.reads == is.reads &&
               _entries[i].is.range.has_value() == is.range.has_value() && _entries[i].whole == whole_of(panel, is);
    }
    _panel_values = values;
    if (!same) {
        build_entries(panel);
    }
    bool other_height = false;
    for (size_t i = 0; i < _entries.size(); ++i) {
        Entry &e = _entries[i];
        e.is = panel.entries[i];
        if (e.whole >= 0) {
            continue;
        }
        const bool on = e.is.on.value_or(false);
        if (e.is.label != lv_label_get_text(e.label)) {
            lv_label_set_text(e.label, e.is.label.c_str());
            other_height = (!values && reads_only(e) && fit_reading(e)) || other_height;
        }
        // Among values the chosen one has an edge: filled, it would hide how far its value is
        const bool is_shown = static_cast<int>(i) == shown, chosen = is_shown && !values, edited = is_shown && panel.editing;
        lv_obj_set_style_bg_color(e.row, lv_color_hex(chosen ? _colors.accent : _colors.surface), 0);
        lv_obj_set_style_outline_width(e.row, is_shown && values ? _side / 130 : 0, 0);
        lv_obj_set_style_opa(e.row, !e.is.enabled ? LV_OPA_40 : panel.editing && !edited ? LV_OPA_50 : LV_OPA_COVER, 0);
        if (e.look != EntryLook::Words) {
            char text[4];
            lv_label_set_text(e.icon, _fonts.icon(e.is.icon.c_str(), text) ? text : "");
        }
        set_hidden(e.dot, !e.is.on || e.look == EntryLook::Alone);      // Alone, the picture is of the state already
        set_hidden(e.about, !on || !e.is.assumed || e.look == EntryLook::Alone);    // Only believed to be on
        const int colour = chosen ? _colors.text : on ? _colors.accent : _colors.quiet;     // The chosen row has the accent itself
        lv_obj_set_style_border_color(e.dot, lv_color_hex(colour), 0);
        lv_obj_set_style_bg_color(e.dot, lv_color_hex(colour), 0);
        lv_obj_set_style_bg_opa(e.dot, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        std::string says = e.is.says;
        if (e.is.range) {
            const double now = edited ? value : e.is.range->shown();
            says = reading(*e.is.range, now);
            lv_obj_set_width(e.fill, _side * 3 / 4 * permille(*e.is.range, now) / 1000);
            lv_obj_set_style_bg_opa(e.fill, edited ? LV_OPA_80 : LV_OPA_30, 0);
        }
        set_hidden(e.says, says.empty() || e.look == EntryLook::Alone);
        lv_label_set_text(e.says, says.c_str());
        lv_obj_set_style_text_color(e.says, lv_color_hex(edited ? _colors.text : _colors.quiet), 0);
        if (values && e.look != EntryLook::Alone) {
            other_height = lay_out_row(e) || other_height;
        }
    }
    for (const Whole &one : _wholes) {
        other_height = show_whole(one, panel, shown, value, view) || other_height;
    }
    const std::string about = panel.title + "\n" + panel.text;
    if (about != _panel_about) {
        _panel_scrolled = _panel_whole = false;
    }
    if (about != _panel_about || !same || other_height) {
        lay_out_panel();
    }
    const bool begins = about != _panel_about;
    if (begins) {
        _panel_about = about;
        lv_obj_scroll_to_y(_panel_page, 0, LV_ANIM_OFF);
    }
    // What has to be read first begins with that, and stays where a finger has scrolled it. The dial goes on to the entries
    const bool there = shown >= 0 && static_cast<size_t>(shown) < _entries.size();
    const std::string on = there ? panel.entries[static_cast<size_t>(shown)].id + (panel.editing ? " " + std::to_string(value) : "") : "";
    const bool by_finger = lv_obj_get_scroll_y(_panel_page) != _panel_at && !_wholes.empty();
    const bool goes_there = _has_to_be_read ? !begins && shown != _panel_shown : begins || ((!by_finger || on != _panel_on) && !held);
    _panel_shown = shown;
    _panel_on = on;
    if (goes_there && there) {
        lv_obj_update_layout(_panel_page);
        const Entry &e = _entries[static_cast<size_t>(shown)];
        if (e.whole < 0) {
            lv_obj_scroll_to_view(e.line, LV_ANIM_OFF);
        } else {                            // It needs the wide part of the glass
            lv_obj_scroll_to_y(_panel_page, lv_obj_get_y(e.line) + lv_obj_get_style_pad_top(_panel_page, LV_PART_MAIN) + lv_obj_get_height(e.line) / 2 - _side / 2, LV_ANIM_OFF);
        }
        _panel_at = lv_obj_get_scroll_y(_panel_page);
    } else if (begins) {
        _panel_at = 0;
    }
    if (held && is_whole(held)) {
        _panel_at += scroll_back(_panel_page, held, held_at);
    }
}

// On a wide screen: what it is about on the left, and all that can be done as rows on the right
void SceneView::show_beside(const Panel &panel, int shown, double value, const std::string &view)
{
    const Whole *under = under_finger();    // As in show_panel
    const lv_obj_t *held = under ? under->place : nullptr;
    const int held_at = held ? top_of(held) : 0;
    const bool any = !panel.entries.empty();
    const bool nothing = panel.title.empty() && panel.text.empty() && panel.image.empty();
    const int margin = _side / 24, left = !any ? _width : nothing ? margin : _width * 42 / 100;
    lv_obj_set_size(_about, left, _side);
    set_hidden(_about, nothing);
    _column->place(left, _width - left - margin, _side);
    for (Whole &one : _wholes) {            // As in build_entries
        one.which = -1;
    }
    std::vector<lv_obj_t *> boxes;
    const int room = _column->room();
    for (const PanelEntry &entry : panel.entries) {
        const int which = whole_of(panel, entry);
        boxes.push_back(which < 0 ? nullptr : build_whole(panel, which, _column->root(), room));
    }
    for (const Whole &one : _wholes) {
        if (one.which >= 0) {
            lv_obj_set_width(one.box, room);
            lv_obj_set_width(one.place, std::min(room, _side));
            show_whole(one, panel, shown, value, view);
        }
    }
    drop_wholes(false);                     // First: where the list is scrolled to depends on what is in it
    _column->show(panel.entries, shown, panel.editing, value, boxes, held && is_whole(held));
    if (held && is_whole(held)) {
        _column->keep_at(held, held_at);
    }
    lv_obj_set_style_text_opa(_about, panel.editing ? LV_OPA_50 : LV_OPA_COVER, 0);
    picture(panel.image);
    const std::string about = panel.image + "\n" + panel.title + "\n" + panel.text + (any ? "" : "\n");
    if (about != _panel_about) {
        _panel_about = about;
        lv_label_set_text(_about_title, panel.title.c_str());
        lv_label_set_text(_about_text, panel.text.c_str());
        lay_out_about();
    }
    _column->has_text(!_is_cut);
}

// The picture gets half of the height, the title up to three lines, and the text what is left
void SceneView::lay_out_about()
{
    // The picture gives way to words that have to be read
    const auto *ready = _has_to_be_read ? nullptr : static_cast<const lv_image_dsc_t *>(lv_image_get_src(_about_picture));
    set_hidden(_about_picture, !ready);
    set_hidden(_about_why, true);
    lv_obj_update_layout(_about);
    const int wide = lv_obj_get_content_width(_about), high = lv_obj_get_content_height(_about);
    int room = high;
    if (ready && ready->header.w > 0 && ready->header.h > 0) {
        const int w = ready->header.w, h = ready->header.h;
        const int most = high * 55 / 100, fits = std::min(wide * h / w, most);
        lv_obj_set_size(_about_picture, std::max(fits * w / h, 1), std::max(fits, 1));
        room -= fits + panel_gap(_side);
    }
    lay_out_about_words(room);
    if (_has_to_be_read && (_is_cut || _is_cut_by_engine)) {    // Why the answers are dim. The words give way to it
        set_hidden(_about_why, false);
        lv_obj_update_layout(_about);
        lay_out_about_words(room - lv_obj_get_height(_about_why) - panel_gap(_side));
    }
}

void SceneView::lay_out_about_words(int room)
{
    _is_cut = false;
    for (lv_obj_t *l : {_about_title, _about_text}) {
        const bool none = !lv_label_get_text(l)[0];
        set_hidden(l, none);
        if (none) {
            continue;
        }
        const int most = l == _about_title ? 3 : std::max(room / line_height(l), 1);
        uncut(l);
        lv_obj_update_layout(_about);
        if (lv_obj_get_height(l) > most * line_height(l)) {
            cut(l, most);
            _is_cut = true;
            lv_obj_update_layout(_about);
        }
        room -= lv_obj_get_height(l) + panel_gap(_side);
    }
}

void SceneView::lay_out_words(const Value &value)
{
    if (_value_room == Components::Room::Whole) {
        set_hidden(_value_caption, value.caption.empty());
        lv_label_set_text(_value_caption, value.caption.c_str());
        lv_obj_align(_value_caption, LV_ALIGN_CENTER, 0, -_side * 16 / 100);        // Above the reading, which stands in the middle
        lv_obj_align(_tap_icon, LV_ALIGN_CENTER, 0, _side * 2 / 9);
        return;
    }
    if (_value_room == Components::Room::Middle) {
        const int top = _side * 17 / 100;
        cut(_value_title, 1);
        lv_label_set_text(_value_title, value.title.c_str());
        lv_obj_align(_value_title, LV_ALIGN_TOP_MID, 0, value.caption.empty() ? top : top - line_height(_value_caption) / 2);
        set_hidden(_value_caption, value.caption.empty());
        lv_label_set_text(_value_caption, value.caption.c_str());
        lv_obj_align(_value_caption, LV_ALIGN_TOP_MID, 0, top + line_height(_value_title) - line_height(_value_caption) / 2);
        lv_obj_align(_reading, LV_ALIGN_CENTER, 0, _side * 32 / 100);
        lv_obj_align(_tap_icon, LV_ALIGN_CENTER, 0, _side * 42 / 100);
        return;
    }
    lv_obj_align(_value_caption, LV_ALIGN_CENTER, 0, -_side / 11);
    lv_obj_align(_reading, LV_ALIGN_CENTER, 0, _side / 12);
    lv_obj_align(_tap_icon, LV_ALIGN_CENTER, 0, _side * 2 / 9);
    set_hidden(_value_caption, value.caption.empty());
    if (value.caption.empty()) {
        cut(_value_title, 2);
        lv_label_set_text(_value_title, value.title.c_str());
        lv_obj_align(_value_title, LV_ALIGN_CENTER, 0, -_side / 8);
        return;
    }
    lv_label_set_text(_value_caption, value.caption.c_str());
    // The title stands right above it, whether it has one line or two
    uncut(_value_title);
    lv_label_set_text(_value_title, value.title.c_str());
    lv_obj_update_layout(_value_title);
    cut(_value_title, lv_obj_get_height(_value_title) > line_height(_value_title) * 3 / 2 ? 2 : 1);
    lv_obj_align(_value_title, LV_ALIGN_BOTTOM_MID, 0, -(_side / 2 + _side / 11 + line_height(_value_caption) / 2 + _side / 90));
}

void SceneView::show_value(const Value &value, double shown, const std::string &view)
{
    picture(value.image);
    const Components::Room room = room_for(value.shown_as, true);
    // Another value is another thing, and never the old one on its way to this one's place
    lv_obj_t *place = place_on(_value_page, room, room == Components::Room::None ? "" : value.affordance + '\n' + value.subject + '\n' + value.shown_as->component);
    const bool whole = room == Components::Room::Whole;
    set_hidden(_arc, place);
    set_hidden(_reading, whole);
    set_hidden(_value_title, whole);
    if (const std::string words = std::to_string(static_cast<int>(room)) + value.title + '\n' + value.caption; words != _value_words) {
        _value_room = room;
        _value_words = words;               // Not at every turn of the dial
        lay_out_words(value);
    }
    char sign[4];
    const bool has_sign = value.tap && _fonts.icon && _fonts.icon(value.tap->icon.c_str(), sign);
    set_hidden(_tap_icon, !has_sign);
    if (has_sign) {
        lv_label_set_text(_tap_icon, sign);
        lv_obj_set_style_text_color(_tap_icon, lv_color_hex(value.tap->on.value_or(false) ? _colors.accent : _colors.text), 0);
        lv_obj_set_style_opa(_tap_icon, value.tap->enabled ? LV_OPA_COVER : LV_OPA_40, 0);
    }
    const std::string text = reading(value, shown);
    lv_label_set_text(_reading, text.c_str());
    if (place) {
        for (lv_obj_t *dot : _mark_dots) {
            set_hidden(dot, true);
        }
        _mark_places.clear();
        _components->value(place, value, shown, text, view);
        return;
    }
    lv_arc_set_value(_arc, permille(value, shown));
    show_marks(value);
}

// Dots on the way of the arc, where the dial stops
void SceneView::show_marks(const Value &value)
{
    std::vector<int> places;
    for (const double mark : value.marks) {
        places.push_back(permille(value, mark));
    }
    if (places == _mark_places) {
        return;                             // Not at every turn of the dial
    }
    _mark_places = places;
    while (_mark_dots.size() < places.size()) {
        lv_obj_t *dot = plain(_value_page);
        lv_obj_set_size(dot, _side / 60, _side / 60);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(_colors.text), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        _mark_dots.push_back(dot);
    }
    const float radius = static_cast<float>(_side - _side / 23) / 2 - static_cast<float>(_side) / 66;
    for (size_t i = 0; i < _mark_dots.size(); i++) {
        set_hidden(_mark_dots[i], i >= places.size());
        if (i < places.size()) {
            const float angle = (135 + 0.27f * static_cast<float>(places[i])) * 3.14159265f / 180;
            const double right = radius * cosf(angle), down = radius * cosf(angle - 3.14159265f / 2);
            lv_obj_align(_mark_dots[i], LV_ALIGN_CENTER, std::lround(right), std::lround(down));
        }
    }
}

// The picture behind a value; "" for none
void SceneView::picture(const std::string &address)
{
    if (address == _backdrop_address) {
        return;
    }
    lv_image_set_src(_backdrop, nullptr);   // Before the picture is freed
    if (_about_picture) {
        lv_image_set_src(_about_picture, nullptr);
    }
    _backdrop_shown = false;
    _backdrop_picture.reset();
    _backdrop_address = address;
    if (!address.empty()) {
        _backdrop_picture = std::make_unique<Wanted>(_pictures, address, std::max(_side, _width));
    }
    poll();
}

Disc SceneView::bell_at() const
{
    Disc at = bell(_side, _page == _panel_page);
    if (_wide && _page == _panel_page) {
        at.x = at.y = _side / 16;           // The corner is free there
    } else {
        at.x += ((_wide && _page != _message_page ? _scene_width : _width) - _side) / 2;    // As in a square in the middle
    }
    return at;
}

void SceneView::show_waiting(const std::optional<Waiting> &waiting)
{
    set_hidden(_bell, !waiting);
    if (!waiting) {
        return;
    }
    _bell_opens = waiting->opens;
    const Disc at = bell_at();
    lv_obj_set_pos(_bell, at.x - at.radius, at.y - at.radius);
    lv_obj_set_style_bg_color(_bell, lv_color_hex(waiting->urgent ? _colors.danger : _colors.accent), 0);
    char text[4];
    const bool drawn = _fonts.icon && _fonts.icon(waiting->urgent ? "bell-ringing" : "bell", text);
    lv_label_set_text(_bell_icon, drawn ? text : "!");
}

void SceneView::hide_notice()
{
    lv_obj_add_flag(_notice, LV_OBJ_FLAG_HIDDEN);
}

void SceneView::show_notice(const std::optional<Notice> &notice)
{
    if (!notice && !_notice_opens.empty()) {
        hide_notice();                      // There is nothing to open any more
    }
    if (!notice || notice->id == _noticed) {
        return;
    }
    _noticed = notice->id;
    _notice_since = lv_tick_get();
    _notice_opens = notice->opens;
    const bool opens = !notice->opens.empty();
    char icon[4];
    const bool drawn = opens && _fonts.icon && _fonts.icon("bell", icon);
    lv_label_set_text(_notice_icon, drawn ? icon : "");
    set_hidden(_notice_icon, !drawn);
    // Filled, it is something to press; with only an edge, something to read
    lv_obj_set_style_bg_color(_notice, lv_color_hex(opens ? _colors.accent : _colors.surface), 0);
    lv_obj_set_style_text_color(_notice_text, lv_color_hex(opens ? 0x000000 : _colors.text), 0);
    lv_obj_set_style_text_color(_notice_icon, lv_color_hex(opens ? 0x000000 : _colors.text), 0);
    lv_label_set_text(_notice_text, notice->text.c_str());
    lv_obj_set_style_border_color(_notice, lv_color_hex(notice->ok ? _colors.accent : _colors.danger), 0);
    lv_obj_remove_flag(_notice, LV_OBJ_FLAG_HIDDEN);
}

void SceneView::poll()
{
    _gallery->poll();
    if (_page == _panel_page && !_wide && !_panel_whole) {
        const int at = lv_obj_get_scroll_y(_panel_page);
        if (at >= panel_row(_side)) {
            _panel_scrolled = true;
        } else if (_panel_scrolled && at <= 0 && !lv_obj_is_scrolling(_panel_page)) {
            _panel_whole = true;
            lay_out_panel();
        }
    }
    if (_backdrop_picture && !_backdrop_shown) {
        if (const lv_image_dsc_t *ready = _backdrop_picture->ready()) {
            _backdrop_shown = true;
            if (_wide && _page == _panel_page) {
                lv_image_set_src(_about_picture, ready);
                lay_out_about();
            } else {
                lv_image_set_src(_backdrop, ready);
            }
        }
    }
    if (!lv_obj_has_flag(_notice, LV_OBJ_FLAG_HIDDEN) && lv_tick_elaps(_notice_since) >= (_notice_opens.empty() ? NOTICE_MS : NOTICE_OPENS_MS)) {
        hide_notice();
    }
}

} // namespace xlinx
