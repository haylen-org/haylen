#pragma once

#include <cstdint>
#include <vector>

#include "haylen/ui/NodeHandle.hpp"

namespace haylen::ui {

class Component;

// Hands out the handles of the nodes of one GUI and finds the node of a handle, or nothing once the node left. A slot that a node frees takes the next node with a new generation, so the slots of a GUI stay as many as its nodes at their most.
class NodeTable final {
  public:
    [[nodiscard]] NodeHandle add(Component& node);
    void remove(NodeHandle handle);

    // The node of the handle, or nothing for a handle of a node that left, of another GUI's slot that this table never handed out, or the null handle.
    [[nodiscard]] Component* find(NodeHandle handle) const noexcept;
    [[nodiscard]] bool contains(NodeHandle handle) const noexcept {
        return find(handle) != nullptr;
    }

    // The nodes the table holds now.
    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }

  private:
    struct Slot {
        Component* node = nullptr;
        std::uint32_t generation = 0;
    };

    std::vector<Slot> slots;
    std::vector<std::uint32_t> freeSlots;
    std::size_t count = 0;
};

} // namespace haylen::ui
