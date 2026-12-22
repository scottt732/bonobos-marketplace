#include <cstdio>
#include "menu_flow.hpp"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

using Page = MenuFlow::Page;
using Seen = MenuFlow::Seen;
constexpr uint32_t PATIENCE = MenuFlow::PATIENCE_MS, AGAIN = MenuFlow::AGAIN_MS;

constexpr Seen NOTHING{true, false, false, true};       // Opening a menu would do nothing
constexpr Seen OFFERED{true, true, false, true};
constexpr Seen OLD{true, true, false, false};           // As offered, from before the last gesture
constexpr Seen OPENED{true, true, true, true};
constexpr Seen OLD_OPENED{true, true, true, false};     // Open, from before the last `close`

static Seen offline(Seen seen)
{
    seen.connected = false;
    return seen;
}

// A flow with its menu pulled down at `now` and its scene in it
static MenuFlow filled(uint32_t now)
{
    MenuFlow flow;
    flow.update(now, OFFERED);
    flow.pulled(now);
    CHECK(flow.update(now, OFFERED).send_open);
    CHECK(flow.update(now + 30, OPENED).page == Page::Scene);
    return flow;
}

static void there_is_a_menu_only_where_it_does_something()
{
    MenuFlow flow;
    CHECK(!flow.update(0, NOTHING).offer);
    CHECK(flow.update(30, OFFERED).offer);
    CHECK(!flow.update(60, offline(OFFERED)).offer);
    const MenuFlow::Do swiped = flow.update(90, NOTHING);       // a list opened by a swipe in the picture
    CHECK(!swiped.hold && !swiped.offer && !swiped.send_close && !swiped.shut);
}

// Nothing that is done on the main screen could choose something in the menu
static bool harmless(const MenuFlow::Do &now)
{
    return !now.may_turn() && !now.may_touch("tap") && !now.may_touch("swipe_left") && !now.may_touch("swipe_down") &&
           !now.may_touch("swipe_up") && now.may_touch("swipe_right") && now.may_touch("long_press");
}

static bool works(const MenuFlow::Do &now)
{
    return now.may_turn() && now.may_touch("tap") && !now.hold && !now.stuck;
}

static void the_main_screen_never_chooses_in_the_menu()
{
    MenuFlow flow;
    CHECK(harmless(MenuFlow::Do()));        // before the first update
    CHECK(works(flow.update(0, OFFERED)) && works(flow.update(0, NOTHING)));
    flow.pulled(10);
    CHECK(harmless(flow.update(10, OFFERED)) && harmless(flow.update(40, OLD)) && harmless(flow.update(70, OPENED)));
    flow.gone(1000);
    // Every `close` gets lost
    for (uint32_t t = 1000; t < 60000; t += 30) {
        const MenuFlow::Do now = flow.update(t, OLD_OPENED);
        CHECK(harmless(now) && now.hold == (t < 1000 + PATIENCE) && now.stuck == !now.hold);
    }
    CHECK(works(flow.update(60000, OFFERED)));      // someone went back

    // Closed before anything came: the engine may have it open without this device knowing
    flow.pulled(70000);
    flow.update(70000, OFFERED);
    flow.gone(70060);
    CHECK(harmless(flow.update(70060, OLD)) && harmless(flow.update(74000, OLD)));
    CHECK(works(flow.update(74030, OFFERED)));

    // An engine that restarted answers nothing, but has nothing open either
    MenuFlow other = filled(0);
    other.gone(100);
    for (uint32_t t = 100; t < 100 + (MenuFlow::MOST_CLOSES + 1) * AGAIN; t += 30) {
        other.update(t, OLD);
    }
    CHECK(works(other.update(20000, OLD)));

    // A choice that ended it: at once
    MenuFlow third = filled(0);
    CHECK(works(third.update(100, OFFERED)));
}

static void the_engine_refuses()
{
    MenuFlow flow;
    flow.pulled(0);
    CHECK(flow.update(0, OFFERED).send_open);
    MenuFlow::Do now = flow.update(30, OLD);
    CHECK(!now.shut && now.page == Page::Loading);
    now = flow.update(60, OFFERED);         // heard, and nothing opened
    CHECK(now.shut && !now.send_close && !now.hold && now.page == Page::Same);
    flow.gone(90);
    now = flow.update(90, OFFERED);
    CHECK(!now.send_close && works(now));
}

static void a_lost_open_is_sent_again_once()
{
    MenuFlow flow;
    flow.pulled(0);
    int sent = 0;
    for (uint32_t t = 0; t < 20000; t += 30) {
        const bool now = flow.update(t, OLD).send_open;
        CHECK(!now || t == 0 || t == AGAIN);
        sent += now;
    }
    CHECK(sent == 2);
    CHECK(flow.update(20000, OPENED).page == Page::Scene);
    MenuFlow other = filled(0);
    CHECK(!other.update(AGAIN + 30, OPENED).send_open);
}

// It ended for a scene that may be from before `open`, which then opens something after all
static void opened_after_it_ended()
{
    MenuFlow flow;
    flow.pulled(0);
    flow.update(0, OFFERED);
    CHECK(flow.update(30, NOTHING).shut);
    MenuFlow::Do now = flow.update(60, OPENED);
    CHECK(harmless(now) && now.hold && now.shut);
    flow.gone(90);
    now = flow.update(90, OPENED);
    CHECK(now.send_close && now.hold && harmless(now));
    CHECK(works(flow.update(200, OFFERED)));
}

static void a_choice_ends_it()
{
    MenuFlow flow;
    flow.update(0, OFFERED);
    flow.pulled(10);
    MenuFlow::Do now = flow.update(10, OFFERED);
    CHECK(now.send_open && !now.send_close && now.page == Page::Loading && !now.shut && !now.hold);
    now = flow.update(40, OLD);             // a video sends a scene each second
    CHECK(!now.send_open && now.page == Page::Loading && !now.shut);
    now = flow.update(70, OPENED);
    CHECK(now.page == Page::Scene && now.hold && !now.shut);
    now = flow.update(100, OPENED);         // a panel, then a list: still in there
    CHECK(now.page == Page::Scene && now.hold);
    now = flow.update(130, OFFERED);
    CHECK(now.shut && !now.send_close && !now.hold && now.page == Page::Same);   // the notice is seen behind it
    now = flow.update(160, OFFERED);        // a finger holds it: asked again
    CHECK(now.shut && !now.send_close);
    flow.gone(190);
    now = flow.update(190, OFFERED);
    CHECK(!now.shut && !now.send_close && !now.hold && now.offer);
}

static void closed_by_hand()
{
    MenuFlow flow = filled(0);
    flow.gone(1000);
    MenuFlow::Do now = flow.update(1000, OPENED);
    CHECK(now.send_close && now.hold && !now.shut);
    now = flow.update(1030, OLD_OPENED);
    CHECK(!now.send_close && now.hold);     // once
    now = flow.update(1200, OFFERED);
    CHECK(!now.send_close && !now.hold);
    CHECK(!flow.update(9000, OFFERED).send_close);
}

static void closed_before_the_scene_came()
{
    MenuFlow flow;
    flow.pulled(0);
    CHECK(flow.update(0, OFFERED).send_open);
    flow.gone(60);
    CHECK(flow.update(60, OLD).send_close);
    MenuFlow::Do now = flow.update(300, OLD_OPENED);
    CHECK(now.hold && !now.send_close);     // it comes after all, and isn't flashed on the main screen
    now = flow.update(400, OFFERED);
    CHECK(!now.hold && !now.send_close);
}

static void a_lost_close_is_sent_again()
{
    MenuFlow flow = filled(0);
    flow.gone(1000);
    CHECK(flow.update(1000, OPENED).send_close);
    CHECK(!flow.update(1000 + AGAIN - 1, OLD_OPENED).send_close);
    CHECK(flow.update(1000 + AGAIN, OLD_OPENED).send_close);
    CHECK(flow.update(1000 + PATIENCE - 1, OLD_OPENED).hold);
    CHECK(flow.update(1000 + PATIENCE, OLD_OPENED).stuck);      // then it says so
    int sent = 0;
    for (uint32_t t = 1000 + PATIENCE + 30; t < 100000; t += 30) {
        sent += flow.update(t, OLD_OPENED).send_close;
    }
    CHECK(sent == MenuFlow::MOST_CLOSES - 3);   // and not forever
    // The next time starts afresh
    flow.pulled(100000);
    CHECK(flow.update(100000, OLD_OPENED).send_open);
    CHECK(flow.update(100030, OLD_OPENED).page == Page::Loading);
    flow.gone(100060);
    CHECK(flow.update(100060, OLD_OPENED).send_close);
}

static void nothing_comes()
{
    MenuFlow flow;
    flow.pulled(0);
    flow.update(0, OFFERED);
    CHECK(flow.update(PATIENCE - 1, OLD).page == Page::Loading);
    CHECK(flow.update(PATIENCE, OLD).page == Page::Silent);
    CHECK(!flow.update(PATIENCE + 30, OLD).shut);
    CHECK(flow.update(PATIENCE + 60, OPENED).page == Page::Scene);     // late is fine
}

static void the_page_moves_on()
{
    MenuFlow flow = filled(0);
    MenuFlow::Do now = flow.update(500, NOTHING);
    CHECK(now.shut && !now.send_close && !now.hold && !now.offer);
    flow.gone(530);
    CHECK(!flow.update(530, NOTHING).send_close);

    flow.pulled(1000);
    flow.update(1000, OFFERED);
    now = flow.update(1030, NOTHING);       // before anything came
    CHECK(now.shut && !now.send_close);
}

static void the_connection_drops()
{
    MenuFlow flow = filled(0);
    CHECK(flow.update(100, offline(OPENED)).page == Page::Offline);
    CHECK(flow.update(60000, offline(OPENED)).page == Page::Offline);
    CHECK(flow.update(60030, OPENED).page == Page::Scene);
    // Closed without a connection: said as soon as there is one
    flow.update(60060, offline(OPENED));
    flow.gone(60090);
    CHECK(!flow.update(60090, offline(OPENED)).send_close);
    CHECK(!flow.update(90000, offline(OPENED)).send_close);
    CHECK(flow.update(90030, OPENED).send_close);

    // Pulled down as it dropped: the same for `open`, and its time starts then
    MenuFlow other;
    other.pulled(0);
    CHECK(!other.update(0, offline(OFFERED)).send_open);
    CHECK(other.update(9000, offline(OFFERED)).page == Page::Offline);
    CHECK(other.update(9030, OFFERED).send_open);
    CHECK(other.update(9060, OLD).page == Page::Loading);
    // Nobody heard of it, so there is nothing to close
    MenuFlow third;
    third.pulled(0);
    third.update(0, offline(OFFERED));
    third.gone(30);
    CHECK(!third.update(60, OFFERED).send_close);
}

static void the_engine_restarts()
{
    MenuFlow flow = filled(0);
    MenuFlow::Do now = flow.update(100, OLD);       // it knows of no `open`
    CHECK(now.page == Page::Same && !now.shut && !now.hold);
    CHECK(flow.update(100 + PATIENCE, OLD).shut);
}

static void this_device_restarts()
{
    MenuFlow flow;                          // The engine still has the menu open. Nothing opens it here.
    MenuFlow::Do now = flow.update(0, OPENED);
    CHECK(now.send_close && now.hold && !now.shut);
    now = flow.update(200, OFFERED);
    CHECK(!now.hold && now.offer);
}

static void time_wraps_around()
{
    MenuFlow flow = filled(0xFFFFFF00u);
    flow.gone(0xFFFFFFF0u);
    CHECK(flow.update(0xFFFFFFF0u, OPENED).send_close);
    CHECK(!flow.update(0x10u, OLD_OPENED).send_close);
    CHECK(flow.update(0xFFFFFFF0u + AGAIN, OLD_OPENED).send_close);
}

int main()
{
    there_is_a_menu_only_where_it_does_something();
    the_main_screen_never_chooses_in_the_menu();
    the_engine_refuses();
    a_lost_open_is_sent_again_once();
    opened_after_it_ended();
    a_choice_ends_it();
    closed_by_hand();
    closed_before_the_scene_came();
    a_lost_close_is_sent_again();
    nothing_comes();
    the_page_moves_on();
    the_connection_drops();
    the_engine_restarts();
    this_device_restarts();
    time_wraps_around();
    if (failures) {
        return 1;
    }
    std::puts("menu: ok");
    return 0;
}
