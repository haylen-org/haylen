#pragma once

#include <cstdint>
#include <memory>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/RenderTargetsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {
class Device;
class TexturesService;
} // namespace haylen::graphics

namespace haylen::graphics {

// The provider of `haylen.graphics.RenderTargets`, which keeps the render targets of plugins by their handles until they are released or their owners end.
class RenderTargetsService final : public RenderTargetsProvider {
  public:
    // Takes the engine, whose device makes the targets, and the service that hands out their textures, once the plugin starts.
    void start(core::Engine& owner, TexturesService& texturesOfTargets) noexcept;
    void stop();

    // Returns the target of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const RenderTarget& get(HaylenHandle target) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RenderTargetsClient::Options& options) override;
    [[nodiscard]] HaylenHandle importImages(HaylenOwner owner, const RenderTargetsClient::External& images) override;
    [[nodiscard]] HaylenHandle getTexture(HaylenHandle target, std::uint32_t color, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle getDepthTexture(HaylenHandle target, HaylenOwner owner) override;
    void generateMipmaps(HaylenHandle target) override;
    [[nodiscard]] RenderTargetsClient::Description describe(HaylenHandle target) override;
    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle target, std::uint32_t color) override;
    [[nodiscard]] std::uint64_t getColorAttachment(HaylenHandle target, std::uint32_t color) override;
    [[nodiscard]] std::uint64_t getDepthAttachment(HaylenHandle target) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle target) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle target) override;

  private:
    [[nodiscard]] Device& getDevice() const noexcept;
    [[nodiscard]] HaylenHandle add(const RenderTarget& target, HaylenOwner owner);

    // The texture of a color that draws sample, which a target over the images of its owner has none of.
    [[nodiscard]] const Texture& getSampled(HaylenHandle target, std::uint32_t color) const;
    [[nodiscard]] static RenderTarget::Options toAttachments(const RenderTargetsClient::Options& options);
    [[nodiscard]] static gpu::Device::ExternalImage toExternal(const RenderTargetsClient::ExternalImage& image);

    core::Engine* engine = nullptr;
    TexturesService* textures = nullptr;

    // Each target stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<RenderTarget>> targets{[](const std::shared_ptr<RenderTarget>&) {}};
};

} // namespace haylen::graphics
