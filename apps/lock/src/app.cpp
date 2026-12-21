#include <cmath>
#include <cstdio>
#include "lock.hpp"
#include "ui.hpp"

using lock::Event;
using lock::Lock;
using lock::NUMBERS;

namespace {

constexpr int FACE = 256, FACE_Y = 116;             // The dial face, and its top
constexpr int SHACKLE = 144, SHACKLE_Y = 56;        // The shackle's width, and its top when locked
constexpr int SHACKLE_RISE = 30;
constexpr int MARKER_Y = FACE_Y - 20;
constexpr uint32_t COLOR_FACE = 0x1C1D24, COLOR_TICK = 0x8E929E, COLOR_METAL = 0x6B7A86;
constexpr uint16_t BUZZ[] = {30};
// Our own: rising, with a pause before the last, high note
constexpr bos_tone_t JINGLE[] = {{523, 110}, {659, 110}, {784, 110}, {1047, 160}, {0, 60}, {1319, 420}};
const char *const FACE_NUMBERS[] = {"0", "5", "10", "15", "20", "25", "30", "35"};

struct Settings {
    std::array<int, 3> combination{};
    bool simplified = true, authentic = false, training = false;
};

Settings s_settings;    // Saved
Settings s_editing;     // On the shelf, until Done
Lock s_lock({0, 0, 0}, {});
lv_obj_t *s_face, *s_shackle, *s_open_label, *s_numbers[3];
lv_obj_t *s_boxes[3];
int s_selected;

int wrap(int number)
{
    return ((number % NUMBERS) + NUMBERS) % NUMBERS;
}

void rebuild_lock()
{
    s_lock = Lock(s_settings.combination, {s_settings.simplified, s_settings.authentic});
}

// The face, drawn turned so that the dial's number is under the marker. Numbers go up clockwise.
void draw_face(lv_event_t *e)
{
    lv_obj_t *face = lv_event_get_current_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_obj_get_coords(face, &area);
    const float cx = (area.x1 + area.x2) / 2.0f, cy = (area.y1 + area.y2) / 2.0f, r = FACE / 2.0f;
    const lv_font_t *font = bos_font(22);
    const int line_height = lv_font_get_line_height(font);
    for (int n = 0; n < NUMBERS; n++) {
        const float angle = (n - s_lock.dial()) * 2 * static_cast<float>(M_PI) / NUMBERS;
        const float sx = sinf(angle), sy = -cosf(angle);
        const bool big = n % 5 == 0;
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init(&line);
        line.color = lv_color_hex(big ? BOS_COLOR_TEXT : COLOR_TICK);
        line.width = big ? 4 : 2;
        line.round_start = line.round_end = 1;
        const float outer = r - 10, inner = r - (big ? 28 : 20);
        line.p1 = {static_cast<lv_value_precise_t>(cx + sx * outer), static_cast<lv_value_precise_t>(cy + sy * outer)};
        line.p2 = {static_cast<lv_value_precise_t>(cx + sx * inner), static_cast<lv_value_precise_t>(cy + sy * inner)};
        lv_draw_line(layer, &line);
        if (big) {
            lv_draw_label_dsc_t label;
            lv_draw_label_dsc_init(&label);
            label.text = FACE_NUMBERS[n / 5];
            label.text_static = 1;
            label.font = font;
            label.color = lv_color_hex(BOS_COLOR_TEXT);
            label.align = LV_TEXT_ALIGN_CENTER;
            const float at = r - 52;
            const int x = static_cast<int>(lroundf(cx + sx * at)), y = static_cast<int>(lroundf(cy + sy * at));
            const lv_area_t box = {x - 30, y - line_height / 2, x + 30, y + line_height / 2};
            lv_draw_label(layer, &label, &box);
        }
    }
}

// A triangle pointing down at the face, drawn with lines from its tip
void draw_marker(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &area);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(BOS_COLOR_ACCENT);
    line.width = 2;
    const lv_value_precise_t tip_x = (area.x1 + area.x2) / 2, tip_y = area.y2;
    for (int32_t x = area.x1; x <= area.x2; x++) {
        line.p1 = {tip_x, tip_y};
        line.p2 = {static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(area.y1)};
        lv_draw_line(layer, &line);
    }
}

void show_locked()
{
    const int count = s_lock.locked_count();
    const std::array<int, 3> numbers = s_lock.locked();
    for (int i = 0; i < 3; i++) {
        char text[8];
        snprintf(text, sizeof(text), i < count ? "%02d" : "__", numbers[i]);
        ui::set_text(s_numbers[i], text);
    }
}

void move_shackle(int32_t from, int32_t to, uint32_t ms, lv_anim_path_cb_t path)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, s_shackle);
    lv_anim_set_values(&anim, from, to);
    lv_anim_set_duration(&anim, ms);
    lv_anim_set_path_cb(&anim, path);
    lv_anim_set_exec_cb(&anim, [](void *obj, int32_t y) { lv_obj_set_y(static_cast<lv_obj_t *>(obj), y); });
    lv_anim_start(&anim);
}

void shake()
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, s_face);
    lv_anim_set_values(&anim, 0, 300);
    lv_anim_set_duration(&anim, 300);
    lv_anim_set_exec_cb(&anim, [](void *obj, int32_t ms) {
        // Three times to either side, 12 px, back in the middle at the end
        const float x = 12 * sinf(ms * 3 * 2 * static_cast<float>(M_PI) / 300);
        lv_obj_set_x(static_cast<lv_obj_t *>(obj), static_cast<int32_t>(lroundf(x)));
    });
    lv_anim_start(&anim);
}

// Back to locked, at once: for a new combination
void reset_screen()
{
    if (!s_face) {
        return;
    }
    lv_anim_delete(s_shackle, nullptr);
    lv_obj_set_y(s_shackle, SHACKLE_Y);
    lv_anim_delete(s_face, nullptr);
    lv_obj_set_x(s_face, 0);
    ui::set_hidden(s_open_label, true);
    show_locked();
    lv_obj_invalidate(s_face);
}

void turn(int steps)
{
    if (!s_face) {
        return;
    }
    const bool was_open = s_lock.is_open();
    const Event event = s_lock.turn(steps);
    lv_obj_invalidate(s_face);
    if (was_open && !s_lock.is_open()) {
        ui::set_hidden(s_open_label, true);
        move_shackle(lv_obj_get_y(s_shackle), SHACKLE_Y, 150, lv_anim_path_ease_in);
    }
    switch (event) {
    case Event::Opened:
        ui::set_hidden(s_open_label, false);
        move_shackle(lv_obj_get_y(s_shackle), SHACKLE_Y - SHACKLE_RISE, 250, lv_anim_path_overshoot);
        bos_tones(JINGLE, std::size(JINGLE));
        break;
    case Event::Failed:
        shake();
        break;
    case Event::Locked:
    case Event::None:
        break;
    }
    show_locked();
    if (s_settings.training && s_lock.on_target()) {
        bos_buzz(BUZZ, std::size(BUZZ));
    }
}

lv_obj_t *dot(lv_obj_t *parent)
{
    lv_obj_t *obj = bos_ui_plain(parent);
    lv_obj_set_size(obj, 6, 6);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_hex(BOS_COLOR_HINT), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    return obj;
}

void build_shackle(lv_obj_t *screen)
{
    constexpr int WIDTH = 22, LEGS = 70;
    s_shackle = bos_ui_plain(screen);
    lv_obj_set_size(s_shackle, SHACKLE, SHACKLE / 2 + LEGS);
    lv_obj_align(s_shackle, LV_ALIGN_TOP_MID, 0, SHACKLE_Y);
    lv_obj_t *arc = lv_arc_create(s_shackle);
    lv_obj_set_size(arc, SHACKLE, SHACKLE);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_arc_set_bg_angles(arc, 180, 360);
    lv_obj_set_style_arc_width(arc, WIDTH, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(COLOR_METAL), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    for (int side = 0; side < 2; side++) {
        lv_obj_t *leg = bos_ui_plain(s_shackle);
        lv_obj_set_size(leg, WIDTH, LEGS);
        lv_obj_set_pos(leg, side ? SHACKLE - WIDTH : 0, SHACKLE / 2);
        lv_obj_set_style_bg_color(leg, lv_color_hex(COLOR_METAL), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(leg, LV_OPA_COVER, LV_PART_MAIN);
    }
}

void build_screen(lv_obj_t *screen)
{
    ui::black(screen);
    build_shackle(screen);      // First, so the face covers its legs

    s_face = bos_ui_plain(screen);
    lv_obj_set_size(s_face, FACE, FACE);
    lv_obj_align(s_face, LV_ALIGN_TOP_MID, 0, FACE_Y);
    lv_obj_set_style_radius(s_face, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_face, lv_color_hex(COLOR_FACE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_face, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_face, lv_color_hex(COLOR_METAL), LV_PART_MAIN);
    lv_obj_set_style_border_width(s_face, 4, LV_PART_MAIN);
    lv_obj_add_event_cb(s_face, draw_face, LV_EVENT_DRAW_MAIN, nullptr);
    s_open_label = bos_ui_label(s_face, bos_font(32), BOS_COLOR_ACCENT);
    lv_label_set_text(s_open_label, "Open");
    lv_obj_center(s_open_label);
    lv_obj_add_flag(s_open_label, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *marker = bos_ui_plain(screen);
    lv_obj_set_size(marker, 25, 18);
    lv_obj_align(marker, LV_ALIGN_TOP_MID, 0, MARKER_Y);
    lv_obj_add_event_cb(marker, draw_marker, LV_EVENT_DRAW_MAIN, nullptr);

    // What is locked in so far: 12 · 34 · __
    lv_obj_t *row = bos_ui_plain(screen);
    lv_obj_set_size(row, 240, LV_SIZE_CONTENT);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, FACE_Y + FACE + 10);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 14, LV_PART_MAIN);
    for (int i = 0; i < 3; i++) {
        if (i) {
            dot(row);
        }
        s_numbers[i] = bos_ui_label(row, bos_font(32), BOS_COLOR_TEXT);
        lv_label_set_text(s_numbers[i], "");
    }
    show_locked();
}

// The shelf

void show_boxes()
{
    for (int i = 0; i < 3; i++) {
        if (!s_boxes[i]) {
            continue;
        }
        char text[8];
        snprintf(text, sizeof(text), "%02d", s_editing.combination[i]);
        ui::set_button_text(s_boxes[i], text);
        lv_obj_set_style_border_width(s_boxes[i], i == s_selected ? 3 : 0, LV_PART_MAIN);
    }
}

void menu_turn(int steps)
{
    if (s_boxes[s_selected]) {
        s_editing.combination[s_selected] = wrap(s_editing.combination[s_selected] + steps);
        show_boxes();
    }
}

void add_switch(lv_obj_t *column, const char *title, bool *value)
{
    lv_obj_t *row = bos_ui_row(column, title, nullptr, [](lv_event_t *e) {
        lv_obj_t *row = lv_event_get_current_target_obj(e);
        lv_obj_t *sw = lv_obj_get_child(row, -1);
        if (!sw || !lv_obj_check_type(sw, &lv_switch_class)) {
            return;
        }
        bool *value = static_cast<bool *>(lv_event_get_user_data(e));
        *value = !*value;
        lv_obj_set_state(sw, LV_STATE_CHECKED, *value);
    }, value);
    lv_obj_t *chevron = lv_obj_get_child(row, -1);
    if (chevron && lv_obj_check_type(chevron, &lv_label_class)) {
        lv_obj_add_flag(chevron, LV_OBJ_FLAG_HIDDEN);   // The switch says what a tap does
    }
    lv_obj_t *sw = lv_switch_create(row);
    lv_obj_set_size(sw, 84, 46);
    lv_obj_set_style_bg_color(sw, lv_color_hex(0x3A3B47), LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, lv_color_hex(BOS_COLOR_ACCENT),
                              static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED);
    lv_obj_remove_flag(sw, LV_OBJ_FLAG_CLICKABLE);      // The whole row is the switch
    lv_obj_set_state(sw, LV_STATE_CHECKED, *value);
}

void fill_menu(lv_obj_t *page)
{
    s_editing = s_settings;
    s_selected = 0;
    lv_obj_add_event_cb(page, [](lv_event_t *) {
        for (lv_obj_t *&box : s_boxes) {
            box = nullptr;
        }
    }, LV_EVENT_DELETE, nullptr);
    lv_obj_t *column = bos_ui_column(page);

    lv_obj_t *boxes = bos_ui_plain(column);
    lv_obj_set_size(boxes, 320, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(boxes, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(boxes, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(boxes, 8, LV_PART_MAIN);
    for (int i = 0; i < 3; i++) {
        if (i) {
            lv_label_set_text(bos_ui_label(boxes, bos_font(28), BOS_COLOR_HINT), "-");
        }
        s_boxes[i] = bos_ui_button(boxes, "", false, [](lv_event_t *e) {
            s_selected = static_cast<int>(ui::tag(e));
            show_boxes();
        }, nullptr);
        ui::set_tag(s_boxes[i], i);
        lv_obj_set_size(s_boxes[i], 84, 64);
        lv_obj_set_style_radius(s_boxes[i], 16, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_boxes[i], lv_color_hex(BOS_COLOR_ACCENT), LV_PART_MAIN);
        lv_obj_set_style_border_opa(s_boxes[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_text_font(lv_obj_get_child(s_boxes[i], 0), bos_font(28), LV_PART_MAIN);
    }
    show_boxes();
    bos_ui_note(column, "Tap a number, then turn to change it.");

    add_switch(column, "Simplified", &s_editing.simplified);
    add_switch(column, "Authentic", &s_editing.authentic);
    add_switch(column, "Training", &s_editing.training);
    bos_ui_note(column, "Simplified: right, left, right. Authentic: two turns right to the first, left past it "
                        "once to the second, right to the third. Training buzzes on the right number.");

    bos_ui_button(column, "Done", false, [](lv_event_t *) {
        s_settings = s_editing;
        const char *const NAMES[] = {"first", "second", "third"};
        for (int i = 0; i < 3; i++) {
            bos_set_int(bos_self, NAMES[i], s_settings.combination[i]);
        }
        bos_set_int(bos_self, "simplified", s_settings.simplified);
        bos_set_int(bos_self, "authentic", s_settings.authentic);
        bos_set_int(bos_self, "training", s_settings.training);
        rebuild_lock();
        reset_screen();
        bos_menu_close(bos_self);
    }, nullptr);
}

void start()
{
    s_settings.combination = {wrap(bos_get_int(bos_self, "first", 0)), wrap(bos_get_int(bos_self, "second", 0)),
                              wrap(bos_get_int(bos_self, "third", 0))};
    s_settings.simplified = bos_get_int(bos_self, "simplified", 1) != 0;
    s_settings.authentic = bos_get_int(bos_self, "authentic", 0) != 0;
    s_settings.training = bos_get_int(bos_self, "training", 0) != 0;
}

void open(lv_obj_t *screen)
{
    rebuild_lock();     // Opening the app starts the dial at 0
    build_screen(screen);
    bos_menu(bos_self, fill_menu, menu_turn);
}

void close()
{
    s_face = s_shackle = s_open_label = nullptr;
    for (lv_obj_t *&number : s_numbers) {
        number = nullptr;
    }
}

} // namespace

extern "C" const bos_app_t bos_app = {
    .start = start, .open = open, .close = close, .pause = nullptr, .resume = nullptr,
    .back = nullptr, .turn = turn, .tick_ms = 0, .tick = nullptr, .busy = nullptr,
};
