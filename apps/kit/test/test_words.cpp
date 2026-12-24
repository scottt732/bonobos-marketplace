#include <cstdio>
#include "words.hpp"

using namespace kit;

static int failures;
static void check(bool fine, const char *what)
{
    if (!fine) {
        failures++;
        printf("Wrong: %s\n", what);
    }
}
#define CHECK(what) check((what), #what)

int main()
{
    Affordance one;
    one.id = "go";
    CHECK(words::about(one) == "Action");
    CHECK(words::next(one, {}).op == Op::Invoke && words::next(one, {}).option.empty());
    one.primary = true;
    CHECK(words::about(one) == "Action, primary");

    Affordance fruit, options;
    fruit.choose_from = options.id = "fruit-options";
    options.kind = Kind::List;
    options.items = {{"apple", "Apple"}, {"fig", "Fig", true}};
    options.total = 2;
    CHECK(words::about(fruit) == "Action with options");
    CHECK(words::next(fruit, {fruit, options}).option == "apple");     // After the last comes the first
    options.items[1].chosen = false;
    CHECK(words::next(fruit, {fruit, options}).option == "apple");
    CHECK(words::next(fruit, {fruit}).option.empty());
    CHECK(words::without_options({one, fruit, options}).size() == 2 && words::without_options({one, options}).size() == 2);

    CHECK(words::about(options) == "List, 2 items" && words::next(options, {}).op == Op::Move);
    options.items[0].chosen = true;
    CHECK(words::about(options) == "List, 2 items, Apple");
    CHECK(words::next(options, {}).op == Op::Select && words::next(options, {}).option == "fig");

    Affordance light;
    light.kind = Kind::Toggle;
    light.on = true;
    light.enabled = false;
    CHECK(words::about(light) == "Toggle, on, disabled" && words::next(light, {}).op == Op::Flip);

    Affordance heat;
    heat.kind = Kind::Range;
    heat.value = 20.5f, heat.min = 5, heat.max = 30, heat.unit = "\xC2\xB0";
    CHECK(words::about(heat) == "Range, 20.5\xC2\xB0 of 5 to 30");
    CHECK(words::next(heat, {}).op == Op::Nudge && words::next(heat, {}).delta == 1);
    heat.value = 30;
    CHECK(words::next(heat, {}).op == Op::Set && words::next(heat, {}).value == 5);

    printf(failures ? "words: %d failed\n" : "words: all passed\n", failures);
    return failures ? 1 : 0;
}
