#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Materials3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/Texture.hpp"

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

    // Hands a material out under a handle of its own.
    [[nodiscard]] HaylenHandle add(const Material3D& material, HaylenOwner owner);

    // The tags that the contract hands over as texts, which the materials and the passes of plugins name.
    [[nodiscard]] static std::vector<std::string> readTags(std::span<const HaylenString> tags);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Materials3DClient::Options& options) override;
    [[nodiscard]] Materials3DClient::Options getDefaults() noexcept override;
    void setOptions(HaylenHandle material, const Materials3DClient::Options& options) override;
    void set(HaylenHandle material, std::string_view name, std::span<const float> values) override;
    void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle material) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle material) override;

  private:
    // Gives the options of the engine the values that the contract hands over, besides the shader, and leaves every other option as it is.
    void apply(const Materials3DClient::Options& options, Material3D::Options& made) const;
    void applyTexture(const Materials3DClient::TextureSlot& slot, graphics::Texture& texture, Material3D::TextureTransform& transform) const;
    [[nodiscard]] static Material3D::Stencil readStencil(const Materials3DClient::Stencil& stencil);
    [[nodiscard]] static gpu::Device::StencilFace readStencilFace(const Materials3DClient::StencilFace& face);

    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a number of the stencil past 255, which a stencil of eight bits cannot hold.
    [[nodiscard]] static std::uint8_t readStencilNumber(std::uint32_t number, std::string_view name);

    // Every bit of a stencil of eight bits.
    static constexpr std::uint32_t kStencilMask = 0xFFU;

    core::Engine* engine = nullptr;

    // Each material stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<Material3D>> materials{[](const std::shared_ptr<Material3D>&) {}};
};

} // namespace haylen::graphics3d
