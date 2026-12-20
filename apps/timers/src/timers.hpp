#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Several timers at once. Knows nothing of screens or clocks: `now` is in milliseconds and only goes up,
// `wall` is the time of day in seconds and lets timers continue after a restart.
namespace timers {

struct Kind {
    const char *name;
    int seconds;            // Suggested the first time
};
enum : int { TIMER, PASTA, EGGS, PANCAKES, OVEN, RICE, MEAT, VEGETABLES, BREAD, COOKIES, PIZZA, TEA, COFFEE, KIND_COUNT };
extern const Kind KINDS[KIND_COUNT];

constexpr size_t MAX_TIMERS = 8;
constexpr int MAX_SECONDS = 24 * 3600 - 1;

struct Timer {
    int id;
    int kind;
    int seconds;            // Set length, with what was added
    int64_t ends;
    int64_t paused_left;    // Milliseconds, or -1 while it runs
    bool noticed = false;   // announce() returned it
};

class Timers {
public:
    // 0 if there are too many
    int add(int kind, int seconds, int64_t now);
    void remove(int id);
    // Longer, or shorter if negative. One that is ringing starts again with this.
    void extend(int id, int seconds, int64_t now);
    void pause(int id, int64_t now);
    void resume(int id, int64_t now);

    const Timer *find(int id) const;
    const std::vector<Timer> &list() const { return _list; }   // The next one to end first
    // Negative once it is over: how long it has been ringing
    static int64_t left(const Timer &timer, int64_t now);

    // The one ringing the longest, or null
    const Timer *ringing(int64_t now) const;
    int ringing_count(int64_t now) const;
    // True once for each timer that starts ringing
    bool announce(int64_t now);
    // True when the alarm should sound again: often at first, then less, but it never gives up
    bool chime(int64_t now);

    std::string save(int64_t now, int64_t wall) const;
    static Timers load(const std::string &saved, int64_t now, int64_t wall);

private:
    Timer *get(int id);
    void sort(int64_t now);

    std::vector<Timer> _list;
    int _last_id = 0;
    int64_t _chimed = INT64_MIN / 2;
};

// "12:05" or "1:02:05". Rounds up, so that it shows 0:00 only when it is over.
std::string clock_text(int64_t ms);
// How long ago: "Just now", "45 seconds", "3 min 20 s", "1 h 5 min"
std::string ago_text(int64_t ms);
// The next length on the dial
int turn(int seconds, int steps);

} // namespace timers
