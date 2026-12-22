#pragma once

#include <cstdint>
#include <cstring>

// When the menu that is pulled down belongs to what xlinx shows, when it is over, and what the engine is told.
// The engine and the person move on independently, and messages take a while or get lost, so all of that is decided
// here, without a screen. Time is in milliseconds and may wrap around.
class MenuFlow {
public:
    static constexpr uint32_t PATIENCE_MS = 3000;       // For an answer to pulling it down, and to closing it
    static constexpr uint32_t AGAIN_MS = 1500;          // Then `open` or `close` is sent again: it may have been lost
    static constexpr int MOST_CLOSES = 5;               // So nothing is sent forever to an engine that can't close it

    // What the engine says, as of its last scene
    struct Seen {
        bool connected = false;
        bool menu = false;          // Opening it would do something here
        bool open = false;          // The scene was opened through the menu
        bool answered = false;      // It knows about the last `open` or `close` from here. Else `open` is old news.
    };
    enum class Page {
        Loading,
        Scene,
        Silent,                     // The engine or the website didn't answer
        Offline,
        Same,                       // As it was. What the engine shows now isn't meant for it.
    };
    // What to do now
    struct Do {
        bool send_open = false, send_close = false;     // Once
        bool shut = false;          // Close the menu. Asked until it is gone: it can't be closed while a finger holds it.
        bool offer = false;         // Whether there should be a menu to pull down. Only change it while no page is there.
        bool hold = false;          // Keep the main screen as it is: the scene isn't meant for it
        // The engine won't close it. Its scene must not be usable on the main screen; that says so and how to go back.
        bool stuck = false;
        // The main screen may not show what the engine has in front, so what is done there could choose something in the
        // menu. Going back is harmless in both.
        bool only_back = true;
        Page page = Page::Loading;  // What belongs on the menu's page, while there is one

        // What the main screen may send now
        bool may_turn() const { return !only_back; }
        bool may_touch(const char *gesture) const
        {
            // As in the board's xlinx.json
            return !only_back || std::strcmp(gesture, "swipe_right") == 0 || std::strcmp(gesture, "long_press") == 0;
        }
    };

    // The page was just made. Call update() right after.
    void pulled(uint32_t now);
    // The page is gone, whoever closed it. Call update() right after, too.
    void gone(uint32_t now);
    Do update(uint32_t now, const Seen &seen);

private:
    enum class Phase {
        Shut,
        Waiting,                    // Pulled down, and the scene hasn't come
        Filled,
        Ending,                     // It has done its work and slides away
        Leaving,                    // Closed by hand. The engine may not know yet.
    };
    void go(Phase phase, uint32_t now);
    void close_there(uint32_t now, const Seen &seen, Do &out);

    Phase _phase = Phase::Shut;
    uint32_t _since = 0;            // When this phase started
    int _opens = 0;                 // Sent since it was pulled down
    int _closes = 0;                // Sent since the engine last had it closed
    uint32_t _closed_at = 0;        // The last of them
};
