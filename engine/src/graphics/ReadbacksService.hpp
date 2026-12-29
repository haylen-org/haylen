#pragma once

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/gpu/PixelLayout.hpp"
#include "haylen/graphics/ReadbacksProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {
class RenderTargetsService;
class TexturesService;
} // namespace haylen::graphics

namespace haylen::graphics {

// The provider of `haylen.graphics.Readbacks`, which reads the pixels of the textures and the render targets that the other two services keep.
class ReadbacksService final : public ReadbacksProvider {
  public:
    void start(core::Engine& owner, const TexturesService& readTextures, const RenderTargetsService& readTargets) noexcept;

    // Drops the reads that run, whose callbacks nothing invokes any more.
    void stop();

    void readTexture(HaylenHandle texture, const ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) override;
    void readTarget(HaylenHandle target, gpu::PixelLayout layout, HaylenOwner owner, HaylenCallback read) override;

  private:
    [[nodiscard]] Device::ReadCallback receiveBytes(HaylenHandle callback);
    [[nodiscard]] Device::LightReadCallback receiveLight(HaylenHandle callback);

    core::Engine* engine = nullptr;
    const TexturesService* textures = nullptr;
    const RenderTargetsService* targets = nullptr;
    core::PendingCallbacks reads;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
