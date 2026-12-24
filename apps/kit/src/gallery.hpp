#pragma once

#include <functional>
#include <string>
#include <vector>
#include "kit/kit.hpp"

// Everything the kit has, to try. It knows LVGL and the kit but nothing of BonobOS, so it also runs on a computer.
class Gallery {
public:
    struct Settings {
        int skin = 0;
        bool animate = true;
    };

    // Both on the screen that is given. It goes away with this, or before.
    Gallery(lv_obj_t *screen, const kit::Fonts &fonts, Settings settings, int inset_top);
    ~Gallery();
    Gallery(const Gallery &) = delete;
    Gallery &operator=(const Gallery &) = delete;

    void turn(int steps);
    void press();
    bool back();                                    // False at the start
    void open(int category);
    static int count();
    void show_semantics();                          // Of the page that is open
    kit::Ref<kit::Stage> stage() const { return _levels.back().stage; }

    // The menu that comes from the top edge
    void fill_menu(lv_obj_t *page, int inset_top);
    void turn_menu(int steps);
    std::function<void()> on_menu_done;             // It should close
    std::function<void(Settings)> on_change;        // To keep them

private:
    struct Level {
        lv_obj_t *root;
        kit::Ref<kit::Stage> stage;
    };
    kit::Theme theme(int inset_top) const;
    Level &add_level();
    void restyle();
    void style_cap();
    void place_back();
    void list_semantics();

    lv_obj_t *_screen, *_cap, *_back;
    kit::Fonts _fonts;
    Settings _settings;
    int _inset_top;
    std::vector<Level> _levels;
    kit::Ref<kit::Stage> _menu, _back_stage;        // The button is no part of the page it leaves
    kit::Ref<kit::Page> _semantics;
    std::vector<std::pair<std::string, kit::Ref<kit::Row>>> _rows;      // By id
};
