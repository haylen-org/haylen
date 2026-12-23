#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::particles3d {

// The liquids that compute programs move and cover with a surface, which look like the ones of the task pool while they start to flow.
class GpuFluid3DTest : public test::Renderer3DFixture {
  protected:
    using Simulation = EmitterConfig3D::Simulation;

    static constexpr int kSide = 192;

    // The sums of the GPU take the particles in another order than the CPU, so a place of the surface moves by a small part of a particle and its light with it.
    static constexpr int kTolerance = 12;
    static constexpr int kDifferentPixels = 300;
};

TEST_P(GpuFluid3DTest, FlowsAsTheLiquidOfTheTaskPool) {
    Particles3DPlugin& plugin = fixture->engine().getService<Particles3DPlugin>();
    if (const Particles3DPlugin::Support support = plugin.getSupport(); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    useSize(kSide);
    lighting3d::Light3D light;
    light.direction = {-0.4F, -0.7F, -0.6F};
    static_cast<void>(world->addLight(light));
    const auto ball = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.spacing = 0.03F, .origin = {-0.48F, -0.48F, -0.48F}, .band = 0.3F});
    ball->apply({.shape = {.radius = 0.3F}});

    for (const Fluid3D::Method method : {Fluid3D::Method::Sph, Fluid3D::Method::Mpm}) {
        std::array<graphics::Image, 2> images;
        for (const Simulation simulation : {Simulation::Cpu, Simulation::Gpu}) {
            const std::shared_ptr<Fluid3D> fluid = plugin.makeFluid({.box = {{-1.2F, -1.0F, -0.4F}, {1.2F, 1.0F, 0.4F}}, .radius = 0.05F, .method = method, .simulation = simulation, .maxParticles = 4096});
            ASSERT_EQ(fluid->getSimulation(), simulation);
            fluid->setObstacles(std::array{Fluid3D::Obstacle{.position = {-0.2F, -0.8F, 0.0F}, .radius = 0.2F}});
            fluid->setCollisionField({.field = ball, .position = {0.7F, -1.0F, 0.0F}});
            ASSERT_GT(fluid->fill({{-1.2F, -1.0F, -0.4F}, {-0.4F, 0.6F, 0.4F}}), 400U);

            // A surface that compute programs built draws by the count they wrote, so its mesh has no range.
            // clang-format off
            ASSERT_TRUE(fixture->frameUntil([&] {
                fluid->update(0.0F);
                return simulation == Simulation::Cpu || !fluid->getMesh().getDrawRange();
            })) << "The compute programs never compiled.";
            // clang-format on
            const graphics3d::MeshInstance3D shown = world->add({.mesh = fluid->getMesh(), .materials = {graphics3d::Material3D::create({.roughness = 0.6F})}});
            for (int frame = 0; frame < 8; ++frame) {
                fluid->update(Fluid3D::kStep * 3.0F);
                images[static_cast<std::size_t>(simulation)] = readScene(1);
            }

            world->remove(shown);
        }

        const test::ImageComparison::Result result = test::ImageComparison::compare(images[1], images[0], kTolerance);
        EXPECT_LE(result.differing, kDifferentPixels) << core::EnumNames<Fluid3D::Method>::name(method) << ", " << result.largest;
        EXPECT_GT(test::ImageComparison::compare(images[0], graphics::Image(kSide, kSide, math::Color::black()), kTolerance).differing, 2000) << "The liquid never showed.";
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuFluid3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuFluid3DTest);

} // namespace haylen::particles3d
