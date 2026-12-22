#pragma once

#include <memory>
#include <string>
#include "menu_flow.hpp"
#include "xlinx/scene_view.hpp"

// What the menu that is pulled down shows: the scene, or why there is none yet. It draws on the glass of the panel,
// below the button that leads to the device's own page.
class MenuPage {
public:
    static constexpr int TOP = 104;             // Which bos_menu() says to keep clear of
    static constexpr int SIDE = 362;            // From there to the bottom edge. The view is a square.

    // Only as long as `page` exists: delete this at its LV_EVENT_DELETE at the latest
    MenuPage(lv_obj_t *page, xlinx::Pictures pictures, xlinx::Fonts fonts, xlinx::Input input);

    void loading(const std::string &label);
    void message(const char *text);         // Two lines at most
    void show(const xlinx::Scene &scene);
    void poll() { _view->poll(); }
    // Whether it shows a scene, so that touches are meant for that
    bool has_scene() const { return _has_scene; }

private:
    std::unique_ptr<xlinx::SceneView> _view;
    bool _has_scene = false;
};
