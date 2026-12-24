#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::physics {

// Destroys what plugins add to the worlds of a dimension by a handle, such as joints, when their owners end. The handle is a value with `isValid` and `destroy`.
template <typename Handle> class OwnedHandles final {
  public:
    OwnedHandles() = default;
    OwnedHandles(const OwnedHandles&) = delete;
    OwnedHandles& operator=(const OwnedHandles&) = delete;

    ~OwnedHandles() {
        clear();
    }

    // What went before its owner leaves its end action behind, so the list drops those each time it grew to twice the ones that lived.
    void keep(const Handle& added, const core::Lifetime& lifetime) {
        if (entries.size() >= room) {
            // clang-format off
            std::erase_if(entries, [](Entry& known) {
                if (known.handle.isValid()) {
                    return false;
                }

                known.ending.disconnect();
                return true;
            });
            // clang-format on
            room = std::max(kMinRoom, entries.size() * 2);
        }

        entries.push_back({.handle = added, .ending = lifetime.onEnd([handle = added]() mutable { handle.destroy(); })});
    }

    // Takes every object out of its world.
    void destroy() {
        std::vector<Entry> ending;
        std::swap(ending, entries);
        for (Entry& known : ending) {
            known.ending.disconnect();
            known.handle.destroy();
        }
    }

    // Forgets every handle, whose objects stay in their worlds.
    void clear() {
        std::ranges::for_each(entries, [](Entry& known) { known.ending.disconnect(); });
        entries.clear();
    }

  private:
    struct Entry {
        Handle handle;
        core::Connection ending;
    };

    // The fewest handles that make the list look for those that are gone.
    static constexpr std::size_t kMinRoom = 64;

    std::vector<Entry> entries;
    std::size_t room = kMinRoom;
};

} // namespace haylen::physics
