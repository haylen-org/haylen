#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Materials3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// The provider of `haylen.graphics3d.Materials3D`, which keeps the materials of plugins by their handles until they are released or their owners end.
class Materials3DService final : public Materials3DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every entry once the plugin stops, before its renderer stops.
    void stop() {
        materials.clear();
    }

    // Returns the material of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const Material3D& get(HaylenHandle material) const;

    // The tags that the contract hands over as texts, which the materials and the passes of plugins name.
    [[nodiscard]] static std::vector<std::string> readTags(std::span<const HaylenString> tags);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Materials3DClient::Options& options) override;
    void release(HaylenHandle material) override;
    void set(HaylenHandle material, std::string_view name, std::span<const float> values) override;

  private:
    [[nodiscard]] static Material3D::Stencil readStencil(const Materials3DClient::Stencil& stencil);
    [[nodiscard]] static gpu::Device::StencilFace readStencilFace(const Materials3DClient::StencilFace& face);

    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a number of the stencil past 255, which a stencil of eight bits cannot hold.
    [[nodiscard]] static std::uint8_t readStencilNumber(std::uint32_t number, std::string_view name);

    core::Engine* engine = nullptr;
    core::OwnedEntries<Material3D> materials{[](const Material3D&) {}};
};

} // namespace haylen::graphics3d
