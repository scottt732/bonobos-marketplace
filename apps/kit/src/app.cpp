#include <memory>
#include "bonobos.h"
#include "gallery.hpp"

namespace {

constexpr int STATUS_BAR = 52, MENU_TOP = 104;      // What the device draws at the top, and what bos_menu() asks to keep clear

std::unique_ptr<Gallery> s_gallery;

void open(lv_obj_t *screen)
{
    const kit::Fonts fonts(bos_font(20), bos_font(26), bos_font(34), bos_font(44));
    const Gallery::Settings settings = {bos_get_int(bos_self, "skin", 0) % kit::Skins::COUNT, bos_get_int(bos_self, "animate", 1) != 0};
    s_gallery = std::make_unique<Gallery>(screen, fonts, settings, STATUS_BAR);
    s_gallery->on_change = [](Gallery::Settings now) {
        bos_set_int(bos_self, "skin", now.skin);
        bos_set_int(bos_self, "animate", now.animate);
    };
    s_gallery->on_menu_done = [] { bos_menu_close(bos_self); };
    bos_menu(bos_self, [](lv_obj_t *page) {
        if (s_gallery) {
            s_gallery->fill_menu(page, MENU_TOP);
        }
    }, [](int steps) {
        if (s_gallery) {
            s_gallery->turn_menu(steps);
        }
    });
}

void close()
{
    s_gallery.reset();
}

bool back()
{
    return s_gallery->back();
}

void turn(int steps)
{
    s_gallery->turn(steps);
}

} // namespace

extern "C" const bos_app_t bos_app = {
    .start = nullptr, .open = open, .close = close, .pause = nullptr, .resume = nullptr,
    .back = back, .turn = turn, .tick_ms = 0, .tick = nullptr, .busy = nullptr,
};
