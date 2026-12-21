#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// Keeps values under the handles of the contract that the registries of plugins answer. A handle holds the place of its value plus one in its low half and the generation of the place in its high half, so the handle of a value that left finds nothing, even once another value takes its place, and a place that a value left serves the next value that comes.
template <typename T> class SlotMap final {
  public:
    [[nodiscard]] HaylenHandle add(T value) {
        std::size_t index = slots.size();
        if (!vacant.empty()) {
            index = vacant.back();
            vacant.pop_back();
        } else {
            slots.emplace_back();
        }

        Slot& slot = slots[index];
        slot.value.emplace(std::move(value));
        return encode(index, slot.generation);
    }

    // The value of a handle, or nothing for a handle whose value left or that the map never answered.
    [[nodiscard]] T* find(HaylenHandle handle) noexcept {
        const std::optional<std::size_t> index = locate(handle);
        return index ? &*slots[*index].value : nullptr;
    }
    [[nodiscard]] const T* find(HaylenHandle handle) const noexcept {
        const std::optional<std::size_t> index = locate(handle);
        return index ? &*slots[*index].value : nullptr;
    }

    // Whether the map answered the handle once, whose value may have left since, so a handle that no value ever had tells itself apart from one whose value left.
    [[nodiscard]] bool hasAnswered(HaylenHandle handle) const noexcept {
        const HaylenHandle place = handle & std::numeric_limits<std::uint32_t>::max();
        if (place == 0 || place > slots.size()) {
            return false;
        }

        const Slot& slot = slots[static_cast<std::size_t>(place - 1)];
        const auto generation = static_cast<std::uint32_t>(handle >> 32U);
        return generation < slot.generation || (generation == slot.generation && slot.value.has_value());
    }

    // Removes the value of a handle and returns it, or nothing for a handle whose value left.
    std::optional<T> remove(HaylenHandle handle) {
        const std::optional<std::size_t> index = locate(handle);
        if (!index) {
            return std::nullopt;
        }

        return take(*index);
    }

    // Removes every value that the predicate takes.
    template <typename Predicate> void removeIf(Predicate predicate) {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            if (slots[index].value && predicate(std::as_const(*slots[index].value))) {
                take(index);
            }
        }
    }

    // Removes every value, whose handles then find nothing.
    void clear() {
        removeIf([](const T&) { return true; });
    }

    // Removes every value and hands each one to the action, in the order of their places.
    template <typename Action> void removeAll(Action action) {
        for (std::size_t index = 0; index < slots.size(); ++index) {
            if (slots[index].value) {
                action(take(index));
            }
        }
    }

    // Calls the function with the handle and a copy of every value, in the order of their places. A value that the function adds may be visited, and a value that it removes is not visited after it left.
    template <typename Visit> void forEach(Visit visit) const {
        const std::size_t count = slots.size();
        for (std::size_t index = 0; index < count; ++index) {
            const Slot& slot = slots[index];
            if (!slot.value) {
                continue;
            }

            const T value = *slot.value;
            visit(encode(index, slot.generation), value);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return slots.size() - vacant.size();
    }

  private:
    struct Slot {
        std::uint32_t generation = 0;
        std::optional<T> value;
    };

    [[nodiscard]] static HaylenHandle encode(std::size_t index, std::uint32_t generation) noexcept {
        return (static_cast<HaylenHandle>(generation) << 32U) | static_cast<HaylenHandle>(index + 1);
    }

    [[nodiscard]] std::optional<std::size_t> locate(HaylenHandle handle) const noexcept {
        const HaylenHandle place = handle & std::numeric_limits<std::uint32_t>::max();
        if (place == 0 || place > slots.size()) {
            return std::nullopt;
        }

        const auto index = static_cast<std::size_t>(place - 1);
        const Slot& slot = slots[index];
        const bool current = slot.value.has_value() && static_cast<std::uint32_t>(handle >> 32U) == slot.generation;
        return current ? std::optional(index) : std::nullopt;
    }

    T take(std::size_t index) {
        Slot& slot = slots[index];
        T value = std::move(*slot.value);
        slot.value.reset();
        ++slot.generation;
        vacant.push_back(index);
        return value;
    }

    std::vector<Slot> slots;
    std::vector<std::size_t> vacant;
};

} // namespace haylen::core
