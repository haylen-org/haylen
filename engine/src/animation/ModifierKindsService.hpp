#pragma once

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/OwnedEntries.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::animation {

// The provider of the registry of the kinds of skeleton modifiers of one dimension, which adds the kinds of plugins to those that the descriptions of animators name, until they are removed or their owners end. The types of the dimension are its `Provider`, the `Client` of a kind, the `Registry` of the kinds and the `Modifier` that asks a plugin.
template <typename Types> class ModifierKindsService : public Types::Provider {
  public:
    explicit ModifierKindsService(typename Types::Registry& target) noexcept : kinds(target) {}

    // Takes the owners of the kernel, which turn the owners of the kinds into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Lets go of every kind once the plugin stops.
    void stop() {
        added.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, typename Types::Client modifier, HaylenOwner owner) override {
        if (!modifier.isPresent()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The kind of skeleton modifier \"{}\" needs the object that makes its modifiers.", name));
        }

        const core::Lifetime lifetime = lifetimes->toLifetime(owner);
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
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<Entry> added{&ModifierKindsService::leave};
};

} // namespace haylen::animation
