#pragma once

#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The values that apps and plugins add by name to a registry of the engine, such as easing curves, each until it is removed or its owner ends. A name holds one value, besides the name of an owner that retires, which the next value takes, while the one of that owner answers again if the next one leaves first.
template <typename Value> class OwnedValues final {
  public:
    // Adds a value, or returns `false` and changes nothing for a name that another value holds.
    [[nodiscard]] bool add(std::string name, Value value, Lifetime owner) {
        std::erase_if(entries, [](const auto& entry) { return entry.second.owner.isEnded(); });
        const auto held = findLast(name);
        if (held != entries.end() && !held->second.owner.isRetiring()) {
            return false;
        }

        entries.emplace(std::move(name), Entry{.value = std::move(value), .owner = std::move(owner)});
        return true;
    }

    // Removes the value of the name, or returns `false` for a name without one.
    [[nodiscard]] bool remove(std::string_view name) {
        const auto held = findLast(name);
        if (held == entries.end()) {
            return false;
        }

        entries.erase(held);
        return true;
    }

    // Returns the value of the name, or null for a name without one.
    [[nodiscard]] const Value* find(std::string_view name) const noexcept {
        const auto held = findLast(name);
        return held == entries.end() ? nullptr : &held->second.value;
    }

    void clear() noexcept {
        entries.clear();
    }

  private:
    struct Entry {
        Value value;
        Lifetime owner;
    };

    // The values of one name stay in the order they were added.
    using Entries = std::multimap<std::string, Entry, std::less<>>;

    [[nodiscard]] typename Entries::const_iterator findLast(std::string_view name) const noexcept {
        const auto [first, last] = entries.equal_range(name);
        for (auto entry = last; entry != first;) {
            --entry;
            if (!entry->second.owner.isEnded()) {
                return entry;
            }
        }

        return entries.end();
    }

    Entries entries;
};

} // namespace haylen::core
