#include "menu_flow.hpp"

void MenuFlow::go(Phase phase, uint32_t now)
{
    _phase = phase;
    _since = now;
}

void MenuFlow::pulled(uint32_t now)
{
    go(Phase::Waiting, now);
    _open_sent = false;
}

void MenuFlow::gone(uint32_t now)
{
    if (_phase == Phase::Filled || (_phase == Phase::Waiting && _open_sent)) {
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
        break;

    case Phase::Waiting:
        if (!seen.connected) {
            _since = now;
            out.page = Page::Offline;
            break;
        }
        if (!_open_sent) {
            _open_sent = true;
            _since = now;
            out.send_open = true;           // What was seen until now is from before it
            break;
        }
        if (open && seen.answered) {
            go(Phase::Filled, now);
            out.page = Page::Scene;
        } else if (!seen.menu) {
            go(Phase::Ending, now);         // What it was pulled down over is gone
            out.shut = true;
            out.page = Page::Same;
        } else if (now - _since >= PATIENCE_MS) {
            out.page = Page::Silent;        // It may still come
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
            out.page = Page::Same;
        } else {
            out.page = !seen.connected ? Page::Offline : open ? Page::Scene : Page::Same;
            out.hold = open;
        }
        break;

    case Phase::Ending:
        out.page = Page::Same;
        out.shut = true;
        out.hold = open;
        break;

    case Phase::Leaving:
        if (over) {
            _closes = 0;
            go(Phase::Shut, now);
            break;
        }
        close_there(now, seen, out);
        out.hold = open && now - _since < PATIENCE_MS;
        if (_closes >= MOST_CLOSES && now - _closed_at >= AGAIN_MS) {
            go(Phase::Shut, now);           // Then the scene is on the main screen, where `back` works
        }
        break;
    }
    return out;
}
