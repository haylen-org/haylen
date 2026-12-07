#include "haylen/ui/NodeTable.hpp"

#include <limits>
#include <stdexcept>

namespace haylen::ui {

NodeHandle NodeTable::add(Component& node) {
    std::uint32_t index = 0;
    if (freeSlots.empty()) {
        index = static_cast<std::uint32_t>(slots.size());
        slots.emplace_back();
    } else {
        index = freeSlots.back();
        freeSlots.pop_back();
    }

    // Generations start at 1, so the null handle never matches a slot, and a slot whose generation would wrap is retired for good.
    Slot& slot = slots[index];
    slot.node = &node;
    slot.generation += 1;
    ++count;
    return {.index = index, .generation = slot.generation};
}

void NodeTable::remove(NodeHandle handle) {
    if (!contains(handle)) {
        throw std::logic_error("A node left its GUI twice, or a GUI removed a node it does not hold.");
    }

    Slot& slot = slots[handle.index];
    slot.node = nullptr;
    --count;
    if (slot.generation != std::numeric_limits<std::uint32_t>::max()) {
        freeSlots.push_back(handle.index);
    }
}

Component* NodeTable::find(NodeHandle handle) const noexcept {
    if (handle.isNull() || handle.index >= slots.size()) {
        return nullptr;
    }

    const Slot& slot = slots[handle.index];
    return slot.generation == handle.generation ? slot.node : nullptr;
}

} // namespace haylen::ui
