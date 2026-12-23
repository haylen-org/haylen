#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageOwner.hpp"

namespace haylen::gpu {

// Draws into images that the test makes itself with the graphics API of each device, as an XR runtime hands a device the images of the eyes of a frame.
class GpuExternalImageTest : public test::GpuFixture {
  protected:
    static constexpr int kWidth = 16;
    static constexpr int kHeight = 8;

    // The frames that the test draws after the one that drew into the image, each finished on the GPU before the next opens, since a device lets go of what a frame used in the first frame it opens after that frame finished.
    static constexpr int kSettleFrames = 2;
};

// The device clears the image of its owner in red and draws green into its left half, the owner reads both colors back with the graphics API, and once the frames after it finished on the GPU, the device holds nothing of the image, so its owner releases it.
TEST_P(GpuExternalImageTest, DrawsIntoAnImageOfAnotherOwnerAndLetsGoOfItOnceItsFramesFinished) {
    if (!capabilities().externalImages) {
        GTEST_SKIP() << "The device draws into no images of other owners.";
    }

    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const std::unique_ptr<test::ImageOwner> owner = test::ImageOwner::make(device(), offscreen(), {.width = kWidth, .height = kHeight});
    const Device::Image imported = device().importImage(owner->describe());
    ASSERT_TRUE(imported.isValid());

    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = imported, .clear = red}}};
    device().beginPass({.colors = colors, .label = "haylen-test-owned"});
    device().applyPipeline(plane);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kWidth) / 2.0F, static_cast<float>(kHeight)});
    drawPlane(green);
    device().endPass();
    device().commit();
    device().destroy(imported);

    const Pixels pixels{.width = kWidth, .height = kHeight, .bytes = owner->read(0)};
    ASSERT_EQ(pixels.bytes.size(), static_cast<std::size_t>(kWidth) * kHeight * 4U);
    for (const int y : {0, kHeight - 1}) {
        EXPECT_TRUE(isNear(pixels.at(0, y), green)) << y;
        EXPECT_TRUE(isNear(pixels.at((kWidth / 2) - 1, y), green)) << y;
        EXPECT_TRUE(isNear(pixels.at(kWidth / 2, y), red)) << y;
        EXPECT_TRUE(isNear(pixels.at(kWidth - 1, y), red)) << y;
    }

    for (int frame = 0; frame < kSettleFrames; ++frame) {
        static_cast<void>(clearAndRead(math::Color::black(), 1, 1));
    }

    EXPECT_TRUE(owner->release());
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuExternalImageTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuExternalImageTest);

} // namespace haylen::gpu
