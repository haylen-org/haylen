#include <gtest/gtest.h>

#include <cstdint>

#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/DrawnClear.hpp"
#include "gpu/opengl/OpenGlTest.hpp"

namespace haylen::gpu::opengl {

class DrawnClearTest : public OpenGlTest {
  protected:
    static constexpr int kTargetSize = 4;

    void SetUp() override {
        OpenGlTest::SetUp();

        if (IsSkipped()) {
            return;
        }

        if (GetParam() != Device::Api::OpenGlEs) {
            GTEST_SKIP() << "The drawn clear serves OpenGL ES drivers alone.";
        }

        opened.gl.load(*context, GetParam());
        opened.state.reset();

        Gl& gl = opened.gl;
        gl.genTextures(1, &target);
        opened.state.bindTexture(0, Gl::kTexture2d, target);
        gl.texStorage2D(Gl::kTexture2d, 1, Gl::kRgba8, kTargetSize, kTargetSize);
        gl.genFramebuffers(1, &framebuffer);
        opened.state.bindDrawFramebuffer(framebuffer);
        gl.framebufferTexture2D(Gl::kDrawFramebuffer, Gl::kColorAttachment0, Gl::kTexture2d, target, 0);
    }

    void TearDown() override {
        if (framebuffer != 0) {
            opened.gl.deleteFramebuffers(1, &framebuffer);
            opened.state.forgetFramebuffer(framebuffer);
            opened.gl.deleteTextures(1, &target);
        }

        OpenGlTest::TearDown();
    }

    [[nodiscard]] std::uint32_t readCorner() {
        opened.state.bindReadFramebuffer(framebuffer);
        opened.gl.readBuffer(Gl::kColorAttachment0);
        std::uint32_t pixel = 0;
        opened.gl.readPixels(kTargetSize - 1, kTargetSize - 1, 1, 1, Gl::kRgba, Gl::kUnsignedByte, &pixel);
        return pixel;
    }

    Context opened;
    Gl::Uint target = 0;
    Gl::Uint framebuffer = 0;
};

// The draw paints every sample of the multisampled attachment of the framebuffer it names, so its resolve reads the whole clear color.
TEST_P(DrawnClearTest, PaintsEverySampleOfAMultisampledAttachment) {
    constexpr Gl::Sizei kSamples = 4;
    constexpr std::uint32_t kRed = 0xFF0000FF;
    Gl& gl = opened.gl;
    Gl::Uint samples = 0;
    gl.genRenderbuffers(1, &samples);
    gl.bindRenderbuffer(Gl::kRenderbuffer, samples);
    gl.renderbufferStorageMultisample(Gl::kRenderbuffer, kSamples, Gl::kRgba8, kTargetSize, kTargetSize);
    Gl::Uint multisampled = 0;
    gl.genFramebuffers(1, &multisampled);
    opened.state.bindDrawFramebuffer(multisampled);
    gl.framebufferRenderbuffer(Gl::kDrawFramebuffer, Gl::kColorAttachment0, Gl::kRenderbuffer, samples);

    DrawnClear clear(opened);
    clear.clear(multisampled, {1.0F, 0.0F, 0.0F, 1.0F}, kTargetSize, kTargetSize);

    // The resolve writes the target of the fixture, whose corner then holds the mean of the samples.
    opened.state.bindReadFramebuffer(multisampled);
    opened.state.bindDrawFramebuffer(framebuffer);
    gl.blitFramebuffer(0, 0, kTargetSize, kTargetSize, 0, 0, kTargetSize, kTargetSize, Gl::kColorBufferBit, Gl::kNearest);
    EXPECT_EQ(readCorner(), kRed);

    gl.deleteFramebuffers(1, &multisampled);
    opened.state.forgetFramebuffer(multisampled);
    gl.deleteRenderbuffers(1, &samples);
}

INSTANTIATE_TEST_SUITE_P(Flavours, DrawnClearTest, ::testing::Values(Device::Api::OpenGl, Device::Api::OpenGlEs), OpenGlTest::getFlavourName);

} // namespace haylen::gpu::opengl
