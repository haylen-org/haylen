#include <gtest/gtest.h>

#include <cstddef>

#include "ShadePlugin.h"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// The effect of a plugin of C, which writes the light of the screen of the views whose cameras name it on the device of each graphics API.
class GpuContractViewEffects3DTest : public test::Renderer3DFixture {
  protected:
    GpuContractViewEffects3DTest() {
        appPlugins = {{.id = "c-shade", .entry = &haylen_plugin_c_shade}};
    }

    // The light of the pixel in the middle of the view, once the view settled.
    [[nodiscard]] float readMiddle() {
        const graphics::Device::TargetLight light = readLight(3);
        const auto width = static_cast<std::size_t>(light.width);
        return light.values.at((static_cast<std::size_t>(light.height / 2) * width + width / 2) * 4);
    }
};

// A white square under an even sky sends the light of the sky back whole, and a quarter of it once the camera names the effect of the plugin.
TEST_P(GpuContractViewEffects3DTest, TheEffectOfAPluginTakesTheLightOfTheSkyFromTheSurfaces) {
    static_cast<void>(world->add({.mesh = makeQuad(20.0F), .materials = {Material3D::create({.baseColor = math::Color::white(), .roughness = 1.0F, .specular = 0.0F})}, .transform = math::Mat4::identity()}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    useLight();
    EXPECT_NEAR(readMiddle(), 1.0F, 0.02F);

    camera.effects = {"shade"};
    EXPECT_NEAR(readMiddle(), 0.25F, 0.01F);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuContractViewEffects3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuContractViewEffects3DTest);

} // namespace haylen::graphics3d
