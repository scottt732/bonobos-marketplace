// sdks/esp-idf/xlinx/xlinx_lvgl/src/gallery_view.cpp
#include "xlinx/gallery_view.hpp"

#include <algorithm>
#include <set>

#include "xlinx/blurhash.hpp"

extern "C" void lv_image_cache_drop(const void *src);      // lvgl.h leaves it out

namespace xlinx {

constexpr int TRACK = 56;                    // Degrees
constexpr int BLUR_SIDE = 48;                // Stretched, it stays as smooth
constexpr uint32_t TRACK_MS = 900, FADE_MS = 300;

// Firmware gives its apps this one, but not the shorter lv_obj_set_style_bg_grad_...
static void set_number(lv_obj_t *obj, lv_style_prop_t prop, int32_t value)
{
    lv_obj_set_local_style_prop(obj, prop, {.num = value}, 0);
}

Wanted::Wanted(const Pictures &pictures, const std::string &address, int side)
    : _pictures(pictures), _address(address), _side(side), _picture(pictures.load(address.c_str(), side))
{
}

Wanted::~Wanted()
{
    if (_picture) {
        _pictures.release(_picture);
    }
}

const lv_image_dsc_t *Wanted::ready()
{
    if (_picture) {
        if (const lv_image_dsc_t *image = _pictures.ready(_picture)) {
            return image;
        }
        if (!_pictures.failed(_picture)) {
            return nullptr;
        }
    }
    if (_again.due(lv_tick_get())) {         // The engine may have been away, or the cable
        if (_picture) {
            _pictures.release(_picture);
        }
        _picture = _pictures.load(_address.c_str(), _side);
    }
    return nullptr;
}

GalleryView::GalleryView(lv_obj_t *screen, Pictures pictures, int side, uint32_t text, Marks marks, int width)
    : _pictures(pictures), _side(side), _width(width > 0 ? width : side), _text(text), _marks(marks)
{
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    for (Beside &beside : _beside) {
        if (_width > side) {
            beside.image = lv_image_create(screen);
            lv_image_set_inner_align(beside.image, LV_IMAGE_ALIGN_CONTAIN);
            lv_obj_set_style_image_opa(beside.image, LV_OPA_40, 0);
            lv_obj_add_flag(beside.image, LV_OBJ_FLAG_HIDDEN);
        }
    }

    _blur = lv_image_create(screen);
    lv_obj_set_style_bg_color(_blur, lv_color_hex(0x22242B), 0);
    lv_obj_set_style_bg_opa(_blur, LV_OPA_COVER, 0);
    lv_image_set_inner_align(_blur, LV_IMAGE_ALIGN_STRETCH);
    lv_obj_center(_blur);
    lv_obj_add_flag(_blur, LV_OBJ_FLAG_HIDDEN);

    _image = lv_image_create(screen);
    lv_obj_center(_image);
    // Contain, not cover: the image proxy bounds the longer side, so the whole picture shows
    lv_image_set_inner_align(_image, LV_IMAGE_ALIGN_CONTAIN);
    lv_obj_set_size(_image, _width, side);

    // Behind the title, so that it can be read on a light picture
    _shade = lv_obj_create(screen);
    lv_obj_remove_style_all(_shade);
    lv_obj_remove_flag(_shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(_shade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(_shade, _width);
    lv_obj_set_style_bg_color(_shade, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(_shade, LV_OPA_COVER, 0);
    lv_obj_set_local_style_prop(_shade, LV_STYLE_BG_GRAD_COLOR, {.color = lv_color_black()}, 0);
    set_number(_shade, LV_STYLE_BG_GRAD_DIR, LV_GRAD_DIR_VER);
    set_number(_shade, LV_STYLE_BG_MAIN_OPA, LV_OPA_TRANSP);
    set_number(_shade, LV_STYLE_BG_GRAD_OPA, LV_OPA_70);
    lv_obj_align(_shade, LV_ALIGN_BOTTOM_MID, 0, 0);

    _title = lv_label_create(screen);
    lv_obj_set_width(_title, _width * 2 / 3);
    lv_label_set_long_mode(_title, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(_title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(_title, lv_color_hex(text), 0);
    lv_obj_align(_title, LV_ALIGN_BOTTOM_MID, 0, -side / 9);

    _track = lv_arc_create(screen);
    lv_obj_remove_style(_track, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(_track, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(_track, side - side / 23, side - side / 23);
    lv_obj_center(_track);
    if (_width != side) {                    // At the right edge there too
        lv_obj_align(_track, LV_ALIGN_RIGHT_MID, -side / 46, 0);
    }
    lv_arc_set_bg_angles(_track, 360 - TRACK / 2, TRACK / 2);
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_arc_width(_track, side / 58, part);
        lv_obj_set_style_arc_color(_track, lv_color_hex(text), part);
        lv_obj_set_style_arc_opa(_track, part == LV_PART_MAIN ? LV_OPA_20 : LV_OPA_90, part);
    }
    lv_obj_add_flag(_track, LV_OBJ_FLAG_HIDDEN);

    _away = lv_label_create(screen);
    lv_label_set_text(_away, "Away");
    lv_obj_set_style_text_color(_away, lv_color_hex(text), 0);
    lv_obj_center(_away);
    lv_obj_add_flag(_away, LV_OBJ_FLAG_HIDDEN);

    _mark = lv_obj_create(screen);
    lv_obj_remove_style_all(_mark);
    lv_obj_remove_flag(_mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(_mark, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(_mark, side / 9, side / 9);
    lv_obj_set_style_radius(_mark, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(_mark, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(_mark, side / 116, 0);
    lv_obj_align(_mark, LV_ALIGN_TOP_MID, 0, side / 14);
    lv_obj_add_flag(_mark, LV_OBJ_FLAG_HIDDEN);
    _mark_icon = lv_label_create(_mark);
    lv_label_set_text(_mark_icon, "");
    if (marks.font) {
        lv_obj_set_style_text_font(_mark_icon, marks.font, 0);
    }
    lv_obj_center(_mark_icon);
}

GalleryView::~GalleryView()
{
    release_all();
    if (_blur_pixels) {
        lv_image_set_src(_blur, nullptr);
        lv_image_cache_drop(_blur_pixels);
        lv_draw_buf_destroy(_blur_pixels);
    }
}

// Its shape at least, and its colors if they are known
void GalleryView::set_preview(const Preview &preview)
{
    if (_center || preview.width <= 0 || preview.height <= 0) {
        lv_obj_add_flag(_blur, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    // As the picture will be: whole, and as large as fits
    const int64_t w = preview.width, h = preview.height;
    const bool high = w * _side <= h * _width;
    lv_obj_set_size(_blur, std::max<int32_t>(1, high ? w * _side / h : _width), std::max<int32_t>(1, high ? _side : h * _width / w));
    if (preview.blurhash != _blurhash) {
        _blurhash = preview.blurhash;
        if (!_blur_pixels) {
            _blur_pixels = lv_draw_buf_create(BLUR_SIDE, BLUR_SIDE, LV_COLOR_FORMAT_XRGB8888, 0);
        }
        const bool drawn = _blur_pixels && draw_blurhash(_blurhash, reinterpret_cast<uint32_t *>(_blur_pixels->data), BLUR_SIDE,
                                                         BLUR_SIDE, static_cast<int>(_blur_pixels->header.stride / 4));
        lv_image_set_src(_blur, nullptr);
        if (drawn) {
            lv_image_cache_drop(_blur_pixels);
            lv_image_set_src(_blur, _blur_pixels);
        }
    }
    lv_obj_remove_flag(_blur, LV_OBJ_FLAG_HIDDEN);
}

void GalleryView::set_center(const lv_image_dsc_t *image)
{
    _center = image != nullptr;
    lv_image_set_src(_image, image);
    if (image) {
        lv_obj_add_flag(_blur, LV_OBJ_FLAG_HIDDEN);
        _shape_w = image->header.w, _shape_h = image->header.h;
        place_beside();
    }
}

void GalleryView::set_beside(int at, const std::string &address)
{
    Beside &beside = _beside[at];
    if (!beside.image || address == beside.address) {
        return;
    }
    lv_image_set_src(beside.image, nullptr); // Before the picture is freed
    beside.address = address;
    beside.shown = false;
}

// A high picture leaves room at both sides, and a wide one has all of the screen
void GalleryView::place_beside()
{
    if (_width <= _side) {
        return;
    }
    const int gap = _side / 40;
    const int center = _shape_h > 0 ? static_cast<int>(std::min<int64_t>(_width, int64_t{_shape_w} * _side / _shape_h)) : _width;
    const int room = (_width - center) / 2 - 2 * gap;
    for (int at = 0; at < 2; ++at) {
        lv_obj_t *image = _beside[at].image;
        if (room < _side / 6 || !_beside[at].shown) {
            lv_obj_add_flag(image, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_set_size(image, room, _side * 7 / 10);
        lv_obj_align(image, at == 0 ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, at == 0 ? gap : -gap, 0);
        lv_obj_remove_flag(image, LV_OBJ_FLAG_HIDDEN);
    }
}

// The disc has a rim of the other color, so that it can be seen on any picture
void GalleryView::set_mark(const GalleryItem *item)
{
    const bool on = item && item->on.value_or(false);
    if (!on && !(item && item->state == "aside")) {
        lv_obj_add_flag(_mark, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const lv_color_t dark = lv_color_black(), light = lv_color_hex(_text);
    lv_obj_set_style_bg_color(_mark, on ? lv_color_hex(_marks.on) : dark, 0);
    lv_obj_set_style_border_color(_mark, on ? dark : light, 0);
    lv_obj_set_style_text_color(_mark_icon, on ? dark : light, 0);
    char text[4] = "";
    const bool drawn = _marks.icon && _marks.icon(on ? "check" : "x", text);
    lv_label_set_text(_mark_icon, drawn ? text : "");
    lv_obj_remove_flag(_mark, LV_OBJ_FLAG_HIDDEN);
}

// Two lines at most, with the shade as high as they need
void GalleryView::set_title(const char *text)
{
    const lv_font_t *font = lv_obj_get_style_text_font(_title, LV_PART_MAIN);
    const int between = lv_obj_get_style_text_line_space(_title, LV_PART_MAIN), line = lv_font_get_line_height(font);
    lv_obj_set_height(_title, LV_SIZE_CONTENT);
    lv_label_set_text(_title, text);
    lv_obj_update_layout(_title);
    const int high = std::min<int>(lv_obj_get_height(_title), 2 * line + between);
    lv_obj_set_height(_title, high);        // LONG_DOT cuts at the object's height
    lv_obj_set_height(_shade, high + _side / 9 + _side / 6);
    // The shade is full where the text begins, not only at the edge
    set_number(_shade, LV_STYLE_BG_GRAD_STOP, 255 * (_side / 6) / (high + _side / 9 + _side / 6));
    if (*text) {
        lv_obj_remove_flag(_shade, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(_shade, LV_OBJ_FLAG_HIDDEN);
    }
}

void GalleryView::release_all()
{
    set_center(nullptr);                     // The image must stop showing a picture before it is freed
    set_beside(0, ""), set_beside(1, "");
    _loaded.clear();
    _center_address.clear();
}

void GalleryView::show(const Gallery &gallery, int shown)
{
    const Layout l = layout(gallery, shown);
    const bool turned = _about == gallery.affordance && _shown >= 0 && shown != _shown;
    _about = gallery.affordance;
    _shown = shown;
    const std::optional<Place> at = place(gallery, shown);
    if (at) {
        const int start = 360 - TRACK / 2 + static_cast<int>(at->at * TRACK);
        lv_arc_set_angles(_track, start % 360, (start + static_cast<int>(at->size * TRACK)) % 360);
    }
    if (turned && at) {
        _turned = lv_tick_get();
        lv_obj_set_style_opa(_track, LV_OPA_COVER, 0);
        lv_obj_remove_flag(_track, LV_OBJ_FLAG_HIDDEN);
    } else if (!at) {
        lv_obj_add_flag(_track, LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text(_away, gallery.app_away ? "Away" : "Loading...");
    if (gallery.app_away || gallery.loading) {
        lv_obj_remove_flag(_away, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(_away, LV_OBJ_FLAG_HIDDEN);
    }

    std::set<std::string> wanted;
    for (int i : l.keep) {
        if (!gallery.items[i].image.empty()) {
            wanted.insert(gallery.items[i].image);
        }
    }
    const GalleryItem *center = l.center >= 0 ? &gallery.items[l.center] : nullptr;
    const bool aside = center && center->state == "aside" && !center->on.value_or(false);
    lv_obj_set_style_image_opa(_image, gallery.app_away || gallery.loading || aside ? LV_OPA_40 : LV_OPA_COVER, 0);
    set_mark(center);
    const std::string center_address = center ? center->image : "";
    if (center_address != _center_address) {
        set_center(nullptr);
        _center_address = center_address;
        _shape_w = _shape_h = 0;
    }
    if (!_center && center && center->preview.height > 0) {
        _shape_w = center->preview.width, _shape_h = center->preview.height;
    }
    for (int at = 0; at < 2; ++at) {
        const int i = l.center + (at == 0 ? -1 : 1);
        const bool there = l.center >= 0 && i >= 0 && static_cast<size_t>(i) < gallery.items.size();
        set_beside(at, there && !gallery.app_away && !gallery.loading ? gallery.items[static_cast<size_t>(i)].image : "");
    }
    place_beside();
    for (auto it = _loaded.begin(); it != _loaded.end();) {
        it = wanted.count(it->first) == 0 ? _loaded.erase(it) : std::next(it);
    }
    for (int i : l.keep) {                   // Nearest first, so the center starts loading first
        const std::string &address = gallery.items[i].image;
        if (!address.empty() && _loaded.count(address) == 0) {
            _loaded[address] = std::make_unique<Wanted>(_pictures, address, std::max(_side, _width));
        }
    }
    set_title(center ? center->label.c_str() : "");
    set_preview(center && !center->image.empty() ? center->preview : Preview{});
    poll();
}

void GalleryView::poll()
{
    if (!lv_obj_has_flag(_track, LV_OBJ_FLAG_HIDDEN)) {
        const uint32_t since = lv_tick_elaps(_turned);
        if (since >= TRACK_MS + FADE_MS) {
            lv_obj_add_flag(_track, LV_OBJ_FLAG_HIDDEN);
        } else if (since > TRACK_MS) {
            lv_obj_set_style_opa(_track, static_cast<lv_opa_t>(LV_OPA_COVER * (TRACK_MS + FADE_MS - since) / FADE_MS), 0);
        }
    }
    for (auto &[address, picture] : _loaded) {
        const lv_image_dsc_t *image = picture->ready();
        if (image && !_center && address == _center_address) {
            set_center(image);
        }
        for (Beside &beside : _beside) {
            if (image && !beside.shown && !address.empty() && address == beside.address) {
                beside.shown = true;
                lv_image_set_src(beside.image, image);
                place_beside();
            }
        }
    }
}

} // namespace xlinx
