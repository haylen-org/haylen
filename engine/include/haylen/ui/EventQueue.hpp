#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/NodeEvent.hpp"

namespace haylen::ui {

// Holds the events that the nodes of a GUI reported until its owner delivers them. The queue keeps its entries and the values of each event type once it cleared them and copies the next events into them, so a frame that reports the events of the frame before it allocates nothing.
class EventQueue final {
  public:
    explicit EventQueue(const core::TypeRegistry& typeRegistry) noexcept : types(&typeRegistry) {}

    // Adds an event of the type `T` that the node of the id reported, which Lua hears by the `kName` of the type or by the name that a `KindEvent` holds, where a cell names the collection cell it came from.
    template <typename T> void push(std::string_view id, const T& event, const NodeEvent::Cell* cell = nullptr) {
        NodeEvent& entry = next();
        entry.id.assign(id);
        const T& held = getValues<T>().take(event);
        if constexpr (std::is_same_v<T, KindEvent>) {
            entry.name = held.getName();
        } else {
            entry.name = T::kName;
        }

        entry.type = &describe(typeid(T));
        entry.value = &held;
        entry.hasCell = cell != nullptr;
        if (cell != nullptr) {
            entry.cell.part.assign(cell->part);
            entry.cell.item.assign(cell->item);
            entry.cell.index = cell->index;
            entry.cell.type.assign(cell->type);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }
    [[nodiscard]] bool empty() const noexcept {
        return count == 0;
    }
    [[nodiscard]] const NodeEvent& operator[](std::size_t index) const noexcept {
        return entries[index];
    }

    // Forgets the events and keeps their room for the next ones.
    void clear() noexcept;

    // Trades the events and the room of the two queues, so the events of one queue are delivered while the nodes report the next ones into the other.
    void swap(EventQueue& other) noexcept {
        std::swap(types, other.types);
        entries.swap(other.entries);
        values.swap(other.values);
        std::swap(count, other.count);
    }

  private:
    // The values of one event type, which keep their place, so the entries point at them.
    class Values {
      public:
        Values() = default;
        virtual ~Values() = default;
        Values(const Values&) = delete;
        Values& operator=(const Values&) = delete;

        virtual void clear() noexcept = 0;
    };

    template <typename T> class TypedValues final : public Values {
      public:
        [[nodiscard]] const T& take(const T& event) {
            if (used == slots.size()) {
                slots.push_back(event);
            } else {
                slots[used] = event;
            }

            return slots[used++];
        }
        void clear() noexcept override {
            used = 0;
        }

      private:
        std::deque<T> slots;
        std::size_t used = 0;
    };

    [[nodiscard]] NodeEvent& next();
    [[nodiscard]] const core::TypeDescriptor& describe(const std::type_info& type) const;

    template <typename T> [[nodiscard]] TypedValues<T>& getValues() {
        for (auto& [type, held] : values) {
            if (*type == typeid(T)) {
                return static_cast<TypedValues<T>&>(*held);
            }
        }

        auto& added = values.emplace_back(&typeid(T), std::make_unique<TypedValues<T>>());
        return static_cast<TypedValues<T>&>(*added.second);
    }

    const core::TypeRegistry* types;
    std::deque<NodeEvent> entries;
    std::vector<std::pair<const std::type_info*, std::unique_ptr<Values>>> values;
    std::size_t count = 0;
};

} // namespace haylen::ui
