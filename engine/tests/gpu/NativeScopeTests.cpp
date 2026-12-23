#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/NativeCommands.hpp"

namespace haylen::gpu {

// Records commands of the graphics API of each device into its native scopes, as a plugin that brings an SDK of its own does.
class GpuNativeScopeTest : public test::GpuFixture {
  protected:
    static constexpr int kWidth = 16;
    static constexpr int kHeight = 8;
};

// A pass of the device clears the image in red, a native scope clears it in green with the graphics API, and a later pass of the device keeps that green and draws blue into the left half, so the device moves the image into the state the scope asked for and back, and goes on as before.
TEST_P(GpuNativeScopeTest, RunsANativePassBetweenThePassesOfTheDevice) {
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    const std::unique_ptr<test::NativeCommands> commands = test::NativeCommands::make(device(), offscreen());
    const Device::Image target = makeTarget(kWidth, kHeight);
    const std::array<Device::ColorAttachment, 1> cleared{{{.image = target, .clear = red}}};
    device().beginPass({.colors = cleared, .label = "haylen-test-red"});
    device().endPass();

    const std::array<Device::NativeUse, 1> uses{{{.image = target, .state = commands->getClearState()}}};
    const Device::NativeImage native = device().getNativeImage(target);
    const Device::NativeScope scope = device().beginNativeScope(uses);
    commands->clear(scope, native, green);
    device().endNativeScope(uses);

    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const std::array<Device::ColorAttachment, 1> kept{{{.image = target, .load = Device::Load::Keep}}};
    device().beginPass({.colors = kept, .label = "haylen-test-blue"});
    device().applyPipeline(plane);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kWidth) / 2.0F, static_cast<float>(kHeight)});
    drawPlane(blue);
    device().endPass();
    device().commit();

    const Pixels pixels = read(target, kWidth, kHeight);
    ASSERT_EQ(pixels.bytes.size(), static_cast<std::size_t>(kWidth) * kHeight * 4U);
    for (const int y : {0, kHeight - 1}) {
        EXPECT_TRUE(isNear(pixels.at(0, y), blue)) << y;
        EXPECT_TRUE(isNear(pixels.at((kWidth / 2) - 1, y), blue)) << y;
        EXPECT_TRUE(isNear(pixels.at(kWidth / 2, y), green)) << y;
        EXPECT_TRUE(isNear(pixels.at(kWidth - 1, y), green)) << y;
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuNativeScopeTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuNativeScopeTest);

} // namespace haylen::gpu
