#include <cmath>
#include <cstdio>
#include "convert.hpp"
using namespace convert;

static int s_failed = 0;
#define CHECK(cond) do { if (!(cond)) { s_failed++; printf("FAIL %s:%d  %s\n", __func__, __LINE__, #cond); } } while (0)
#define SAME(a, b) do { const std::string x = (a); if (x != (b)) { s_failed++; printf("FAIL %d  \"%s\", not \"%s\"\n", __LINE__, x.c_str(), b); } } while (0)
static bool near(double a, double b, double by = 0.01) { return std::fabs(a - b) < by; }

static void test_amounts()
{
    CHECK(near(convert::convert(1, TBSP, TSP, 0), 3));
    CHECK(near(convert::convert(1, CUP, TBSP, 0), 16));
    CHECK(near(convert::convert(1, CUP, FL_OZ, 0), 8));
    CHECK(near(convert::convert(1, CUP, ML, 0), 236.59));
    CHECK(near(convert::convert(1, GALLON, QUART, 0), 4) && near(convert::convert(1, QUART, PINT, 0), 2));
    CHECK(near(convert::convert(1, GALLON, LITER, 0), 3.785));
    CHECK(near(convert::convert(1, LB, GRAM, 0), 453.59) && near(convert::convert(1, KG, LB, 0), 2.2046));
    CHECK(near(convert::convert(350, FAHRENHEIT, CELSIUS, 0), 176.67) && near(convert::convert(100, CELSIUS, FAHRENHEIT, 0), 212));
    CHECK(near(convert::convert(9, INCH, CM, 0), 22.86));
    CHECK(near(convert::convert(2, CUP, GRAM, 1), 240) && near(convert::convert(240, GRAM, CUP, 1), 2));
    CHECK(needs_ingredient(CUP, GRAM) && !needs_ingredient(CUP, ML) && !possible(CUP, CELSIUS) && !possible(INCH, LB));
    for (int from = 0; from < UNIT_COUNT; from++) {
        for (int to = 0; to < UNIT_COUNT; to++) {
            CHECK(near(convert::convert(convert::convert(7, from, to, 3), to, from, 3), 7, 1e-6));
        }
    }
}

static void test_dial()
{
    double cups = 0;
    std::string seen;
    for (int i = 0; i < 8; i++) { cups = turn(cups, CUP, 1, false); seen += format(cups, CUP) + ","; }
    SAME(seen, "1/4,1/3,1/2,2/3,3/4,1,1 1/4,1 1/3,");
    for (int i = 0; i < 8; i++) { cups = turn(cups, CUP, -1, false); }
    CHECK(cups == 0 && turn(0, CUP, -1, false) == 0);
    SAME(format(turn(0, TSP, 1, false), TSP), "1/8");
    SAME(format(turn(1, TBSP, 1, false), TBSP), "1 1/2");
    CHECK(turn(237, ML, 1, false) == 240 && turn(237, ML, -1, false) == 235 && turn(235, ML, 1, true) == 250);
    CHECK(turn(0, CELSIUS, -1, false) == -5 && turn(9999, GRAM, 3, true) == 9999);
    CHECK(near(turn(0.3, LITER, 1, false), 0.4, 1e-9) && near(turn(0.3, LITER, -3, false), 0, 1e-9));
}

static void test_text()
{
    SAME(format(0, CUP), "0");
    SAME(format(0.3333, CUP), "1/3");
    SAME(format(2.9999, CUP), "3");
    SAME(format(236.59, ML), "237");
    SAME(format(0.0021, CUP), "0.002");
    SAME(format(14.79, ML), "14.8");
    SAME(format(1.5, LITER), "1.5");
    SAME(format(-0.2, CELSIUS), "0");
    SAME(format(176.67, CELSIUS), "177");
    SAME(unit_text(1, CUP), "cup");
    SAME(unit_text(0.5, CUP), "cup");
    SAME(unit_text(1.5, CUP), "cups");
    SAME(measure(5 / 16.0, CUP), "1/4 cup + 1 tbsp");
    SAME(measure(1.5, CUP), "");
    SAME(measure(1.6, CUP), "1 1/2 cups + 1 tbsp + 1 3/4 tsp");
    SAME(measure(4, TSP), "1 tbsp + 1 tsp");
    SAME(measure(2, TSP), "");
    SAME(measure(16, TBSP), "1 cup");
    SAME(measure(32, TBSP), "2 cups");
    SAME(measure(2.2046, LB), "2 lb + 3.3 oz");
    SAME(measure(1.9999, LB), "");
    SAME(measure(3.3, ML), "");
}

int main()
{
    test_amounts();
    test_dial();
    test_text();
    puts(s_failed ? "failed" : "all passed");
    return s_failed != 0;
}
