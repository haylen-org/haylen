#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"
#include "haylen/scenes/SceneTypesProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::plugins {

// The provider of `haylen.scenes.SceneTypes`, which keeps the types of scenes that plugins add by name while their owners last and they were not removed.
class SceneTypesService final : public scenes::SceneTypesProvider {
  public:
    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, scenes::SceneTypeClient type, HaylenOwner owner) override;
    void remove(HaylenHandle type) override;

    // Returns the type of the name, or nothing for a name that no type holds.
    [[nodiscard]] std::optional<scenes::SceneTypeClient> find(std::string_view name) const;

    // Forgets every type, which the stop of the app needs.
    void clear() noexcept {
        added.clear();
    }

  private:
    struct Entry {
        std::string name;
        scenes::SceneTypeClient type;
        core::Lifetime owner;
    };

    void forgetEnded();

    const core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, Entry> added;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
