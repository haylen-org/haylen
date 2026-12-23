#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "net/StateObject.hpp"

namespace haylen::net {

// The objects of a `StateReplicator` by their identifiers and in slots, which the links of the players number the objects by, with the latest objects that were removed, since packets that left before the removal still name them.
class StateObjects final {
  public:
    struct Tombstone {
        // The type of the object, or nothing when this player never had it.
        std::optional<std::size_t> type;
        std::uint64_t step = 0;
    };

    StateObject& add(std::uint32_t id, std::size_t type, const StateLayout& layout, std::size_t history);

    // Removes an object that exists and remembers the step of its removal.
    void remove(std::uint32_t id, std::uint64_t step);
    void bury(std::uint32_t id, std::optional<std::size_t> type, std::uint64_t step);

    // Forgets the removals of an earlier authority, whose packets no longer arrive.
    void forgetRemoved() noexcept;

    [[nodiscard]] StateObject* find(std::uint32_t id) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findSlot(std::uint32_t id) const noexcept;
    [[nodiscard]] const Tombstone* findTombstone(std::uint32_t id) const noexcept;

    [[nodiscard]] std::size_t size() const noexcept {
        return slotOf.size();
    }

    // The highest identifier that an object ever had here.
    [[nodiscard]] std::uint32_t getHighest() const noexcept {
        return highest;
    }

    // The slots, some of which are free and hold null.
    [[nodiscard]] std::size_t getSlotCount() const noexcept {
        return slots.size();
    }
    [[nodiscard]] StateObject* getSlot(std::size_t slot) const noexcept {
        return slots[slot].get();
    }

  private:
    static constexpr std::size_t kMaxTombstones = 4096;

    struct Burial {
        std::uint32_t id = 0;
        std::uint64_t step = 0;
    };

    std::vector<std::unique_ptr<StateObject>> slots;
    std::vector<std::size_t> freeSlots;
    std::unordered_map<std::uint32_t, std::size_t> slotOf;
    std::unordered_map<std::uint32_t, Tombstone> tombstones;
    std::deque<Burial> burials;
    std::uint32_t highest = 0;
};

} // namespace haylen::net
