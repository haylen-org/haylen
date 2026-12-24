#include "gpu/support/GraphicsFixture.hpp"

#include <array>
#include <chrono>
#include <string>
#include <utility>

#include "haylen/graphics/RenderTarget.hpp"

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
    // clang-format off
    wrapped->readTexture(texture, place, [&read](std::optional<graphics::Image> image, const std::string& error) {
        EXPECT_TRUE(image.has_value()) << error;
        read = image ? std::move(image) : graphics::Image(1, 1, math::Color::transparent());
    });
    // clang-format on
    finish(read);
    return read.value_or(graphics::Image(1, 1, math::Color::transparent()));
}

std::vector<float> GraphicsFixture::readLight(const graphics::Texture& texture, graphics::Device::TextureLayer place) {
    std::optional<std::vector<float>> read;
    // clang-format off
    wrapped->readTextureLight(texture, place, [&read](std::optional<graphics::Device::TargetLight> light, const std::string& error) {
        EXPECT_TRUE(light.has_value()) << error;
        read = light ? std::move(light->values) : std::vector<float>{};
    });
    // clang-format on
    finish(read);
    return read.value_or(std::vector<float>{});
}

graphics::Texture GraphicsFixture::clearTarget(int width, int height, gpu::Device::PixelFormat format, math::Color color) {
    const graphics::RenderTarget target = wrapped->createRenderTarget(width, height, {}, {.colors = {format}});
    const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = target.getColorAttachment(0), .clear = color}}};
    device().beginPass({.colors = colors, .label = "haylen-test-clear"});
    device().endPass();
    return target.getTexture();
}

void GraphicsFixture::playUntil(const std::function<bool()>& isDone) {
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (!isDone()) {
        ASSERT_LT(std::chrono::steady_clock::now(), deadline) << "The work of the graphics device did not finish within " << kReadTimeout.count() << " seconds.";
        wrapped->drawCompressions();
        wrapped->drawTextureReads();
        device().commit();
        wrapped->processReads(graphicsJobs);
        graphicsJobs.poll(std::chrono::milliseconds(1));
    }
}

} // namespace haylen::test
