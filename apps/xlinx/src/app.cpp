#include <cstring>
#include <optional>
#include "bonobos.h"
#include "menu_flow.hpp"
#include "menu_page.hpp"
#include "xlinx/scene_view.hpp"

namespace {

constexpr uint32_t SHOW_RETRY_MS = 1000;    // bos_show() refuses while something important is in front

xlinx::Pictures pictures()
{
    return {
        [](const char *address, int side) -> void * { return bos_picture_load(address, side); },
        [](void *p) { return bos_picture_image(static_cast<bos_picture_t *>(p)); },
        [](void *p) { return bos_picture_state(static_cast<bos_picture_t *>(p)) == BOS_PICTURE_FAILED; },
        [](void *p) { bos_picture_free(static_cast<bos_picture_t *>(p)); },
    };
}

xlinx::Fonts fonts()
{
    return {bos_font(20), bos_font(26), bos_font(36), bos_font_icons(32), bos_font_icons(44), bos_icon};
}

// The menu's page has less room
xlinx::Fonts menu_fonts()
{
    return {bos_font(20), bos_font(24), bos_font(30), bos_font_icons(28), bos_font_icons(40), bos_icon};
}

void touched(const char *gesture, const char *target)
{
    bos_xlinx_touch("screen_touch", gesture, target);
}

MenuFlow::Do s_do;                  // As of the last update of the flow

void wake_code();

// From the main screen, which may show something else than the engine has in front
void main_touched(const char *gesture, const char *target)
{
    wake_code();
    if (s_do.may_touch(gesture)) {
        touched(gesture, target);
    }
}

void main_turned(int steps)
{
    wake_code();
    if (s_do.may_turn()) {
        bos_xlinx_turn(steps);
    }
}

#if !LV_USE_QRCODE
#error "This SDK can't draw QR codes, and the view would leave them out without a word. Name a later one in store.json"
#endif

// Where someone learns what xlinx needs. The step is about giving this device its broker
constexpr const char *START = "https://xlinx.net/start", *START_DEVICE = "https://xlinx.net/start?step=device",
                     *START_SHORT = "xlinx.net/start";

constexpr uint32_t CUT_OFF_MS = 5000;

xlinx::SceneView *s_view = nullptr;
std::optional<xlinx::Scene> s_drawn;        // What the main screen shows
uint32_t s_version = 0;
bool s_redraw = false;              // Draw at the next tick whatever the version
bool s_cut_off = false;             // No connection for so long that the last scene gives way to the reason
bool s_says_stuck = false;          // The main screen says that the menu is still open
bool s_front = false;               // Open and not covered by another screen
bool s_came_forward = false;        // This app brought itself to the front for a scene
bool s_scene = false;               // There is a scene to draw, as of the last tick
bool s_dismissed = false;           // Closed or covered by hand while there was one
uint32_t s_show_tried = 0;          // lv_tick_get() of the last refused bos_show()
bool s_show_refused = false;

// A white square that stays for hours wears an AMOLED screen, so after a while only its words are left
constexpr uint32_t CODE_MS = 60 * 1000;
const char *s_code_title = nullptr;         // While the main screen shows a code
const char *s_code_address = nullptr;
uint32_t s_code_since = 0;
bool s_code_hidden = false;

void show_code(const char *title, const char *address)
{
    if (s_code_title != title) {            // Not again just because something else changed
        s_code_since = lv_tick_get();
        s_code_hidden = false;
    }
    s_code_title = title;
    s_code_address = address;
    s_view->message(title, START_SHORT, s_code_hidden ? nullptr : address);
}

void wake_code()
{
    if (s_view && s_code_title) {
        s_code_since = lv_tick_get();
        if (s_code_hidden) {
            s_code_hidden = false;
            show_code(s_code_title, s_code_address);
        }
    }
}

void rest_code()
{
    if (s_code_title && !s_code_hidden && lv_tick_elaps(s_code_since) >= CODE_MS) {
        s_code_hidden = true;
        show_code(s_code_title, s_code_address);
    }
}

MenuFlow s_flow;
MenuPage *s_menu = nullptr;         // While the menu is pulled down
MenuFlow::Page s_menu_page;         // What it was last asked to show
bool s_offered = false;             // There is a menu to pull down

// Whether this app can draw what is on the device
bool drawable()
{
    static bos_xlinx_panel_t panel;         // Large for the stack
    bos_xlinx_list_t list;
    bos_xlinx_value_t value;
    return bos_xlinx_list(&list) || bos_xlinx_value(&value) || bos_xlinx_panel(&panel);
}

template<typename List> void read_numbers(const bos_xlinx_scene_info_t &info, const bos_xlinx_list_t &list, List &out)
{
    out.affordance = list.affordance;
    out.loading = list.loading;
    out.selected_index = info.selected_index;
    out.window_start = info.window_start;
    out.total = info.total;
    out.more = info.more;
    out.app_away = info.app_away;
}

std::optional<xlinx::Notice> read_notice()
{
    bos_xlinx_notice_t notice;
    if (!bos_xlinx_notice(&notice)) {
        return std::nullopt;
    }
    char opens[64];
    return xlinx::Notice{notice.id, notice.text, notice.ok, bos_xlinx_notice_opens(opens) ? opens : ""};
}

// Not for the menu, where a message is an entry
std::optional<xlinx::Waiting> read_waiting()
{
    bos_xlinx_waiting_t waiting;
    if (!bos_xlinx_waiting(&waiting)) {
        return std::nullopt;
    }
    return xlinx::Waiting{waiting.count, waiting.urgent, waiting.opens};
}

xlinx::Scene read_scene()
{
    static bos_xlinx_panel_t panel;
    bos_xlinx_scene_info_t info;
    bos_xlinx_scene_info(&info);
    xlinx::Scene out;
    out.shown = info.selected_index;
    out.notice = read_notice();
    bos_xlinx_list_t list;
    bos_xlinx_value_t value;
    bos_xlinx_item_t item;
    if (bos_xlinx_list(&list) && std::strcmp(info.type, "gallery") == 0) {
        read_numbers(info, list, out.gallery.emplace());
        for (int i = 0; i < info.count && bos_xlinx_item(i, &item); ++i) {
            xlinx::GalleryItem &added = out.gallery->items.emplace_back();
            added.id = item.id;
            added.label = item.label;
            added.image = item.image;
            bos_xlinx_item_mark_t mark;
            if (bos_xlinx_item_mark(i, &mark)) {
                added.state = mark.state;
                if (mark.has_state) {
                    added.on = mark.on;
                }
            }
        }
    } else if (bos_xlinx_list(&list)) {
        read_numbers(info, list, out.rows.emplace());
        out.rows->prompt = list.prompt;
        for (int i = 0; i < info.count && bos_xlinx_item(i, &item); ++i) {
            out.rows->items.push_back({item.id, item.label});
        }
    } else if (bos_xlinx_panel(&panel)) {
        xlinx::Panel &to = out.panel.emplace();
        to.title = panel.title;
        to.text = panel.text;
        to.image = panel.image;
        to.selected_index = out.shown = panel.selected_index;
        to.app_away = panel.app_away;
        bos_xlinx_entry_t entry;
        for (int i = 0; i < panel.count && bos_xlinx_entry(i, &entry); ++i) {
            xlinx::PanelEntry &added = to.entries.emplace_back();
            added.id = entry.id;
            added.label = entry.label;
            added.enabled = entry.enabled;
            if (entry.has_state) {
                added.on = entry.on;
            }
            char icon[49];
            if (bos_xlinx_entry_icon(i, icon, &added.icon_alone)) {
                added.icon = icon;
            }
            bos_xlinx_entry_more_t more;
            if (bos_xlinx_entry_more(i, &more)) {
                added.reads = more.reads;
                added.assumed = more.assumed;
                added.read_first = more.read_first;
            }
        }
    } else if (bos_xlinx_value(&value)) {
        xlinx::Value &to = out.value.emplace();
        to.title = value.title;
        to.image = value.image;
        to.unit = value.unit;
        to.min = value.min;
        to.max = value.max;
        to.step = value.step;
        to.value = out.shown_value = value.value;
        to.app_away = value.app_away;
        to.assumed = bos_xlinx_value_assumed();
        bos_xlinx_value_more_t more;
        if (bos_xlinx_value_more(&more)) {
            to.caption = more.caption;
            if (more.has_tap) {
                to.tap = xlinx::Tap{more.tap_label, more.tap_icon, more.tap_has_state ? std::optional(more.tap_on) : std::nullopt, more.tap_enabled};
            }
        }
    }
    return out;
}

// --- the menu ------------------------------------------------------------------------------------------

// What the pulled down menu shows
void draw_menu(MenuFlow::Page page, const bos_xlinx_menu_t &menu, bool changed)
{
    if (page == MenuFlow::Page::Same || (page == s_menu_page && (page != MenuFlow::Page::Scene || !changed))) {
        return;
    }
    s_menu_page = page;
    switch (page) {
    case MenuFlow::Page::Loading:
        s_menu->loading(menu.label);
        break;
    case MenuFlow::Page::Scene:
        s_menu->show(read_scene());
        break;
    case MenuFlow::Page::Silent:
        s_menu->message("The page didn't answer. Pull this down again.");
        break;
    case MenuFlow::Page::Offline:
        s_menu->message("Waiting for the connection to xlinx");
        break;
    case MenuFlow::Page::Same:
        break;
    }
}

void fill_menu(lv_obj_t *page);

// Tells the engine what became of the menu, and does what comes of its answer
void follow_menu(bool changed)
{
    bos_xlinx_status_t status;
    bos_xlinx_status(&status);
    bos_xlinx_menu_t menu;
    const bool there = bos_xlinx_menu(&menu);
    const MenuFlow::Do now = s_do = s_flow.update(lv_tick_get(), {status.connected, there, menu.open, menu.answered});
    if (now.send_open || now.send_close) {
        bos_xlinx_touch("menu", now.send_open ? "open" : "close", nullptr);
    }
    if (s_menu) {
        draw_menu(now.page, menu, changed);
        if (now.shut) {
            bos_menu_close(bos_self);
        }
    } else if (now.offer != s_offered) {
        s_offered = now.offer;
        bos_menu(bos_self, s_offered ? fill_menu : nullptr, [](int steps) {
            if (s_menu && s_menu->has_scene()) {
                bos_xlinx_turn(steps);
            }
        });
    }
}

void menu_touched(const char *gesture, const char *target)
{
    if (std::strcmp(gesture, "swipe_up") == 0) {
        bos_menu_close(bos_self);           // It came from the top edge
    } else if (std::strcmp(gesture, "swipe_down") != 0 && s_menu && s_menu->has_scene()) {
        touched(gesture, target);
    }
}

void fill_menu(lv_obj_t *page)
{
    s_menu = new MenuPage(page, pictures(), menu_fonts(), {bos_xlinx_turn, menu_touched});
    s_menu_page = MenuFlow::Page::Same;
    lv_obj_add_event_cb(page, [](lv_event_t *) {
        delete s_menu;                      // Frees its pictures before the page goes
        s_menu = nullptr;
        s_flow.gone(lv_tick_get());
        follow_menu(false);
    }, LV_EVENT_DELETE, nullptr);
    s_flow.pulled(lv_tick_get());
    follow_menu(true);
}

// --- the main screen -------------------------------------------------------------------------------------

// Something came that no app could draw. Firmware from before it could tell never says so
bool unreadable()
{
    bos_xlinx_scene_info_t info;
    bos_xlinx_scene_info(&info);
    return !strcmp(info.type, "unreadable");
}

// Also when nothing new is drawn: a notice that lay over the words may have gone
void say_what_is_read()
{
    static bool s_said = false;
    const bool all = s_drawn && s_drawn->panel && s_view->shows_all_text();
    if (all || s_said) {
        bos_xlinx_shows_all_of(all ? s_drawn->panel->title.c_str() : nullptr, all ? s_drawn->panel->text.c_str() : nullptr);
    }
    s_said = all;
}

void redraw(const bos_xlinx_status_t &status)
{
    if (drawable() && !s_cut_off) {
        s_code_title = nullptr;
        s_drawn = read_scene();
        s_drawn->waiting = read_waiting();
        s_view->show(*s_drawn);
        return;
    }
    s_drawn.reset();
    if (!status.device_id[0]) {
        show_code("Set up xlinx", START_DEVICE);
        return;
    }
    if (status.connected && !unreadable() && !status.bound_app_id[0] && status.scene_id[0]) {
        show_code("Nothing open", START);
        return;
    }
    s_code_title = nullptr;
    bos_xlinx_trouble_t trouble;
    if (bos_xlinx_trouble(&trouble)) {
        s_view->trouble(trouble.title, trouble.help);
    } else if (!status.connected) {
        s_view->waiting("Connecting", status.device_id);
    } else if (unreadable()) {
        xlinx::Scene scene;
        scene.unreadable = true;
        s_view->show(scene);
    } else if (status.bound_app_id[0]) {
        s_view->message("Nothing here", "What is open has nothing to control");
    } else {
        s_view->waiting("Waiting", status.device_id);
    }
}

// The scene is the menu's, but something to say is seen wherever someone looks
void redraw_notice()
{
    if (const std::optional<xlinx::Notice> notice = read_notice()) {
        s_drawn->notice = notice;
        s_view->show(*s_drawn);
    }
}

void draw_main(const bos_xlinx_status_t &status, bool changed)
{
    if (s_do.stuck) {
        if (!s_says_stuck) {
            s_says_stuck = true;
            s_code_title = nullptr;
            s_view->message("Menu still open", "Swipe right to go back");
        }
        s_redraw = true;                    // Once that is over
    } else if (s_do.hold && s_drawn) {
        if (s_says_stuck) {
            s_says_stuck = false;
            s_view->show(*s_drawn);
        }
        if (changed) {
            redraw_notice();
        }
    } else if (s_redraw) {                  // Without anything of its own to keep, it shows what there is
        s_redraw = s_says_stuck = false;
        redraw(status);
    }
}

// For what plays, whatever the screen shows: the engine finds out what that is, and says so in a notice
void two_fingers(bos_two_fingers_t what)
{
    wake_code();
    bos_xlinx_press(what == BOS_TWO_FINGERS_TAP ? "two_tap" : what == BOS_TWO_FINGERS_LEFT ? "two_left" : "two_right");
}

void on_start()
{
    bos_two_fingers(bos_self, two_fingers);
    bos_stay(bos_self, true);               // Keep watching for a scene while closed
}

void on_open(lv_obj_t *screen)
{
    s_front = true;
    s_view = new xlinx::SceneView(screen, pictures(), fonts(), {main_turned, main_touched}, BOS_SCREEN);
    s_redraw = true;
    s_says_stuck = false;
}

// Someone sent the app away: don't bring it back until there was nothing to draw for once
void went_away()
{
    s_front = false;
    if (s_scene) {
        s_dismissed = true;
    }
}

void on_close()
{
    went_away();
    s_drawn.reset();
    s_code_title = nullptr;
    delete s_view;                          // Frees its pictures before the screen goes
    s_view = nullptr;
}

void on_pause()
{
    went_away();
}

void on_resume()
{
    s_front = true;
}

// Comes forward when there starts to be a scene to draw, and leaves again when there is none. Going from one
// scene to the next, such as from a gallery to a panel, is neither.
void follow(bool scene)
{
    s_scene = scene;
    if (!scene) {
        const bool leave = s_came_forward && s_front;
        s_came_forward = false;
        s_dismissed = false;
        s_show_refused = false;
        if (leave) {
            bos_leave(bos_self);
        }
        return;
    }
    if (s_came_forward || s_front || s_dismissed) {
        return;                             // Already here, or sent away by hand
    }
    const uint32_t now = lv_tick_get();
    if (s_show_refused && lv_tick_diff(now, s_show_tried) < SHOW_RETRY_MS) {
        return;
    }
    s_came_forward = bos_show(bos_self);
    s_show_refused = !s_came_forward;
    s_show_tried = now;
}

// A short break isn't worth a flicker
void follow_connection(bool connected)
{
    static uint32_t last;
    const uint32_t now = lv_tick_get();
    if (connected) {
        last = now;
    }
    const bool cut_off = lv_tick_diff(now, last) > CUT_OFF_MS;
    s_redraw = s_redraw || cut_off != s_cut_off;
    s_cut_off = cut_off;
}

void on_tick()
{
    bos_xlinx_status_t status;
    bos_xlinx_status(&status);
    const bool changed = status.version != s_version;
    s_version = status.version;
    s_redraw = s_redraw || changed;         // Stays while the main screen has to wait
    follow_menu(changed);
    follow(drawable());
    follow_connection(status.connected);
    if (s_view) {
        draw_main(status, changed);
        rest_code();
        s_view->poll();
        say_what_is_read();
    }
    if (s_menu) {
        s_menu->poll();
    }
}

} // namespace

const bos_app_t bos_app = {
    .start = on_start,
    .open = on_open,
    .close = on_close,
    .pause = on_pause,
    .resume = on_resume,
    .turn = main_turned,
    .tick_ms = 30,
    .tick = on_tick,
};
