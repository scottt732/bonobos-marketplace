// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/scene_of.hpp
#pragma once

#include <algorithm>
#include "xlinx/protocol.hpp"
#include "xlinx/scene_view.hpp"

namespace xlinx {

// A choice with all of its options is to SceneView one thing with one part. What can't draw it leaves it a row
inline void put_choices(Panel &panel)
{
    for (PanelEntry &e : panel.entries) {
        if (e.options.empty() || !e.shown_as || !e.together.empty()) {
            continue;
        }
        // What the drawing can't say stands in its name: that nobody knows which one it is at, or that nothing says whether it is so
        const bool sure = e.says.rfind('~', 0) != 0 && std::any_of(e.options.begin(), e.options.end(), [](const Option &one) { return one.on; });
        e.together = e.id + ":";                // As no other has
        e.part = "choice";
        panel.together.push_back({e.together, sure || e.says.empty() ? e.label : e.label + "  " + e.says, *e.shown_as});
    }
}

// What SceneView draws of what the engine sent. shown, value: ahead of that by what is still on its way there, as in
// LinkState::View. `waiting` is left out, because a device's own menu shows the same as an entry.
inline Scene scene_of(const DeviceState &state, int shown, double value)
{
    Scene scene;
    scene.gallery = state.gallery;
    scene.rows = state.rows;
    scene.panel = state.panel;
    if (scene.panel) {
        put_choices(*scene.panel);
    }
    scene.value = state.value;
    scene.notice = state.notice;
    scene.unreadable = state.unreadable;
    scene.shown = shown;
    scene.shown_value = value;
    scene.view = state.view;
    return scene;
}

} // namespace xlinx
