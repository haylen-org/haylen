#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/MotionProbe.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::particles3d {

// The cloths that compute programs move, which look like the ones of the task pool while they start to blow.
class GpuCloth3DTest : public test::Renderer3DFixture {
  protected:
    using Simulation = EmitterConfig3D::Simulation;

    static constexpr int kSide = 192;

    // Both do the same with the same numbers, whose last bits differ from device to device.
    static constexpr int kTolerance = 12;
    static constexpr int kDifferentPixels = 200;

    // A surface that stands still reads the difference of its two places on the screen, which the shader computes along two ways that round apart.
    // Each place divides two clip coordinates, which each round four times in the matrix of the world, four in the one of the camera and three between the corners of a triangle, and a graphics API lets the division miss by five more roundings.
    // Each rounding is at most half an epsilon of a place that lies within half the side of the view, in pixels.
    static constexpr int kPlaceRoundings = 2 * (4 + 4 + 3) + 5;
    static constexpr float kStill = static_cast<float>(2 * kPlaceRoundings) * (std::numeric_limits<float>::epsilon() * 0.5F) * (static_cast<float>(kSide) * 0.5F);

    // How far the first pixels of the cloth from the top, which its pins hold, moved to the right in the motion image, in pixels, and the farthest that any of them moved along either axis.
    struct Motion {
        float atPins = 0.0F;
        float farthest = 0.0F;
        int covered = 0;
    };

    [[nodiscard]] static Motion measure(const std::vector<float>& pixels) {
        Motion motion;
        for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            if (pixels[pixel + 2] <= 0.0F) {
                continue;
            }

            if (motion.covered < kSide) {
                motion.atPins += pixels[pixel];
            }

            ++motion.covered;
            motion.farthest = std::max({motion.farthest, std::abs(pixels[pixel]), std::abs(pixels[pixel + 1])});
        }

        motion.atPins /= static_cast<float>(std::clamp(motion.covered, 1, kSide));
        return motion;
    }
};

TEST_P(GpuCloth3DTest, BlowsAsTheClothOfTheTaskPool) {
    Particles3DPlugin& plugin = fixture->engine().getService<Particles3DPlugin>();
    if (const Particles3DPlugin::Support support = plugin.getSupport(); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    useSize(kSide);

    // The wind lifts the cloth until part of it turns away from the light, so it shows by what it covers in front of a color that no light of the scene gives it.
    const math::Color backdrop{0.0F, 0.0F, 1.0F, 1.0F};
    camera.clearColor = backdrop;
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
    EXPECT_GT(test::ImageComparison::compare(images[0], graphics::Image(kSide, kSide, backdrop), kTolerance).differing, 2000) << "The cloth never showed.";
}

// A flag that lets go of its pole in a light wind falls into a heap whose layers stay apart, so it covers far more of the floor than one that passes through itself, wherever it moves.
TEST_P(GpuCloth3DTest, FallsIntoAHeapWhoseLayersStayApart) {
    constexpr float kSpan = 3.0F;
    constexpr float kPixelArea = (kSpan / static_cast<float>(kSide)) * (kSpan / static_cast<float>(kSide));
    useSize(kSide);
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = kSpan;
    camera.position = {-1.5F, 2.6F, 0.2F};
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kHalfPi);
    const graphics::Image empty = readScene(1);
    const graphics3d::MeshData3D sheet = graphics3d::Primitives3D::plane({.size = {1.35F, 0.9F}, .widthSegments = 30, .depthSegments = 20});
    for (const Simulation simulation : {Simulation::Cpu, Simulation::Gpu}) {
        std::array<float, 2> covered{};
        for (const bool apart : {false, true}) {
            const Cloth3D::Options options{
                .pinnedBox = math::Box3D{{-0.68F, -0.01F, -0.46F}, {-0.67F, 0.01F, 0.46F}},
                .position = {-1.39F, 1.78F, 0.0F},
                .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi),
                .simulation = simulation,
                .selfCollision = apart,
                .wind = math::Vec3{1.0F, 0.0F, 0.2F}.getNormalized(),
                .box = math::Box3D{{-3.0F, 0.0F, -2.0F}, {3.0F, 3.0F, 2.0F}},
            };
            const std::shared_ptr<Cloth3D> cloth = fixture->engine().getService<Particles3DPlugin>().makeCloth(sheet, options);
            const std::uint32_t made = cloth->getMesh().getVersion();
            // clang-format off
            ASSERT_TRUE(fixture->frameUntil([&] {
                cloth->update(0.0F);
                return cloth->getMesh().getVersion() != made;
            })) << "The cloth never started.";
            // clang-format on
            for (int update = 0; update < 120; ++update) {
                if (update == 60) {
                    cloth->release();
                }

                cloth->update(Cloth3D::kStep * 3.0F);
                fixture->frames(1);
            }

            const graphics3d::MeshInstance3D shown = world->add({.mesh = cloth->getMesh(), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .doubleSided = true})}});
            covered[apart ? 1 : 0] = static_cast<float>(test::ImageComparison::compare(readScene(1), empty, kTolerance).differing) * kPixelArea;
            world->remove(shown);
        }

        SCOPED_TRACE(simulation == Simulation::Cpu ? "The task pool moves the cloth." : "The compute programs move the cloth where the device runs them.");
        EXPECT_GT(covered[0], 0.03F) << "The cloth never showed.";
        EXPECT_LT(covered[0], 0.2F);
        // The folds of a heap grow from the last bits of each step, so every driver lays another heap, from 0.34 to 0.57 square meters where it was measured, and the same cloth without its layers apart, on the same device, tells how far they keep it open.
        EXPECT_GT(covered[1], 2.0F * covered[0]);
    }
}

// The effects that follow the motion of the surfaces see a cloth move by the way of its pins, stand still in the first frame without an update, and jump to another place without a trail when it restarts there.
TEST_P(GpuCloth3DTest, TellsTheViewsHowFarItsVerticesMoved) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(graphics3d::ViewEffect3D::kMotionFormat).render) {
        GTEST_SKIP() << "The device draws no half floats, which the motion image of the G-buffer holds.";
    }

    useSize(kSide);
    const auto probe = std::make_shared<test::MotionProbe>();
    graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    const core::Connection probing = renderer.addPostEffect("motionProbe", probe);
    camera.post.effects = {{"motionProbe"}};
    // clang-format off
    fixture->engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &renderer](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        renderer.render(world, camera);
        engine.getFrameComposer().endCapture();
    }));
    // clang-format on

    // The first rows of pixels lie between the three rows of vertices that the box of the pins holds, so they move by the way of the pins alone.
    for (const Simulation simulation : {Simulation::Cpu, Simulation::Gpu}) {
        SCOPED_TRACE(simulation == Simulation::Cpu ? "The task pool moves the cloth." : "The compute programs move the cloth where the device runs them.");
        const Cloth3D::Options options{
            .pinnedBox = math::Box3D{{-1.0F, -0.01F, -0.76F}, {1.0F, 0.01F, -0.62F}},
            .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi),
            .simulation = simulation,
        };
        const std::shared_ptr<Cloth3D> cloth = fixture->engine().getService<Particles3DPlugin>().makeCloth(graphics3d::Primitives3D::plane({.size = {1.6F, 1.5F}, .widthSegments = 24, .depthSegments = 24}), options);
        const graphics3d::MeshInstance3D shown = world->add({.mesh = cloth->getMesh(), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .doubleSided = true})}});

        // A view skips its effects, and the probe with them, while the pipelines of its surfaces compile.
        fixture->frames(1);
        ASSERT_TRUE(fixture->frameUntil([this] { return fixture->engine().isFrameComplete(); })) << "The cloth never drew.";

        // Each update takes the pins a centimeter to the right or back, while the programs that move the cloth still compile without a motion.
        constexpr float kWay = 0.01F;
        float side = 0.0F;
        Motion moving;
        std::unique_ptr<gpu::Device::Readback> colors;
        // clang-format off
        const bool followed = fixture->frameUntil([&] {
            side = side > 0.0F ? 0.0F : kWay;
            cloth->setPose({side, 0.0F, 0.0F}, cloth->getRotation());
            cloth->update(Cloth3D::kStep);
            fixture->frames(1);
            colors = fixture->engine().getGraphics().getGpu().readImage(target.getColorAttachment(0), kSide, kSide, gpu::Device::ReadbackLayout::Rgba8);
            moving = measure(probe->read(*fixture));
            return moving.farthest > kStill && side > 0.0F;
        });
        // clang-format on
        ASSERT_TRUE(followed) << "No view saw the cloth move.";
        const float pixels = kWay * static_cast<float>(kSide) / (2.0F * 4.0F * std::tan(camera.fieldOfView * 0.5F));
        EXPECT_NEAR(moving.atPins, pixels, pixels * 0.05F);

        // The white cloth on black shows its light wherever its motion drew, besides the few pixels of its edge that two programs may round apart.
        std::optional<std::vector<std::uint8_t>> light;
        // clang-format off
        ASSERT_TRUE(fixture->frameUntil([&] {
            light = colors->poll();
            return light.has_value();
        })) << "The read of the light of the cloth never finished.";
        // clang-format on
        int lit = 0;
        for (std::size_t pixel = 0; pixel < light->size(); pixel += 4) {
            lit += (*light)[pixel] > 0 ? 1 : 0;
        }

        EXPECT_NEAR(lit, moving.covered, 4) << "The cloth that moved shows holes in its light.";

        // The frame of the update moves, and the one after it stands still.
        cloth->setPose({}, cloth->getRotation());
        cloth->update(Cloth3D::kStep);
        fixture->frames(2);
        EXPECT_LT(measure(probe->read(*fixture)).farthest, kStill) << "A cloth without an update still moved.";

        cloth->setPose({0.4F, 0.0F, 0.0F}, cloth->getRotation());
        cloth->restart();
        cloth->update(Cloth3D::kStep);
        fixture->frames(1);
        const Motion restarted = measure(probe->read(*fixture));
        EXPECT_GT(restarted.covered, kSide * kSide / 16) << "The cloth never showed again.";
        EXPECT_LT(restarted.farthest, kStill) << "The jump of the restart passed for motion.";
        world->remove(shown);
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuCloth3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuCloth3DTest);

} // namespace haylen::particles3d
