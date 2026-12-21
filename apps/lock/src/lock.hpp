#pragma once

#include <array>

// A locker's combination lock, without a screen: it takes steps of the dial and says what they did.
namespace lock {

constexpr int NUMBERS = 40;     // 0 to 39 on the face; one detent is one number

// Each is a separate way to open it. Both off means Simplified.
struct Styles {
    bool simplified = true;
    bool authentic = false;
};

enum class Event { None, Locked, Opened, Failed };

class Lock {
public:
    Lock(std::array<int, 3> combination, Styles styles);

    // + is clockwise. Steps one detent at a time, and returns the most important event of the turn:
    // Opened, then Failed, then Locked, then None.
    Event turn(int steps);

    int dial() const { return _dial; }
    int locked_count() const;           // 0..3, of the try furthest along
    std::array<int, 3> locked() const;  // The numbers locked in so far; the rest are 0
    bool on_target() const;             // The dial is on the number a live try needs next
    bool is_open() const { return _open; }

private:
    enum class Style { Simplified, Authentic };
    enum class Phase { Waiting, First, Second, Third };   // Waiting: no clockwise step yet
    struct Try {
        Style style;
        Phase phase = Phase::Waiting;
        int travel = 0;         // Clockwise steps toward the first number
        int passes = 0;         // Authentic: counterclockwise steps that landed on the first number
        bool failed = false;
    };

    Event step(int direction);
    Event apply(Try &t, int direction, int before);
    void restart(int direction, int before);
    const Try *furthest() const;

    std::array<int, 3> _combination;
    std::array<Try, 2> _tries;
    int _try_count = 0;
    int _dial = 0;
    bool _open = false;
};

} // namespace lock
