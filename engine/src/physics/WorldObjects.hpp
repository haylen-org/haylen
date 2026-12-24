#pragma once

#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics {

// Keeps the objects that plugins make in the worlds of a dimension, such as characters, as handles. An object goes when the plugin releases it, when its owner ends or when its world ends, and its handle fails from then on.
template <typename Types, typename Object> class WorldObjects final {
  public:
    // The noun names an object in the sentences of the errors, such as `character`.
    WorldObjects(const WorldsService<Types>& made, std::string_view noun) noexcept : worlds(made), name(noun) {}

    WorldObjects(const WorldObjects&) = delete;
    WorldObjects& operator=(const WorldObjects&) = delete;

    // Lets go of every object.
    void clear() {
        entries.clear();
    }

    // Keeps an object of the world under the owner. Throws as `WorldsService::require` does.
    [[nodiscard]] HaylenHandle add(HaylenHandle world, std::unique_ptr<Object> object, const core::Lifetime& owner) {
        const std::shared_ptr<typename Types::World> holder = worlds.require(world);
        auto ending = std::make_shared<core::Connection>();
        const HaylenHandle handle = entries.add({.world = world, .object = std::move(object), .worldEnding = ending}, owner);
        *ending = holder->addDestroyHook([this, handle] { entries.remove(handle, describe(handle)); });
        return handle;
    }

    // Returns an object that lives in a world that takes calls. Throws as `WorldsService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for an object that is gone.
    [[nodiscard]] Object& require(HaylenHandle handle) const {
        const Entry* entry = entries.find(handle);
        if (entry == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was released, or its owner or its world ended.", describe(handle)));
        }

        static_cast<void>(worlds.require(entry->world));
        if (!entry->object->isValid()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} lost its body, which was destroyed.", describe(handle)));
        }

        return *entry->object;
    }

    // Lets go of an object, also of one that lost its body. Throws as `require` does for one that is gone.
    void release(HaylenHandle handle) {
        if (const Entry* entry = entries.find(handle)) {
            static_cast<void>(worlds.require(entry->world));
        }

        entries.remove(handle, describe(handle));
    }

  private:
    struct Entry {
        HaylenHandle world = 0;
        std::unique_ptr<Object> object;
        std::shared_ptr<core::Connection> worldEnding;
    };

    [[nodiscard]] std::string describe(HaylenHandle handle) const {
        return std::format("The {} {} {}", Types::kDimension, name, handle);
    }

    const WorldsService<Types>& worlds;
    std::string_view name;

    // The object goes with its entry, and lets go of the end of its world first.
    core::OwnedEntries<Entry> entries{[](const Entry& entry) { entry.worldEnding->disconnect(); }};
};

} // namespace haylen::physics
