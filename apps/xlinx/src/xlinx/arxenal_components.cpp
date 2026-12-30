// sdks/esp-idf/xlinx/xlinx_arxenal/src/arxenal_components.cpp
#include "xlinx/arxenal_components.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include "arxenal/cards.hpp"
#include "arxenal/values.hpp"
#include "lvgl_private.h"         // What a finger is tested with

namespace xlinx {
namespace {

constexpr int CARDS = 20;               // As many as the hand is made for: `most` in protocol/arxenal/shown_as.json

const std::string *word(const Looks &looks, const char *name)
{
    const auto at = std::find_if(looks.begin(), looks.end(), [&](const auto &look) { return look.first == name; });
    return at == looks.end() ? nullptr : std::get_if<std::string>(&at->second);
}

bool yes(const Looks &looks, const char *name, bool otherwise)
{
    const auto at = std::find_if(looks.begin(), looks.end(), [&](const auto &look) { return look.first == name; });
    const bool *said = at == looks.end() ? nullptr : std::get_if<bool>(&at->second);
    return said ? *said : otherwise;
}

arx::Tone tone(const Looks &looks)
{
    static const std::pair<const char *, arx::Tone> all[] = {{"neutral", arx::Tone::Neutral}, {"success", arx::Tone::Success},
                                                             {"warning", arx::Tone::Warning}, {"danger", arx::Tone::Danger}};
    const std::string *said = word(looks, "tone");
    for (const auto &[name, is] : all) {
        if (said && *said == name) {
            return is;
        }
    }
    return arx::Tone::Primary;
}

arx::FillFrom fill(const Looks &looks, arx::FillFrom otherwise)
{
    const std::string *said = word(looks, "fill");
    return !said ? otherwise : *said == "zero" ? arx::FillFrom::Zero : *said == "start" ? arx::FillFrom::Start
         : *said == "none" ? arx::FillFrom::None : otherwise;
}

// Only some of a component takes a finger. Beside that it is the scene's, as if nothing were there
void takes_only(arx::Component *one, std::function<bool(int x, int y)> where)
{
    auto *kept = new std::function<bool(int, int)>(std::move(where));
    lv_obj_add_flag(one->obj(), LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_event_cb(one->obj(), [](lv_event_t *event) {
        auto *at = static_cast<lv_hit_test_info_t *>(lv_event_get_param(event));
        lv_area_t area;
        lv_obj_get_coords(lv_event_get_target_obj(event), &area);
        const auto &takes = *static_cast<std::function<bool(int, int)> *>(lv_event_get_user_data(event));
        at->res = at->res && takes(at->point->x - area.x1, at->point->y - area.y1);
    }, LV_EVENT_HIT_TEST, kept);
    lv_obj_add_event_cb(one->obj(), [](lv_event_t *event) {
        delete static_cast<std::function<bool(int, int)> *>(lv_event_get_user_data(event));
    }, LV_EVENT_DELETE, kept);
}

} // namespace

// A value from its lowest to its highest one
struct ArxenalComponents::Way {
    arx::Ref<arx::Stage> stage;
    arx::Ref<arx::Ranged> drawn;
    std::string made_for;               // All that it can't be told later
    std::string text;                   // What is written for `shown`
    std::string range, view;            // Whose value it is, and the scene that it is drawn in
    std::string held;                   // `view` as it was when the finger that is on it came down
    double shown = 0, step = 1;
};

struct ArxenalComponents::Hand {
    arx::Ref<arx::Stage> stage;
    arx::Ref<arx::CardHand> drawn;
    int shown = -1, first = 0;          // As in a list: which one is selected, and the place of the first card
};

ArxenalComponents::ArxenalComponents(arx::Skin skin, arx::Metrics metrics, arx::Fonts fonts, Input input)
    : _skin(std::move(skin)), _metrics(metrics), _fonts(fonts), _input(input), _way(std::make_unique<Way>()), _hand(std::make_unique<Hand>())
{
}

ArxenalComponents::~ArxenalComponents() = default;

std::string ArxenalComponents::draws(const char *screen, const char *touch)
{
    return std::string(R"({"surfaces":{")") + screen + R"(":{"arxenal":12,"components":{"card_hand":{"items":)" + std::to_string(CARDS) +
           R"(},"fader":{},"dial":{}}}},"components":{")" + touch + R"(":{"input":{"gestures":{"drag":"adjust"}}}}})";
}

Components::Room ArxenalComponents::room_for(const ShownAs &shown_as) const
{
    return shown_as.component == "dial" ? Room::Whole : shown_as.component == "fader" || shown_as.component == "card_hand" ? Room::Middle : Room::None;
}

// The dial in the hand is never the kit's: it turns what the engine says. So a value has no mark that says who has the dial. In a
// hand of cards that mark is the card that stands out, and it is put where the engine has it
arx::Theme ArxenalComponents::theme(bool turns) const
{
    arx::Metrics metrics = turns ? _metrics : _metrics.without_dial();
    metrics.dial_turns_only = turns;
    return {_skin, metrics, _fonts, {}};
}

static arx::Ref<arx::Stage> stage_on(lv_obj_t *place, const arx::Theme &theme)
{
    lv_obj_clean(place);
    const arx::Ref<arx::Stage> stage = arx::Stage::create(place, theme);
    lv_obj_remove_flag(place, LV_OBJ_FLAG_CLICKABLE);       // A finger beside what is on it is the scene's
    lv_obj_set_style_bg_opa(place, LV_OPA_TRANSP, 0);
    return stage;
}

void ArxenalComponents::value(lv_obj_t *place, const Value &value, double shown, const std::string &text, const std::string &view)
{
    Way &way = *_way;
    way.range = value.affordance;
    way.view = view;
    way.text = text;
    way.shown = shown;
    way.step = value.step;
    std::string made_for = value.affordance + '\n' + value.title + '\n' + value.unit + '\n' + std::to_string(value.min) + ' ' + std::to_string(value.max) + ' ' + std::to_string(value.step);
    for (const double mark : value.marks) {
        made_for += ' ' + std::to_string(mark);
    }
    for (const auto &[name, look] : value.shown_as->looks) {
        const std::string *said = std::get_if<std::string>(&look);
        made_for += '\n' + name + '=' + (said ? *said : std::get<bool>(look) ? "yes" : "no");
    }
    if (!way.drawn || !way.stage || way.stage->root() != place || way.made_for != made_for) {
        way.made_for = std::move(made_for);
        const bool is_dial = value.shown_as->component == "dial";
        const Looks &looks = value.shown_as->looks;
        way.stage = stage_on(place, theme(false));
        std::vector<arx::Mark> marks;
        for (const double mark : value.marks) {
            marks.push_back({static_cast<float>(mark)});
        }
        const auto change = [this, low = value.min, high = value.max](float to) {
            if (_input.drag && high > low) {
                _input.drag(_way->range.c_str(), (static_cast<double>(to) - low) / (high - low), _way->held.c_str());
            }
        };
        const float now = static_cast<float>(shown), min = static_cast<float>(value.min), max = static_cast<float>(value.max), step = static_cast<float>(value.step);
        if (is_dial) {
            arx::DialOptions options;
            options.label = value.title;
            options.value = now, options.min = min, options.max = max, options.step = step;
            options.tone = tone(looks);
            options.fill = fill(looks, arx::FillFrom::Zero);
            options.on_change = change;
            options.marks = std::move(marks);
            options.size = lv_obj_get_style_width(place, LV_PART_MAIN) * 23 / 24;
            // The app's own words, and none for a value that a finger is ahead with and that nobody has words for yet
            options.says = arx::Says([this](float at) { return std::fabs(static_cast<double>(at) - _way->shown) < _way->step / 2 ? _way->text : std::string(); });
            const arx::Ref<arx::Dial> made = arx::dial(place, std::move(options));
            way.drawn = made;
            takes_only(way.drawn.get(), [one = made.get()](int x, int y) {      // The ring, and not what it is around
                const float middle = static_cast<float>(one->size().w) / 2;
                return std::hypot(static_cast<float>(x) - middle, static_cast<float>(y) - middle) > middle * 0.7f;
            });
        } else {
            arx::FaderOptions options;
            options.label = value.title;
            options.shows_label = options.shows_value = false;      // They stand above and below
            options.value = now, options.min = min, options.max = max, options.step = step;
            options.tone = tone(looks);
            options.fill = fill(looks, arx::FillFrom::Start);
            options.ruler = yes(looks, "ruler", false);
            options.on_change = change;
            options.marks = std::move(marks);
            options.length = lv_obj_get_style_height(place, LV_PART_MAIN) - _metrics.px(34);
            way.drawn = arx::fader(place, std::move(options));
        }
        lv_obj_center(way.drawn->obj());
        lv_obj_add_event_cb(way.drawn->obj(), [](lv_event_t *event) {
            Way &its = *static_cast<Way *>(lv_event_get_user_data(event));
            its.held = its.view;
        }, static_cast<lv_event_code_t>(LV_EVENT_PRESSED | LV_EVENT_PREPROCESS), &way);
    }
    if (value.unknown) {
        way.drawn->set_unknown();
    } else {
        way.drawn->set_value(static_cast<float>(shown));
    }
}

void ArxenalComponents::rows(lv_obj_t *place, const Rows &rows, int shown)
{
    Hand &hand = *_hand;
    hand.shown = shown;
    hand.first = rows.window_start;
    std::vector<arx::HandCard> cards;
    for (const Row &row : rows.items) {
        const std::string *card = word(row.looks, "card");
        const bool face_up = card && yes(row.looks, "face_up", true);
        cards.push_back({row.id, face_up ? *card : std::string(), face_up});
    }
    if (!hand.drawn || !hand.stage || hand.stage->root() != place) {
        hand.stage = stage_on(place, theme(true));
        arx::CardHandOptions options;
        options.id = "cards";              // And no label: SceneView writes the prompt above it, and what the card is called below
        options.cards = std::move(cards);
        options.fan = yes(rows.shown_as->looks, "fan", true);
        // The one that stands out is played, and another one is gone to first: they are narrow, and a card played can't be taken back
        options.on_play = [this](const std::string &id) {
            const std::vector<arx::HandCard> &all = _hand->drawn->cards();
            const auto at = std::find_if(all.begin(), all.end(), [&](const arx::HandCard &one) { return one.id == id; });
            const int to = _hand->first + static_cast<int>(at - all.begin());
            if (at == all.end()) {
                return;
            }
            if (to == _hand->shown) {
                _input.gesture("tap", "");
            } else {
                _input.turn(to - _hand->shown);
            }
        };
        hand.drawn = arx::card_hand(place, std::move(options));
        takes_only(hand.drawn.get(), [one = hand.drawn.get()](int x, int y) { return one->under(x, y) >= 0; });
        lv_obj_center(hand.drawn->obj());
    } else {
        const std::vector<arx::HandCard> &is = hand.drawn->cards();
        const bool same = std::equal(is.begin(), is.end(), cards.begin(), cards.end(), [](const arx::HandCard &a, const arx::HandCard &b) {
            return a.id == b.id && a.card == b.card && a.face_up == b.face_up;
        });
        if (!same) {
            hand.drawn->set_cards(std::move(cards));
        }
    }
    const int at = shown - rows.window_start;
    if (at >= 0 && at < static_cast<int>(rows.items.size()) && (hand.stage->focused() != hand.drawn.get() || hand.stage->focused_stop() != at || !hand.stage->shows_focus())) {
        hand.stage->turn_to(hand.drawn.get(), at);
    }
}

} // namespace xlinx
