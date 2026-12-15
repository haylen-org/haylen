#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ReadableSurface.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::gpu {

// A native surface that a plugin hands the engine, such as the surface of a car display, which the test reads back from the surface itself.
class GpuNativeSurfaceTest : public test::GpuFixture {
  protected:
    void SetUp() override {
        GpuFixture::SetUp();

        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        try {
            readable = std::make_unique<test::ReadableSurface>(device(), offscreen(), 32, 24);
        } catch (const std::runtime_error& error) {
            GTEST_SKIP() << error.what();
        }

        const std::array<Device::ColorTarget, 1> formats{};
        plane = device().makePipeline({.program = program("plane"), .colors = formats, .swapchain = true, .label = "haylen-test-native-surface-plane"});
    }

    // The surface goes after the device let go of it, and before the device itself.
    void TearDown() override {
        if (plane.isValid()) {
            device().destroy(plane);
        }

        GpuFixture::TearDown();
        readable.reset();
    }

    // Waits within the bound for the color in the middle of the surface, since the image of a frame reaches the surface after the frame.
    [[nodiscard]] std::optional<math::Color> waitForMiddle(math::Color color) {
        const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
        std::optional<math::Color> middle = readable->readMiddle();
        while ((!middle.has_value() || !isNear(*middle, color)) && std::chrono::steady_clock::now() < deadline) {
            middle = readable->readMiddle();
        }

        return middle;
    }

    std::unique_ptr<test::ReadableSurface> readable;
    Device::Pipeline plane;
};

// The device draws a plane into the surface over a black clear, and the surface shows its pixels. The colors are whole channels, which read the same whether the surface stores them in sRGB or not.
TEST_P(GpuNativeSurfaceTest, DrawsTheExpectedPixelsIntoANativeSurfaceOfAPlugin) {
    const int number = device().addSurface(readable->getSurface());
    for (const math::Color color : {math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{1.0F, 0.0F, 1.0F, 1.0F}}) {
        device().beginPass({.clear = math::Color::black(), .label = "haylen-test-native-surface", .surface = number});
        device().applyPipeline(plane);
        drawPlane(color);
        device().endPass();
        device().commit();

        const std::optional<math::Color> middle = waitForMiddle(color);
        ASSERT_TRUE(middle.has_value()) << "The surface received no image of the device.";
        EXPECT_TRUE(isNear(*middle, color));
    }

    device().removeSurface(number);
    device().commit();
    EXPECT_FALSE(device().isLost());
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuNativeSurfaceTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuNativeSurfaceTest);

} // namespace haylen::gpu
