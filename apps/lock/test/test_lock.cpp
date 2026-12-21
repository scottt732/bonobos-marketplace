#include "lock.hpp"
#include <cassert>
#include <cstdio>
using lock::Event; using lock::Lock; using lock::Styles;

static Event turns(Lock &l, std::initializer_list<int> moves) { Event e = Event::None; for (int m : moves) e = l.turn(m); return e; }

int main()
{
    // Simplified: right to 12, left to 34, right to 7
    { Lock l({12, 34, 7}, {}); assert(turns(l, {12}) == Event::None); assert(l.dial() == 12);
      assert(l.turn(-18) == Event::Locked); assert(l.locked_count() == 1); assert(l.locked()[0] == 12);
      assert(l.dial() == 34); assert(l.turn(13) == Event::Opened); assert(l.is_open()); assert(l.locked_count() == 3); }
    // Wrapping: 38 down through 0 counts as counterclockwise; 0 - 1 is 39
    { Lock l({38, 2, 39}, {}); turns(l, {38}); assert(turns(l, {-36}) == Event::Locked); assert(l.dial() == 2);
      assert(turns(l, {37}) == Event::Opened); }
    { Lock l({0, 0, 0}, {}); l.turn(-1); assert(l.dial() == 39); l.turn(1); assert(l.dial() == 0); }
    // Wrong first number fails at the change of direction
    { Lock l({12, 34, 7}, {}); turns(l, {11}); assert(l.turn(-1) == Event::Failed); assert(!l.is_open()); }
    // Overshooting the first number fails too
    { Lock l({12, 34, 7}, {}); turns(l, {15}); assert(l.turn(-1) == Event::Failed); }
    // Overshooting the second, then turning back, locks in a wrong one
    { Lock l({12, 34, 7}, {}); turns(l, {12, -19}); assert(l.turn(1) == Event::Failed); assert(l.locked_count() == 0); }
    // Counterclockwise before the first clockwise turn only moves
    { Lock l({12, 34, 7}, {}); turns(l, {-5, 17}); assert(l.dial() == 12); assert(l.turn(-18) == Event::Locked); }
    // Opens on reaching the third: no overshoot needed
    { Lock l({5, 1, 3}, {}); turns(l, {5, -4}); assert(l.turn(1) == Event::Locked); assert(l.turn(1) == Event::Opened); }
    // Counterclockwise while dialing the third fails
    { Lock l({5, 1, 30}, {}); turns(l, {5, -4, 3}); assert(l.turn(-1) == Event::Failed); }
    // A turn after opening starts a new try
    { Lock l({5, 1, 3}, {}); turns(l, {5, -4, 2}); assert(l.is_open()); l.turn(1); assert(!l.is_open()); assert(l.locked_count() == 0); }
    // After a fail it starts over from where the dial is
    { Lock l({12, 34, 7}, {}); turns(l, {11, -1}); assert(l.dial() == 10); turns(l, {2}); assert(l.turn(-18) == Event::Locked); }
    // The most important event of a turn: a turn that locks and then opens reports Opened
    { Lock l({5, 1, 3}, {}); turns(l, {5, -4}); assert(l.turn(2) == Event::Opened); }
    // Authentic needs the pass: 12 → 34 counterclockwise without landing on 12 again is wrong
    { Lock l({12, 34, 7}, {false, true}); turns(l, {92}); assert(l.turn(-18) == Event::Locked);
      assert(l.turn(1) == Event::Failed); }
    // Authentic, done right: 92 right, a full turn plus 18 left (lands on 12 once), 13 right
    { Lock l({12, 34, 7}, {false, true}); turns(l, {92, -58}); assert(l.dial() == 34); assert(turns(l, {13}) == Event::Opened); }
    // Authentic: too few turns fails at the first change of direction
    { Lock l({12, 34, 7}, {false, true}); turns(l, {52}); assert(l.turn(-1) == Event::Failed); }
    // Authentic: passing the first number twice fails
    { Lock l({12, 34, 7}, {false, true}); turns(l, {92, -98}); assert(l.dial() == 34); assert(l.turn(1) == Event::Failed); }
    // Authentic: overshooting the first fails
    { Lock l({12, 34, 7}, {false, true}); turns(l, {93}); assert(l.turn(-1) == Event::Failed); }
    // Authentic: the failing step is the first of the new try, so it counts toward the 80
    { Lock l({12, 34, 7}, {false, true}); turns(l, {92, -40}); assert(l.dial() == 12); assert(l.turn(1) == Event::Failed);
      turns(l, {79}); assert(l.dial() == 12); assert(l.on_target()); assert(l.turn(-1) == Event::Locked); }
    // Both: Simplified's way opens even with Authentic on, and a fail needs both
    { Lock l({12, 34, 7}, {true, true}); turns(l, {12, -18}); assert(turns(l, {13}) == Event::Opened); }
    { Lock l({12, 34, 7}, {true, true}); turns(l, {92}); assert(l.turn(-58) != Event::Failed); assert(turns(l, {13}) == Event::Opened); }
    { Lock l({12, 34, 7}, {true, true}); turns(l, {12}); assert(l.turn(-19) == Event::Locked);   // Authentic failed
      assert(l.locked_count() == 1); assert(l.turn(1) == Event::Failed); assert(l.locked_count() == 0); }
    { Lock l({12, 34, 7}, {true, true}); turns(l, {11}); assert(l.turn(-1) == Event::Failed); }
    // Both off means Simplified
    { Lock l({12, 34, 7}, {false, false}); assert(turns(l, {12, -18, 13}) == Event::Opened); }
    // Training hints
    { Lock l({12, 34, 7}, {}); turns(l, {11}); assert(!l.on_target()); l.turn(1); assert(l.on_target());
      l.turn(-18); assert(l.on_target()); }
    { Lock l({12, 34, 7}, {false, true}); turns(l, {12}); assert(!l.on_target()); turns(l, {80}); assert(l.on_target()); }
    { Lock l({12, 34, 7}, {false, true}); turns(l, {92, -18}); assert(l.dial() == 34); assert(!l.on_target());
      turns(l, {-40}); assert(l.dial() == 34); assert(l.on_target()); }
    (void)Styles{};
    puts("lock: all passed");
}
