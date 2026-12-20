#pragma once

#include <string>

// Amounts as cooks write them. Knows nothing of screens, so it can be tested on a computer.
namespace convert {

enum class Kind { Volume, Weight, Temperature, Length };

struct Unit {
    const char *name;       // For picking
    const char *one;        // Next to an amount
    const char *many;
    Kind kind;
    double size;            // In mL, g or mm
    double step;            // Of the dial; 0 for the fractions on measuring cups and spoons
};

enum : int {
    TSP, TBSP, FL_OZ, CUP, PINT, QUART, GALLON, ML, LITER, OZ, LB, GRAM, KG, FAHRENHEIT, CELSIUS, INCH, CM, UNIT_COUNT
};
extern const Unit UNITS[UNIT_COUNT];

// How much a cup weighs
struct Ingredient {
    const char *name;
    double grams_per_cup;
};
extern const Ingredient INGREDIENTS[];
extern const int INGREDIENT_COUNT;

// Between volume and weight it depends on the ingredient
bool possible(int from, int to);
bool needs_ingredient(int from, int to);
double convert(double amount, int from, int to, int ingredient);

// The next amount on the dial. Fast turning takes larger steps where the steps are small.
double turn(double amount, int unit, int steps, bool fast);

// "1 1/2", "0.35" or "355"
std::string format(double amount, int unit);
const char *unit_text(double amount, int unit);
// How to measure an amount that no single cup or spoon holds: "1/4 cup + 1 tbsp". Empty if there is no need.
std::string measure(double amount, int unit);

} // namespace convert
