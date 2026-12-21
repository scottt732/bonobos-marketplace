#include "lock.hpp"

namespace lock {

namespace {

constexpr int AUTHENTIC_TRAVEL = 2 * NUMBERS;  // Two full turns before the first number

int wrap(int number)
{
    return ((number % NUMBERS) + NUMBERS) % NUMBERS;
}

int rank(Event event)
{
    switch (event) {
    case Event::Opened:
        return 3;
    case Event::Failed:
        return 2;
    case Event::Locked:
        return 1;
    case Event::None:
        break;
    }
    return 0;
}

} // namespace

Lock::Lock(std::array<int, 3> combination, Styles styles)
{
    for (int &number : combination) {
        number = wrap(number);
    }
    _combination = combination;
    if (styles.simplified || !styles.authentic) {
        _tries[_try_count++] = Try{Style::Simplified};
    }
    if (styles.authentic) {
        _tries[_try_count++] = Try{Style::Authentic};
    }
}

Event Lock::turn(int steps)
{
    Event most = Event::None;
    const int direction = steps > 0 ? 1 : -1;
    for (int i = 0; i < (steps > 0 ? steps : -steps); i++) {
        const Event event = step(direction);
        if (rank(event) > rank(most)) {
            most = event;
        }
    }
    return most;
}

Event Lock::step(int direction)
{
    const int before = _dial;
    _dial = wrap(_dial + direction);
    if (_open) {
        _open = false;
        restart(direction, before);     // A turn after opening starts a new try with this step
        return Event::None;
    }
    Event most = Event::None;
    bool any_live = false;
    for (int i = 0; i < _try_count; i++) {
        Try &t = _tries[i];
        if (t.failed) {
            continue;
        }
        const Event event = apply(t, direction, before);
        if (event == Event::Opened) {
            _open = true;
            return Event::Opened;
        }
        if (rank(event) > rank(most)) {
            most = event;
        }
        any_live = any_live || !t.failed;
    }
    if (!any_live) {
        restart(direction, before);     // The failing step is the first step of the new try
        return Event::Failed;
    }
    return most;
}

void Lock::restart(int direction, int before)
{
    for (int i = 0; i < _try_count; i++) {
        _tries[i] = Try{_tries[i].style};
        apply(_tries[i], direction, before);    // A first step only moves, or starts the clockwise travel
    }
}

// One step of one try. `before` is where the dial was; _dial is where it is now.
Event Lock::apply(Try &t, int direction, int before)
{
    const bool clockwise = direction > 0;
    const bool authentic = t.style == Style::Authentic;
    const auto fail = [&t] {
        t.failed = true;
        return Event::None;     // step() decides whether the lock as a whole failed
    };
    switch (t.phase) {
    case Phase::Waiting:
        if (clockwise) {
            t.phase = Phase::First;
            t.travel = 1;
        }
        return Event::None;     // Counterclockwise before the first clockwise step only moves
    case Phase::First:
        if (clockwise) {
            t.travel++;
            return Event::None;
        }
        if (before != _combination[0] || (authentic && t.travel < AUTHENTIC_TRAVEL)) {
            return fail();
        }
        t.phase = Phase::Second;
        return Event::Locked;
    case Phase::Second:
        if (!clockwise) {
            if (_dial == _combination[0]) {
                t.passes++;
            }
            return Event::None;
        }
        if (before != _combination[1] || (authentic && t.passes != 1)) {
            return fail();
        }
        t.phase = Phase::Third;
        return _dial == _combination[2] ? Event::Opened : Event::Locked;
    case Phase::Third:
        if (!clockwise) {
            return fail();
        }
        return _dial == _combination[2] ? Event::Opened : Event::None;
    }
    return Event::None;
}

const Lock::Try *Lock::furthest() const
{
    const Try *best = nullptr;
    for (int i = 0; i < _try_count; i++) {
        const Try &t = _tries[i];
        if (!t.failed && (!best || t.phase > best->phase)) {
            best = &t;
        }
    }
    return best;
}

int Lock::locked_count() const
{
    if (_open) {
        return 3;
    }
    const Try *t = furthest();
    if (!t) {
        return 0;
    }
    switch (t->phase) {
    case Phase::Second:
        return 1;
    case Phase::Third:
        return 2;
    default:
        return 0;
    }
}

std::array<int, 3> Lock::locked() const
{
    std::array<int, 3> numbers{};
    for (int i = 0; i < locked_count(); i++) {
        numbers[i] = _combination[i];
    }
    return numbers;
}

bool Lock::on_target() const
{
    if (_open) {
        return false;
    }
    for (int i = 0; i < _try_count; i++) {
        const Try &t = _tries[i];
        if (t.failed) {
            continue;
        }
        const bool authentic = t.style == Style::Authentic;
        switch (t.phase) {
        case Phase::Waiting:
        case Phase::First:
            if (_dial == _combination[0] && (!authentic || t.travel >= AUTHENTIC_TRAVEL)) {
                return true;
            }
            break;
        case Phase::Second:
            if (_dial == _combination[1] && (!authentic || t.passes == 1)) {
                return true;
            }
            break;
        case Phase::Third:
            if (_dial == _combination[2]) {
                return true;
            }
            break;
        }
    }
    return false;
}

} // namespace lock
