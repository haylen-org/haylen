#include "gpu/support/GraphicsFixture.hpp"

#include <array>
#include <chrono>
#include <utility>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "support/EventLoop.hpp"

namespace haylen::test {

void GraphicsFixture::SetUp() {
    GpuFixture::SetUp();
    if (IsSkipped() || HasFatalFailure()) {
        return;
    }

    wrapped = std::make_unique<graphics::Device>(std::make_unique<gpu::EmbeddedDevice>(device(), census), graphicsJobs);
}

void GraphicsFixture::TearDown() {
    wrapped.reset();
    GpuFixture::TearDown();
}

graphics::Image GraphicsFixture::readPixels(const graphics::Texture& texture, graphics::Device::TextureLayer place) {
    std::optional<graphics::Image> read;
    const core::LifetimeSource reading;
    // clang-format off
    wrapped->readTexture(texture, place, [&read](core::Result<graphics::Image> image) {
        EXPECT_TRUE(image.isOk()) << image.getFailure().message;
        read = image.isOk() ? std::move(image).getValue() : graphics::Image(1, 1, math::Color::transparent());
    }, reading.getLifetime());
    // clang-format on
    finish(read);
    return read.value_or(graphics::Image(1, 1, math::Color::transparent()));
}

std::vector<float> GraphicsFixture::readLight(const graphics::Texture& texture, graphics::Device::TextureLayer place) {
    std::optional<std::vector<float>> read;
    const core::LifetimeSource reading;
    // clang-format off
    wrapped->readTextureLight(texture, place, [&read](core::Result<graphics::Device::TargetLight> light) {
        EXPECT_TRUE(light.isOk()) << light.getFailure().message;
        read = light.isOk() ? std::move(light).getValue().values : std::vector<float>{};
    }, reading.getLifetime());
    // clang-format on
    finish(read);
    return read.value_or(std::vector<float>{});
}

graphics::Texture GraphicsFixture::clearTarget(int width, int height, gpu::Device::PixelFormat format, math::Color color) {
    const graphics::RenderTarget target = wrapped->createRenderTarget(width, height, {}, {.colorFormats = {format}});
    const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = target.getColorAttachment(0), .clear = color}}};
    device().beginPass({.colors = colors, .label = "haylen-test-clear"});
    device().endPass();
    return target.getTexture();
}

void GraphicsFixture::playFrame() {
    wrapped->drawCompressions();
    wrapped->drawTextureReads();
    wrapped->gatherReads();
    device().commit();
    wrapped->processReads(graphicsJobs);
    graphicsJobs.poll(std::chrono::milliseconds(1));
    EventLoop::yield();
}

void GraphicsFixture::playUntil(const std::function<bool()>& isDone) {
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (!isDone()) {
        ASSERT_LT(std::chrono::steady_clock::now(), deadline) << "The work of the graphics device did not finish within " << kReadTimeout.count() << " seconds.";
        playFrame();
    }
}

} // namespace haylen::test
