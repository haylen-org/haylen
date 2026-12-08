#pragma once

#include <cstdint>

namespace haylen::ui {

// Where a node sits across the room its container gives it. A row lines up the first baselines of the text of the nodes that take the baseline, and every other container places them at the start.
enum class Alignment : std::uint8_t {
    Start,
    Center,
    End,
    Stretch,
    Baseline,
};

} // namespace haylen::ui
