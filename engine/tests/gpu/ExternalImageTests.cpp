#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageOwner.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gpu {

// Draws into images that the test makes itself with the graphics API of each device, as an XR runtime hands a device the images of the eyes of a frame.
class GpuExternalImageTest : public test::GpuFixture {
  protected:
    static constexpr int kWidth = 16;
    static constexpr int kHeight = 8;

    // The frames that the test draws after the one that drew into the image, each finished on the GPU before the next opens, since a device lets go of what a frame used in the first frame it opens after that frame finished.
    static constexpr int kSettleFrames = 2;

    // The pixels of a side of each face of the cube of an owner.
    static constexpr int kSide = 8;
    static constexpr int kFaces = 6;

    // The color that a program samples from a cube of the device in a direction.
    [[nodiscard]] math::Color look(Device::Image cube, Device::Sampler sampler, math::Vec3 direction) {
        const Device::Image target = makeTarget(1, 1);
        const std::array<Device::ColorTarget, 1> formats{};
        const Device::Pipeline pipeline = device().makePipeline({.program = program("cube_direction"), .colors = formats, .label = "haylen-test-look"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        Device::Bindings bindings;
        bindings.textures[0] = cube;
        bindings.samplers[0] = sampler;
        const std::array<float, 4> lookup{direction.x, direction.y, direction.z, 0.0F};

        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        const Pixels pixels = read(target, 1, 1);
        device().destroy(pipeline);
        return pixels.at(0, 0);
    }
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

// The top of a picture that the device draws into a face of a cube of an owner is the top of the face to whoever looks at the cube. The expectation comes from the table of the faces of a cube in the section "Cube Map Texture Selection" of the specification of OpenGL, which Vulkan, Direct3D, Metal and WebGPU share: the first row of a side face lies toward positive y and the first row of the top face toward negative z. The rows that the owner reads in the order its API keeps them become a cube that a program samples by direction.
TEST_P(GpuExternalImageTest, DrawsTheTopOfAPictureAtTheTopOfTheFacesOfTheCubeOfAnotherOwner) {
    if (!capabilities().externalImages) {
        GTEST_SKIP() << "The device draws into no images of other owners.";
    }

    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const std::unique_ptr<test::ImageOwner> owner = test::ImageOwner::make(device(), offscreen(), {.width = kSide, .height = kSide, .layers = kFaces, .cube = true});
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    for (int face = 0; face < kFaces; ++face) {
        Device::ExternalImage external = owner->describe();
        external.layer = face;
        const Device::Image imported = device().importImage(external);
        ASSERT_TRUE(imported.isValid());

        const std::array<Device::ColorAttachment, 1> colors{{{.image = imported, .clear = red}}};
        device().beginPass({.colors = colors, .label = "haylen-test-owned-face"});
        device().applyPipeline(plane);
        device().applyViewport({0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide) / 2.0F});
        drawPlane(green);
        device().endPass();
        device().destroy(imported);
    }

    device().commit();

    std::vector<std::uint8_t> rows;
    for (int face = 0; face < kFaces; ++face) {
        const std::vector<std::uint8_t> pixels = owner->read(face);
        rows.insert(rows.end(), pixels.begin(), pixels.end());
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(rows))};
    const Device::Image cube = makeImage({.type = Device::TextureType::Cube, .width = kSide, .height = kSide, .layers = kFaces, .levels = levels, .label = "haylen-test-cube"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const std::array<math::Vec3, 4> sides{{{1.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}}};
    for (const math::Vec3& side : sides) {
        EXPECT_TRUE(isNear(look(cube, sampler, {side.x, 0.5F, side.z}), green)) << side.x << ", " << side.z;
        EXPECT_TRUE(isNear(look(cube, sampler, {side.x, -0.5F, side.z}), red)) << side.x << ", " << side.z;
    }

    EXPECT_TRUE(isNear(look(cube, sampler, {0.0F, 1.0F, -0.5F}), green));
    EXPECT_TRUE(isNear(look(cube, sampler, {0.0F, 1.0F, 0.5F}), red));
    device().destroy(sampler);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuExternalImageTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuExternalImageTest);

} // namespace haylen::gpu
