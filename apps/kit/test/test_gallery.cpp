// Opens every page on a pretend screen, in every skin, and uses all that is on it. AddressSanitizer watches.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include "gallery.hpp"
#include "words.hpp"

using namespace kit;

static constexpr int SIZE = 466;
static uint32_t now = 1;
static uint16_t pixels[SIZE * SIZE];
static lv_point_t finger;
static bool down;
static int failures;

static void check(bool fine, const std::string &what)
{
    if (!fine) {
        failures++;
        printf("Wrong: %s\n", what.c_str());
    }
}

static void run(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i += 5) {
        now += 5;
        lv_timer_handler();
    }
}

static void tap(int x, int y)
{
    finger = {x, y};
    down = true;
    run(70);
    down = false;
    run(70);
}

static void draw(const std::string &path)
{
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << SIZE << " " << SIZE << "\n255\n";
    for (int i = 0; i < SIZE * SIZE; i++) {
        const int x = 2 * (i % SIZE) - SIZE + 1, y = 2 * (i / SIZE) - SIZE + 1;
        const uint16_t p = x * x + y * y > SIZE * SIZE ? 0x528A : pixels[i];
        const char rgb[] = {static_cast<char>((p >> 11) * 255 / 31), static_cast<char>((p >> 5 & 63) * 255 / 63), static_cast<char>((p & 31) * 255 / 31)};
        out.write(rgb, 3);
    }
}

static void use_everything(Gallery &gallery, const std::string &name)
{
    // As another device would. Dialogs that open are used too, and left.
    for (int round = 0; round < 2; round++) {
        const std::vector<Affordance> all = gallery.stage()->registry().list();
        for (const Affordance &one : words::without_options(all)) {
            const Result result = gallery.stage()->registry().operate(one.id, words::next(one, all));
            check(result == Result::Done || result == Result::NoEffect || result == Result::Unknown, name + ": " + one.id + " says " + (error_key(result) ? error_key(result) : ""));
            run(40);
        }
        run(500);
    }
    // By hand
    for (int i = 0; i < 40; i++) {
        gallery.turn(i % 7 == 6 ? -2 : 1);
        if (i % 3 == 0) {
            gallery.press();
        }
        run(35);
    }
    for (int i = 0; i < 12; i++) {
        tap(90 + i * 53 % 290, 100 + i * 97 % 290);
    }
    run(600);
}

int main(int count, char **arguments)
{
    lv_init();
    lv_tick_set_cb([] { return now; });
    static std::vector<char> font;
    std::ifstream file(arguments[1], std::ios::binary);
    font.assign(std::istreambuf_iterator<char>(file), {});
    const auto size = [](int pixels) { return lv_tiny_ttf_create_data(font.data(), font.size(), pixels); };
    const Fonts fonts(size(20), size(26), size(34), size(44));
    const std::string out = count > 2 ? arguments[2] : "";

    lv_display_t *display = lv_display_create(SIZE, SIZE);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    static uint8_t buffer[SIZE * 60 * 2];
    lv_display_set_buffers(display, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, [](lv_display_t *display, const lv_area_t *area, uint8_t *data) {
        const auto *from = reinterpret_cast<const uint16_t *>(data);
        for (int y = area->y1; y <= area->y2; y++) {
            for (int x = area->x1; x <= area->x2; x++) {
                pixels[y * SIZE + x] = *from++;
            }
        }
        lv_display_flush_ready(display);
    });
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, [](lv_indev_t *, lv_indev_data_t *data) {
        data->point = finger;
        data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    // About what the device draws there
    lv_obj_t *clock = lv_label_create(lv_layer_top());
    lv_label_set_text(clock, "10:24");
    lv_obj_set_style_text_font(clock, fonts.small.font, LV_PART_MAIN);
    lv_obj_set_style_text_color(clock, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(clock, LV_ALIGN_TOP_MID, 0, 16);

    for (int skin = 0; skin < Skins::COUNT; skin++) {
        lv_obj_t *old = lv_screen_active(), *screen = lv_obj_create(nullptr);
        lv_screen_load(screen);
        lv_obj_delete(old);
        auto all = std::make_unique<Gallery>(screen, fonts, Gallery::Settings{skin, skin % 2 == 0}, 52);
        Gallery &gallery = *all;
        run(300);
        const std::string look = out + "/" + std::to_string(skin) + "-";
        if (!out.empty()) {
            draw(look + "home.ppm");
        }
        for (int i = 0; i < Gallery::count(); i++) {
            gallery.open(i);
            run(700);
            const std::string name = std::to_string(i);
            if (!out.empty()) {
                draw(look + name + ".ppm");
            }
            gallery.show_semantics();
            run(300);
            if (!out.empty()) {
                draw(look + name + "s.ppm");
            }
            for (int press = 0; press < 25; press++) {
                gallery.turn(1);
                gallery.press();
                run(35);
            }
            check(gallery.back(), name + ": leave what others see");
            // By hand, with the only way there is on the device
            gallery.show_semantics();
            run(300);
            const Ref<Stage> above = gallery.stage();
            tap(96, 82);
            run(100);
            check(!above, name + ": the button leaves what others see");
            const Ref<Stage> page = gallery.stage();
            for (int i = 0; i < 3 && page; i++) {       // A dialog that is open closes first
                tap(96, 82);
                run(400);
            }
            check(!page, name + ": the button leaves the page");
            gallery.open(i);
            run(300);
            use_everything(gallery, name);
            int steps = 0;
            while (gallery.back()) {
                run(20);
                steps++;
            }
            check(steps > 0 && steps < 8, name + ": back " + std::to_string(steps) + " times");
            check(gallery.stage()->registry().contexts().size() == 1, name + ": nothing stays open");
        }
        // The menu over it, and it goes away while it is open
        lv_obj_t *menu = plain(lv_layer_top());
        lv_obj_set_size(menu, SIZE, SIZE);
        int changes = 0;
        gallery.on_change = [&](Gallery::Settings) { changes++; };
        gallery.fill_menu(menu, 104);
        run(300);
        if (!out.empty()) {
            draw(look + "menu.ppm");
        }
        for (int i = 0; i < 9; i++) {
            gallery.turn_menu(1);
            run(40);
        }
        const lv_point_t row = {233, 250};
        tap(row.x, row.y);
        check(changes == 1, "the menu changes the skin");
        lv_obj_delete(menu);
        gallery.turn_menu(1);
        gallery.open(8);
        run(200);
        gallery.show_semantics();
        run(50);
        // It closes with everything open, and something that was still to be told
        lv_obj_t *late = plain(lv_layer_top());
        lv_obj_set_size(late, SIZE, SIZE);
        gallery.fill_menu(late, 104);
        gallery.back();
        gallery.stage()->changed();
        gallery.show_semantics();
        gallery.press();
        all.reset();
        run(300);
        tap(233, 250);
        lv_obj_delete(late);
    }
    printf(failures ? "gallery: %d failed\n" : "gallery: all passed\n", failures);
    return failures ? 1 : 0;
}
