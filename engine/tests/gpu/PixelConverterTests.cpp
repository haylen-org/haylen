#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

#include "gpu/PixelConverter.hpp"

namespace haylen::gpu {

class PixelConverterTest : public ::testing::Test {
  protected:
    // Converts one row of the stored values into floats, four for each pixel.
    template <typename Stored, std::size_t Count> [[nodiscard]] static std::vector<float> readFloats(Device::PixelFormat format, const std::array<Stored, Count>& stored, std::size_t pixelCount) {
        std::vector<std::uint8_t> pixels(pixelCount * PixelConverter::getPixelBytes(Device::ReadbackLayout::RgbaFloat));
        PixelConverter::convertRow(format, Device::ReadbackLayout::RgbaFloat, std::as_bytes(std::span(stored)), pixels);

        std::vector<float> values(pixelCount * 4);
        std::memcpy(values.data(), pixels.data(), pixels.size());
        return values;
    }

    // Converts one row of the stored values into bytes, four for each pixel.
    template <typename Stored, std::size_t Count> [[nodiscard]] static std::vector<std::uint8_t> readBytes(Device::PixelFormat format, const std::array<Stored, Count>& stored, std::size_t pixelCount) {
        std::vector<std::uint8_t> pixels(pixelCount * PixelConverter::getPixelBytes(Device::ReadbackLayout::Rgba8));
        PixelConverter::convertRow(format, Device::ReadbackLayout::Rgba8, std::as_bytes(std::span(stored)), pixels);
        return pixels;
    }
};

TEST_F(PixelConverterTest, NamesTheSizeOfAPixelOfEachLayout) {
    EXPECT_EQ(PixelConverter::getPixelBytes(Device::ReadbackLayout::Rgba8), 4U);
    EXPECT_EQ(PixelConverter::getPixelBytes(Device::ReadbackLayout::RgbaFloat), 16U);
}

TEST_F(PixelConverterTest, WidensHalfFloatsWithoutClampingThem) {
    // The halves of 2.5, -0.5, the smallest denormal, the largest half, infinity, minus infinity, not a number and 1.
    const std::array<std::uint16_t, 8> halves{0x4100U, 0xB800U, 0x0001U, 0x7BFFU, 0x7C00U, 0xFC00U, 0x7E00U, 0x3C00U};
    const std::vector<float> values = readFloats(Device::PixelFormat::Rgba16Float, halves, 2);

    EXPECT_EQ(values[0], 2.5F);
    EXPECT_EQ(values[1], -0.5F);
    EXPECT_EQ(values[2], std::ldexp(1.0F, -24));
    EXPECT_EQ(values[3], 65504.0F);
    EXPECT_EQ(values[4], std::numeric_limits<float>::infinity());
    EXPECT_EQ(values[5], -std::numeric_limits<float>::infinity());
    EXPECT_TRUE(std::isnan(values[6]));
    EXPECT_EQ(values[7], 1.0F);
}

TEST_F(PixelConverterTest, WidensTheSmallFloatsOfPackedLight) {
    // Red holds 4, green not a number and blue 1.5, with their exponents of five bits and fractions of six, six and five bits.
    const std::uint32_t red = (17U << 6U);
    const std::uint32_t green = (31U << 6U) | 1U;
    const std::uint32_t blue = (15U << 5U) | 16U;
    const std::array<std::uint32_t, 1> packed{red | (green << 11U) | (blue << 22U)};
    const std::vector<float> values = readFloats(Device::PixelFormat::Rg11B10Float, packed, 1);

    EXPECT_EQ(values[0], 4.0F);
    EXPECT_TRUE(std::isnan(values[1]));
    EXPECT_EQ(values[2], 1.5F);
    EXPECT_EQ(values[3], 1.0F);
}

TEST_F(PixelConverterTest, KeepsTheBitsOfFullFloats) {
    const float payload = std::bit_cast<float>(0x7FC01234U);
    const std::array<float, 4> stored{payload, -3.0F, 1.0e-30F, 7.5F};
    const std::vector<float> values = readFloats(Device::PixelFormat::Rgba32Float, stored, 1);

    EXPECT_EQ(std::bit_cast<std::uint32_t>(values[0]), 0x7FC01234U);
    EXPECT_EQ(values[1], -3.0F);
    EXPECT_EQ(values[2], 1.0e-30F);
    EXPECT_EQ(values[3], 7.5F);
}

TEST_F(PixelConverterTest, FillsTheChannelsAFormatLacksAsASamplerReadsThem) {
    const std::array<float, 2> stored{0.75F, 9.0F};
    const std::vector<float> values = readFloats(Device::PixelFormat::Rg32Float, stored, 1);

    EXPECT_EQ(values[0], 0.75F);
    EXPECT_EQ(values[1], 9.0F);
    EXPECT_EQ(values[2], 0.0F);
    EXPECT_EQ(values[3], 1.0F);
}

TEST_F(PixelConverterTest, ReadsBytesOfEightBitFormatsAsFloatsInTheOrderOfTheLayout) {
    const std::array<std::uint8_t, 4> stored{0x00U, 0x33U, 0xFFU, 0x66U};
    const std::vector<float> values = readFloats(Device::PixelFormat::Bgra8, stored, 1);

    EXPECT_EQ(values[0], 1.0F);
    EXPECT_EQ(values[1], 0x33 / 255.0F);
    EXPECT_EQ(values[2], 0.0F);
    EXPECT_EQ(values[3], 0x66 / 255.0F);
}

TEST_F(PixelConverterTest, ClampsLightToBytesAndReadsNotANumberAsZero) {
    // The halves of 2.5, -0.5, 0.25 and not a number.
    const std::array<std::uint16_t, 4> halves{0x4100U, 0xB800U, 0x3400U, 0x7E00U};
    const std::vector<std::uint8_t> bytes = readBytes(Device::PixelFormat::Rgba16Float, halves, 1);

    EXPECT_EQ(bytes, (std::vector<std::uint8_t>{255, 0, 64, 0}));
}

} // namespace haylen::gpu
