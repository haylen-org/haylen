#include <gtest/gtest.h>

#include <cstdint>

#include "TallyPlugin.h"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The device of the plugin `c-tally`, which is written in C and stands in front of the device of each graphics API while the app draws.
class GpuContractDevice3DTest : public test::Renderer3DFixture {
  protected:
    static constexpr int kFrames = 4;

    // Draws a red square under a lamp that casts the shadow of a glowing green one on it, with the effects of the screen and of the lens.
    [[nodiscard]] graphics::Image draw() {
        static_cast<void>(world->add({.mesh = makeQuad(4.0F), .materials = {Material3D::create({.baseColor = {0.8F, 0.1F, 0.1F, 1.0F}})}}));
        static_cast<void>(world->add({.mesh = makeQuad(1.0F), .materials = {Material3D::create({.baseColor = {0.1F, 0.8F, 0.1F, 1.0F}, .emissiveColor = {0.0F, 1.0F, 0.0F, 1.0F}, .emissiveStrength = 4.0F})}, .transform = placedAt({0.3F, 0.2F, 0.8F})}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = math::Math::kPi, .direction = math::Vec3{0.3F, -0.4F, -1.0F}.getNormalized(), .castsShadows = castsShadows()}));
        camera.effects = {"ambientOcclusion"};
        camera.post.effects = {{"bloom"}};
        return readScene(kFrames);
    }
};

TEST_P(GpuContractDevice3DTest, TheAppDrawsTheSameImageThroughTheDeviceOfAPlugin) {
    const graphics::Image plain = draw();
    EXPECT_GT(plain.getPixel(kSize / 4, kSize / 4).r, 0.3F);

    appPlugins = {{.id = "c-tally", .entry = &haylen_plugin_c_tally_process, .scope = core::PluginDefinition::Scope::Process}};
    restartEngine();
    const graphics::Image wrapped = draw();
    const HaylenObject tally = fixture->engine().findObject(core::Names::intern(TEST_TALLY_SERVICE));
    ASSERT_NE(tally.table, nullptr);
    EXPECT_GT(static_cast<const TestTallyTable*>(tally.table)->getPasses(tally.self), static_cast<std::uint32_t>(kFrames));

    const test::ImageComparison::Result result = test::ImageComparison::compare(wrapped, plain, 0);
    EXPECT_EQ(result.differing, 0) << "The largest difference is " << result.largest << ".";
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuContractDevice3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuContractDevice3DTest);

} // namespace haylen::graphics3d
