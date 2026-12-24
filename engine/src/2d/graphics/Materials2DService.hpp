#pragma once

#include <span>
#include <string_view>

#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Materials2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

// The provider of `haylen.graphics2d.Materials2D`, which keeps the materials of plugins by their handles until they are released or their owners end. A draw list that names one keeps it for as long as it draws with it.
class Materials2DService final : public Materials2DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every material once the plugin stops, before its renderer stops.
    void stop() {
        materials.clear();
    }

    // Returns the material of a handle, or an empty one for the handle 0, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Material2D get(HaylenHandle material) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Materials2DClient::Options& options) override;
    void release(HaylenHandle material) override;
    void set(HaylenHandle material, std::string_view name, std::span<const float> values) override;
    void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) override;

  private:
    // Returns the material of a handle that a call changes, which the handle 0 never names.
    [[nodiscard]] Material2D require(HaylenHandle material) const;

    core::Engine* engine = nullptr;
    core::OwnedEntries<Material2D> materials{[](const Material2D&) {}};
};

} // namespace haylen::graphics2d
