#pragma once

#include <functional>
#include <memory>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::physics {

// Keeps the helpers that plugins add to the worlds of a dimension, such as vehicles, ragdolls and characters, until they end. A helper is removed when its owner ends, and leaves when it is removed another way, such as by a script or with its world.
class OwnedHelpers final {
  public:
    OwnedHelpers() = default;
    OwnedHelpers(const OwnedHelpers&) = delete;
    OwnedHelpers& operator=(const OwnedHelpers&) = delete;

    template <typename Helper> void keep(std::shared_ptr<Helper> helper, const core::Lifetime& owner) {
        const core::Lifetime lifetime = helper->getLifetime();
        const HaylenHandle handle = entries.add([held = std::move(helper)] { held->remove(); }, owner);
        lifetime.onEnd([this, handle] { drop(handle); });
    }

    // Removes every helper.
    void clear() {
        entries.clear();
    }

  private:
    void drop(HaylenHandle handle) {
        if (entries.find(handle) != nullptr) {
            entries.remove(handle, "The helper of a physics world");
        }
    }

    // Each entry holds its helper in the call that removes it.
    core::OwnedEntries<std::function<void()>> entries{[](const std::function<void()>& destroy) { destroy(); }};
};

} // namespace haylen::physics
