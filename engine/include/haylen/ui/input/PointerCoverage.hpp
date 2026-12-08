#pragma once

#include <cstdint>

namespace haylen::ui {

// How a node takes a pointer that lands on it. A control takes it, a surface blocks it over its whole box so nothing under the surface hears it, and a container lets it pass through its empty space to what lies under it, while its children take it where they cover.
enum class PointerCoverage : std::uint8_t {
    Pass,
    Block,
    Take,
};

} // namespace haylen::ui
