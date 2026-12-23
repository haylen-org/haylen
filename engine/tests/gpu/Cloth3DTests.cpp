#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::particles3d {

// The cloths that compute programs move, which look like the ones of the task pool while they start to blow.
class GpuCloth3DTest : public test::Renderer3DFixture {
  protected:
    using Simulation = EmitterConfig3D::Simulation;

    static constexpr int kSide = 192;

    // Both do the same with the same numbers, whose last bits differ from device to device.
    static constexpr int kTolerance = 12;
    static constexpr int kDifferentPixels = 200;
};

TEST_P(GpuCloth3DTest, BlowsAsTheClothOfTheTaskPool) {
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

    std::array<graphics::Image, 2> images;
    for (const Simulation simulation : {Simulation::Cpu, Simulation::Gpu}) {
        const Cloth3D::Options options{
            .pinnedBox = math::Box3D{{-1.0F, -0.01F, -0.76F}, {1.0F, 0.01F, -0.74F}},
            .position = {0.0F, 0.1F, 0.0F},
            .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi),
            .simulation = simulation,
            .wind = {1.0F, 0.0F, -6.0F},
        };
        const std::shared_ptr<Cloth3D> cloth = plugin.makeCloth(graphics3d::Primitives3D::plane({.size = {1.6F, 1.5F}, .widthSegments = 24, .depthSegments = 24}), options);
        ASSERT_EQ(cloth->getSimulation(), simulation);
        cloth->setObstacles(std::array{Cloth3D::Obstacle{.position = {-0.6F, -0.3F, -0.35F}, .tip = math::Vec3{-0.2F, -0.5F, -0.35F}, .radius = 0.15F}});
        cloth->setCollisionField({.field = ball, .position = {0.4F, -0.2F, -0.4F}});

        const std::uint32_t made = cloth->getMesh().getVersion();
        // clang-format off
        ASSERT_TRUE(fixture->frameUntil([&] {
            cloth->update(0.0F);
            return cloth->getMesh().getVersion() != made;
        })) << "The compute programs never compiled.";
        // clang-format on
        const graphics3d::MeshInstance3D shown = world->add({.mesh = cloth->getMesh(), .materials = {graphics3d::Material3D::create({.roughness = 0.6F, .doubleSided = true})}});
        for (int frame = 0; frame < 8; ++frame) {
            cloth->setPose({0.02F * static_cast<float>(frame), 0.1F, 0.0F}, cloth->getRotation());
            cloth->update(Cloth3D::kStep * 3.0F);
            images[static_cast<std::size_t>(simulation)] = readScene(1);
        }

        world->remove(shown);
    }

    const test::ImageComparison::Result result = test::ImageComparison::compare(images[1], images[0], kTolerance);
    EXPECT_LE(result.differing, kDifferentPixels) << result.largest;
    EXPECT_GT(test::ImageComparison::compare(images[0], graphics::Image(kSide, kSide, math::Color::black()), kTolerance).differing, 2000) << "The cloth never showed.";
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuCloth3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuCloth3DTest);

} // namespace haylen::particles3d
