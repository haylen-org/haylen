#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::test {

// An effect of the lens that keeps the light of the view as it is and keeps the motion image of the G-buffer that the view drew last, which a test reads once the frame that drew it was committed.
class MotionProbe final : public graphics3d::PostEffect3D {
  public:
    [[nodiscard]] Support getSupport(graphics3d::Tier3D, const gpu::Device::Capabilities&) const override {
        return {};
    }
    [[nodiscard]] Needs getNeeds(graphics3d::Tier3D, const gpu::Device::Capabilities&) const override {
        return {.motion = true};
    }
    [[nodiscard]] Stage getStage() const noexcept override {
        return Stage::Lens;
    }
    [[nodiscard]] std::vector<std::string> getTileChanges(int, const graphics3d::PostSettings3D&) const override {
        return {};
    }

    void checkSettings(const graphics3d::PostSettings3D&) const override {}
    Result render(const Frame& frame) override;

    // Plays frames until the image is read, whose pixels hold four floats each: how many pixels the surface moved to the right and down or up since the frame before, its distance along the camera, which is 0 where no surface drew, and the last channel of the image. A read that fails is a failure of the test, which gets no pixels.
    [[nodiscard]] std::vector<float> read(EngineFixture& fixture) const;

  private:
    gpu::Device::Image motion;
    int width = 0;
    int height = 0;
};

} // namespace haylen::test
