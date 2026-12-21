#pragma once

#include <format>
#include <functional>
#include <map>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The entries that a registry of the contract adds for the objects of plugins, such as a mounted package or a provider of content keys, each under the handle that the registry answers and with the end of its owner, which hands the entry to the action that takes it out of what it joined. Every entry that stays leaves through that action with the entries. The entries live on the frame thread, as the functions of a registry do.
template <typename Value> class OwnedEntries final {
  public:
    explicit OwnedEntries(std::function<void(const Value&)> leaveAction) : leave(std::move(leaveAction)) {}

    ~OwnedEntries() {
        for (auto& entry : entries) {
            entry.second.ending.disconnect();
            leave(entry.second.value);
        }
    }

    OwnedEntries(const OwnedEntries&) = delete;
    OwnedEntries& operator=(const OwnedEntries&) = delete;

    // Keeps an entry that just joined under an owner, whose end makes it leave.
    [[nodiscard]] HaylenHandle add(Value value, const Lifetime& owner) {
        const HaylenHandle handle = next++;
        entries.emplace(handle, Entry{.value = std::move(value), .ending = {}});

        // clang-format off
        Connection ending = owner.onEnd([this, handle] {
            end(handle);
        });
        // clang-format on

        // An owner that ended already made the entry leave at once.
        const auto added = entries.find(handle);
        if (added != entries.end()) {
            added->second.ending = std::move(ending);
        }

        return handle;
    }

    // Makes the entry of the handle leave. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left, with a sentence that starts with `subject`, such as `The mount 3 of a package`.
    void remove(HaylenHandle handle, std::string_view subject) {
        const auto found = entries.find(handle);
        if (found == entries.end()) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed or its owner ended.", subject));
        }

        found->second.ending.disconnect();
        end(handle);
    }

  private:
    struct Entry {
        Value value;
        Connection ending;
    };

    void end(HaylenHandle handle) {
        const auto found = entries.find(handle);
        if (found == entries.end()) {
            return;
        }

        leave(found->second.value);
        entries.erase(found);
    }

    std::function<void(const Value&)> leave;
    std::map<HaylenHandle, Entry> entries;
    HaylenHandle next = 1;
};

} // namespace haylen::core
