// sdks/esp-idf/xlinx/xlinx_lvgl/test/test_layout.cpp
#include <cstdio>
#include "xlinx/again.hpp"
#include "xlinx/gallery_layout.hpp"
#include "xlinx/scene_layout.hpp"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

using namespace xlinx;

static Gallery gallery(int window_start, int count, int total)
{
    Gallery g;
    g.window_start = window_start;
    g.total = total;
    for (int i = 0; i < count; ++i) {
        g.items.push_back({"e" + std::to_string(window_start + i), "", ""});
    }
    return g;
}

static std::vector<std::string> labels(const Rows &rows, int shown)
{
    std::vector<std::string> out;
    for (const WheelRow &row : wheel(rows, shown)) {
        out.push_back(row.label);
    }
    return out;
}

static void lists()
{
    Rows r;
    r.items = {{"a", "A"}, {"b", "B"}, {"c", "C"}, {"d", "D"}};
    using V = std::vector<std::string>;
    CHECK((labels(r, 0) == V{"", "", "A", "B", "C"}));
    CHECK((labels(r, 3) == V{"B", "C", "D", "", ""}));
    r.window_start = 10;
    r.total = 20;
    CHECK((labels(r, 13) == V{"B", "C", "D", "...", "..."}));
    CHECK((labels(r, 10) == V{"...", "...", "A", "B", "C"}));
    r.total = -1;
    CHECK((labels(r, 13) == V{"B", "C", "D", "", ""}));
    r.more = true;
    CHECK((labels(r, 13) == V{"B", "C", "D", "...", "..."}));
    CHECK((labels(Rows{}, 0) == V{"", "", "", "", ""}));

    for (int offset = -ROWS_EACH_SIDE; offset <= ROWS_EACH_SIDE; ++offset) {
        CHECK(row_at(233 + row_y(offset, 466), 466) == offset);     // a tap on what is drawn there
    }
    CHECK(!row_at(0, 466) && !row_at(465, 466));     // a tap on the prompt chooses nothing
}

static void values()
{
    Value v;
    v.max = 600;
    v.unit = "s";
    CHECK(reading(v, 65) == "1:05 / 10:00");
    v.max = 3723;
    CHECK(reading(v, 0) == "0:00 / 1:02:03" && reading(v, 3723) == "1:02:03 / 1:02:03");
    CHECK(reading(v, -5) == "0:00 / 1:02:03");
    v.unit = "%";
    v.max = 100;
    CHECK(reading(v, 35) == "35%" && permille(v, 35) == 350 && permille(v, 900) == 1000);
    v.unit = "";
    CHECK(reading(v, 0.5) == "0.5");
    v.assumed = true;
    CHECK(reading(v, 0.5) == "~0.5");
    v.assumed = false;
    v.says = "1.20 kHz";
    v.value = 80;
    CHECK(reading(v, 80) == "1.20 kHz" && reading(v, 81) == "~1.20 kHz");   // Ahead of the app it has no words of its own
    v.other_unit = OtherUnit{"°F", 1.8, 32, 1};     // Unless it knows how to write any value
    CHECK(reading(v, 80) == "1.20 kHz" && reading(v, 21.5) == "70.7 °F" && reading(v, -17.8) == "0.0 °F" && reading(v, -40) == "-40.0 °F");
    v.assumed = true;
    CHECK(reading(v, 21.5) == "~70.7 °F");
    v.assumed = false, v.other_unit.reset();
    v.says.clear();
    CHECK(reading(v, 100) == "100" && reading(v, 0) == "0" && reading(v, 0.05 * 3) == "0.15" && reading(v, 1200000) == "1200000");
    CHECK(reading(v, -0.25) == "-0.25" && reading(v, -0.0001) == "0" && reading(v, 19.9999) == "20" && reading(v, 7.005) == "7.005");
    v.max = v.min = 7;
    CHECK(permille(v, 7) == 0);
}

static void panels()
{
    for (int side : {240, 362, 466}) {
        const int title = 72, line = 30;
        const int lines = panel_lines(side, title, line, 5, false);
        // The second entry ends where the glass is still wide enough
        const int end = panel_top(side) + title + panel_gap(side) + lines * line + 2 * (panel_gap(side) + panel_row(side));
        CHECK(lines == 0 || end <= side * 5 / 6);
        CHECK(panel_lines(side, title, line, 1, false) >= lines);
        CHECK(panel_lines(side, title, line, 5, true) > lines);
        CHECK(panel_lines(side, 0, line, 5, false) > lines);
    }
    CHECK(panel_lines(466, 72, 30, 5, false) == 3 && panel_lines(362, 72, 30, 5, false) == 2);
    using L = EntryLook;
    CHECK((panel_line_sizes({L::Alone, L::Alone, L::Alone, L::Icon, L::Alone, L::Words}) == std::vector<int>{3, 1, 1, 1}));
    CHECK((panel_line_sizes({L::Alone, L::Alone, L::Alone, L::Alone, L::Alone}) == std::vector<int>{4, 1}));
    CHECK(panel_line_sizes({}).empty());
    for (int in_line = 2; in_line <= ALONE_IN_LINE; ++in_line) {        // no wider than an entry
        CHECK(in_line * panel_button(466, in_line) + (in_line - 1) * 2 * panel_gap(466) <= 466 * 3 / 4);
        CHECK(panel_button(466, in_line) >= panel_row(466));
    }
    CHECK(panel_lines(240, 72, 30, 5, false) == 0);
    CHECK(panel_lines(100, 500, 0, 5, true) == 0);
}

static void asks_again_with_longer_pauses()
{
    Again again;
    std::vector<uint32_t> at;
    const uint32_t start = UINT32_MAX - 5000;   // The clock may begin anew meanwhile
    for (uint32_t ms = 0; ms <= 130000; ms += 100) {
        if (again.due(start + ms)) {
            at.push_back(ms);                   // and that failed as well
        }
    }
    CHECK((at == std::vector<uint32_t>{2000, 6100, 14200, 30300, 60400, 90500, 120600}));
}

int main()
{
    asks_again_with_longer_pauses();
    lists();
    panels();
    values();
    Layout l = layout(gallery(10, 15, 240), 13);
    CHECK(l.center == 3);
    CHECK((l.keep == std::vector<int>{3, 2, 4, 1, 5}));

    l = layout(gallery(10, 15, 240), 10);       // first in the window
    CHECK(l.center == 0 && (l.keep == std::vector<int>{0, 1, 2}));

    l = layout(gallery(10, 15, 240), 40);       // ahead of the window: wait for the next scene
    CHECK(l.center == -1 && l.keep.empty());

    l = layout(gallery(0, 3, -1), 2);
    CHECK(l.center == 2);

    l = layout(gallery(0, 0, 0), 0);
    CHECK(l.center == -1);

    if (failures) {
        return 1;
    }
    std::puts("layout: ok");
    return 0;
}
