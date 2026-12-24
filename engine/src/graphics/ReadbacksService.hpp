#pragma once

#include <string_view>

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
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
    void readTarget(HaylenHandle target, ReadbacksClient::Values values, HaylenOwner owner, HaylenCallback read) override;

  private:
    // Starts a read with the callback of the device for the values, which `start` hands to the device, and drops the callback of the plugin when the device refuses the read.
    template <typename Start> void begin(core::ContractCallback callback, HaylenOwner owner, std::string_view function, const Start& start);

    void finish(HaylenHandle callback, const ReadbacksClient::Pixels& pixels);
    [[nodiscard]] Device::ReadCallback receiveBytes(HaylenHandle callback);
    [[nodiscard]] Device::LightReadCallback receiveLight(HaylenHandle callback);

    core::Engine* engine = nullptr;
    const TexturesService* textures = nullptr;
    const RenderTargetsService* targets = nullptr;
    core::PendingCallbacks reads;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
