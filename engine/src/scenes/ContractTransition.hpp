#pragma once

#include <memory>
#include <optional>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::scenes {

// The effect of a transition that a plugin built, which the scenes play as any other. It draws through the client of the transition with the handles of the two images, which stay the same while the images do and end with the effect, and releases the transition once the change that plays it let go of the effect.
class ContractTransition final : public core::TransitionEffect {
  public:
    // Takes over the transition, which the effect releases from here on.
    ContractTransition(core::Engine& engineOfScenes, TransitionClient taken) noexcept : engine(engineOfScenes), client(taken) {}
    ~ContractTransition() override;

    ContractTransition(const ContractTransition&) = delete;
    ContractTransition& operator=(const ContractTransition&) = delete;

    // Returns the effect of the transition, the one that the engine lent or an effect that plays the transition of a plugin, and releases a lent object. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a transition of a plugin whose needs no change can meet.
    [[nodiscard]] static std::shared_ptr<core::TransitionEffect> take(core::Engine& engine, TransitionClient transition);

    // Asks the transition what it needs, which a change must know before it plays the effect.
    void readNeeds();

    // Eases the progress with the curve of the transition.
    [[nodiscard]] float ease(float progress) const {
        return client.ease(progress);
    }

    [[nodiscard]] float getSwitchProgress() const noexcept override {
        return switchProgress;
    }
    [[nodiscard]] float getExitProgress() const noexcept override {
        return exitProgress;
    }
    [[nodiscard]] std::optional<gpu::Device::PixelFormat> getDepthFormat() const noexcept override {
        return depthFormat;
    }

    void render(core::Engine& engineOfFrame, const Frames& frames, float progress) override;

  private:
    // An image of the change with the handle that the transition reads it by.
    struct Shared {
        graphics::RenderTarget image;
        HaylenHandle handle = 0;
    };

    // Returns the handle of an image, a new one once the scenes render into another image, or 0 for no image.
    [[nodiscard]] HaylenHandle share(Shared& shared, const graphics::RenderTarget& image);

    core::Engine& engine;
    TransitionClient client;
    float switchProgress = 0.0F;
    float exitProgress = 1.0F;
    std::optional<gpu::Device::PixelFormat> depthFormat;
    HaylenOwner owner = 0;
    Shared outgoing;
    Shared incoming;
};

} // namespace haylen::scenes
