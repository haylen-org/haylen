#pragma once

#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::physics {

// The parts that plugins add to the worlds of a dimension and that act in their steps by themselves, such as force fields and occlusions of sounds, by the handles that the contract names them by. A part is removed by its handle and when its owner ends, and it keeps its world object, so it never outlives it. A part has `remove` and `isValid`.
template <typename Types, typename Part> class WorldParts final {
  public:
    using World = typename Types::World;

    // The noun names a part in the sentences of the errors, such as `force field`.
    explicit WorldParts(std::string_view noun) noexcept : name(noun) {}

    [[nodiscard]] HaylenHandle add(std::shared_ptr<World> world, std::shared_ptr<Part> part, const core::Lifetime& owner) {
        dropEnded();
        return entries.add({.world = std::move(world), .part = std::move(part)}, owner);
    }

    // Returns a part that acts in a world that lives. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that is gone.
    [[nodiscard]] Part& require(HaylenHandle handle) const {
        const Entry* found = entries.find(handle);
        if (found == nullptr || found->world->isDestroyed() || !found->part->isValid()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed, or its owner or its world ended.", describe(handle)));
        }

        return *found->part;
    }

    // Removes a part. Throws as `require` does for one that is gone.
    void remove(HaylenHandle handle) {
        static_cast<void>(require(handle));
        entries.remove(handle, describe(handle));
    }

    // Removes every part.
    void clear() {
        entries.clear();
    }

  private:
    // The part goes before the world that it acts in.
    struct Entry {
        std::shared_ptr<World> world;
        std::shared_ptr<Part> part;
    };

    [[nodiscard]] std::string describe(HaylenHandle handle) const {
        return std::format("The {} {} {}", Types::kDimension, name, handle);
    }

    // Lets go of the worlds that ended with their parts.
    void dropEnded() {
        std::vector<HaylenHandle> ended;
        // clang-format off
        entries.forEach([&ended](HaylenHandle handle, const Entry& entry) {
            if (entry.world->isDestroyed()) {
                ended.push_back(handle);
            }
        });
        // clang-format on
        for (const HaylenHandle handle : ended) {
            entries.remove(handle, describe(handle));
        }
    }

    std::string_view name;
    core::OwnedEntries<Entry> entries{[](const Entry& entry) { entry.part->remove(); }};
};

} // namespace haylen::physics
