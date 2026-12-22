#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <numbers>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Turns the ambient light of a baked environment with its sky on the CPU, so a turn bakes nothing.
class EnvironmentBaker3DTest : public ::testing::Test {
  protected:
    using Harmonics = std::array<std::array<float, 4>, 9>;

    // The light of the harmonics along a direction, in the basis that the lit surfaces read them in.
    [[nodiscard]] static float evaluate(const Harmonics& harmonics, std::size_t channel, math::Vec3 d) {
        const std::array<float, 9> basis{0.282095F, 0.488603F * d.y, 0.488603F * d.z, 0.488603F * d.x, 1.092548F * d.x * d.y, 1.092548F * d.y * d.z, 0.315392F * (3.0F * d.z * d.z - 1.0F), 1.092548F * d.x * d.z, 0.546274F * (d.x * d.x - d.y * d.y)};
        float light = 0.0F;
        for (std::size_t index = 0; index < basis.size(); ++index) {
            light += harmonics[index][channel] * basis[index];
        }
        return light;
    }
};

// A sky turned by a rotation gives a direction the light that the sky without its rotation gives the direction turned back by that rotation, a tilt as well as a turn around the up axis.
TEST_F(EnvironmentBaker3DTest, TurnsTheHarmonicsOfItsAmbientLightWithItsSky) {
    Harmonics harmonics{};
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        harmonics[index] = {0.3F + 0.1F * static_cast<float>(index), -0.2F + 0.07F * static_cast<float>(index), 0.5F - 0.05F * static_cast<float>(index), 0.0F};
    }

    const math::Quat rotation = math::Quat::fromAxisAngle(math::Vec3{0.4F, 1.0F, -0.3F}.getNormalized(), 0.8F);
    const Harmonics turned = EnvironmentBaker3D::turnIrradiance(harmonics, rotation);
    const math::Quat back = rotation.getInverse();
    const std::array<math::Vec3, 5> directions{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, -1.0F}, math::Vec3{0.3F, -0.5F, 0.8F}.getNormalized(), math::Vec3{-0.7F, 0.2F, 0.4F}.getNormalized()};
    for (const math::Vec3 d : directions) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            EXPECT_NEAR(evaluate(turned, channel, d), evaluate(harmonics, channel, back.rotate(d)), 1e-4F);
        }
    }
}

// A sky tilted by a quarter turn around the x axis takes its light along y to z, so the harmonic along y moves to the harmonic along z and the harmonic of xy to the harmonic of xz, while the constant harmonic stays.
TEST_F(EnvironmentBaker3DTest, TiltsTheHarmonicsOfItsAmbientLightWithItsSky) {
    Harmonics harmonics{};
    harmonics[0] = {3.0F, 0.0F, 0.0F, 0.0F};
    harmonics[1] = {2.0F, 0.0F, 0.0F, 0.0F};
    harmonics[4] = {0.5F, 0.0F, 0.0F, 0.0F};

    const Harmonics turned = EnvironmentBaker3D::turnIrradiance(harmonics, math::Quat::fromAxisAngle(math::Vec3::right(), std::numbers::pi_v<float> / 2.0F));
    const std::array<float, 9> expected{3.0F, 0.0F, 2.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 0.0F};
    for (std::size_t index = 0; index < expected.size(); ++index) {
        EXPECT_NEAR(turned[index][0], expected[index], 1e-5F) << index;
    }
}

} // namespace haylen::graphics3d
