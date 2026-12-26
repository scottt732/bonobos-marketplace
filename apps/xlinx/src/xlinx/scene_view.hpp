// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/scene_view.hpp
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "lvgl.h"
#include "xlinx/gallery_view.hpp"
#include "xlinx/scene_layout.hpp"

namespace xlinx {

// The fonts to draw with. NULL: the theme's.
struct Fonts {
    const lv_font_t *small = nullptr;       // About 18
    const lv_font_t *normal = nullptr;      // About 24
    const lv_font_t *large = nullptr;       // About 34
    // Pictures, for a device that says "icons": true, such as those of xlinx_icons. NULL: words only
    const lv_font_t *icons = nullptr;       // About 32
    const lv_font_t *icons_large = nullptr; // About 44
    bool (*icon)(const char *name, char text[4]) = nullptr;     // What to write in them, or false if there is none
};

// What to draw in, as 0xRRGGBB
struct Colors {
    uint32_t text = 0xFFFFFF;
    uint32_t quiet = 0xC4C8D2;              // What matters less. Also read over a dimmed picture, so not too dark.
    uint32_t accent = 0x3D9BFF;
    uint32_t surface = 0x1C1D24;            // Under a row or a notice
    uint32_t idle = 0x2B2D35;               // Around the black logo of waiting()
    uint32_t danger = 0xFF5A5F;
};

// What a person did, for the engine
struct Input {
    void (*turn)(int steps);
    void (*gesture)(const char *name, const char *target);  // target may be ""
};

// A whole scene: one of these, what is selected, and perhaps something to say
struct Scene {
    std::optional<Gallery> gallery;
    std::optional<Rows> rows;
    std::optional<Panel> panel;
    std::optional<Value> value;
    std::optional<Notice> notice;
    std::optional<Waiting> waiting;
    bool unreadable = false;                // Something came that can't be shown: DeviceState::unreadable
    int shown = -1;
    double shown_value = 0;
};

// Draws any scene on a round screen, and turns touches on it into input. Call everything on the LVGL task.
// `side` is the screen's height, and its width too unless `width` says otherwise: then the scene is as wide as that.
class SceneView {
public:
    SceneView(lv_obj_t *screen, Pictures pictures, Fonts fonts, Input input, int side, Colors colors = {}, int width = 0);
    ~SceneView();
    SceneView(const SceneView &) = delete;
    SceneView &operator=(const SceneView &) = delete;

    void show(const Scene &scene);
    // For when there is no scene. show() itself says so if one can't be shown.
    // With an address, a QR code of it is between the two; the title is then where a round screen is narrow, so keep
    // it to two short words. Without LV_USE_QRCODE only the words are shown.
    void message(const char *title, const char *text, const char *address = nullptr);
    // The same with the logo behind it: there is nothing to show yet, but it is alive
    void waiting(const char *title, const char *text);
    // What is wrong and what helps, which may be a few lines
    void trouble(const char *title, const char *help);
    void poll();
    // For a view that is a part of something else: no background, and no logo
    void see_through();

private:
    static void on_event(lv_event_t *event);
    void tapped(lv_point_t point);
    void only(lv_obj_t *page);
    bool code(const char *address);
    void show_rows(const Rows &rows, int shown);
    void show_panel(const Panel &panel, int shown);
    void lay_out_words(const Value &value);
    void show_value(const Value &value, double shown);
    void show_notice(const std::optional<Notice> &notice);
    void show_waiting(const std::optional<Waiting> &waiting);
    void hide_notice();
    bool tapped_over(lv_point_t point);
    EntryLook look_of(const PanelEntry &entry) const;
    void build_entries(const Panel &panel);
    void lay_out_panel();
    void lay_out_text();
    void drop_idle();
    void picture(const std::string &address);

    lv_obj_t *_screen;
    Pictures _pictures;
    Fonts _fonts;
    Input _input;
    int _side, _width;
    Colors _colors;

    lv_obj_t *_idle;                        // The logo, behind the pages
    lv_draw_buf_t *_mark = nullptr;

    lv_obj_t *_gallery_page, *_rows_page, *_panel_page, *_value_page, *_message_page;
    std::unique_ptr<GalleryView> _gallery;

    lv_obj_t *_prompt, *_band, *_empty;
    lv_obj_t *_rows[2 * ROWS_EACH_SIDE + 1];
    bool _can_choose = false;               // There is a row in the middle

    lv_obj_t *_panel_title, *_panel_text;
    struct Entry {
        lv_obj_t *line, *row, *label, *dot, *about, *icon;
        PanelEntry is;
        EntryLook look;
    };
    std::vector<Entry> _entries;
    static bool reads_only(const Entry &e);
    bool fit_reading(Entry &e);             // True if it is as high as it wasn't
    std::string _panel_about;               // To keep the scroll position while it is about the same thing
    bool _panel_scrolled = false;           // Someone has seen the entries that follow
    bool _panel_whole = false;              // So its text may take their place

    lv_obj_t *_backdrop, *_arc, *_value_title, *_reading;
    std::string _backdrop_address;
    void *_backdrop_picture = nullptr;
    bool _backdrop_shown = false;

    lv_obj_t *_message_title, *_message_text;
    lv_obj_t *_code = nullptr;              // Once a message had an address

    lv_obj_t *_value_caption, *_tap_icon;
    std::string _value_words;               // What the title and the line below it were laid out for
    lv_obj_t *_bell, *_bell_icon;
    std::string _bell_opens;                // What a tap on it is for, while it is there

    lv_obj_t *_notice, *_notice_icon, *_notice_text;
    std::string _notice_opens;
    std::optional<uint32_t> _notice_gone;   // When one that could be tapped went away
    std::string _noticed;                   // The last notice shown
    uint32_t _notice_since = 0;
    lv_obj_t *_page = nullptr;
};

} // namespace xlinx
