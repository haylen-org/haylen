#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/ColorLut.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

class ColorLutTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-3F;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] static std::string refusal(const auto& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    static void expectColor(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, kTolerance);
        EXPECT_NEAR(actual.y, expected.y, kTolerance);
        EXPECT_NEAR(actual.z, expected.z, kTolerance);
    }

    // A table of two steps that inverts every color, as a `.cube` file writes it with red changing fastest.
    // clang-format off
    static constexpr std::string_view kInvertingCube = R"(# Made by hand
TITLE "Invert"
LUT_3D_SIZE 2
DOMAIN_MIN 0 0 0
DOMAIN_MAX 1 1 1
1 1 1
0 1 1
1 0 1
0 0 1
1 1 0
0 1 0
1 0 0
0 0 0
)";
    // clang-format on
};

// A `.cube` file reads into its steps with red fastest, and the table blends between them, so the inverting table inverts every color, also between its steps.
TEST_F(ColorLutTest, ReadsACubeFileAndBlendsBetweenItsSteps) {
    const ColorLut lut = ColorLut::parseCube(bytes(kInvertingCube), "invert.cube");
    EXPECT_EQ(lut.getSize(), 2);
    expectColor(lut.sample({0.0F, 0.0F, 0.0F}), {1.0F, 1.0F, 1.0F});
    expectColor(lut.sample({0.25F, 0.5F, 0.75F}), {0.75F, 0.5F, 0.25F});
    expectColor(lut.sample({2.0F, -1.0F, 0.5F}), {0.0F, 1.0F, 0.5F});
}

// The content of a file tells its format, whatever the file is called, and an image is no table in text.
TEST_F(ColorLutTest, FindsTheFormatOfATableByItsContent) {
    const std::optional<ColorLut> cube = ColorLut::parse(bytes(kInvertingCube), "look.table");
    const std::optional<ColorLut> steps = ColorLut::parse(bytes("# Steps\n0 1023\n0 0 0\n0 0 1023\n0 1023 0\n0 1023 1023\n1023 0 0\n1023 0 1023\n1023 1023 0\n1023 1023 1023\n"), "look.table");
    ASSERT_TRUE(cube.has_value());
    ASSERT_TRUE(steps.has_value());
    expectColor(cube->sample({}), {1.0F, 1.0F, 1.0F});
    expectColor(steps->sample({}), {});
    EXPECT_FALSE(ColorLut::parse(std::vector<std::uint8_t>{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'}, "strip.png").has_value());
}

// A `.3dl` file names the input of each step on its first line, its steps change blue fastest, and the largest value tells that the file holds 10 bits, so 1023 is 1.
TEST_F(ColorLutTest, ReadsA3dlFileWithBlueChangingFastest) {
    const std::string text = "0 1023\n1023 0 0\n1023 0 1023\n1023 1023 0\n1023 1023 1023\n0 0 0\n0 0 1023\n0 1023 0\n0 1023 1023\n";
    const ColorLut lut = ColorLut::parse3dl(bytes(text), "swap.3dl");
    EXPECT_EQ(lut.getSize(), 2);
    expectColor(lut.sample({0.0F, 0.0F, 0.0F}), {1.0F, 0.0F, 0.0F});
    expectColor(lut.sample({0.0F, 0.0F, 1.0F}), {1.0F, 0.0F, 1.0F});
    expectColor(lut.sample({1.0F, 0.0F, 0.0F}), {0.0F, 0.0F, 0.0F});
}

// A strip of tiles takes blue from the tile, red from the column inside it and green from the row, and an image of another shape does not read.
TEST_F(ColorLutTest, ReadsAStripOfTilesInAnImage) {
    Image strip(4, 2, math::Color::black());
    for (int x = 0; x < 4; ++x) {
        for (int y = 0; y < 2; ++y) {
            strip.setPixel(x, y, {static_cast<float>(x % 2), static_cast<float>(y), static_cast<float>(x / 2), 1.0F});
        }
    }

    const ColorLut lut = ColorLut::fromStrip(strip, "neutral.png");
    for (const math::Vec3 color : {math::Vec3{0.0F, 0.0F, 0.0F}, math::Vec3{1.0F, 0.0F, 1.0F}, math::Vec3{0.0F, 1.0F, 1.0F}, math::Vec3{0.5F, 0.5F, 0.5F}}) {
        expectColor(lut.sample(color), color);
    }

    EXPECT_NE(refusal([] { static_cast<void>(ColorLut::fromStrip(Image(5, 2, math::Color::black()), "wrong.png")); }).find("row of square tiles"), std::string::npos);
}

// Files that are cut short, too large, of one dimension, of another domain or with words that are no numbers raise sentences that name the file.
TEST_F(ColorLutTest, RefusesTablesItCannotRead) {
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(bytes("LUT_3D_SIZE 2\n0 0 0\n"), "short.cube")); }).find("\"short.cube\" lacks \"LUT_3D_SIZE\" or holds fewer steps"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(bytes("LUT_3D_SIZE 4096\n"), "huge.cube")); }).find("has 4096 steps on each axis"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(bytes("LUT_1D_SIZE 16\n"), "line.cube")); }).find("table of one dimension"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(bytes("LUT_3D_SIZE 2\nDOMAIN_MAX 4 4 4\n"), "log.cube")); }).find("is not 0 to 1"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(bytes("LUT_3D_SIZE 2\n0 zero 0\n"), "word.cube")); }).find("\"zero\", which is not a number"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parse3dl(bytes("0 1023\n0 0 0\n"), "short.3dl")); }).find("holds 1 lines of steps"), std::string::npos);
    EXPECT_NE(refusal([&] { static_cast<void>(ColorLut::parseCube(std::vector<std::uint8_t>{'L', 0, 'U'}, "binary.cube")); }).find("no text file"), std::string::npos);
}

// The identity table keeps every color, and its texels are half floats with an alpha of 1.
TEST_F(ColorLutTest, KeepsEveryColorThroughTheIdentityTable) {
    const ColorLut lut = ColorLut::identity(17);
    expectColor(lut.sample({0.3F, 0.6F, 0.9F}), {0.3F, 0.6F, 0.9F});
    EXPECT_EQ(lut.toHalfTexels().size(), static_cast<std::size_t>(17 * 17 * 17 * 8));
}

} // namespace haylen::graphics
