#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/navigation/BackendRegistry3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::gpu {

// Draws the debug drawings of the physics and the navigation of 3D over a view on the device of each graphics API, and compares its pixels with the lines that the drawings give: every pixel on a line shows it, and every pixel away from all of them stays black.
class GpuDebugDrawing3DTest : public test::Renderer3DFixture {
  protected:
    static constexpr int kSide = 256;

    // A line of a drawing in pixels of the view, with half of its thickness.
    struct Stroke {
        math::Vec2 from{};
        math::Vec2 to{};
        float reach = 0.0F;
    };

    [[nodiscard]] debug::DebugPlugin& debugging() {
        return fixture->engine().getService<debug::DebugPlugin>();
    }

    // The lines that the drawings that are on give the view of the camera.
    [[nodiscard]] std::vector<Stroke> findStrokes() {
        graphics3d::DebugDraw3D draw;
        draw.begin(camera.rotation.rotate(math::Vec3::right()), camera.rotation.rotate(math::Vec3::up()));
        debugging().draw(draw.getClient());

        const math::Rect2D view{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
        std::vector<Stroke> strokes;
        for (const graphics3d::DebugDraw3D::Line& line : draw.getLines()) {
            const math::Vec3 from = camera.project(line.from, view);
            const math::Vec3 to = camera.project(line.to, view);
            strokes.push_back({.from = {from.x, from.y}, .to = {to.x, to.y}, .reach = line.style.thickness * 0.5F});
        }
        return strokes;
    }

    // How far the middle of a pixel lies past the edge of the nearest line, negative on the line.
    [[nodiscard]] static float findDistance(const std::vector<Stroke>& strokes, int x, int y) {
        const math::Vec2 point{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
        float nearest = std::numeric_limits<float>::max();
        for (const Stroke& stroke : strokes) {
            const math::Vec2 along = stroke.to - stroke.from;
            const float length2 = math::Vec2::dot(along, along);
            const float share = length2 > 0.0F ? std::clamp(math::Vec2::dot(point - stroke.from, along) / length2, 0.0F, 1.0F) : 0.0F;
            nearest = std::min(nearest, (point - stroke.from - along * share).getLength() - stroke.reach);
        }
        return nearest;
    }

    // Expects the columns of the view from the first one to show the lines of the drawings alone.
    static void expectStrokes(const graphics::Image& image, const std::vector<Stroke>& strokes, int firstColumn = 0) {
        int drawn = 0;
        for (int y = 0; y < kSide; ++y) {
            for (int x = firstColumn; x < kSide; ++x) {
                const float distance = findDistance(strokes, x, y);
                if (distance < -0.5F) {
                    EXPECT_GT(getBrightness(image, x, y), 0.2F) << "A line is missing at " << x << ", " << y << ".";
                    ++drawn;
                } else if (distance > 1.5F) {
                    EXPECT_LT(getBrightness(image, x, y), 0.01F) << "Something draws away from every line at " << x << ", " << y << ".";
                }
            }
        }
        EXPECT_GT(drawn, kSide);
    }

    [[nodiscard]] static float getBrightness(const graphics::Image& image, int x, int y) {
        const math::Color color = image.getPixel(x, y);
        return std::max({color.r, color.g, color.b});
    }
};

// The shapes of the bodies and the limits of a joint of a world without gravity show where they stand, and a wall in front of the left half of the view hides the lines behind it where the device reads the depth of the view.
TEST_P(GpuDebugDrawing3DTest, DrawsTheBodiesAndJointsOfThePhysicsBehindTheSurfacesInFrontOfThem) {
    physics3d::Physics3DPlugin& physics = fixture->engine().getService<physics3d::Physics3DPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
    physics3d::WorldSettings3D settings = physics.getDefaultSettings();
    settings.gravity = {};
    const std::shared_ptr<physics3d::PhysicsWorld3D> bodies = physics.createWorld(*nodesWorld, settings);
    // clang-format off
    const auto makeBox = [&physics](math::Vec3 size) {
        return physics.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = size}});
    };
    // clang-format on
    static_cast<void>(bodies->addBody({.type = physics3d::Body3D::Type::Static, .shape = makeBox({3.0F, 0.2F, 2.0F}), .position = {0.0F, -1.2F, 0.0F}}));
    const physics3d::Body3D crate = bodies->addBody({.shape = makeBox({1.0F, 1.0F, 1.0F}), .position = {0.4F, 0.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 0.5F)});
    static_cast<void>(bodies->addJoint(physics3d::Joint3D::Type::Hinge, crate, std::nullopt, {.point = {0.4F, 0.9F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .normal = {1.0F, 0.0F, 0.0F}, .lower = -0.5F, .upper = 0.5F}));

    useSize(kSide);
    debugging().setDrawing(physics3d::Physics3DPlugin::kDrawing, true);
    const std::vector<Stroke> strokes = findStrokes();
    ASSERT_GT(strokes.size(), 24U);
    expectStrokes(readScene(3), strokes);

    if (!samplesViewDepth()) {
        return;
    }

    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = makeQuad(4.0F), .materials = {black}, .transform = placedAt({-2.0F, 0.0F, 2.0F})}));
    const graphics::Image hidden = readScene(3);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide / 2 - 1; ++x) {
            EXPECT_LT(getBrightness(hidden, x, y), 0.01F) << "A line shows through the wall at " << x << ", " << y << ".";
        }
    }
    expectStrokes(hidden, strokes, kSide / 2 + 1);
}

// The edges of a navigation mesh, an obstacle, a link and an agent of a crowd with its path show where they lie, seen from above.
TEST_P(GpuDebugDrawing3DTest, DrawsTheMeshAndTheAgentsOfTheNavigation) {
    navigation3d::Navigation3DPlugin& navigation = fixture->engine().getService<navigation3d::Navigation3DPlugin>();
    navigation3d::SourceGeometry3D source;
    source.addBox({.center = {0.0F, -0.5F, 0.0F}, .rotation = math::Quat::identity(), .halfExtents = {5.0F, 0.5F, 5.0F}});
    source.addBox({.center = {0.0F, 1.0F, -1.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.25F, 1.0F, 4.0F}});
    navigation3d::NavMeshSettings3D meshSettings;
    meshSettings.agentRadius = 0.4F;
    const auto mesh = std::make_shared<navigation3d::NavMesh3D>(navigation3d::NavMesh3D::build(*navigation.getBackends().getSelected(), source, meshSettings));
    static_cast<void>(mesh->addLink({.start = {-1.5F, 0.0F, 0.0F}, .end = {1.5F, 0.0F, 0.0F}, .bidirectional = false}));

    const auto crowd = std::make_shared<navigation3d::Crowd3D>(*mesh);
    const navigation3d::Crowd3D::AgentId walking = crowd->addAgent({.position = {-3.0F, 0.0F, -3.0F}, .radius = 0.4F});
    ASSERT_TRUE(crowd->setTarget(walking, {3.0F, 0.0F, -3.0F}));
    crowd->step(0.1F);
    navigation.track(mesh);
    navigation.track(crowd);

    useSize(kSide);
    camera.position = {0.0F, 11.0F, 7.0F};
    camera.lookAt({});
    debugging().setDrawing(navigation3d::Navigation3DPlugin::kDrawing, true);
    const std::vector<Stroke> strokes = findStrokes();
    ASSERT_GT(strokes.size(), 24U);
    expectStrokes(readScene(3), strokes);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuDebugDrawing3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
