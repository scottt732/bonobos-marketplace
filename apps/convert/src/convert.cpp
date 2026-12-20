#include "convert.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace convert {

static constexpr double ML_PER_TSP = 4.92892159375;
static constexpr double G_PER_OZ = 28.349523125;

const Unit UNITS[UNIT_COUNT] = {
    {"Teaspoons", "tsp", "tsp", Kind::Volume, ML_PER_TSP, 0},
    {"Tablespoons", "tbsp", "tbsp", Kind::Volume, ML_PER_TSP * 3, 0},
    {"Fluid ounces", "fl oz", "fl oz", Kind::Volume, ML_PER_TSP * 6, 0.5},
    {"Cups", "cup", "cups", Kind::Volume, ML_PER_TSP * 48, 0},
    {"Pints", "pint", "pints", Kind::Volume, ML_PER_TSP * 96, 0.5},
    {"Quarts", "quart", "quarts", Kind::Volume, ML_PER_TSP * 192, 0.25},
    {"Gallons", "gallon", "gallons", Kind::Volume, ML_PER_TSP * 768, 0.25},
    {"Milliliters", "mL", "mL", Kind::Volume, 1, 5},
    {"Liters", "liter", "liters", Kind::Volume, 1000, 0.1},
    {"Ounces (weight)", "oz", "oz", Kind::Weight, G_PER_OZ, 0.5},
    {"Pounds", "lb", "lb", Kind::Weight, G_PER_OZ * 16, 0.25},
    {"Grams", "g", "g", Kind::Weight, 1, 5},
    {"Kilograms", "kg", "kg", Kind::Weight, 1000, 0.1},
    {"Fahrenheit", "\u00B0F", "\u00B0F", Kind::Temperature, 0, 5},
    {"Celsius", "\u00B0C", "\u00B0C", Kind::Temperature, 0, 5},
    {"Inches", "inch", "inches", Kind::Length, 25.4, 0.5},
    {"Centimeters", "cm", "cm", Kind::Length, 10, 1},
};

// Usual kitchen values. Flour and the like vary by a tenth with how the cup is filled.
const Ingredient INGREDIENTS[] = {
    {"Water", 236.6}, {"Flour", 120}, {"Sugar", 200}, {"Brown sugar, packed", 213}, {"Powdered sugar", 113},
    {"Butter", 227}, {"Milk", 242}, {"Oil", 216}, {"Honey", 336}, {"Maple syrup", 312}, {"Rice, uncooked", 198},
    {"Rolled oats", 90}, {"Cocoa powder", 84}, {"Cornstarch", 112}, {"Chocolate chips", 170}, {"Peanut butter", 270},
    {"Yogurt", 227}, {"Table salt", 288}, {"Baking soda", 288}, {"Baking powder", 192},
};
const int INGREDIENT_COUNT = static_cast<int>(std::size(INGREDIENTS));

static constexpr double MAX = 9999;

bool needs_ingredient(int from, int to)
{
    const Kind a = UNITS[from].kind, b = UNITS[to].kind;
    return (a == Kind::Volume && b == Kind::Weight) || (a == Kind::Weight && b == Kind::Volume);
}

bool possible(int from, int to)
{
    return UNITS[from].kind == UNITS[to].kind || needs_ingredient(from, to);
}

double convert(double amount, int from, int to, int ingredient)
{
    if (from == to || !possible(from, to)) {
        return amount;
    }
    if (UNITS[from].kind == Kind::Temperature) {
        return from == FAHRENHEIT ? (amount - 32) * 5 / 9 : amount * 9 / 5 + 32;
    }
    double base = amount * UNITS[from].size;
    if (needs_ingredient(from, to)) {
        const double g_per_ml = INGREDIENTS[ingredient].grams_per_cup / UNITS[CUP].size;
        base = UNITS[from].kind == Kind::Volume ? base * g_per_ml : base / g_per_ml;
    }
    return base / UNITS[to].size;
}

struct Fraction {
    double value;
    const char *text;
};
static constexpr Fraction CUPS[] = {{0, ""}, {0.25, "1/4"}, {1 / 3.0, "1/3"}, {0.5, "1/2"}, {2 / 3.0, "2/3"}, {0.75, "3/4"}};
static constexpr Fraction SPOONS[] = {{0, ""}, {0.125, "1/8"}, {0.25, "1/4"}, {0.5, "1/2"}, {0.75, "3/4"}};
static constexpr Fraction QUARTERS[] = {{0, ""}, {0.25, "1/4"}, {0.5, "1/2"}, {0.75, "3/4"}};

struct Fractions {
    const Fraction *list;
    int count;
};

// What the dial stops at and an amount is written with. None for units that use decimals.
static Fractions fractions(int unit)
{
    switch (unit) {
    case CUP:
        return {CUPS, static_cast<int>(std::size(CUPS))};
    case TSP:
        return {SPOONS, static_cast<int>(std::size(SPOONS))};
    case ML: case LITER: case GRAM: case KG: case FAHRENHEIT: case CELSIUS: case CM:
        return {nullptr, 0};
    default:
        return {QUARTERS, static_cast<int>(std::size(QUARTERS))};
    }
}

static double least(int unit)
{
    return UNITS[unit].kind == Kind::Temperature ? -100 : 0;
}

static double next_fraction(double amount, int unit, bool up)
{
    // A tablespoon is set in halves, though a quarter can be written
    const Fractions use = fractions(unit);
    const double near = 1e-4;
    double best = up ? MAX : 0;
    for (int whole = static_cast<int>(amount) - 1; whole <= static_cast<int>(amount) + 1; whole++) {
        for (int i = 0; i < use.count; i++) {
            const double value = whole + use.list[i].value;
            if (unit == TBSP && use.list[i].value != 0 && use.list[i].value != 0.5) {
                continue;
            }
            if (up && value > amount + near) {
                best = std::min(best, value);
            } else if (!up && value < amount - near) {
                best = std::max(best, value);
            }
        }
    }
    return best;
}

double turn(double amount, int unit, int steps, bool fast)
{
    const double step = UNITS[unit].step;
    for (int i = 0; i < std::abs(steps); i++) {
        if (step == 0) {
            amount = next_fraction(amount, unit, steps > 0);
        } else {
            const double by = fast && (step == 5 || step == 1) ? step * 5 : step;
            // To a whole number of steps, so an odd amount gets round
            const double at = amount / by;
            amount = by * (steps > 0 ? std::floor(at + 1 + 1e-6) : std::ceil(at - 1 - 1e-6));
        }
    }
    return std::clamp(amount, least(unit), MAX);
}

std::string format(double amount, int unit)
{
    char text[32];
    const Fractions use = fractions(unit);
    const int whole = static_cast<int>(amount + 0.004);
    for (int i = 0; i < use.count; i++) {
        if (amount >= 0 && std::fabs(amount - whole - use.list[i].value) < 0.004 && (whole || i || amount == 0)) {
            if (i == 0) {
                snprintf(text, sizeof(text), "%d", whole);
            } else if (whole == 0) {
                return use.list[i].text;
            } else {
                snprintf(text, sizeof(text), "%d %s", whole, use.list[i].text);
            }
            return text;
        }
    }
    const double size = std::fabs(amount);
    const int digits = UNITS[unit].kind == Kind::Temperature || size >= 99.95 ? 0 : size >= 9.995 ? 1 :
                       size >= 0.0995 ? 2 : 3;
    snprintf(text, sizeof(text), "%.*f", digits, amount);
    std::string out = text;
    if (digits > 0) {
        out.erase(out.find_last_not_of('0') + 1);
        if (out.back() == '.') {
            out.pop_back();
        }
    }
    return out == "-0" ? "0" : out;
}

const char *unit_text(double amount, int unit)
{
    return amount > 0 && amount < 1.004 ? UNITS[unit].one : UNITS[unit].many;
}

static void add(std::string &out, const std::string &part)
{
    out += (out.empty() ? "" : " + ") + part;
}

std::string measure(double amount, int unit)
{
    const std::string simple = format(amount, unit);
    const bool written_simply = simple.find('.') == std::string::npos;
    std::string out;
    if (unit == LB && !written_simply && amount >= 1) {
        const int pounds = static_cast<int>(amount);
        const double ounces = std::round((amount - pounds) * 160) / 10;
        if (ounces >= 16) {
            return std::to_string(pounds + 1) + " lb";
        }
        add(out, std::to_string(pounds) + " lb");
        if (ounces > 0) {
            add(out, format(ounces, OZ) + " oz");
        }
        return out;
    }
    const bool spoons = unit == TSP || unit == TBSP || unit == CUP;
    if (!spoons || (written_simply && !(unit == TSP && amount >= 3) && !(unit == TBSP && amount >= 4))) {
        return out;
    }
    // Everything on cups and spoons is a whole number of quarter teaspoons
    int quarters = static_cast<int>(std::lround(amount * UNITS[unit].size / ML_PER_TSP * 4));
    if (quarters <= 0 || quarters > 192 * 100) {
        return out;
    }
    static constexpr struct { int size; const char *text; } PARTS[] = {
        {144, "3/4 cup"}, {128, "2/3 cup"}, {96, "1/2 cup"}, {64, "1/3 cup"}, {48, "1/4 cup"},
    };
    const int cups = quarters / 192;
    quarters %= 192;
    std::string part;
    for (const auto &p : PARTS) {
        if (quarters >= p.size) {
            part = p.text;
            quarters -= p.size;
            break;
        }
    }
    if (cups) {
        add(out, std::to_string(cups) + (part.empty() ? (cups == 1 ? " cup" : " cups") : " " + part + (cups ? "s" : "")));
    } else if (!part.empty()) {
        add(out, part);
    }
    if (quarters >= 12) {
        add(out, std::to_string(quarters / 12) + " tbsp");
        quarters %= 12;
    }
    if (quarters) {
        add(out, format(quarters / 4.0, TSP) + " tsp");
    }
    return out;
}

} // namespace convert
