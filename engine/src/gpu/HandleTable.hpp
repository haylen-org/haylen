#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/ObjectRules.hpp"

namespace haylen::gpu {

// The records of one kind of object of a device under the ids of their handles. The low bits of an id name the slot of its record and the high bits the generation of that slot, which grows each time the slot is freed, so the id of a destroyed object never finds the record that takes its slot later. The generation wraps only after a slot was taken 2^40 times, which no app reaches. Id 0 names nothing, and records never move while they live. The table of a device that replaces a lost one gives a record the id it had there, and starts every other id past those of the lost device, so an id that anything still keeps from it never names a new record.
template <typename Record> class HandleTable final {
  public:
    static constexpr std::uint32_t kIndexBits = 24;
    static constexpr std::uint64_t kIndexMask = (std::uint64_t{1} << kIndexBits) - 1;
    static constexpr std::uint64_t kGenerationMask = (std::uint64_t{1} << (64 - kIndexBits)) - 1;
    static constexpr std::size_t kMaxSlots = kIndexMask;

    // The bits of a generation that count the reuses of a slot on one device, under those that count the devices lost before it.
    static constexpr std::uint32_t kReuseBits = 32;

    explicit HandleTable(std::string_view kind) noexcept : name(kind) {}
    HandleTable(const HandleTable&) = delete;
    HandleTable& operator=(const HandleTable&) = delete;

    // Starts the slots of the device that comes after as many lost ones past every generation that a slot of theirs reached, before the first record, and past the slots of the lost device for the one that stands in for it, whose ids then share no slot with those that come back.
    void continueAfter(std::uint32_t losses, std::size_t taken) noexcept {
        firstGeneration = (std::uint64_t{losses} << kReuseBits) & kGenerationMask;
        firstSlot = taken;
    }

    // Takes the record only once it has a slot, so a caller whose record finds no room still holds it and releases what it owns. A record takes the id it had on a lost device when `kept` names one, and throws `ContractError` of the rule `KeptHandle` when a live record holds the slot of that id.
    [[nodiscard]] std::uint64_t add(Record&& record, std::uint64_t kept = 0) {
        const std::size_t index = kept != 0 ? takeSlot(kept) : takeFreeSlot();
        slots[index].record.emplace(std::move(record));
        ++live;
        return makeId(index);
    }

    // An id of its own that names nothing on this device, for an object that a lost device was asked to make, which the device that replaces it makes under that id. Its slot is taken for good, since the table goes with the lost device.
    [[nodiscard]] std::uint64_t reserve() {
        const std::size_t index = takeFreeSlot();
        return makeId(index);
    }

    [[nodiscard]] Record* find(std::uint64_t id) noexcept {
        Slot* slot = findSlot(id);
        if (slot == nullptr) {
            return nullptr;
        }

        // A smart pointer of COM overloads its address operator, so the record takes its address apart.
        return std::addressof(*slot->record);
    }

    [[nodiscard]] const Record* find(std::uint64_t id) const noexcept {
        return const_cast<HandleTable*>(this)->find(id);
    }

    // The record of the id, which throws `ContractError` of the rule `MissingObject` when the id names no live object.
    [[nodiscard]] Record& get(std::uint64_t id) {
        return ObjectRules::require(find(id));
    }

    [[nodiscard]] const Record& get(std::uint64_t id) const {
        return ObjectRules::require(find(id));
    }

    // Takes the record out of its slot, or nothing when the id names no live object, without allocating, so the destroys of a device never fail.
    std::optional<Record> remove(std::uint64_t id) noexcept {
        Slot* slot = findSlot(id);
        if (slot == nullptr) {
            return std::nullopt;
        }

        std::optional<Record> removed = std::exchange(slot->record, std::nullopt);
        slot->generation = (slot->generation + 1) & kGenerationMask;
        release(static_cast<std::size_t>((id & kIndexMask) - 1) - firstSlot);
        --live;
        return removed;
    }

    // Drops every record, whose objects the caller released, and keeps the generations, so no id made before finds a record made after.
    void clear() noexcept {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            Slot& slot = slots[index];
            if (slot.record) {
                slot.record.reset();
                slot.generation = (slot.generation + 1) & kGenerationMask;
                release(index);
            }
        }

        live = 0;
    }

    template <typename Visit> void forEach(Visit&& visit) {
        for (Slot& slot : slots) {
            if (slot.record) {
                visit(*slot.record);
            }
        }
    }

    [[nodiscard]] std::string_view getKind() const noexcept {
        return name;
    }

    [[nodiscard]] int size() const noexcept {
        return static_cast<int>(live);
    }

    [[nodiscard]] int capacity() const noexcept {
        return static_cast<int>(slots.size());
    }

    // The largest number of a slot that an id of the table names.
    [[nodiscard]] std::size_t getLastSlot() const noexcept {
        return firstSlot + slots.size();
    }

  private:
    struct Slot {
        std::optional<Record> record;
        std::uint64_t generation = 0;

        // Whether the free slots hold the slot, which a record that kept its id takes without leaving them.
        bool listed = false;
    };

    [[nodiscard]] std::uint64_t makeId(std::size_t index) const noexcept {
        return (slots[index].generation << kIndexBits) | (firstSlot + index + 1);
    }

    void addSlot() {
        if (firstSlot + slots.size() >= kMaxSlots) {
            throw std::runtime_error(std::format("The graphics device has no room for another {}. At most {} can exist at once.", name, kMaxSlots));
        }

        // The free slots have room for every slot, so a removal never allocates.
        freeSlots.reserve(slots.size() + 1);
        slots.emplace_back().generation = firstGeneration;
        release(slots.size() - 1);
    }

    void release(std::size_t index) noexcept {
        if (!slots[index].listed) {
            slots[index].listed = true;
            freeSlots.push_back(index);
        }
    }

    [[nodiscard]] std::size_t takeFreeSlot() {
        while (true) {
            if (freeSlots.empty()) {
                addSlot();
            }

            const std::size_t index = freeSlots.back();
            freeSlots.pop_back();
            slots[index].listed = false;
            if (!slots[index].record) {
                return index;
            }
        }
    }

    [[nodiscard]] std::size_t takeSlot(std::uint64_t id) {
        const auto slotNumber = static_cast<std::size_t>(id & kIndexMask);
        ObjectRules::requireKept(slotNumber > firstSlot);
        const std::size_t index = slotNumber - firstSlot - 1;
        while (slots.size() <= index) {
            addSlot();
        }

        Slot& slot = slots[index];
        ObjectRules::requireKept(!slot.record.has_value());
        slot.generation = id >> kIndexBits;
        return index;
    }

    [[nodiscard]] Slot* findSlot(std::uint64_t id) noexcept {
        const auto slotNumber = static_cast<std::size_t>(id & kIndexMask);
        if (slotNumber <= firstSlot || slotNumber > getLastSlot()) {
            return nullptr;
        }

        Slot& slot = slots[slotNumber - firstSlot - 1];
        return slot.record && slot.generation == id >> kIndexBits ? &slot : nullptr;
    }

    std::string_view name;
    std::deque<Slot> slots;
    std::vector<std::size_t> freeSlots;
    std::size_t live = 0;
    std::uint64_t firstGeneration = 0;
    std::size_t firstSlot = 0;
};

} // namespace haylen::gpu
