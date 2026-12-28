// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/gallery_view.hpp
#pragma once

#include <map>
#include <memory>
#include <string>
#include "lvgl.h"
#include "xlinx/again.hpp"
#include "xlinx/gallery_layout.hpp"

namespace xlinx {

// How the view gets pictures; on the knob, knob_picture_*
struct Pictures {
    void *(*load)(const char *address, int side);  // side: the screen's longer one, which bounds the picture
    const lv_image_dsc_t *(*ready)(void *picture);   // NULL while waiting or failed
    bool (*failed)(void *picture);
    void (*release)(void *picture);
};

// One that is wanted, and that is asked for again if it failed.
class Wanted {
public:
    Wanted(const Pictures &pictures, const std::string &address, int side);
    ~Wanted();
    Wanted(const Wanted &) = delete;
    Wanted &operator=(const Wanted &) = delete;

    const lv_image_dsc_t *ready();           // Call it now and then: this is also what asks again

private:
    const Pictures _pictures;
    const std::string _address;
    const int _side;
    void *_picture;
    Again _again;
};

// How to draw the mark of a picture. Without icons it is a full disc or an empty one.
struct Marks {
    uint32_t on = 0x3D9BFF;                  // The disc of one that is on
    const lv_font_t *font = nullptr;
    bool (*icon)(const char *name, char text[4]) = nullptr;
};

// The gallery scene on a round screen, or on one that is `width` wide and `side` high. Call every function on the
// LVGL task.
class GalleryView {
public:
    GalleryView(lv_obj_t *screen, Pictures pictures, int side, uint32_t text = 0xFFFFFF, Marks marks = {}, int width = 0);
    ~GalleryView();
    GalleryView(const GalleryView &) = delete;
    GalleryView &operator=(const GalleryView &) = delete;

    void show(const Gallery &gallery, int shown);
    void poll();

private:
    void release_all();
    void set_center(const lv_image_dsc_t *image);
    void set_beside(int at, const std::string &address);
    void place_beside();
    void set_preview(const Preview &preview);
    void set_title(const char *text);
    void set_mark(const GalleryItem *item);

    Pictures _pictures;
    int _side, _width;
    uint32_t _text;
    Marks _marks;
    lv_obj_t *_image;
    lv_obj_t *_blur;                         // Behind the picture until it is there, as large as it will be
    lv_draw_buf_t *_blur_pixels = nullptr;
    std::string _blurhash;                   // What is in them
    lv_obj_t *_shade;
    lv_obj_t *_title;
    lv_obj_t *_track;                        // Where one is, at the right edge while turning
    int _shown = -1;
    std::string _about;
    uint32_t _turned = 0;
    lv_obj_t *_away;
    lv_obj_t *_mark, *_mark_icon;            // A check for one that is on, a cross for one that was set aside
    std::map<std::string, std::unique_ptr<Wanted>> _loaded;   // By picture address
    std::string _center_address;
    bool _center = false;                    // Its picture is shown
    // Before and after it, in the room that it leaves on a wide screen
    struct Beside {
        lv_obj_t *image = nullptr;
        std::string address;
        bool shown = false;
    } _beside[2];
    int _shape_w = 0, _shape_h = 0;          // Of the center, as soon as it is known
};

} // namespace xlinx
