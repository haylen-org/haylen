#include "net/StateObjects.hpp"

#include <algorithm>

namespace haylen::net {

StateObject& StateObjects::add(std::uint32_t id, std::size_t type, const StateLayout& layout, std::size_t history) {
    std::unique_ptr<StateObject> object = std::make_unique<StateObject>(id, type, layout, history);
    std::size_t slot = slots.size();
    if (freeSlots.empty()) {
        slots.push_back(std::move(object));
    } else {
        slot = freeSlots.back();
        freeSlots.pop_back();
        slots[slot] = std::move(object);
    }

    slotOf.emplace(id, slot);
    highest = std::max(highest, id);
    tombstones.erase(id);
    return *slots[slot];
}

void StateObjects::remove(std::uint32_t id, std::uint64_t step) {
    const auto found = slotOf.find(id);
    const std::size_t slot = found->second;
    slotOf.erase(found);
    freeSlots.push_back(slot);

    // The subjects of the object are app code, so it leaves the store before it is destroyed.
    const std::unique_ptr<StateObject> object = std::move(slots[slot]);
    bury(id, object->type, step);
}

void StateObjects::bury(std::uint32_t id, std::optional<std::size_t> type, std::uint64_t step) {
    highest = std::max(highest, id);
    tombstones.insert_or_assign(id, Tombstone{.type = type, .step = step});
    burials.push_back({.id = id, .step = step});
    if (burials.size() <= kMaxTombstones) {
        return;
    }

    // An identifier that was buried again keeps the tombstone of its later burial.
    const Burial oldest = burials.front();
    burials.pop_front();
    const auto found = tombstones.find(oldest.id);
    if (found != tombstones.end() && found->second.step == oldest.step) {
        tombstones.erase(found);
    }
}

void StateObjects::forgetRemoved() noexcept {
    tombstones.clear();
    burials.clear();
}

StateObject* StateObjects::find(std::uint32_t id) const noexcept {
    const std::optional<std::size_t> slot = findSlot(id);
    return slot ? slots[*slot].get() : nullptr;
}

std::optional<std::size_t> StateObjects::findSlot(std::uint32_t id) const noexcept {
    const auto found = slotOf.find(id);
    return found == slotOf.end() ? std::nullopt : std::optional(found->second);
}

const StateObjects::Tombstone* StateObjects::findTombstone(std::uint32_t id) const noexcept {
    const auto found = tombstones.find(id);
    return found == tombstones.end() ? nullptr : &found->second;
}

} // namespace haylen::net
