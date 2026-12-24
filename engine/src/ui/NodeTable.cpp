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
    reserve(handle);
    free(handle);
}

void NodeTable::reserve(NodeHandle handle) {
    if (!contains(handle)) {
        throw std::logic_error("A node left its GUI twice, or a GUI removed a node it does not hold.");
    }

    slots[handle.index].node = nullptr;
    --count;
}

void NodeTable::requireReserved(NodeHandle handle) const {
    if (handle.isNull() || handle.index >= slots.size() || slots[handle.index].generation != handle.generation || slots[handle.index].node != nullptr) {
        throw std::logic_error("A GUI handed out the place of a node that it did not keep.");
    }
}

void NodeTable::give(NodeHandle handle, Component& node) {
    requireReserved(handle);
    slots[handle.index].node = &node;
    ++count;
}

void NodeTable::free(NodeHandle handle) {
    requireReserved(handle);
    if (slots[handle.index].generation != std::numeric_limits<std::uint32_t>::max()) {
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
