// sdks/esp-idf/xlinx/xlinx_lvgl/include/xlinx/again.hpp
#pragma once

#include <algorithm>
#include <cstdint>

namespace xlinx {

// When to ask again for something that failed: after two seconds, and then after longer and longer pauses.
class Again {
public:
    static constexpr uint32_t FIRST_MS = 2000, LONGEST_MS = 30000;

    // Call it while the last try counts as failed. True: try once more, now.
    bool due(uint32_t now)
    {
        if (!_waits) {
            _waits = true;
            _since = now;
            return false;
        }
        if (now - _since < _pause) {
            return false;
        }
        _waits = false;
        _pause = std::min(_pause * 2, LONGEST_MS);
        return true;
    }

private:
    uint32_t _pause = FIRST_MS, _since = 0;
    bool _waits = false;
};

} // namespace xlinx
