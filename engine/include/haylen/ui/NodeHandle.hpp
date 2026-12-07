#pragma once

#include <cstdint>

namespace haylen::ui {

// Names a node of a GUI by its slot in the node table of the GUI and the generation of that slot, so a handle of a node that left the GUI never reaches the node that takes its slot. The default handle names no node.
struct NodeHandle {
    std::uint32_t index = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isNull() const noexcept {
        return generation == 0;
    }

    friend bool operator==(const NodeHandle&, const NodeHandle&) = default;
};

} // namespace haylen::ui
