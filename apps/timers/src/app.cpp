#include <algorithm>
#include <cstdio>
#include <ctime>
#include "icons.h"
#include "timers.hpp"
#include "ui.hpp"

using namespace timers;

namespace {

enum class Page { List, Pick, Length, One, Ringing };

constexpr uint32_t COLOR_RUN = 0xFF9F2E, COLOR_PAUSED = 0x6B7A86, COLOR_RING = 0xE8453C;
constexpr uint32_t COME_BACK_MS = 10000;
constexpr time_t CLOCK_IS_SET = 1700000000;

Timers s_timers;
Page s_page;
int s_id;               // Shown on Page::One or Page::Ringing
int s_kind, s_seconds;  // Being set
bool s_open, s_front;
uint32_t s_left_at;      // When something else covered a ringing timer
lv_obj_t *s_screen, *s_root, *s_column, *s_ring, *s_time, *s_note, *s_pause;
struct Row {
    int id;
    lv_obj_t *obj, *time;
};
std::vector<Row> s_rows;

int64_t now()
{
    // The tick starts again after 49 days
    static uint32_t s_last;
    static int64_t s_turns;
    const uint32_t tick = lv_tick_get();
    if (tick < s_last) {
        s_turns += int64_t{1} << 32;
    }
    s_last = tick;
    return s_turns + tick;
}

void show(Page page);

void changed()
{
    bos_stay(bos_self, !s_timers.list().empty());
    // Without the time of day, timers can't continue after a restart
    const time_t wall = time(nullptr);
    bos_set_text(bos_self, "timers", wall > CLOCK_IS_SET ? s_timers.save(now(), wall).c_str() : "");
}

lv_obj_t *icon(lv_obj_t *parent, int kind, uint32_t color)
{
    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, &KIND_ICONS[kind]);
    lv_obj_set_style_image_recolor(image, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(image, LV_OBJ_FLAG_CLICKABLE);
    return image;
}

void build_list()
{
    lv_obj_t *title = ui::line(s_root, bos_font(24), BOS_COLOR_TEXT, 200, 62);
    lv_label_set_text(title, "Timers");
    s_column = bos_ui_column(s_root);
    for (const Timer &t : s_timers.list()) {
        lv_obj_t *row = bos_ui_plain(s_column);
        lv_obj_set_size(row, 320, 76);
        lv_obj_set_style_radius(row, 24, LV_PART_MAIN);
        lv_obj_set_style_bg_color(row, lv_color_hex(0x1C1D24), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        ui::set_tag(row, t.id);
        lv_obj_add_event_cb(row, [](lv_event_t *e) {
            s_id = static_cast<int>(ui::tag(e));
            show(Page::One);
        }, LV_EVENT_CLICKED, nullptr);
        lv_obj_t *image = icon(row, t.kind, t.paused_left >= 0 ? COLOR_PAUSED : COLOR_RUN);
        lv_image_set_scale(image, 180);
        lv_obj_align(image, LV_ALIGN_LEFT_MID, 2, 0);
        lv_obj_t *name = bos_ui_label(row, bos_font_text(), BOS_COLOR_TEXT);
        lv_label_set_text(name, KINDS[t.kind].name);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 76, 0);
        lv_obj_t *left = bos_ui_label(row, bos_font(28), BOS_COLOR_TEXT);
        lv_obj_align(left, LV_ALIGN_RIGHT_MID, -18, 0);
        s_rows.push_back({t.id, row, left});
    }
    if (s_timers.list().size() < MAX_TIMERS) {
        bos_ui_button(s_column, "New timer", false, [](lv_event_t *) { show(Page::Pick); }, nullptr);
    } else {
        bos_ui_note(s_column, "No more than 8 at once.");
    }
}

void build_pick()
{
    bos_ui_title(s_root, "New timer", [](lv_event_t *) {
        if (!s_timers.list().empty()) {
            show(Page::List);
        }
    }, nullptr);
    s_column = bos_ui_column(s_root);
    lv_obj_t *grid = bos_ui_plain(s_column);
    lv_obj_set_size(grid, 336, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(grid, 10, LV_PART_MAIN);
    lv_obj_set_style_pad_column(grid, 10, LV_PART_MAIN);
    for (int kind = 0; kind < KIND_COUNT; kind++) {
        lv_obj_t *tile = bos_ui_plain(grid);
        lv_obj_set_size(tile, 104, 112);
        lv_obj_set_style_radius(tile, 24, LV_PART_MAIN);
        lv_obj_set_style_bg_color(tile, lv_color_hex(0x1C1D24), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        ui::set_tag(tile, kind);
        lv_obj_add_event_cb(tile, [](lv_event_t *e) {
            s_kind = static_cast<int>(ui::tag(e));
            s_seconds = std::clamp(bos_get_int(bos_self, KINDS[s_kind].name, KINDS[s_kind].seconds), 5, MAX_SECONDS);
            show(Page::Length);
        }, LV_EVENT_CLICKED, nullptr);
        lv_obj_align(icon(tile, kind, COLOR_RUN), LV_ALIGN_TOP_MID, 0, 6);
        lv_obj_t *name = bos_ui_label(tile, bos_font(16), BOS_COLOR_TEXT);
        lv_label_set_text(name, KINDS[kind].name);
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -8);
    }
}

void build_length()
{
    lv_obj_align(icon(s_root, s_kind, COLOR_RUN), LV_ALIGN_TOP_MID, 0, 72);
    lv_label_set_text(ui::line(s_root, bos_font(24), BOS_COLOR_HINT, 260, 150), KINDS[s_kind].name);
    s_time = ui::line(s_root, bos_font(44), BOS_COLOR_TEXT, 320, 190);
    lv_label_set_text(ui::line(s_root, bos_font_text(), BOS_COLOR_HINT, 300, 250), "Turn to change");
    lv_obj_align(ui::button(s_root, 190, 76, COLOR_RUN, bos_font(28), "Start", [](lv_event_t *) {
        bos_set_int(bos_self, KINDS[s_kind].name, s_seconds);
        s_timers.add(s_kind, s_seconds, now());
        changed();
        show(Page::List);
    }, nullptr), LV_ALIGN_TOP_MID, 0, 296);
}

void add_minutes_button(int y, int x, int width, const char *text, int seconds)
{
    lv_obj_t *btn = ui::button(s_root, width, 60, ui::COLOR_CONTROL, bos_font(22), text, [](lv_event_t *e) {
        s_timers.extend(s_id, static_cast<int>(ui::tag(e)), now());
        changed();
        show(Page::One);
    }, nullptr);
    ui::set_tag(btn, seconds);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, x, y);
}

void build_one(const Timer &t)
{
    s_ring = ui::ring(s_root, COLOR_RUN);
    lv_arc_set_bg_angles(s_ring, 0, 360);
    lv_arc_set_rotation(s_ring, 270);
    lv_obj_align(icon(s_root, t.kind, COLOR_RUN), LV_ALIGN_TOP_MID, 0, 88);
    lv_label_set_text(ui::line(s_root, bos_font_text(), BOS_COLOR_HINT, 220, 162), KINDS[t.kind].name);
    s_time = ui::line(s_root, bos_font(44), BOS_COLOR_TEXT, 270, 190);
    s_note = ui::line(s_root, bos_font(16), BOS_COLOR_HINT, 260, 244);
    add_minutes_button(272, -64, 118, "+1 min", 60);
    s_pause = ui::button(s_root, 118, 60, ui::COLOR_CONTROL, bos_font(22), "", [](lv_event_t *) {
        const Timer *timer = s_timers.find(s_id);
        if (timer) {
            timer->paused_left >= 0 ? s_timers.resume(s_id, now()) : s_timers.pause(s_id, now());
            changed();
        }
    }, nullptr);
    lv_obj_align(s_pause, LV_ALIGN_TOP_MID, 64, 272);
    lv_obj_align(ui::button(s_root, 110, 44, ui::COLOR_CONTROL, bos_font_text(), "Delete", [](lv_event_t *) {
        s_timers.remove(s_id);
        changed();
        show(s_timers.list().empty() ? Page::Pick : Page::List);
    }, nullptr), LV_ALIGN_TOP_MID, 0, 342);
}

void build_ringing(const Timer &t)
{
    lv_obj_set_style_bg_color(s_root, lv_color_hex(0x4A1210), LV_PART_MAIN);
    lv_obj_align(icon(s_root, t.kind, BOS_COLOR_TEXT), LV_ALIGN_TOP_MID, 0, 54);
    lv_label_set_text_fmt(ui::line(s_root, bos_font(28), BOS_COLOR_TEXT, 320, 128), "%s done", KINDS[t.kind].name);
    s_time = ui::line(s_root, bos_font(40), BOS_COLOR_TEXT, 350, 166);
    s_note = ui::line(s_root, bos_font_text(), 0xE8B5B2, 340, 220);
    lv_obj_align(ui::button(s_root, 220, 84, COLOR_RING, bos_font(32), "Stop", [](lv_event_t *) {
        s_timers.remove(s_id);
        changed();
        show(s_timers.list().empty() ? Page::Pick : Page::List);
    }, nullptr), LV_ALIGN_TOP_MID, 0, 256);
    add_minutes_button(356, -66, 118, "+1 min", 60);
    add_minutes_button(356, 66, 118, "+5 min", 300);
}

std::string time_of_day(const tm &local)
{
    char text[16];
    strftime(text, sizeof(text), "%I:%M %p", &local);
    return text[0] == '0' ? text + 1 : text;
}

void refresh()
{
    const int64_t at = now();
    if (s_page == Page::List) {
        for (const Row &row : s_rows) {
            if (const Timer *t = s_timers.find(row.id)) {
                ui::set_text(row.time, clock_text(Timers::left(*t, at)).c_str());
            }
        }
    } else if (s_page == Page::Length) {
        ui::set_text(s_time, clock_text(s_seconds * int64_t{1000}).c_str());
    } else if (const Timer *t = s_timers.find(s_id); t && (s_page == Page::One || s_page == Page::Ringing)) {
        const int64_t left = Timers::left(*t, at);
        const bool paused = t->paused_left >= 0;
        char text[48] = "";
        const time_t wall = time(nullptr), ends = wall + left / 1000;
        tm local;
        localtime_r(&ends, &local);
        if (s_page == Page::One) {
            ui::set_text(s_time, clock_text(left).c_str());
            lv_arc_set_value(s_ring, static_cast<int>(std::clamp<int64_t>(left / t->seconds, 0, 1000)));
            lv_obj_set_style_arc_color(s_ring, lv_color_hex(paused ? COLOR_PAUSED : COLOR_RUN), LV_PART_INDICATOR);
            ui::set_button_text(s_pause, paused ? "Go on" : "Pause");
            if (!paused && wall > CLOCK_IS_SET) {
                snprintf(text, sizeof(text), "Done at %s", time_of_day(local).c_str());
            }
            ui::set_text(s_note, paused ? "Paused" : text);
        } else {
            const std::string ago = ago_text(-left);
            ui::set_text(s_time, -left < 5000 ? ago.c_str() : (ago + " ago").c_str());
            if (wall > CLOCK_IS_SET) {
                snprintf(text, sizeof(text), "Since %s", time_of_day(local).c_str());
            }
            const int more = s_timers.ringing_count(at) - 1;
            ui::set_text(s_note, more > 0 ? (std::string(text) + (text[0] ? ", and " : "And ") + std::to_string(more) + " more").c_str() : text);
        }
    }
}

void show(Page page)
{
    const int64_t at = now();
    const Timer *ringing = s_timers.ringing(at);
    if (ringing) {
        page = Page::Ringing;
        s_id = ringing->id;
    } else if (page == Page::Ringing) {
        page = Page::List;
    }
    const Timer *one = s_timers.find(s_id);
    if (page == Page::One && !one) {
        page = Page::List;
    }
    if (page == Page::List && s_timers.list().empty()) {
        page = Page::Pick;
    }
    if (s_root) {
        lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
        lv_obj_delete_async(s_root);
    }
    s_column = s_ring = s_time = s_note = s_pause = nullptr;
    s_rows.clear();
    s_page = page;
    s_root = ui::page(s_screen);
    switch (page) {
    case Page::List:
        build_list();
        break;
    case Page::Pick:
        build_pick();
        break;
    case Page::Length:
        build_length();
        break;
    case Page::One:
        build_one(*one);
        break;
    case Page::Ringing:
        build_ringing(*ringing);
        break;
    }
    refresh();
}

void start()
{
    char saved[512];
    bos_get_text(bos_self, "timers", "", saved, sizeof(saved));
    s_timers = Timers::load(saved, now(), time(nullptr));
    changed();
}

void open(lv_obj_t *screen)
{
    s_screen = screen;
    s_root = nullptr;
    s_open = s_front = true;
    ui::black(screen);
    show(Page::List);
}

void close()
{
    s_open = s_front = false;
    s_screen = s_root = s_column = s_ring = s_time = s_note = s_pause = nullptr;
    s_rows.clear();
}

bool back()
{
    if (s_page == Page::Length) {
        show(Page::Pick);
    } else if (s_page == Page::One || (s_page == Page::Pick && !s_timers.list().empty())) {
        show(Page::List);
    } else {
        return false;       // A ringing timer goes on, and is here when the app opens again
    }
    return true;
}

void turn_dial(int steps)
{
    if (s_page == Page::Length) {
        s_seconds = turn(s_seconds, steps);
    } else if (s_page == Page::One) {
        s_timers.extend(s_id, steps * 60, now());
        changed();
    } else if (s_column) {
        bos_ui_scroll(s_column, steps);
    }
    refresh();
}

void tick()
{
    const int64_t at = now();
    if (s_timers.announce(at)) {
        s_left_at = static_cast<uint32_t>(at) - COME_BACK_MS;
        if (s_open) {
            show(Page::Ringing);
        }
    }
    const Timer *ringing = s_timers.ringing(at);
    if (s_timers.chime(at)) {
        bos_chime();
    }
    if (!ringing || s_front) {
        s_left_at = static_cast<uint32_t>(at);
    } else if (static_cast<uint32_t>(at) - s_left_at >= COME_BACK_MS) {
        bos_show(bos_self);       // Again and again: a beep alone doesn't say what it is
    }
    if (s_open) {
        refresh();
    }
}

} // namespace

extern "C" const bos_app_t bos_app = {
    .start = start, .open = open, .close = close, .pause = [] { s_front = false; }, .resume = [] { s_front = true; },
    .back = back, .turn = turn_dial, .tick_ms = 200, .tick = tick, .busy = nullptr,
};
