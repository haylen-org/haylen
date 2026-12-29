#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "gpu/EmbeddedDevice.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::test {

// Runs a test on a graphics device over the device of each graphics API, without an engine, and reads the textures it makes back.
class GraphicsFixture : public GpuFixture {
  protected:
    void SetUp() override;
    void TearDown() override;

    [[nodiscard]] graphics::Device& getGraphics() noexcept {
        return *wrapped;
    }
    [[nodiscard]] core::JobSystem& getJobs() noexcept {
        return graphicsJobs;
    }

    // Read a layer of a texture back, whose failure fails the test and reads as one transparent pixel and as no light.
    [[nodiscard]] graphics::Image readPixels(const graphics::Texture& texture, graphics::Device::TextureLayer place = {});
    [[nodiscard]] std::vector<float> readLight(const graphics::Texture& texture, graphics::Device::TextureLayer place = {});

    // The texture of a render target that a pass cleared to the color as the target holds it, already multiplied by its alpha.
    [[nodiscard]] graphics::Texture clearTarget(int width, int height, gpu::Device::PixelFormat format, math::Color color);

    // Plays a frame that draws the compressions and copies the reads that wait, and hands over the results that arrived.
    void playFrame();
    // Plays such frames until the result arrived.
    void playUntil(const std::function<bool()>& isDone);
    template <typename Result> void finish(const std::optional<Result>& result) {
        playUntil([&result] { return result.has_value(); });
    }

  private:
    core::JobSystem graphicsJobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    gpu::EmbeddedDevice::Census census;
    std::unique_ptr<graphics::Device> wrapped;
};

} // namespace haylen::test
