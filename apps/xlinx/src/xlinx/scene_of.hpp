// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/scene_of.hpp
#pragma once

#include "xlinx/protocol.hpp"
#include "xlinx/scene_view.hpp"

namespace xlinx {

// What SceneView draws of what the engine sent. shown, value: ahead of that by what is still on its way there, as in
// LinkState::View. `waiting` is left out, because a device's own menu shows the same as an entry.
inline Scene scene_of(const DeviceState &state, int shown, double value)
{
    Scene scene;
    scene.gallery = state.gallery;
    scene.rows = state.rows;
    scene.panel = state.panel;
    scene.value = state.value;
    scene.notice = state.notice;
    scene.unreadable = state.unreadable;
    scene.shown = shown;
    scene.shown_value = value;
    scene.view = state.view;
    return scene;
}

} // namespace xlinx
