#pragma once

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Owners.hpp"

namespace haylen::animation {

// The provider of the registry of the kinds of skeleton modifiers of one dimension, which adds the kinds of plugins to those that the descriptions of animators name, until they are removed or their owners end. The types of the dimension are its `Provider`, the `Client` of a kind, the `Registry` of the kinds and the `Modifier` that asks a plugin.
template <typename Types> class ModifierKindsService : public Types::Provider {
  public:
    explicit ModifierKindsService(typename Types::Registry& target) noexcept : kinds(target) {}

    // Takes the owners of the kernel, which turn the owners of the kinds into their lifetimes, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    // Lets go of every kind once the plugin stops.
    void stop() {
        added.clear();
    }

    HaylenHandle add(std::string_view name, typename Types::Client modifier, HaylenOwner owner) override {
        const core::Lifetime lifetime = owners->toLifetime(owner);
        Entry entry{.presence = std::make_shared<core::LifetimeSource>()};
        // clang-format off
        auto factory = [modifier, present = entry.presence->getLifetime()](const core::JsonReader& description) {
            return std::make_shared<typename Types::Modifier>(modifier, present, description);
        };
        // clang-format on
        core::ContractError::asInvalidResult([&] { entry.connection = kinds.add(std::string(name), std::move(factory), lifetime); });
        return added.add(std::move(entry), lifetime);
    }

    void remove(HaylenHandle modifier) override {
        added.remove(modifier, std::format("The kind of skeleton modifier {}", modifier));
    }

  private:
    // A kind among those of the animators, with the lifetime that tells its modifiers once it left.
    struct Entry {
        core::Connection connection{};
        std::shared_ptr<core::LifetimeSource> presence{};
    };

    static void leave(const Entry& entry) {
        entry.presence->end();
        core::Connection connection = entry.connection;
        connection.disconnect();
    }

    typename Types::Registry& kinds;
    std::optional<core::Owners> owners;
    core::OwnedEntries<Entry> added{&ModifierKindsService::leave};
};

} // namespace haylen::animation
