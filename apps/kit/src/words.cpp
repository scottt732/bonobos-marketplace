#include "words.hpp"

#include <cstdio>

using kit::Affordance;
using kit::Item;
using kit::Kind;
using kit::Op;
using kit::Operation;

namespace words {

static std::string number(float value)
{
    char text[24];
    snprintf(text, sizeof(text), "%.4g", static_cast<double>(value));
    return text;
}

static const Affordance *find(const std::vector<Affordance> &all, const std::string &id)
{
    for (const Affordance &one : all) {
        if (one.id == id) {
            return &one;
        }
    }
    return nullptr;
}

static std::string chosen_in(const std::vector<Item> &items)
{
    for (const Item &item : items) {
        if (item.chosen) {
            return item.label.empty() ? item.id : item.label;
        }
    }
    return {};
}

std::string about(const Affordance &one)
{
    std::string text;
    switch (one.kind) {
    case Kind::Action: text = one.choose_from.empty() ? "Action" : "Action with options"; break;
    case Kind::Toggle: text = one.on ? "Toggle, on" : "Toggle, off"; break;
    case Kind::Range: text = "Range, " + number(one.value) + one.unit + " of " + number(one.min) + " to " + number(one.max); break;
    case Kind::List: {
        const std::string chosen = chosen_in(one.items);
        text = "List, " + std::to_string(one.total) + (one.total == 1 ? " item" : " items") + (chosen.empty() ? "" : ", " + chosen);
        break;
    }
    }
    return one.primary ? text + ", primary" : one.enabled ? text : text + ", disabled";
}

// The item after the chosen one
static std::string after_chosen(const std::vector<Item> &items)
{
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].chosen) {
            return items[(i + 1) % items.size()].id;
        }
    }
    return {};
}

Operation next(const Affordance &one, const std::vector<Affordance> &all)
{
    Operation next;
    switch (one.kind) {
    case Kind::Action:
        next.op = Op::Invoke;
        if (const Affordance *options = one.choose_from.empty() ? nullptr : find(all, one.choose_from); options && !options->items.empty()) {
            next.option = after_chosen(options->items);
            if (next.option.empty()) {
                next.option = options->items[0].id;
            }
        }
        break;
    case Kind::Toggle:
        next.op = Op::Flip;
        break;
    case Kind::Range:
        next.op = one.value >= one.max ? Op::Set : Op::Nudge;
        next.value = one.min;
        next.delta = 1;
        break;
    case Kind::List:
        next.option = after_chosen(one.items);
        next.op = next.option.empty() ? Op::Move : Op::Select;
        next.delta = 1;
        break;
    }
    return next;
}

std::vector<Affordance> without_options(std::vector<Affordance> all)
{
    std::vector<Affordance> kept;
    for (const Affordance &one : all) {
        bool options = false;
        for (const Affordance &other : all) {
            options = options || (!other.choose_from.empty() && other.choose_from == one.id);
        }
        if (!options) {
            kept.push_back(one);
        }
    }
    return kept;
}

} // namespace words
