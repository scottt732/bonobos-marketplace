// sdks/esp-idf/xlinx/xlinx_arxenal/include/xlinx/arxenal_components.hpp
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>
#include "arxenal/theme.hpp"
#include "xlinx/components.hpp"

namespace xlinx {

// Draws a fader, a dial, a hand of cards, the ten that are several controls in one, and the five that a choice can be, with Arxenal. Call everything on the LVGL task.
//
// Nothing here changes anything by itself. What a person does goes to the engine, and what is drawn follows what the device
// shows: the engine's word, and what this device is ahead of it. Arxenal keeps what a finger holds until that is up.
class ArxenalComponents final : public Components {
public:
    // What to tell the engine: see LinkState::draws. The ids that the board gives its screen, and the touches on it
    static std::string draws(const char *screen, const char *touch);
    // `metrics` are those of the screen
    ArxenalComponents(arx::Skin skin, arx::Metrics metrics, arx::Fonts fonts, Input input);
    ~ArxenalComponents() override;
    ArxenalComponents(const ArxenalComponents &) = delete;
    ArxenalComponents &operator=(const ArxenalComponents &) = delete;

    Room room_for(const ShownAs &shown_as) const override;
    void value(lv_obj_t *place, const Value &value, double shown, const std::string &text, const std::string &view) override;
    void rows(lv_obj_t *place, const Rows &rows, int shown) override;
    bool draws(const Together &together) const override;
    bool draws_choice(const PanelEntry &entry, int side) const override;
    Whole whole(lv_obj_t *place, const Together &together, const std::vector<Part> &parts, const std::string &view) override;

private:
    struct Way;
    struct Hand;
    struct Several;
    arx::Theme theme(bool turns) const;
    int width_in(int side) const;           // Of what stands in a place that is so wide
    const arx::Skin _skin;
    const arx::Metrics _metrics;
    const arx::Fonts _fonts;
    const Input _input;
    std::unique_ptr<Way> _way;
    std::unique_ptr<Hand> _hand;
    std::map<std::string, std::unique_ptr<Several>> _several;      // By the id of the whole
};

} // namespace xlinx
