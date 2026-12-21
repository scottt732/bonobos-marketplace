#include <cmath>
#include <cstdio>
#include <cstring>
#include "lock.hpp"
#include "ui.hpp"

using lock::Event;
using lock::Lock;
using lock::NUMBERS;

namespace {

// The screen is round and 466 px across. Everything is drawn around its middle.
constexpr float BEZEL = 233, GROOVE = 216, RIM = 210, KNURL = 196, FACE = 192, HUB = 80, CAP = 64;
constexpr float NUMBER_AT = 132, NUMBER_HEIGHT = 28;    // Clear of the long ticks, which end at 162
constexpr uint32_t COLOR_PAINT = 0xF2F2EE, COLOR_MARK = 0xD3352B, COLOR_OPEN = 0x3CC46B;
// Two short buzzes from the motor, so they feel unlike a detent's click
constexpr uint16_t BUZZ[] = {45, 60, 45};
// Our own: rising, with a pause before the last, high note
constexpr bos_tone_t JINGLE[] = {{523, 110}, {659, 110}, {784, 110}, {1047, 160}, {0, 60}, {1319, 420}};

struct Settings {
    std::array<int, 3> combination{};
    bool simplified = true, authentic = false, training = false;
};

Settings s_settings;    // Saved
Lock s_lock({0, 0, 0}, {});
lv_obj_t *s_dial, *s_mark;
lv_draw_buf_t *s_pictures[3];
lv_obj_t *s_boxes[3];
int s_selected;

int wrap(int number)
{
    return ((number % NUMBERS) + NUMBERS) % NUMBERS;
}

void rebuild_lock()
{
    // Lock counts clockwise steps up. On the face, clockwise brings lower numbers to the mark, so the lock
    // works on the negated numbers: its dial d shows face number -d.
    std::array<int, 3> negated{};
    for (int i = 0; i < 3; i++) {
        negated[i] = wrap(-s_settings.combination[i]);
    }
    s_lock = Lock(negated, {s_settings.simplified, s_settings.authentic});
}

// Drawing

struct Point {
    float x, y;
};

lv_point_precise_t at(Point p)
{
    return {static_cast<lv_value_precise_t>(p.x), static_cast<lv_value_precise_t>(p.y)};
}

// A disc, lit from above: `top` at its top edge, `bottom` at its bottom
void disc(lv_layer_t *layer, Point c, float r, uint32_t top, uint32_t bottom, int shadow = 0)
{
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.radius = LV_RADIUS_CIRCLE;
    rect.bg_opa = LV_OPA_COVER;
    rect.bg_color = lv_color_hex(top);
    rect.bg_grad.dir = LV_GRAD_DIR_VER;
    rect.bg_grad.stops_count = 2;
    rect.bg_grad.stops[0] = {lv_color_hex(top), LV_OPA_COVER, 0};
    rect.bg_grad.stops[1] = {lv_color_hex(bottom), LV_OPA_COVER, 255};
    if (shadow) {
        rect.shadow_color = lv_color_black();
        rect.shadow_opa = LV_OPA_70;
        rect.shadow_width = shadow;
        rect.shadow_offset_y = shadow / 3;
    }
    const lv_area_t area = {static_cast<int32_t>(lroundf(c.x - r)), static_cast<int32_t>(lroundf(c.y - r)),
                            static_cast<int32_t>(lroundf(c.x + r)) - 1, static_cast<int32_t>(lroundf(c.y + r)) - 1};
    lv_draw_rect(layer, &rect, &area);
}

void line(lv_layer_t *layer, Point a, Point b, uint32_t color, int width, lv_opa_t opa = LV_OPA_COVER)
{
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = lv_color_hex(color);
    dsc.width = width;
    dsc.opa = opa;
    dsc.round_start = dsc.round_end = 1;
    dsc.p1 = at(a);
    dsc.p2 = at(b);
    lv_draw_line(layer, &dsc);
}

// Digits as strokes, in a box 0.6 wide and 1 high, y down. Strokes keep them sharp at any angle.
struct Stroke {
    const float (*points)[2];
    int count;
};
constexpr float D0[][2] = {{0.30f, 0}, {0.48f, 0.06f}, {0.58f, 0.25f}, {0.60f, 0.5f}, {0.58f, 0.75f}, {0.48f, 0.94f},
                           {0.30f, 1}, {0.12f, 0.94f}, {0.02f, 0.75f}, {0, 0.5f}, {0.02f, 0.25f}, {0.12f, 0.06f},
                           {0.30f, 0}};
constexpr float D1[][2] = {{0.12f, 0.2f}, {0.36f, 0}, {0.36f, 1}};
constexpr float D2[][2] = {{0.03f, 0.22f}, {0.12f, 0.06f}, {0.30f, 0}, {0.48f, 0.06f}, {0.57f, 0.22f},
                           {0.54f, 0.40f}, {0.38f, 0.57f}, {0.02f, 1}, {0.60f, 1}};
constexpr float D3[][2] = {{0.04f, 0.13f}, {0.18f, 0.02f}, {0.38f, 0}, {0.53f, 0.08f}, {0.56f, 0.24f},
                           {0.47f, 0.40f}, {0.26f, 0.47f}, {0.47f, 0.53f}, {0.59f, 0.68f}, {0.57f, 0.86f},
                           {0.42f, 0.98f}, {0.22f, 1}, {0.02f, 0.89f}};
constexpr float D5[][2] = {{0.56f, 0}, {0.10f, 0}, {0.05f, 0.45f}, {0.22f, 0.38f}, {0.40f, 0.39f}, {0.55f, 0.49f},
                           {0.60f, 0.68f}, {0.55f, 0.88f}, {0.38f, 1}, {0.18f, 1}, {0.02f, 0.90f}};
constexpr Stroke DIGITS[] = {{D0, 13}, {D1, 3}, {D2, 9}, {D3, 13}, {}, {D5, 11}};
constexpr float DIGIT_WIDTH = 0.6f, DIGIT_GAP = 0.2f;

// Draws `text` upright toward the rim, centred on `c`, at `angle` (radians clockwise from the top)
void number(lv_layer_t *layer, Point c, float angle, const char *text)
{
    const Point right = {cosf(angle), sinf(angle)}, down = {-sinf(angle), cosf(angle)};
    const int count = static_cast<int>(strlen(text));
    const float h = NUMBER_HEIGHT, width = (count * DIGIT_WIDTH + (count - 1) * DIGIT_GAP) * h;
    for (int pass = 0; pass < 2; pass++) {      // First a shadow, as if the paint sat in an engraving
        const Point shift = pass ? Point{0, 0} : Point{1.2f, 1.8f};
        for (int i = 0; i < count; i++) {
            const Stroke &digit = DIGITS[text[i] - '0'];
            const float left = -width / 2 + i * (DIGIT_WIDTH + DIGIT_GAP) * h;
            auto place = [&](const float p[2]) {
                const float u = left + p[0] * h, v = (p[1] - 0.5f) * h;
                return Point{c.x + shift.x + u * right.x + v * down.x, c.y + shift.y + u * right.y + v * down.y};
            };
            for (int k = 1; k < digit.count; k++) {
                line(layer, place(digit.points[k - 1]), place(digit.points[k]), pass ? COLOR_PAINT : 0x000000, 4,
                     pass ? LV_OPA_COVER : LV_OPA_60);
            }
        }
    }
}

// The lock is drawn once, as pictures: a fixed bezel, the dial, which turns as a picture, and the knob on
// top. Numbers go up clockwise around the face, as on a locker: 5 is right of 0, 35 left of it. Turning
// clockwise turns the face with the hand, which brings lower numbers to the mark.

Point centre(lv_event_t *e)
{
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &area);
    return {(area.x1 + area.x2 + 1) / 2.0f, (area.y1 + area.y2 + 1) / 2.0f};
}

Point polar(Point c, float angle, float r)
{
    return {c.x + sinf(angle) * r, c.y - cosf(angle) * r};
}

void draw_bezel(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    const Point c = centre(e);
    disc(layer, c, BEZEL, 0xE6E9EC, 0x4E545B);          // Polished steel
    disc(layer, c, GROOVE, 0x30343A, 0xB9BEC4);         // Its inner bevel, lit from the other side
}

// At 0 under the mark; the picture is turned for the rest
void draw_dial(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    const Point c = centre(e);
    disc(layer, c, RIM, 0x5A6068, 0x23262B);            // The knurled edge
    for (int i = 0; i < 120; i++) {
        const float a = i * 2 * static_cast<float>(M_PI) / 120;
        line(layer, polar(c, a, KNURL), polar(c, a, RIM - 1), (i & 1) ? 0x9AA0A8 : 0x15171A, 3);
    }
    disc(layer, c, FACE, 0x1E2024, 0x08090A);           // Satin black face
    for (int n = 0; n < NUMBERS; n++) {
        const float a = n * 2 * static_cast<float>(M_PI) / NUMBERS;
        const bool five = n % 5 == 0;
        line(layer, polar(c, a, FACE - 6), polar(c, a, FACE - (five ? 30 : 18)), COLOR_PAINT, five ? 5 : 3);
        if (five) {
            char text[4];
            snprintf(text, sizeof(text), "%d", n);
            number(layer, polar(c, a, NUMBER_AT), a, text);
        }
    }
}

// A raised boss with a dished cap, and its shadow on the face
void draw_knob(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    const Point c = centre(e);
    disc(layer, c, HUB, 0xEDEFF1, 0x5C626A, 36);
    disc(layer, c, CAP, 0x737981, 0xE2E5E8);
}

// The mark on the bezel, pointing down at the dial
void draw_mark(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_current_target_obj(e), &area);
    const uint32_t mark = s_lock.is_open() ? COLOR_OPEN : COLOR_MARK;
    const Point tip = {(area.x1 + area.x2 + 1) / 2.0f, static_cast<float>(area.y2)};
    for (int32_t x = area.x1; x <= area.x2; x++) {
        line(layer, tip, {static_cast<float>(x), static_cast<float>(area.y1)}, mark, 2);
    }
}

// A fast spin moves further, so a lap takes a moment; a slow one moves one number a detent
int accelerate(int steps, uint32_t &last, int &direction)
{
    const uint32_t gap = lv_tick_elaps(last);
    last = lv_tick_get();
    const int now = steps > 0 ? 1 : -1;
    const bool same = now == direction;
    direction = now;
    if (!same) {
        return steps;
    }
    return steps * (gap < 30 ? 4 : gap < 70 ? 2 : 1);
}

void turn(int steps)
{
    if (!s_dial) {
        return;
    }
    static uint32_t last;
    static int direction;
    const bool was_open = s_lock.is_open();
    const Event event = s_lock.turn(accelerate(steps, last, direction));
    lv_image_set_rotation(s_dial, s_lock.dial() * 3600 / NUMBERS);
    if (s_lock.is_open() != was_open) {
        lv_obj_invalidate(s_mark);
    }
    if (event == Event::Opened) {
        bos_tones(JINGLE, std::size(JINGLE));
    } else if (s_settings.training && s_lock.on_target()) {
        bos_buzz(BUZZ, std::size(BUZZ));
    }
}

// Draws `draw` once into a picture `size` across, in the middle of the screen. Touches go through it, so
// the gestures that leave the app still work.
lv_obj_t *picture(lv_obj_t *screen, int size, lv_event_cb_t draw, lv_color_format_t format, int slot)
{
    lv_obj_t *canvas = bos_ui_plain(screen);
    lv_obj_set_size(canvas, size, size);
    lv_obj_center(canvas);
    lv_obj_add_event_cb(canvas, draw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_update_layout(canvas);
    s_pictures[slot] = lv_snapshot_create_draw_buf(canvas, format);
    if (s_pictures[slot] && lv_snapshot_take_to_draw_buf(canvas, format, s_pictures[slot]) != LV_RESULT_OK) {
        lv_draw_buf_destroy(s_pictures[slot]);
        s_pictures[slot] = nullptr;
    }
    lv_obj_delete(canvas);
    lv_obj_t *image = lv_image_create(screen);
    lv_obj_remove_flag(image, LV_OBJ_FLAG_CLICKABLE);
    if (s_pictures[slot]) {
        lv_image_set_src(image, s_pictures[slot]);
    }
    lv_obj_center(image);
    lv_image_set_pivot(image, size / 2, size / 2);
    return image;
}

void build_screen(lv_obj_t *screen)
{
    ui::black(screen);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    picture(screen, static_cast<int>(2 * BEZEL), draw_bezel, LV_COLOR_FORMAT_RGB565, 0);
    s_dial = picture(screen, static_cast<int>(2 * RIM), draw_dial, LV_COLOR_FORMAT_ARGB8888, 1);
    picture(screen, static_cast<int>(2 * (HUB + 28)), draw_knob, LV_COLOR_FORMAT_ARGB8888, 2);
    s_mark = bos_ui_plain(screen);
    lv_obj_remove_flag(s_mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_mark, 27, static_cast<int>(BEZEL - RIM));
    lv_obj_align(s_mark, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_add_event_cb(s_mark, draw_mark, LV_EVENT_DRAW_MAIN, nullptr);
    lv_image_set_rotation(s_dial, s_lock.dial() * 3600 / NUMBERS);
}

void reset_screen()
{
    if (s_dial) {
        lv_image_set_rotation(s_dial, s_lock.dial() * 3600 / NUMBERS);
        lv_obj_invalidate(s_mark);
    }
}

// The shelf

void show_boxes()
{
    for (int i = 0; i < 3; i++) {
        if (!s_boxes[i]) {
            continue;
        }
        char text[8];
        snprintf(text, sizeof(text), "%02d", s_settings.combination[i]);
        ui::set_button_text(s_boxes[i], text);
        lv_obj_set_style_border_width(s_boxes[i], i == s_selected ? 3 : 0, LV_PART_MAIN);
    }
}

void save()
{
    const char *const NAMES[] = {"first", "second", "third"};
    for (int i = 0; i < 3; i++) {
        bos_set_int(bos_self, NAMES[i], s_settings.combination[i]);
    }
    bos_set_int(bos_self, "simplified", s_settings.simplified);
    bos_set_int(bos_self, "authentic", s_settings.authentic);
    bos_set_int(bos_self, "training", s_settings.training);
}

// A change on the shelf counts at once, from the start of a new try
void changed()
{
    rebuild_lock();
    reset_screen();
}

void menu_turn(int steps)
{
    if (s_boxes[s_selected]) {
        static uint32_t last;
        static int direction;
        s_settings.combination[s_selected] = wrap(s_settings.combination[s_selected] + accelerate(steps, last, direction));
        show_boxes();
        changed();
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
        changed();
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
    s_selected = 0;
    lv_obj_add_event_cb(page, [](lv_event_t *) {
        for (lv_obj_t *&box : s_boxes) {
            box = nullptr;
        }
        save();     // Written once as the shelf closes, not at every detent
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

    add_switch(column, "Simplified", &s_settings.simplified);
    add_switch(column, "Authentic", &s_settings.authentic);
    add_switch(column, "Training", &s_settings.training);
    bos_ui_note(column, "Simplified: right, left, right. Authentic: two laps right to the first, left past it "
                        "once to the second, right to the third.");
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
    s_dial = s_mark = nullptr;     // The screen and its pictures' objects are gone
    for (lv_draw_buf_t *&buf : s_pictures) {
        if (buf) {
            lv_draw_buf_destroy(buf);
            buf = nullptr;
        }
    }
}

} // namespace

extern "C" const bos_app_t bos_app = {
    .start = start, .open = open, .close = close, .pause = nullptr, .resume = nullptr,
    .back = nullptr, .turn = turn, .tick_ms = 0, .tick = nullptr, .busy = nullptr,
};
