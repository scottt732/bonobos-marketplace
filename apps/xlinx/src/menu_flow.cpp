#include "menu_flow.hpp"

void MenuFlow::go(Phase phase, uint32_t now)
{
    _phase = phase;
    _since = now;
}

void MenuFlow::pulled(uint32_t now)
{
    go(Phase::Waiting, now);
    _opens = 0;
}

void MenuFlow::gone(uint32_t now)
{
    if (_phase == Phase::Filled || (_phase == Phase::Waiting && _opens > 0)) {
        _closes = 0;
        go(Phase::Leaving, now);
    } else if (_phase == Phase::Waiting || _phase == Phase::Ending) {
        go(Phase::Shut, now);       // The engine never heard of it, or closed it itself
    }
}

void MenuFlow::close_there(uint32_t now, const Seen &seen, Do &out)
{
    if (seen.connected && _closes < MOST_CLOSES && (_closes == 0 || now - _closed_at >= AGAIN_MS)) {
        ++_closes;
        _closed_at = now;
        out.send_close = true;
    }
}

MenuFlow::Do MenuFlow::update(uint32_t now, const Seen &seen)
{
    Do out;
    // Without a connection it could do nothing, and the device's own panel has the Wi-Fi
    out.offer = seen.connected && seen.menu;
    const bool open = seen.menu && seen.open;
    const bool over = !seen.menu || (seen.answered && !seen.open);

    if (_phase == Phase::Shut) {
        if (over) {
            _closes = 0;
        } else if (open && _closes < MOST_CLOSES) {
            go(Phase::Leaving, now);        // Left open there, such as from before this device restarted
        }
    }
    switch (_phase) {
    case Phase::Shut:
        // Still open after all those closes. One that is only unanswered, such as by an engine that restarted, isn't shown
        // to be open, and must not keep the main screen from working.
        out.stuck = out.only_back = open;
        break;

    case Phase::Waiting:
        if (!seen.connected) {
            _since = now;
            out.page = Page::Offline;
            break;
        }
        if (_opens == 0) {
            _opens = 1;
            _since = now;
            out.send_open = true;           // What was seen until now is from before it
            break;
        }
        if (open && seen.answered) {
            go(Phase::Filled, now);
            out.page = Page::Scene;
        } else if (over) {
            // Either the engine heard `open` and refused, perhaps with a notice for the main screen, or what this was
            // pulled down over is gone. That scene may be from before `open`, and the engine may open something after
            // all. It is safe to end here even so: Shut finds that open, and closes it before anything can be chosen.
            go(Phase::Ending, now);
            out.shut = true;
            out.only_back = open;
            out.page = Page::Same;
        } else if (now - _since >= PATIENCE_MS) {
            out.page = Page::Silent;        // It may still come
        } else if (_opens == 1 && now - _since >= AGAIN_MS) {
            _opens = 2;
            out.send_open = true;           // Opening it twice is the same as once
        }
        out.hold = open;
        break;

    case Phase::Filled:
        if (open) {
            _since = now;
        }
        // An engine that restarted knows of no menu, nor that one was opened
        if (over || now - _since >= PATIENCE_MS) {
            go(Phase::Ending, now);
            out.shut = true;
            out.only_back = open;
            out.page = Page::Same;
        } else {
            out.page = !seen.connected ? Page::Offline : open ? Page::Scene : Page::Same;
            out.hold = open;
        }
        break;

    case Phase::Ending:
        out.page = Page::Same;
        out.shut = true;
        out.hold = out.only_back = open;
        break;

    case Phase::Leaving:
        if (over) {
            _closes = 0;
            go(Phase::Shut, now);
            out.only_back = false;
            break;
        }
        close_there(now, seen, out);
        out.hold = open && now - _since < PATIENCE_MS;
        out.stuck = open && !out.hold;
        if (_closes >= MOST_CLOSES && now - _closed_at >= AGAIN_MS) {
            go(Phase::Shut, now);
        }
        break;
    }
    return out;
}
