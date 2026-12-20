#include "timers.hpp"

#include <algorithm>
#include <cstdio>

namespace timers {

const Kind KINDS[KIND_COUNT] = {
    {"Timer", 300}, {"Pasta", 600}, {"Eggs", 420}, {"Pancakes", 120}, {"Oven", 1800}, {"Rice", 1080}, {"Meat", 1200},
    {"Vegetables", 480}, {"Bread", 2100}, {"Cookies", 660}, {"Pizza", 720}, {"Tea", 240}, {"Coffee", 240},
};

static constexpr int64_t SECOND = 1000, MINUTE = 60 * SECOND;

int64_t Timers::left(const Timer &timer, int64_t now)
{
    return timer.paused_left >= 0 ? timer.paused_left : timer.ends - now;
}

void Timers::sort(int64_t now)
{
    std::sort(_list.begin(), _list.end(), [now](const Timer &a, const Timer &b) {
        return left(a, now) != left(b, now) ? left(a, now) < left(b, now) : a.id < b.id;
    });
}

Timer *Timers::get(int id)
{
    for (Timer &t : _list) {
        if (t.id == id) {
            return &t;
        }
    }
    return nullptr;
}

const Timer *Timers::find(int id) const
{
    return const_cast<Timers *>(this)->get(id);
}

int Timers::add(int kind, int seconds, int64_t now)
{
    if (_list.size() >= MAX_TIMERS || kind < 0 || kind >= KIND_COUNT || seconds <= 0 || seconds > MAX_SECONDS) {
        return 0;
    }
    _list.push_back({++_last_id, kind, seconds, now + seconds * SECOND, -1});
    sort(now);
    return _last_id;
}

void Timers::remove(int id)
{
    _list.erase(std::remove_if(_list.begin(), _list.end(), [id](const Timer &t) { return t.id == id; }), _list.end());
}

void Timers::extend(int id, int seconds, int64_t now)
{
    Timer *t = get(id);
    if (!t) {
        return;
    }
    const int64_t before = std::max<int64_t>(left(*t, now), 0);
    if (before == 0 && seconds <= 0) {
        return;
    }
    const int64_t after = std::clamp<int64_t>(before + seconds * SECOND, SECOND, MAX_SECONDS * SECOND);
    t->seconds = std::max<int>(before == 0 ? seconds : t->seconds + seconds, static_cast<int>((after + SECOND - 1) / SECOND));
    if (t->paused_left >= 0) {
        t->paused_left = after;
    } else {
        t->ends = now + after;
    }
    t->noticed = false;
    sort(now);
}

void Timers::pause(int id, int64_t now)
{
    Timer *t = get(id);
    if (t && t->paused_left < 0 && left(*t, now) > 0) {
        t->paused_left = left(*t, now);
    }
}

void Timers::resume(int id, int64_t now)
{
    Timer *t = get(id);
    if (t && t->paused_left >= 0) {
        t->ends = now + t->paused_left;
        t->paused_left = -1;
        sort(now);
    }
}

const Timer *Timers::ringing(int64_t now) const
{
    const Timer *longest = nullptr;
    for (const Timer &t : _list) {
        if (left(t, now) <= 0 && (!longest || t.ends < longest->ends)) {
            longest = &t;
        }
    }
    return longest;
}

int Timers::ringing_count(int64_t now) const
{
    return static_cast<int>(std::count_if(_list.begin(), _list.end(), [now](const Timer &t) { return left(t, now) <= 0; }));
}

bool Timers::announce(int64_t now)
{
    bool any = false;
    for (Timer &t : _list) {
        if (!t.noticed && left(t, now) <= 0) {
            t.noticed = any = true;
        }
    }
    return any;
}

bool Timers::chime(int64_t now)
{
    // The newest decides, so that a second one is heard too
    int64_t newest = INT64_MAX;
    for (const Timer &t : _list) {
        if (left(t, now) <= 0) {
            newest = std::min(newest, now - t.ends);
        }
    }
    if (newest == INT64_MAX) {
        return false;
    }
    const int64_t every = newest < 2 * MINUTE ? 2500 : newest < 10 * MINUTE ? 10 * SECOND : MINUTE;
    if (now - _chimed < every) {
        return false;
    }
    _chimed = now;
    return true;
}

// "kind,seconds,ends" or "kind,seconds,-left" for each
std::string Timers::save(int64_t now, int64_t wall) const
{
    std::string out;
    for (const Timer &t : _list) {
        const int64_t left_s = t.paused_left >= 0 ? -(t.paused_left / SECOND + 1) : wall + (t.ends - now) / SECOND;
        out += (out.empty() ? "" : " ") + std::to_string(t.kind) + "," + std::to_string(t.seconds) + "," +
               std::to_string(left_s);
    }
    return out;
}

Timers Timers::load(const std::string &saved, int64_t now, int64_t wall)
{
    Timers timers;
    const char *at = saved.c_str();
    int kind, seconds, length;
    long long when;
    while (sscanf(at, "%d,%d,%lld%n", &kind, &seconds, &when, &length) == 3) {
        at += length;
        while (*at == ' ') {
            at++;
        }
        // Over for more than a day, or ending later than it can: not worth ringing for
        const int64_t left_s = when < 0 ? -when : when - wall;
        if (left_s > MAX_SECONDS + 1 || left_s < -24 * 3600 || !timers.add(kind, seconds, now)) {
            continue;
        }
        Timer *t = timers.get(timers._last_id);
        if (when < 0) {
            t->paused_left = left_s * SECOND;
        } else {
            t->ends = now + left_s * SECOND;
        }
        timers.sort(now);
    }
    return timers;
}

std::string clock_text(int64_t ms)
{
    const int s = static_cast<int>((std::max<int64_t>(ms, 0) + SECOND - 1) / SECOND);
    char text[24];
    if (s >= 3600) {
        snprintf(text, sizeof(text), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    } else {
        snprintf(text, sizeof(text), "%d:%02d", s / 60, s % 60);
    }
    return text;
}

std::string ago_text(int64_t ms)
{
    const int s = static_cast<int>(ms / SECOND);
    char text[32];
    if (s < 5) {
        return "Just now";
    } else if (s < 60) {
        snprintf(text, sizeof(text), "%d seconds", s);
    } else if (s < 3600) {
        snprintf(text, sizeof(text), "%d min %d s", s / 60, s % 60);
    } else {
        snprintf(text, sizeof(text), "%d h %d min", s / 3600, s / 60 % 60);
    }
    return text;
}

int turn(int seconds, int steps)
{
    for (int i = 0; i < std::abs(steps); i++) {
        const bool up = steps > 0;
        const int at = up ? seconds : seconds - 1;
        const int step = at < 60 ? 5 : at < 300 ? 15 : at < 600 ? 30 : at < 3600 ? 60 : 300;
        seconds = up ? (seconds / step + 1) * step : (seconds - 1) / step * step;
    }
    return std::clamp(seconds, 5, MAX_SECONDS);
}

} // namespace timers
