#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::gpu {

// Draws the terms of the reflection of the shader library of 3D on the device of each graphics API into a float render target and compares each one with the formula it follows, worked out on the CPU, so every lit surface of every device reflects the same light.
class GpuBrdf3DTest : public test::GpuFixture {
  protected:
    static constexpr int kWidth = 64;

    // The share of a value that a term may differ by, which covers the half floats of a device without render targets of whole floats.
    static constexpr float kWholeTolerance = 1e-4F;
    static constexpr float kHalfTolerance = 2e-3F;

    static constexpr float kPi = std::numbers::pi_v<float>;

    // The parameters of a column, as `engine/tests/gpu/shaders/brdf-terms.glsl` picks them.
    [[nodiscard]] static float cosineOf(int column) {
        return static_cast<float>(column % 8 + 1) / 8.0F;
    }
    [[nodiscard]] static float roughnessOf(int column) {
        return static_cast<float>(column / 8 + 2) / 9.0F;
    }

    [[nodiscard]] static float distributionGgx(float nDotH, float alpha) {
        const float alpha2 = alpha * alpha;
        const float spread = nDotH * nDotH * (alpha2 - 1.0F) + 1.0F;
        return alpha2 / (kPi * spread * spread);
    }

    [[nodiscard]] static float visibilitySmith(float nDotL, float nDotV, float alpha) {
        const float alpha2 = alpha * alpha;
        const float viewTerm = nDotL * std::sqrt(nDotV * nDotV * (1.0F - alpha2) + alpha2);
        const float lightTerm = nDotV * std::sqrt(nDotL * nDotL * (1.0F - alpha2) + alpha2);
        return 0.5F / (viewTerm + lightTerm);
    }

    [[nodiscard]] static float fresnelSchlick(float f0, float cosine) {
        return f0 + (1.0F - f0) * std::pow(1.0F - cosine, 5.0F);
    }

    [[nodiscard]] static float diffuseBurley(float nDotL, float nDotV, float lDotH, float roughness) {
        const float grazing = 0.5F + 2.0F * roughness * lDotH * lDotH;
        const float lightScatter = 1.0F + (grazing - 1.0F) * std::pow(1.0F - nDotL, 5.0F);
        const float viewScatter = 1.0F + (grazing - 1.0F) * std::pow(1.0F - nDotV, 5.0F);
        return lightScatter * viewScatter / kPi;
    }

    [[nodiscard]] static float multipleScattering(float f0, float scale, float bias) {
        return 1.0F + f0 * (1.0F / (scale + bias) - 1.0F);
    }

    // The float format that the device draws into, whole floats where it can, and whether it has one.
    [[nodiscard]] bool pickFormat() {
        if (capabilities().getFormat(Device::PixelFormat::Rgba32Float).render) {
            format = Device::PixelFormat::Rgba32Float;
            tolerance = kWholeTolerance;
            return true;
        }

        format = Device::PixelFormat::Rgba16Float;
        tolerance = kHalfTolerance;
        return capabilities().getFormat(Device::PixelFormat::Rgba16Float).render;
    }

    // Draws a program of the terms over a row of the width and reads back its four floats a pixel.
    [[nodiscard]] std::vector<float> drawTerms(std::string_view name) {
        const Device::Image target = makeTarget(kWidth, 1, format);
        const Device::Program drawn = shader.getResource()->getProgram(device(), getPreparations(), name).program.get();
        const std::array<Device::ColorTarget, 1> formats{{{.format = format}}};
        const Device::Pipeline pipeline = device().makePipeline({.program = drawn, .colors = formats, .label = "haylen-test-brdf"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::transparent()}}};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        device().applyBindings({});
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        const std::unique_ptr<Device::Readback> copy = device().readImage(target, kWidth, 1, Device::ReadbackLayout::RgbaFloat);
        const std::vector<std::uint8_t> bytes = finishCopy(*copy);
        device().destroy(pipeline);
        std::vector<float> values(static_cast<std::size_t>(kWidth) * 4);
        EXPECT_EQ(bytes.size(), values.size() * sizeof(float));
        std::memcpy(values.data(), bytes.data(), std::min(bytes.size(), values.size() * sizeof(float)));
        return values;
    }

    [[nodiscard]] ::testing::AssertionResult isClose(float actual, float expected) const {
        if (std::abs(actual - expected) <= tolerance * std::max(std::abs(expected), 1.0F)) {
            return ::testing::AssertionSuccess();
        }
        return ::testing::AssertionFailure() << actual << " differs from " << expected;
    }

    graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getBrdfTermsShader());
    Device::PixelFormat format = Device::PixelFormat::Rgba32Float;
    float tolerance = kWholeTolerance;
};

// The distribution of GGX, the visibility of Smith, the reflectance of Schlick and the diffuse light of Burley follow their formulas across the cosines and the roughness.
TEST_P(GpuBrdf3DTest, ReflectsByTheFormulasOfTheTerms) {
    if (!pickFormat()) {
        GTEST_SKIP() << "The device draws into no render targets of floats.";
    }

    const std::vector<float> values = drawTerms("terms");
    for (int column = 0; column < kWidth; ++column) {
        const float cosine = cosineOf(column);
        const float roughness = roughnessOf(column);
        const float alpha = roughness * roughness;
        const std::size_t pixel = static_cast<std::size_t>(column) * 4;
        EXPECT_TRUE(isClose(values[pixel], distributionGgx(cosine, alpha))) << column;
        EXPECT_TRUE(isClose(values[pixel + 1], visibilitySmith(cosine, 0.5F * cosine, alpha))) << column;
        EXPECT_TRUE(isClose(values[pixel + 2], fresnelSchlick(0.04F, cosine))) << column;
        EXPECT_TRUE(isClose(values[pixel + 3], diffuseBurley(cosine, 0.5F * cosine, cosine, roughness))) << column;
    }
}

// The diffuse light of Lambert keeps the energy of a white surface, and the multiple scattering gives back what one bounce of a rough surface loses, tinted by the reflectance.
TEST_P(GpuBrdf3DTest, GivesBackTheEnergyOfMultipleScattering) {
    if (!pickFormat()) {
        GTEST_SKIP() << "The device draws into no render targets of floats.";
    }

    const std::vector<float> values = drawTerms("scattering");
    const std::array<float, 3> reflectances{0.04F, 0.5F, 1.0F};
    for (int column = 0; column < kWidth; ++column) {
        const float scale = cosineOf(column);
        const float bias = 0.1F * roughnessOf(column);
        const std::size_t pixel = static_cast<std::size_t>(column) * 4;
        EXPECT_TRUE(isClose(values[pixel], 1.0F / kPi)) << column;
        for (std::size_t channel = 0; channel < reflectances.size(); ++channel) {
            EXPECT_TRUE(isClose(values[pixel + 1 + channel], multipleScattering(reflectances[channel], scale, bias))) << column << " " << channel;
        }
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuBrdf3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuBrdf3DTest);

} // namespace haylen::gpu
