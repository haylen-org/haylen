#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// The `physics3d` debug drawing: the shapes of the bodies in the colors of their state, the joints with their limits, and the drawer of the physics plugin, which draws the worlds it made only in views of 3D.
class PhysicsDrawing3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Physics3DPlugin& physics() {
        return fixture.engine().getService<Physics3DPlugin>();
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> makeBox(math::Vec3 size) {
        return physics().createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    // The lines that a world draws alone.
    [[nodiscard]] static std::size_t countLines(const PhysicsWorld3D& world) {
        graphics3d::DebugDraw3D draw;
        draw.begin(math::Vec3::right(), math::Vec3::up());
        world.drawDebug(draw.getClient());
        return draw.getLines().size();
    }

    test::EngineFixture fixture;
    std::shared_ptr<nodes::World> nodesWorld = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
};

// A static ground and a dynamic crate draw the edges of their boxes in different colors, a joint adds the lines of its limits, and a destroyed world draws nothing.
TEST_F(PhysicsDrawing3DTest, DrawsTheShapesOfItsBodiesAndItsJoints) {
    const std::shared_ptr<PhysicsWorld3D> world = physics().createWorld(*nodesWorld, physics().getDefaultSettings());
    EXPECT_EQ(countLines(*world), 0U);

    static_cast<void>(world->addBody({.type = Body3D::Type::Static, .shape = makeBox({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}}));
    graphics3d::DebugDraw3D ground;
    ground.begin(math::Vec3::right(), math::Vec3::up());
    world->drawDebug(ground.getClient());
    ASSERT_FALSE(ground.getLines().empty());
    const math::Color groundColor = ground.getLines()[0].color;

    const Body3D crate = world->addBody({.shape = makeBox({1.0F, 1.0F, 1.0F}), .position = {0.0F, 2.0F, 0.0F}});
    graphics3d::DebugDraw3D both;
    both.begin(math::Vec3::right(), math::Vec3::up());
    world->drawDebug(both.getClient());
    ASSERT_GT(both.getLines().size(), ground.getLines().size());
    EXPECT_NE(both.getLines().back().color, groundColor);

    const std::size_t bodies = both.getLines().size();
    static_cast<void>(world->addJoint(Joint3D::Type::Hinge, crate, std::nullopt, {.point = {0.0F, 3.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .normal = {1.0F, 0.0F, 0.0F}, .lower = -0.5F, .upper = 0.5F}));
    EXPECT_GT(countLines(*world), bodies);

    world->destroy();
    EXPECT_EQ(countLines(*world), 0U);
}

// The plugin draws the worlds it made into a view of 3D while the drawing is on, and nothing once their world is destroyed.
TEST_F(PhysicsDrawing3DTest, DrawsTheWorldsOfThePluginWhileTheDrawingIsOn) {
    debug::DebugPlugin& debugging = fixture.engine().getService<debug::DebugPlugin>();
    const std::shared_ptr<PhysicsWorld3D> world = physics().createWorld(*nodesWorld, physics().getDefaultSettings());
    static_cast<void>(world->addBody({.shape = makeBox({1.0F, 1.0F, 1.0F}), .position = {0.0F, 2.0F, 0.0F}}));

    graphics3d::DebugDraw3D draw;
    draw.begin(math::Vec3::right(), math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());

    debugging.setDrawing(Physics3DPlugin::kDrawing, true);
    debugging.draw(draw.getClient());
    EXPECT_EQ(draw.getLines().size(), countLines(*world));

    nodesWorld->destroy();
    draw.begin(math::Vec3::right(), math::Vec3::up());
    debugging.draw(draw.getClient());
    EXPECT_TRUE(draw.getLines().empty());
}

} // namespace haylen::physics3d
