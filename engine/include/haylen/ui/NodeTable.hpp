#pragma once

#include <atomic>
#include <cstddef>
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

    // Takes the node of the handle out and keeps the handle for the node that takes its place, which `give` hands it to, or which nobody takes once `free` lets the slot go.
    void reserve(NodeHandle handle);
    void give(NodeHandle handle, Component& node);
    void free(NodeHandle handle);

    // The node of the handle, or nothing for a handle of a node that left, of another GUI's slot that this table never handed out, or the null handle.
    [[nodiscard]] Component* find(NodeHandle handle) const noexcept;
    [[nodiscard]] bool contains(NodeHandle handle) const noexcept {
        return find(handle) != nullptr;
    }

    // Calls the visit with every node, which neither adds nor removes one.
    template <typename Visit> void forEach(Visit visit) const {
        for (const Slot& slot : slots) {
            if (slot.node != nullptr) {
                visit(*slot.node);
            }
        }
    }

    // The nodes the table holds now.
    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }

    // A number that no other table of the process shares, which tells the handles of two GUIs apart.
    [[nodiscard]] std::uint64_t getIdentity() const noexcept {
        return identity;
    }

  private:
    void requireReserved(NodeHandle handle) const;

    struct Slot {
        Component* node = nullptr;
        std::uint32_t generation = 0;
    };

    static inline std::atomic<std::uint64_t> nextIdentity{1};

    std::uint64_t identity = nextIdentity.fetch_add(1, std::memory_order_relaxed);
    std::vector<Slot> slots;
    std::vector<std::uint32_t> freeSlots;
    std::size_t count = 0;
};

} // namespace haylen::ui
