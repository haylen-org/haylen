#pragma once

#include <format>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/SlotMap.hpp"

namespace haylen::core {

// The entries that a registry of the contract adds for the objects of plugins, such as a mounted package or a provider of content keys, each under the handle that the registry answers and with the end of its owner, which hands the entry to the action that takes it out of what it joined. Every entry that stays leaves through that action with the entries. The entries live on the frame thread, as the functions of a registry do.
template <typename Value> class OwnedEntries final {
  public:
    explicit OwnedEntries(std::function<void(const Value&)> leaveAction) : leave(std::move(leaveAction)) {}

    ~OwnedEntries() {
        clear();
    }

    OwnedEntries(const OwnedEntries&) = delete;
    OwnedEntries& operator=(const OwnedEntries&) = delete;

    // Keeps an entry that just joined under an owner, whose end makes it leave.
    [[nodiscard]] HaylenHandle add(Value value, const Lifetime& owner) {
        const HaylenHandle handle = entries.add(Entry{.value = std::move(value), .ending = {}});

        // clang-format off
        Connection ending = owner.onEnd([this, handle] {
            end(handle);
        });
        // clang-format on

        // An owner that ended already made the entry leave at once.
        Entry* added = entries.find(handle);
        if (added != nullptr) {
            added->ending = std::move(ending);
        }

        return handle;
    }

    // Makes the entry of the handle leave. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left, with a sentence that starts with `subject`, such as `The mount 3 of a package`.
    void remove(HaylenHandle handle, std::string_view subject) {
        Entry* found = entries.find(handle);
        if (found == nullptr) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed or its owner ended.", subject));
        }

        found->ending.disconnect();
        end(handle);
    }

    // Makes every entry leave, such as when the plugin that keeps them stops.
    void clear() {
        // clang-format off
        entries.removeAll([this](Entry entry) {
            entry.ending.disconnect();
            leave(entry.value);
        });
        // clang-format on
    }

    // Returns the value of the entry of the handle, or null for an entry that left.
    [[nodiscard]] const Value* find(HaylenHandle handle) const noexcept {
        const Entry* found = entries.find(handle);
        return found == nullptr ? nullptr : &found->value;
    }

    // Calls the function with the handle and the value of every entry, in the order of their places.
    template <typename Visit> void forEach(Visit visit) const {
        entries.forEach([&visit](HaylenHandle handle, const Entry& entry) { visit(handle, entry.value); });
    }

  private:
    struct Entry {
        Value value;
        Connection ending;
    };

    void end(HaylenHandle handle) {
        const std::optional<Entry> left = entries.remove(handle);
        if (left) {
            leave(left->value);
        }
    }

    std::function<void(const Value&)> leave;
    SlotMap<Entry> entries;
};

} // namespace haylen::core
