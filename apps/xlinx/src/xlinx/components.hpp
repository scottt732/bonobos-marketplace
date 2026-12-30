// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/components.hpp
#pragma once

#include <string>
#include <vector>
#include "lvgl.h"
#include "xlinx/scene_layout.hpp"

namespace xlinx {

// What a person did, for the engine
struct Input {
    void (*turn)(int steps);
    void (*gesture)(const char *name, const char *target);  // target may be ""
    // A finger is on a range, at a share of its way from 0 to 1: LinkState::drag. Said with each move, and with the `view` that was drawn
    // when the finger came down. Only `Components` need it
    void (*drag)(const char *range, double share, const char *view) = nullptr;
};

// Draws a scene as its app would like it: Value::shown_as and Rows::shown_as. SceneView does everything else of the scene, and
// leaves a place for this. An own library of components can be behind it: xlinx_arxenal is one. Without any, all is drawn as
// what it is. Say to the engine which there are: Link::draws.
class Components {
public:
    // How much of the screen it wants
    enum class Room {
        None,                       // It can't draw that
        Middle,                     // Between the title and the reading, which SceneView writes
        Whole,                      // It writes the title and the reading itself
    };
    virtual ~Components() = default;
    virtual Room room_for(const ShownAs &shown_as) const = 0;
    // Brings what is in `place` up to date, or makes it if it is empty. Where nothing of it can be touched the finger is the
    // scene's: a tap there is a tap on it. `text` is what to write for the value, and `view` the scene's, for Input::drag.
    virtual void value(lv_obj_t *place, const Value &value, double shown, const std::string &text, const std::string &view) = 0;
    virtual void rows(lv_obj_t *place, const Rows &rows, int shown) = 0;

    // Some rows of a panel that are one thing, such as an envelope: Panel::together
    struct Part {
        const PanelEntry *is;
        double shown;               // Of its range: ahead of the app by what is on its way
        bool on = false, held = false;      // The dial goes from part to part. While it holds one, it changes that
    };
    struct Whole {
        int height;                 // Of what is drawn
        bool says_name;             // If it doesn't, SceneView writes that above it
        // Of the part that the dial is on. What it doesn't say SceneView writes below it
        bool says_part = false, says_value = false;
    };
    virtual bool draws(const Together &) const { return false; }        // If not, they stay rows
    // The same of a choice that says all of its options: it is one thing with one part, and a tap names an option. `side` is how
    // wide its place will be. Where a name would be cut it stays a row
    virtual bool draws_choice(const PanelEntry &, int /*side*/) const { return false; }
    // As value(), in a place as wide as the screen. Beside what can be touched a finger scrolls
    virtual Whole whole(lv_obj_t *, const Together &, const std::vector<Part> &, const std::string & /*view*/) { return {}; }
};

} // namespace xlinx
