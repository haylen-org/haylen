#include <gtest/gtest.h>

#include <android/hardware_buffer.h>

#include <array>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/android/VideoBuffer.hpp"

namespace haylen::gpu {

class GpuVideoBufferTest : public test::GpuFixture {
  protected:
    static constexpr int kSide = 16;
    static constexpr test::VideoBuffer::Texel kTexel{.luma = 128, .blue = 90, .red = 210};

    void SetUp() override {
        GpuFixture::SetUp();
        if (!IsSkipped() && !HasFatalFailure() && !(capabilities().hasFrameImport(FrameKind::HardwareBuffer) && capabilities().hasFrameFormat(FrameFormat::Nv12))) {
            GTEST_SKIP() << "The driver of this graphics API samples no video in the hardware buffers of Android.";
        }
    }

    [[nodiscard]] static math::Color toColor(int red, int green, int blue) noexcept {
        return {static_cast<float>(red) / 255.0F, static_cast<float>(green) / 255.0F, static_cast<float>(blue) / 255.0F, 1.0F};
    }

    // Draws the frame at the slot of a stream frame into a target of one pixel and reads it back.
    [[nodiscard]] math::Color sample(Device::Image frame) {
        const Device::Image target = makeTarget(1, 1);
        const Device::Sampler sampler = device().makeSampler({});
        const std::array<Device::ColorTarget, 1> formats{};
        const Device::Pipeline pipeline = device().makePipeline({.program = program("frame"), .colors = formats, .label = "haylen-test-video"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.textures[0] = frame;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();
        const math::Color color = read(target, 1, 1).at(0, 0);
        device().destroy(pipeline);
        device().destroy(sampler);
        return color;
    }
};

// A frame of video whose producer knows no colors, as a frame of the camera, samples in the colors that the driver picks without a copy, which lie near each other for every matrix and range of a camera, and its buffer goes back once the GPU no longer reads it.
TEST_P(GpuVideoBufferTest, SamplesVideoInTheColorsThatTheDriverPicks) {
    const std::unique_ptr<test::VideoBuffer> buffer = test::VideoBuffer::make(kSide, kSide, AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE, kTexel);
    if (buffer == nullptr) {
        GTEST_SKIP() << "This device lets no program write the planes of a hardware buffer of video.";
    }

    const Device::Image image = device().importFrame(buffer->makeFrame(ColorMatrix::Unknown, ColorRange::Unknown));
    EXPECT_TRUE(isNear(sample(image), toColor(249, 86, 55), 14));
    EXPECT_EQ(buffer->getReleases(), 0) << "The device holds the buffer while the image lives.";

    // The first read finishes the frame that ended the image on the GPU, and the next frame runs its release.
    device().destroy(image);
    static_cast<void>(clearAndRead(math::Color::black(), 1, 1));
    static_cast<void>(clearAndRead(math::Color::black(), 1, 1));
    EXPECT_EQ(buffer->getReleases(), 1);
}

// Vulkan converts video with the matrix and the range that its producer names, while the external textures of OpenGL ES take neither.
TEST_P(GpuVideoBufferTest, ConvertsVideoInTheColorsThatItsProducerNames) {
    if (device().getApi() != Api::Vulkan) {
        GTEST_SKIP() << "The external textures of OpenGL ES take no matrix and no range, so the driver picks both.";
    }

    const std::unique_ptr<test::VideoBuffer> buffer = test::VideoBuffer::make(kSide, kSide, AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE, kTexel);
    if (buffer == nullptr) {
        GTEST_SKIP() << "This device lets no program write the planes of a hardware buffer of video.";
    }

    const Device::Image full = device().importFrame(buffer->makeFrame(ColorMatrix::Bt601, ColorRange::Full));
    EXPECT_TRUE(isNear(sample(full), toColor(243, 83, 61), 4));
    const Device::Image video = device().importFrame(buffer->makeFrame(ColorMatrix::Bt709, ColorRange::Video));
    EXPECT_TRUE(isNear(sample(video), toColor(255, 95, 50), 4));
    device().destroy(full);
    device().destroy(video);
}

// A buffer that the GPU does not sample fails with a sentence that tells what its producer changes, and goes back to its producer.
TEST_P(GpuVideoBufferTest, RefusesAVideoBufferThatTheGpuDoesNotSample) {
    const std::unique_ptr<test::VideoBuffer> buffer = test::VideoBuffer::make(kSide, kSide, 0, kTexel);
    if (buffer == nullptr) {
        GTEST_SKIP() << "This device lets no program write the planes of a hardware buffer of video.";
    }

    try {
        static_cast<void>(device().importFrame(buffer->makeFrame(ColorMatrix::Unknown, ColorRange::Unknown)));
        ADD_FAILURE() << "The device took a buffer that the GPU does not sample.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("USAGE_GPU_SAMPLED_IMAGE"), std::string::npos) << error.what();
    }

    EXPECT_EQ(buffer->getReleases(), 1);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuVideoBufferTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuVideoBufferTest);

} // namespace haylen::gpu
