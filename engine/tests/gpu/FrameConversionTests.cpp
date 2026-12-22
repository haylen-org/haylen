#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>

#include "gpu/FrameConversion.hpp"

namespace haylen::gpu {

class FrameConversionTest : public ::testing::Test {
  protected:
    // The color that the conversion of a frame gives the luma and chroma that a program samples, as the code of `haylen_sampleFrame` does.
    [[nodiscard]] static std::array<float, 3> convert(const FrameConversion::Block& block, float luma, float blue, float red) {
        std::array<float, 12> rows{};
        std::memcpy(rows.data(), block.data(), sizeof(rows));
        std::array<float, 3> color{};
        for (std::size_t row = 0; row < 3; ++row) {
            color[row] = (rows[row * 4] * luma) + (rows[(row * 4) + 1] * blue) + (rows[(row * 4) + 2] * red) + rows[(row * 4) + 3];
        }

        return color;
    }

    [[nodiscard]] static std::int32_t getPlanes(const FrameConversion::Block& block) {
        std::int32_t planes = 0;
        std::memcpy(&planes, block.data() + (12 * sizeof(float)), sizeof(planes));
        return planes;
    }

    [[nodiscard]] static ImageRules::Description makeFrame(Device::ExternalFrame::Format format, Device::ExternalFrame::Matrix matrix, Device::ExternalFrame::Range range) {
        return {.width = 2, .height = 2, .frame = true, .frameFormat = format, .frameMatrix = matrix, .frameRange = range};
    }

    static void expectColor(const std::array<float, 3>& color, float red, float green, float blue) {
        EXPECT_NEAR(color[0], red, 1.0e-4F);
        EXPECT_NEAR(color[1], green, 1.0e-4F);
        EXPECT_NEAR(color[2], blue, 1.0e-4F);
    }
};

// The video range puts black at 16 and white at 235 with the chroma around 128, the full range spreads them over every code value, and P010 holds its 10 bits in the high bits of 16.
TEST_F(FrameConversionTest, TurnsTheLumaAndChromaOfVideoIntoColorsByItsMatrixAndRange) {
    using Frame = Device::ExternalFrame;
    const FrameConversion::Block video = FrameConversion::make(makeFrame(Frame::Format::Nv12, Frame::Matrix::Bt709, Frame::Range::Video));
    EXPECT_EQ(getPlanes(video), 2);
    expectColor(convert(video, 235.0F / 255.0F, 128.0F / 255.0F, 128.0F / 255.0F), 1.0F, 1.0F, 1.0F);
    expectColor(convert(video, 16.0F / 255.0F, 128.0F / 255.0F, 128.0F / 255.0F), 0.0F, 0.0F, 0.0F);

    // A pure red of BT.601 in the full range has the luma of its weight and a red difference of one half.
    const FrameConversion::Block full = FrameConversion::make(makeFrame(Frame::Format::Nv12, Frame::Matrix::Bt601, Frame::Range::Full));
    const float luma = 0.299F;
    const float blue = 128.0F / 255.0F + (-0.299F / (2.0F * (1.0F - 0.114F))) * (255.0F / 255.0F);
    const float red = 128.0F / 255.0F + 0.5F;
    expectColor(convert(full, luma, blue, red), 1.0F, 0.0F, 0.0F);

    const FrameConversion::Block deep = FrameConversion::make(makeFrame(Frame::Format::P010, Frame::Matrix::Bt2020, Frame::Range::Video));
    const float scale = 64.0F / 65535.0F;
    expectColor(convert(deep, 940.0F * scale, 512.0F * scale, 512.0F * scale), 1.0F, 1.0F, 1.0F);
    expectColor(convert(deep, 64.0F * scale, 512.0F * scale, 512.0F * scale), 0.0F, 0.0F, 0.0F);
}

// An image that holds its colors in one plane, a frame of colors or any other texture, samples as it is.
TEST_F(FrameConversionTest, LeavesTheColorsOfOnePlaneAsTheyAre) {
    EXPECT_EQ(getPlanes(FrameConversion::make(makeFrame(Device::ExternalFrame::Format::Bgra8, Device::ExternalFrame::Matrix::Bt709, Device::ExternalFrame::Range::Video))), 1);
    EXPECT_EQ(getPlanes(FrameConversion::make({.width = 4, .height = 4})), 1);
}

} // namespace haylen::gpu
