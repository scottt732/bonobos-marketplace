#pragma once

#include <string>
#include <vector>
#include "kit/semantics.hpp"

// What the semantics page says about a component, and what a press there does to it. Needs no screen.
namespace words {

std::string about(const kit::Affordance &one);      // "Range, 40% of 0 to 100"
// The obvious next thing: press it, flip it, one step more, or the next choice. `all` has the lists of what it chooses from.
kit::Operation next(const kit::Affordance &one, const std::vector<kit::Affordance> &all);

// Without the lists that are only there for an action's options
std::vector<kit::Affordance> without_options(std::vector<kit::Affordance> all);

} // namespace words
