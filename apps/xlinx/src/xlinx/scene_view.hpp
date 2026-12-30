// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/scene_view.hpp
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "lvgl.h"
#include "xlinx/components.hpp"
#include "xlinx/gallery_view.hpp"
#include "xlinx/look.hpp"
#include "xlinx/row_list.hpp"
#include "xlinx/scene_layout.hpp"

namespace xlinx {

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
    double shown_value = 0;                 // Of the value scene, or of the entry that is being changed
    std::string view = {};                  // DeviceState::view
};

// Draws any scene on a round screen, and turns touches on it into input. Call everything on the LVGL task.
// `side` is the screen's height, and its width too unless `width` says otherwise: then the scene is as wide as that. A
// screen that is clearly wider than high has what can be done as rows on the right, and what it is about on the left.
class SceneView {
public:
    SceneView(lv_obj_t *screen, Pictures pictures, Fonts fonts, Input input, int side, Colors colors = {}, int width = 0);
    ~SceneView();
    SceneView(const SceneView &) = delete;
    SceneView &operator=(const SceneView &) = delete;

    // Who draws what an app would like to be drawn as a component. It has to live as long as this.
    void draw_with(Components *components) { _components = components; }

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
    // Of what show() has drawn: it is a panel with something that has to be read first, and all of its title and text is
    // there, if perhaps to be scrolled to, with no notice over it. That can change until the next show(), so ask after
    // each poll(). Tell the link which view that is: LinkState::shows_all_of.
    bool shows_all_text() const;
    // Before a push or a key is sent that uses the highlighted entry. False: a notice lay over words that have to be read.
    // That has only taken it away, as a tap on an entry does, and nothing is to be sent.
    bool uncovered();
    // For a view that is a part of something else: no background, and no logo
    void see_through();

private:
    struct Whole {
        std::string id;
        lv_obj_t *box = nullptr, *name = nullptr, *place = nullptr, *part = nullptr;
        int which = -1;                     // Of the panel's `together`. -1: not on the page now
    };
    static void on_event(lv_event_t *event);
    void tapped(lv_point_t point);
    void only(lv_obj_t *page);
    bool code(const char *address);
    void show_rows(const Rows &rows, int shown);
    Components::Room room_for(const std::optional<ShownAs> &shown_as, bool there);
    lv_obj_t *place_on(lv_obj_t *page, Components::Room room, const std::string &what);
    void show_panel(const Panel &panel, int shown, double value, const std::string &view);
    int whole_of(const Panel &panel, const PanelEntry &entry) const;
    // `which`: of the panel's `together`, as in Whole
    lv_obj_t *build_whole(const Panel &panel, int which, lv_obj_t *page, int width);
    void drop_wholes(bool all);             // Those that aren't on the page now
    const Whole *under_finger() const;      // Null: there is none, or no finger is on one
    bool is_whole(const lv_obj_t *place) const;     // Still
    bool show_whole(const Whole &one, const Panel &panel, int shown, double value, const std::string &view);
    bool is_drawn(const lv_obj_t *obj) const;
    void show_beside(const Panel &panel, int shown, double value, const std::string &view);
    void show_column(const std::vector<PanelEntry> *entries);
    void lay_out_about();
    void lay_out_about_words(int room);
    Disc bell_at() const;
    void lay_out_words(const Value &value);
    void show_value(const Value &value, double shown, const std::string &view);
    void show_marks(const Value &value);
    void show_notice(const std::optional<Notice> &notice);
    void show_waiting(const std::optional<Waiting> &waiting);
    void hide_notice();
    bool tapped_over(lv_point_t point);
    bool is_covered() const;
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
        lv_obj_t *line, *row, *label, *dot, *about, *icon, *says;
        lv_obj_t *fill = nullptr;           // Only where a range is
        PanelEntry is;
        EntryLook look;
        int whole = -1;                     // The one of the panel's `together` that it is drawn in: then it has no row
    };
    std::vector<Whole> _wholes;
    std::vector<Entry> _entries;
    static bool reads_only(const Entry &e);
    bool fit_reading(Entry &e);             // True if it is as high as it wasn't
    bool lay_out_row(Entry &e);             // One in a panel with values. True if it is as high as it wasn't
    bool _panel_values = false;             // Entries say how they are now
    std::string _panel_about;               // To keep the scroll position while it is about the same thing
    bool _is_cut_by_engine = false;
    bool _has_to_be_read = false;           // An entry is `read_first`: then nothing of the text is cut if it can be helped
    bool _is_cut = false;                   // On a wide screen, where the text doesn't scroll
    int _panel_shown = -1;                  // The entry that was highlighted last
    std::string _panel_on;                  // Its id, and its value while it is being changed
    int _panel_at = 0;                      // Where the page was scrolled to for it. Elsewhere: by a finger
    bool _panel_scrolled = false;           // Someone has seen the entries that follow
    bool _panel_whole = false;              // So its text may take their place

    bool _wide;                             // Room for a column beside the scene
    int _scene_width = 0;                   // What the column leaves for it
    std::unique_ptr<RowList> _column;
    lv_obj_t *_about = nullptr, *_about_picture = nullptr, *_about_title = nullptr, *_about_text = nullptr, *_about_why = nullptr;

    lv_obj_t *_backdrop, *_arc, *_value_title, *_reading;
    std::vector<lv_obj_t *> _mark_dots;     // As many as a value has had at most
    std::vector<int> _mark_places;          // Where those that are shown are, of 1000
    Components *_components = nullptr;
    lv_obj_t *_place = nullptr;             // Where they draw, while they do
    std::string _placed;                    // What for
    Components::Room _value_room = Components::Room::None;      // How the words around it were laid out

    std::string _backdrop_address;
    std::unique_ptr<Wanted> _backdrop_picture;
    bool _backdrop_shown = false;

    lv_obj_t *_message_title, *_message_text;
    lv_obj_t *_code = nullptr;              // Once a message had an address

    lv_obj_t *_value_caption, *_tap_icon;
    std::string _value_words;               // What the title and the line below it were laid out for
    lv_obj_t *_bell, *_bell_icon;
    std::string _bell_opens;                // What a tap on it is for, while it is there

    lv_obj_t *_notice, *_notice_icon, *_notice_text;
    std::string _notice_opens;
    std::string _noticed;                   // The last notice shown
    uint32_t _notice_since = 0;
    lv_obj_t *_page = nullptr;
};

} // namespace xlinx
