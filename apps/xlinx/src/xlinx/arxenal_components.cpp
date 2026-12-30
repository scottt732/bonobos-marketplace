// sdks/esp-idf/xlinx/xlinx_arxenal/src/arxenal_components.cpp
#include "xlinx/arxenal_components.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <set>
#include <utility>
#include "arxenal/cards.hpp"
#include "arxenal/cells.hpp"
#include "arxenal/choose.hpp"
#include "arxenal/colour.hpp"
#include "arxenal/colour_math.hpp"
#include "arxenal/controls.hpp"
#include "arxenal/days.hpp"
#include "arxenal/letters.hpp"
#include "arxenal/media.hpp"
#include "arxenal/mixing.hpp"
#include "arxenal/moves.hpp"
#include "arxenal/pickers.hpp"
#include "arxenal/shaping.hpp"
#include "arxenal/surfaces.hpp"
#include "arxenal/values.hpp"
#include "arxenal/version.hpp"

namespace xlinx {
namespace {

// Those of `together` there
constexpr const char *WHOLES[] = {"range_slider", "cell", "pad", "time_picker", "color_picker", "weekdays", "channels", "envelope", "mixer_strip", "transport"};

// Those of a choice
constexpr const char *CHOICES[] = {"segmented", "radio", "tabs", "wheel", "bottom_bar"};

template <size_t N> bool is_one(const char *const (&names)[N], const std::string &component)
{
    return std::any_of(std::begin(names), std::end(names), [&](const char *name) { return component == name; });
}

std::vector<arx::Choice> choices_of(const std::vector<Option> &options)
{
    std::vector<arx::Choice> choices;
    for (const Option &one : options) {
        choices.push_back({one.id, one.label});
    }
    return choices;
}

// Two of them have all of their options beside each other, each with the same part of the width. A row says more than names that
// are cut. The others have a line for each, or move sideways
bool fits(const PanelEntry &choice, const arx::Theme &theme, int width)
{
    const auto asks = [&](auto options, auto &&says) {
        options.choices = choices_of(choice.options);
        return says(options, theme, width);
    };
    const std::string &name = choice.shown_as->component;
    return name == "segmented"    ? asks(arx::SegmentedOptions(), arx::Segmented::fits)
           : name == "bottom_bar" ? asks(arx::BottomBarOptions(), arx::BottomBar::fits)
                                  : true;
}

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
    std::optional<OtherUnit> other;     // That of whoever reads it, for a value that a finger is ahead with
};

struct ArxenalComponents::Hand {
    arx::Ref<arx::Stage> stage;
    arx::Ref<arx::CardHand> drawn;
    int shown = -1, first = 0;          // As in a list: which one is selected, and the place of the first card
};

// Several rows that are one thing. What a hand does to it is each part's own input: a range is put somewhere, and the others are tapped
struct ArxenalComponents::Several {
    struct Has {
        PanelEntry is;
        double shown = 0;
    };
    arx::Ref<arx::Stage> stage;
    arx::Ref<arx::Component> drawn;
    std::string made_for;
    std::string view, held;             // As of a Way
    std::map<std::string, Has> parts;
    std::vector<Option> options;        // Of a choice
    std::function<void()> follow;       // Brings it to what the parts are now. None of it calls back
    std::map<std::string, int> given;   // Of those that say all their parts at once: what they had before a hand came
    Input input;

    const Has *part(const std::string &name) const
    {
        const auto at = parts.find(name);
        return at == parts.end() ? nullptr : &at->second;
    }
    bool has(const std::string &name) const { return part(name); }
    const Range *range(const std::string &name) const { return has(name) && part(name)->is.range ? &*part(name)->is.range : nullptr; }
    std::string label(const std::string &name) const { return has(name) ? part(name)->is.label : std::string(); }
    bool on(const std::string &name) const { return has(name) && part(name)->is.on.value_or(false); }
    double at(const std::string &name) const { return has(name) ? part(name)->shown : 0; }
    float number(const std::string &name) const { return static_cast<float>(at(name)); }
    int whole(const std::string &name) const { return static_cast<int>(std::lround(at(name))); }
    float min(const std::string &name) const { return range(name) ? static_cast<float>(range(name)->min) : 0; }
    float max(const std::string &name) const { return range(name) ? static_cast<float>(range(name)->max) : 1; }
    float step(const std::string &name) const { return range(name) ? static_cast<float>(range(name)->step) : 1; }
    std::string unit(const std::string &name) const { return range(name) ? range(name)->unit : std::string(); }
    int steps(const std::string &name) const
    {
        const Range *it = range(name);
        return it && it->step > 0 ? std::max(1, static_cast<int>(std::lround((it->max - it->min) / it->step))) : 1;
    }
    float share(const std::string &name) const
    {
        const Range *it = range(name);
        return it && it->max > it->min ? static_cast<float>((at(name) - it->min) / (it->max - it->min)) : 0;
    }
    void put_share(const std::string &name, double share) const
    {
        if (const Range *it = range(name); it && input.drag) {
            input.drag(it->affordance.c_str(), std::clamp(share, 0.0, 1.0), held.c_str());
        }
    }
    void put(const std::string &name, double value) const
    {
        if (const Range *it = range(name); it && it->max > it->min) {
            put_share(name, (value - it->min) / (it->max - it->min));
        }
    }
    // Only what a hand has changed
    void put_all(const std::map<std::string, int> &all)
    {
        for (const auto &[name, value] : all) {
            if (has(name) && value != given[name]) {
                given[name] = value;
                put(name, value);
            }
        }
    }
    // The kit shows at once what a hand has chosen. Here that is only asked for: it stays at what the engine says, which may be no
    void ask(const std::string &id) const
    {
        input.gesture("tap", id.c_str());
        if (follow) {
            follow();
        }
    }
    void tap(const std::string &name) const { ask(part(name)->is.id); }
    std::function<void()> press(const std::string &name) const
    {
        return has(name) ? std::function<void()>([this, name] { tap(name); }) : nullptr;
    }
    std::function<void(bool)> flip(const std::string &name) const
    {
        return has(name) ? std::function<void(bool)>([this, name](bool) { tap(name); }) : nullptr;
    }
    // What to write for a part, as in its row. `counts_shares`: the kit has the value as a share of the way
    arx::Says words(const std::string &name, bool counts_shares = false) const
    {
        return arx::Says([this, name, counts_shares](float is) {
            const Range *it = range(name);
            if (!it) {
                return std::string();
            }
            const double value = counts_shares ? it->min + std::round(static_cast<double>(is) * (it->max - it->min) / it->step) * it->step : static_cast<double>(is);
            const double near = it->step / 1000;
            return reading(*it, std::abs(value - it->value) < near ? it->value : value);
        });
    }
    // The same only where the app has words. If not, the kit writes the number
    arx::Says own_words(const std::string &name) const { return range(name) && !range(name)->says.empty() ? words(name) : arx::Says(); }
    std::vector<arx::Mark> marks(const std::string &name) const
    {
        std::vector<arx::Mark> all;
        for (const double mark : range(name) ? range(name)->marks : std::vector<double>()) {
            all.push_back({static_cast<float>(mark)});
        }
        return all;
    }
};

ArxenalComponents::ArxenalComponents(arx::Skin skin, arx::Metrics metrics, arx::Fonts fonts, Input input)
    : _skin(std::move(skin)), _metrics(metrics), _fonts(fonts), _input(input), _way(std::make_unique<Way>()), _hand(std::make_unique<Hand>())
{
}

ArxenalComponents::~ArxenalComponents() = default;

std::string ArxenalComponents::draws(const char *screen, const char *touch)
{
    std::string wholes;
    const auto add = [&](const char *name) { wholes += std::string(",\"") + name + "\":{}"; };
    std::for_each(std::begin(WHOLES), std::end(WHOLES), add);
    std::for_each(std::begin(CHOICES), std::end(CHOICES), add);
    return std::string(R"({"surfaces":{")") + screen + R"(":{"arxenal":)" + std::to_string(arx::CATALOGUE_VERSION) +
           R"(,"components":{"card_hand":{"items":)" + std::to_string(arx::CardHand::MOST) + R"(},"fader":{},"dial":{})" + wholes + R"(}}},"components":{")" + touch + R"(":{"input":{"gestures":{"drag":"adjust"}}}}})";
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

// A finger on any part of it: what it does is for the view that is there now
template <class T> static void hears_finger(lv_obj_t *drawn, T &its)
{
    lv_obj_tree_walk(drawn, [](lv_obj_t *obj, void *to) {
        lv_obj_add_event_cb(obj, [](lv_event_t *event) {
            T &one = *static_cast<T *>(lv_event_get_user_data(event));
            one.held = one.view;
        }, static_cast<lv_event_code_t>(LV_EVENT_PRESSED | LV_EVENT_PREPROCESS), to);
        return LV_OBJ_TREE_WALK_NEXT;
    }, &its);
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
    way.other = value.other_unit;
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
            // The app's own words. For a value that a finger is ahead with there are only those of the unit that is read here
            options.says = arx::Says([this](float at) {
                return std::fabs(static_cast<double>(at) - _way->shown) < _way->step / 2 ? _way->text : _way->other ? _way->other->words(at) : std::string();
            });
            options.lets_through = true;        // What isn't its ring is the scene's
            way.drawn = arx::dial(place, std::move(options));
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
        hears_finger(way.drawn->obj(), way);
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
        options.lets_through = true;            // What isn't a card is the scene's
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

// --- several controls in one ------------------------------------------------------------------------------------------

namespace {

using Made = arx::Ref<arx::Component>;
const char *const STAGES[] = {"attack", "hold", "decay", "sustain", "release"};
const char *const WEEK[] = {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"};

struct Look {
    std::string label;
    arx::Tone tone;
    int width, side;                    // Of the column, and of the screen
};

template <class S> Made make_pad(lv_obj_t *place, S &its, const Look &look)
{
    arx::XyFieldOptions options;
    options.label = look.label;
    options.x = "x", options.y = "y", options.can_choose = false;
    options.width = look.width, options.size = look.side * 48 / 100;
    for (const char *name : {"x", "y"}) {
        arx::XyTarget one;
        one.id = name, one.label = its.label(name), one.unit = its.unit(name);
        one.value = its.number(name), one.min = its.min(name), one.max = its.max(name), one.step = its.step(name);
        one.marks = its.marks(name), one.says = its.own_words(name);
        options.targets.push_back(std::move(one));
    }
    options.on_change = [&its](const std::string &name, float value) { its.put(name, static_cast<double>(value)); };
    const auto made = arx::xy_field(place, std::move(options));
    its.follow = [&its, made] {
        for (const char *name : {"x", "y"}) {
            made->set_says(name, its.own_words(name)), made->set(name, its.number(name));
        }
    };
    return made;
}

template <class S> Made make_range_slider(lv_obj_t *place, S &its, const Look &look)
{
    arx::RangeSliderOptions options;
    options.label = look.label;
    options.low = its.number("low"), options.high = its.number("high");
    options.min = its.min("low"), options.max = its.max("high"), options.step = its.step("low"), options.unit = its.unit("low");
    options.width = look.width;
    options.low_says = its.own_words("low"), options.high_says = its.own_words("high");
    options.on_change = [&its](float low, float high) {
        for (const auto &[name, value] : {std::pair("low", low), std::pair("high", high)}) {
            if (std::abs(value - its.number(name)) > its.step(name) / 1000) {
                its.put(name, static_cast<double>(value));
            }
        }
    };
    const auto made = arx::range_slider(place, std::move(options));
    its.follow = [&its, made] {
        made->set_low_says(its.own_words("low")), made->set_high_says(its.own_words("high"));
        made->set(its.number("low"), its.number("high"));
    };
    return made;
}

template <class S> Made make_envelope(lv_obj_t *place, S &its, const Look &look)
{
    arx::EnvelopeOptions options;
    options.label = look.label, options.tone = look.tone, options.width = look.width;
    for (const char *name : STAGES) {
        if (!its.has(name)) {
            continue;
        }
        arx::EnvelopeStage stage;
        stage.id = name, stage.label = its.label(name);
        if (std::string(name) == "sustain") {
            stage.level = its.share(name), stage.level_steps = its.steps(name), stage.level_says = its.words(name, true);
        } else {
            // It falls to where the next one is, and to nothing without one
            stage.fixed = true, stage.place = its.share(name), stage.steps = its.steps(name), stage.time_says = its.words(name, true);
            if (std::string(name) == "release" || (std::string(name) == "decay" && !its.has("sustain"))) {
                stage.level = 0.0f;
            } else if (std::string(name) != "decay") {
                stage.level = 1.0f;
            }
        }
        options.stages.push_back(std::move(stage));
    }
    options.on_change = [&its](const std::string &name, const std::string &, float share) { its.put_share(name, static_cast<double>(share)); };
    const auto made = arx::envelope(place, std::move(options));
    its.follow = [&its, made] {
        for (const char *name : STAGES) {
            if (its.has(name)) {
                const bool level = std::string(name) == "sustain";
                level ? made->set(name, {}, its.share(name)) : made->set(name, its.share(name), {});
            }
        }
    };
    return made;
}

template <class S> Made make_mixer_strip(lv_obj_t *place, S &its, const Look &look)
{
    arx::MixerStripOptions options;
    options.label = look.label, options.tone = look.tone;
    options.level = its.number("level"), options.min = its.min("level"), options.max = its.max("level"), options.level_steps = its.steps("level");
    options.level_says = its.words("level");
    options.length = look.side * (its.has("pan") ? 19 : 36) / 100;
    options.on_level = [&its](float value) { its.put("level", static_cast<double>(value)); };
    const bool even = its.min("pan") == -its.max("pan");        // From left to right the kit has words of its own
    if (its.has("pan")) {
        options.pan = its.number("pan"), options.pan_min = its.min("pan"), options.pan_max = its.max("pan"), options.pan_step = its.step("pan");
        options.pan_middle = (options.pan_min + options.pan_max) / 2;
        options.pan_says = even ? its.own_words("pan") : its.words("pan");
        options.on_pan = [&its](float value) { its.put("pan", static_cast<double>(value)); };
    }
    options.mute = its.on("mute"), options.solo = its.on("solo"), options.arm = its.on("arm");
    options.on_mute = its.flip("mute"), options.on_solo = its.flip("solo"), options.on_arm = its.flip("arm");
    const auto made = arx::mixer_strip(place, std::move(options));
    its.follow = [&its, made] {
        made->set_level(its.number("level"));
        if (its.has("pan")) {
            made->set_pan(its.number("pan"));
        }
        made->set_mute(its.on("mute")), made->set_solo(its.on("solo")), made->set_arm(its.on("arm"));
    };
    return made;
}

template <class S> Made make_cell(lv_obj_t *place, S &its, const Look &look, const std::string *color)
{
    arx::CellOptions options;
    options.label = look.label, options.tone = look.tone;
    options.on = its.on("on"), options.amount = its.share("amount"), options.step = 1.0f / static_cast<float>(its.steps("amount"));
    if (uint32_t rgba = 0; color && arx::colour::parse(*color, rgba)) {
        options.color = arx::colour::rgb_of(rgba);
    }
    options.size = look.side * 36 / 100;
    options.amount_says = its.words("amount", true);
    options.on_change = its.flip("on");
    options.on_amount = [&its](float share) { its.put_share("amount", static_cast<double>(share)); };
    const auto made = arx::cell(place, std::move(options));
    its.follow = [&its, made] { made->set(its.on("on"), its.share("amount")); };
    return made;
}

template <class S> uint32_t rgba_of(const S &its)
{
    const auto byte = [&](const char *name) { return static_cast<uint32_t>(std::clamp(its.whole(name), 0, 255)); };
    const int alpha = its.has("alpha") ? arx::colour::alpha_at(std::clamp(its.whole("alpha"), 0, 100)) : 255;
    return arx::colour::with_alpha(byte("red") << 16 | byte("green") << 8 | byte("blue"), alpha);
}

template <class S> Made make_channels(lv_obj_t *place, S &its, const Look &look)
{
    const auto text = [&its] { return its.has("alpha") ? arx::colour::rgba_text(rgba_of(its)) : arx::colour::rgb_text(arx::colour::rgb_of(rgba_of(its))); };
    const auto split = [](uint32_t rgba) {
        return std::map<std::string, int>{{"red", rgba >> 24 & 255}, {"green", rgba >> 16 & 255}, {"blue", rgba >> 8 & 255}, {"alpha", arx::colour::percent_of(arx::colour::alpha_of(rgba))}};
    };
    arx::ChannelsOptions options;
    options.label = look.label, options.value = text(), options.alpha = its.has("alpha"), options.width = look.width;
    options.step = static_cast<int>(its.step("red"));
    options.on_change = [&its, split](const std::string &, uint32_t rgba) { its.put_all(split(rgba)); };
    const auto made = arx::channels(place, std::move(options));
    its.follow = [&its, made, text, split] {
        made->set_value(text());
        its.given = split(made->rgba());
    };
    return made;
}

template <class S> Made make_color_picker(lv_obj_t *place, S &its, const Look &look)
{
    arx::ColorOptions options;
    options.size = look.side * 60 / 100;
    options.empty_middle = true;                // What would be there stands above and below it
    options.hue = std::min(its.whole("hue"), 359), options.light = its.whole("light");
    options.saturation = its.has("saturation") ? its.whole("saturation") : -1, options.alpha = its.has("alpha") ? its.whole("alpha") : -1;
    options.on_change = [&its](const arx::PickedColor &now) {
        its.put_all({{"hue", now.hue}, {"saturation", now.saturation}, {"light", now.light}, {"alpha", now.alpha}});
    };
    const auto made = arx::color_picker(place, std::move(options));
    const auto have = [made] { return std::map<std::string, int>{{"hue", made->hue()}, {"saturation", made->saturation()}, {"light", made->light()}, {"alpha", made->alpha()}}; };
    its.follow = [&its, made, have] {
        std::map<std::string, int> now = have();
        bool same = true;
        for (const auto &[name, value] : now) {
            same = same && (!its.has(name) || value == (name == "hue" ? std::min(its.whole(name), 359) : its.whole(name)));
        }
        if (!same && its.has("saturation")) {
            const auto part = [&](const char *name, int otherwise) { return static_cast<float>(its.has(name) ? its.whole(name) : otherwise); };
            const uint32_t rgb = arx::colour::from_hsl({part("hue", 0), part("saturation", 100) / 100, part("light", 50) / 100});
            made->set_rgba(arx::colour::with_alpha(rgb, arx::colour::alpha_at(static_cast<int>(part("alpha", 100)))));
        } else if (!same) {
            made->set(std::min(its.whole("hue"), 359), its.whole("light"));
        }
        its.given = have();
    };
    return made;
}

template <class S> Made make_time_picker(lv_obj_t *place, S &its, const Look &look)
{
    arx::TimeOptions options;
    options.label = look.label;
    options.hour = its.whole("hour"), options.minute = its.whole("minute"), options.step = std::max(1, static_cast<int>(its.step("minute")));
    const bool seconds = its.has("second");
    if (seconds) {                              // Both are told of an hour then, and one of them is enough
        options.second = its.whole("second");
        options.on_time = [&its](int hour, int minute, int second) { its.put_all({{"hour", hour}, {"minute", minute}, {"second", second}}); };
    } else {
        options.on_change = [&its](int hour, int minute) { its.put_all({{"hour", hour}, {"minute", minute}}); };
    }
    const auto made = arx::time_picker(place, std::move(options));
    its.follow = [&its, made, seconds] {
        made->set(its.whole("hour"), its.whole("minute"));
        its.given = {{"hour", made->hour()}, {"minute", made->minute()}};
        if (seconds) {
            made->set_second(its.whole("second"));
            its.given["second"] = made->second().value_or(0);
        }
    };
    return made;
}

template <class S> Made make_weekdays(lv_obj_t *place, S &its, const Look &look)
{
    const auto days = [&its] {
        std::vector<std::string> all;
        std::copy_if(std::begin(WEEK), std::end(WEEK), std::back_inserter(all), [&](const char *day) { return its.on(day); });
        return all;
    };
    arx::WeekdaysOptions options;
    options.label = look.label, options.days = days(), options.width = look.width;
    options.on_change = [&its](const std::vector<std::string> &now) {
        for (const char *day : WEEK) {      // Against what it showed: the engine may not have heard of the day before
            const int on = std::find(now.begin(), now.end(), day) != now.end();
            if (std::exchange(its.given[day], on) != on) {
                its.tap(day);
            }
        }
    };
    const auto made = arx::weekdays(place, std::move(options));
    its.follow = [&its, made, days] {
        made->set_days(days());
        for (const char *day : WEEK) {
            its.given[day] = its.on(day);
        }
    };
    return made;
}

template <class S> Made make_transport(lv_obj_t *place, S &its)
{
    arx::TransportOptions options;
    options.playing = its.on("play"), options.record = its.on("record"), options.loop = its.on("loop"), options.metronome = its.on("metronome");
    options.on_play = its.flip("play"), options.on_record = its.flip("record"), options.on_loop = its.flip("loop"), options.on_metronome = its.flip("metronome");
    options.on_previous = its.press("previous"), options.on_next = its.press("next"), options.on_stop = its.press("stop");
    if (its.has("tempo")) {
        options.tempo = its.number("tempo"), options.slowest = its.min("tempo"), options.fastest = its.max("tempo"), options.tempo_step = its.step("tempo");
        options.tempo_says = its.own_words("tempo"), options.tempo_unit = its.unit("tempo");
        options.on_tempo = [&its](float value) { its.put("tempo", static_cast<double>(value)); };
    }
    const auto made = arx::transport(place, std::move(options));
    its.follow = [&its, made] {
        made->set_playing(its.on("play")), made->set_record(its.on("record")), made->set_loop(its.on("loop")), made->set_metronome(its.on("metronome"));
        if (its.has("tempo")) {
            made->set_tempo_says(its.own_words("tempo")), made->set_tempo(its.number("tempo"));
        }
    };
    return made;
}

template <class S> Made make(const ShownAs &shown_as, lv_obj_t *place, S &its, const Look &look)
{
    const std::string &name = shown_as.component;
    return name == "pad" ? make_pad(place, its, look) : name == "range_slider" ? make_range_slider(place, its, look)
         : name == "envelope" ? make_envelope(place, its, look) : name == "mixer_strip" ? make_mixer_strip(place, its, look)
         : name == "cell" ? make_cell(place, its, look, word(shown_as.looks, "color")) : name == "channels" ? make_channels(place, its, look)
         : name == "color_picker" ? make_color_picker(place, its, look) : name == "time_picker" ? make_time_picker(place, its, look)
         : name == "weekdays" ? make_weekdays(place, its, look) : make_transport(place, its);
}

// A choice with all of its options. What is chosen is what the engine says: a tap only asks for it
template <class S> int chosen_of(const S &its)
{
    const auto at = std::find_if(its.options.begin(), its.options.end(), [](const Option &one) { return one.on; });
    return at == its.options.end() ? -1 : static_cast<int>(at - its.options.begin());
}

template <class S, class Options, class Create> Made make_choice(lv_obj_t *place, S &its, const Look &look, Options options, Create create)
{
    options.label = look.label, options.width = look.width, options.chosen = chosen_of(its);
    options.on_change = [&its](int to) {
        if (to >= 0 && static_cast<size_t>(to) < its.options.size()) {
            its.ask(its.options[static_cast<size_t>(to)].id);
        }
    };
    const auto made = create(place, std::move(options));
    its.follow = [&its, made] { made->choose(chosen_of(its)); };
    return made;
}

template <class S> Made make_choice(const std::string &name, lv_obj_t *place, S &its, const Look &look)
{
    if (name == "wheel") {
        arx::WheelOptions options;
        for (const Option &one : its.options) {
            options.items.push_back(one.label), options.ids.push_back(one.id);
        }
        return make_choice(place, its, look, std::move(options), arx::wheel);
    }
    const auto made = [&](auto options, auto create) {
        options.choices = choices_of(its.options);
        return make_choice(place, its, look, std::move(options), create);
    };
    return name == "radio" ? made(arx::RadioOptions(), arx::radio) : name == "tabs" ? made(arx::TabsOptions(), arx::tabs)
         : name == "bottom_bar" ? made(arx::BottomBarOptions(), arx::bottom_bar) : made(arx::SegmentedOptions(), arx::segmented);
}

// What the app calls the parts. The switches of a strip have only a letter, so where two would be the same they keep the kit's
std::vector<arx::PartName> names_of(const Together &together, const std::vector<Components::Part> &parts)
{
    static const std::map<std::string, std::string> SWITCHES = {{"mute", "M"}, {"solo", "S"}, {"arm", "R"}};
    const bool strip = together.shown_as.component == "mixer_strip";
    std::set<std::string> letters;
    bool clash = false;
    for (const auto &part : parts) {
        if (strip && SWITCHES.count(part.is->part)) {
            clash = !letters.insert(arx::letters::upper(arx::letters::at(part.is->label, 0))).second || clash;
        }
    }
    std::vector<arx::PartName> names;
    for (const auto &part : parts) {
        const auto kits = SWITCHES.find(part.is->part);
        names.push_back({part.is->part, part.is->label, clash && kits != SWITCHES.end() ? kits->second : std::string()});
    }
    return names;
}

} // namespace

bool ArxenalComponents::draws(const Together &together) const
{
    return is_one(WHOLES, together.shown_as.component);
}

int ArxenalComponents::width_in(int side) const
{
    return _metrics.round ? side * 3 / 4 : side - _metrics.px(16);
}

bool ArxenalComponents::draws_choice(const PanelEntry &entry, int side) const
{
    return entry.shown_as && is_one(CHOICES, entry.shown_as->component) && fits(entry, theme(false), width_in(side));
}

Components::Whole ArxenalComponents::whole(lv_obj_t *place, const Together &together, const std::vector<Part> &parts, const std::string &view)
{
    for (auto one = _several.begin(); one != _several.end();) {         // What has gone with its page
        one = one->second->drawn || one->first == together.id ? std::next(one) : _several.erase(one);
    }
    std::unique_ptr<Several> &kept = _several[together.id];
    if (!kept) {
        kept = std::make_unique<Several>();
    }
    Several &its = *kept;
    its.input = _input;
    its.view = view;
    its.parts.clear();
    its.options = parts.size() == 1 ? parts.front().is->options : std::vector<Option>();
    const bool is_choice = !its.options.empty();
    const int side = lv_obj_get_style_width(place, LV_PART_MAIN);
    std::string made_for = std::to_string(side) + together.shown_as.component + '\n' + together.label;
    for (const auto &[name, look] : together.shown_as.looks) {
        const std::string *said = std::get_if<std::string>(&look);
        made_for += '\n' + name + '=' + (said ? *said : std::get<bool>(look) ? "yes" : "no");
    }
    for (const Option &one : its.options) {
        made_for += '\n' + one.id + ' ' + one.label;
    }
    for (const Part &part : parts) {
        its.parts[part.is->part] = {*part.is, part.shown};
        made_for += '\n' + part.is->part + ' ' + part.is->id + ' ' + part.is->label;
        if (const auto &range = part.is->range) {
            made_for += ' ' + std::to_string(range->min) + ' ' + std::to_string(range->max) + ' ' + std::to_string(range->step) + ' ' + range->unit + (range->says.empty() ? "" : " says");
            for (const double mark : range->marks) {
                made_for += ' ' + std::to_string(mark);
            }
        }
    }
    if (!its.drawn || !its.stage || its.stage->root() != place || its.made_for != made_for) {
        its.made_for = std::move(made_for);
        its.stage = stage_on(place, theme(false));
        lv_obj_add_flag(place, LV_OBJ_FLAG_EVENT_BUBBLE);
        const Look look{together.label, tone(together.shown_as.looks), width_in(side), side};
        its.drawn = is_choice ? make_choice(together.shown_as.component, place, its, look) : make(together.shown_as, place, its, look);
        if (!is_choice) {
            its.drawn->set_part_names(names_of(together, parts));
        }
        hears_finger(its.drawn->obj(), its);
    }
    its.follow();
    std::vector<arx::DisabledPart> off;
    std::string on;
    bool held = false;
    for (const Part &part : parts) {
        if (!part.is->enabled) {
            off.push_back({part.is->part, {}});
        }
        if (part.on) {
            on = part.is->part, held = part.held;
        }
    }
    const int reach = _metrics.px(8), height = its.drawn->size().h;     // What it draws beyond its box, such as a shadow
    lv_obj_align(its.drawn->obj(), LV_ALIGN_TOP_MID, 0, reach);
    if (is_choice) {
        // The dial is on all of it, as on a row, and a press opens the list. One that is off isn't so to the kit: a tap asks why
        lv_obj_set_style_outline_width(its.drawn->obj(), on.empty() ? 0 : _metrics.px(3), 0);
        lv_style_value_t pad{};                 // lv_obj_set_style_outline_pad isn't among what BonobOS 0.2 offers to apps
        pad.num = _metrics.px(4);
        lv_obj_set_local_style_prop(its.drawn->obj(), LV_STYLE_OUTLINE_PAD, pad, 0);
        lv_obj_set_style_outline_color(its.drawn->obj(), lv_color_hex(_skin.colors.focus), 0);
        lv_obj_set_style_radius(its.drawn->obj(), _metrics.px(14), 0);
        return {height + 2 * reach, false, true, true};
    }
    its.drawn->set_disabled_parts(std::move(off));
    its.drawn->set_marked_part(on, held);       // The dial is the scene's: Theme::without_dial
    const std::string &name = together.shown_as.component;
    // `writes` in protocol/arxenal/shown_as.json, from version 14 on
    const bool writes = name == "mixer_strip" ? on == "level" : name == "transport" ? on == "tempo" : name != "cell" && name != "color_picker" && name != "weekdays";
    // `names` there: an envelope writes "Sustain 70%" by itself, in the app's words
    return {height + 2 * reach, name != "time_picker" && name != "transport" && name != "color_picker", name == "envelope", writes};
}

} // namespace xlinx
