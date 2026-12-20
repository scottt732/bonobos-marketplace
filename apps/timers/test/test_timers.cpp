#include <cstdio>
#include "timers.hpp"
using namespace timers;

static int s_failed = 0;
#define CHECK(cond) do { if (!(cond)) { s_failed++; printf("FAIL %s:%d  %s\n", __func__, __LINE__, #cond); } } while (0)
static constexpr int64_t S = 1000;

static void test_running()
{
    Timers t;
    const int pasta = t.add(PASTA, 600, 0), eggs = t.add(EGGS, 420, 0);
    CHECK(pasta && eggs && t.list().size() == 2 && t.list()[0].id == eggs);
    CHECK(!t.ringing(419 * S) && !t.announce(419 * S) && !t.chime(419 * S));
    CHECK(t.ringing(420 * S)->id == eggs && t.announce(420 * S) && !t.announce(421 * S));
    CHECK(t.ringing_count(700 * S) == 2 && t.ringing(700 * S)->id == eggs && t.announce(700 * S));
    CHECK(Timers::left(*t.find(eggs), 500 * S) == -80 * S);
    t.remove(eggs);
    CHECK(t.ringing(700 * S)->id == pasta && !t.find(eggs));
    CHECK(!t.add(PASTA, 0, 0) && !t.add(KIND_COUNT, 5, 0) && !t.add(PASTA, MAX_SECONDS + 1, 0));
    for (int i = 0; i < 20; i++) { t.add(TEA, 60, 0); }
    CHECK(t.list().size() == MAX_TIMERS);
}

static void test_extend()
{
    Timers t;
    const int id = t.add(OVEN, 60, 0);
    t.extend(id, 60, 30 * S);
    CHECK(Timers::left(*t.find(id), 30 * S) == 90 * S && t.find(id)->seconds == 120);
    t.extend(id, -300, 30 * S);
    CHECK(Timers::left(*t.find(id), 30 * S) == 1 * S);
    CHECK(t.announce(50 * S));
    t.extend(id, -60, 200 * S);
    CHECK(t.ringing(200 * S));              // Nothing to take away
    t.extend(id, 120, 200 * S);             // From now, not from when it was over
    CHECK(!t.ringing(200 * S) && Timers::left(*t.find(id), 200 * S) == 120 * S && t.find(id)->seconds == 120);
    CHECK(!t.announce(319 * S) && t.announce(320 * S));
}

static void test_pause()
{
    Timers t;
    const int id = t.add(TEA, 100, 0);
    t.pause(id, 40 * S);
    CHECK(Timers::left(*t.find(id), 900 * S) == 60 * S && !t.ringing(900 * S));
    t.extend(id, 60, 900 * S);
    CHECK(Timers::left(*t.find(id), 950 * S) == 120 * S);
    t.resume(id, 1000 * S);
    CHECK(t.ringing(1120 * S) && !t.ringing(1119 * S));
    t.pause(id, 1130 * S);
    CHECK(t.ringing(1130 * S));
}

static void test_chime()
{
    Timers t;
    t.add(TEA, 10, 0);
    int first = 0, later = 0, late = 0;
    for (int64_t now = 10 * S; now < 130 * S; now += 100) { first += t.chime(now); }
    for (int64_t now = 130 * S; now < 610 * S; now += 100) { later += t.chime(now); }
    for (int64_t now = 610 * S; now < 4210 * S; now += 100) { late += t.chime(now); }
    CHECK(first == 48 && later >= 47 && later <= 49 && late >= 59 && late <= 61);
    t.add(EGGS, 10, 4200 * S);
    CHECK(!t.chime(4209 * S + 999) && t.chime(4210 * S + 2500));
}

static void test_restart()
{
    Timers t;
    t.add(PASTA, 600, 0);
    const int paused = t.add(OVEN, 1800, 0);
    t.pause(paused, 100 * S);
    const std::string saved = t.save(100 * S, 1800000000);
    // 30 seconds later the device has started again and counts from zero
    const Timers after = Timers::load(saved, 5 * S, 1800000030);
    CHECK(after.list().size() == 2 && after.list()[0].kind == PASTA);
    CHECK(Timers::left(after.list()[0], 5 * S) == 470 * S);
    CHECK(after.list()[1].paused_left / S >= 1700 && after.list()[1].paused_left / S <= 1701);
    // Over while it was off
    const Timers late = Timers::load(saved, 5 * S, 1800000000 + 560);
    CHECK(late.ringing(5 * S) && Timers::left(*late.ringing(5 * S), 5 * S) == -60 * S);
    // The clock was lost, or it was off for days
    CHECK(Timers::load(saved, 0, 0).list().size() == 1);
    CHECK(Timers::load(saved, 0, 1800000000 + 5 * 24 * 3600).list().size() == 1);
    for (const char *bad : {"", "x", "1", "1,2", "1,2,", "99,5,-5", "1,-5,-5", "1,5,99999999999999999999999"}) {
        CHECK(Timers::load(bad, 0, 1800000000).list().empty());
    }
}

static void test_text()
{
    CHECK(clock_text(0) == "0:00" && clock_text(1) == "0:01" && clock_text(65 * S) == "1:05");
    CHECK(clock_text(3725 * S) == "1:02:05" && clock_text(-5) == "0:00");
    CHECK(ago_text(4 * S) == "Just now" && ago_text(45 * S) == "45 seconds" && ago_text(200 * S) == "3 min 20 s");
    CHECK(ago_text(3900 * S) == "1 h 5 min");
    CHECK(turn(60, 1) == 75 && turn(60, -1) == 55 && turn(300, 1) == 330 && turn(300, -1) == 285);
    CHECK(turn(3600, 1) == 3900 && turn(3600, -1) == 3540 && turn(5, -1) == 5 && turn(MAX_SECONDS, 1) == MAX_SECONDS);
    CHECK(turn(67, 1) == 75 && turn(67, -1) == 60);
}

int main()
{
    test_running();
    test_extend();
    test_pause();
    test_chime();
    test_restart();
    test_text();
    puts(s_failed ? "failed" : "all passed");
    return s_failed != 0;
}
