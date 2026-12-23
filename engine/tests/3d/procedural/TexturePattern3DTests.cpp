#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/procedural/TexturePattern3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

class TexturePattern3DTest : public ::testing::Test {
  protected:
    static constexpr int kSide = 64;

    // How much the pattern changes from one column to another one, and from one row to another one, as a mean.
    [[nodiscard]] static float compareColumns(const TexturePattern3D& pattern, int first, int second) {
        float sum = 0.0F;
        for (int row = 0; row < kSide; ++row) {
            sum += std::abs(read(pattern, first, row) - read(pattern, second, row));
        }
        return sum / static_cast<float>(kSide);
    }
    [[nodiscard]] static float compareRows(const TexturePattern3D& pattern, int first, int second) {
        float sum = 0.0F;
        for (int column = 0; column < kSide; ++column) {
            sum += std::abs(read(pattern, column, first) - read(pattern, column, second));
        }
        return sum / static_cast<float>(kSide);
    }
    [[nodiscard]] static float read(const TexturePattern3D& pattern, int column, int row) {
        return pattern.getValues()[static_cast<std::size_t>(row) * static_cast<std::size_t>(kSide) + static_cast<std::size_t>(column)];
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    math::Random random{6};
};

// The step over the edge of a texture that repeats is no larger than the steps inside it, for every kind of noise, also once it is warped.
TEST_F(TexturePattern3DTest, RepeatsWithoutASeam) {
    for (const auto& [name, kind] : core::EnumNames<TexturePattern3D::Kind>::kNames) {
        SCOPED_TRACE(name);
        const TexturePattern3D pattern = TexturePattern3D::paint({.width = kSide, .height = kSide, .layers = {{.kind = kind, .frequency = {5, 3, 1}, .octaves = 3, .warp = 0.3F}}}, random, jobs);
        float columns = 0.0F;
        float rows = 0.0F;
        for (int step = 1; step < kSide; ++step) {
            columns = std::max(columns, compareColumns(pattern, step - 1, step));
            rows = std::max(rows, compareRows(pattern, step - 1, step));
        }
        EXPECT_LE(compareColumns(pattern, kSide - 1, 0), columns * 1.2F);
        EXPECT_LE(compareRows(pattern, kSide - 1, 0), rows * 1.2F);
    }
}

// A ground that rises to the right by its own width leans its normals half a right angle to the left, and one that rises to the top leans them down.
TEST_F(TexturePattern3DTest, TurnsHeightsIntoTheNormalsOfTheirSlopes) {
    std::vector<float> right;
    std::vector<float> up;
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 8; ++column) {
            right.push_back(static_cast<float>(column) / 8.0F);
            up.push_back(static_cast<float>(7 - row) / 8.0F);
        }
    }

    // The sine and the cosine of half a right angle, 0.7071, as the bytes of a normal.
    const math::Color leftward = TexturePattern3D(8, 8, 1, right, false).toNormalMap(1.0F).getPixel(3, 3);
    EXPECT_EQ(leftward, math::Color::fromRgba8(37, 128, 218));
    const math::Color downward = TexturePattern3D(8, 8, 1, up, false).toNormalMap(1.0F).getPixel(3, 3);
    EXPECT_EQ(downward, math::Color::fromRgba8(128, 37, 218));
}

} // namespace haylen::procedural3d
