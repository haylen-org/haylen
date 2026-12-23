#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/TimeOfDay3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Turns the lights of a render world and the node of the stars by the `timeOfDay3d` component of a tree, as the frames of the engine run.
class TimeOfDayComponent3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// The lights reach the world in their new directions in the same frame, whatever their parents turn, and a light that shows as nothing in the sky keeps its own. The sun of the equator stands in the zenith, where a light runs along the up axis of the world.
TEST_F(TimeOfDayComponent3DTest, TurnsTheSunTheMoonAndTheStarsInTheFrameThatChangesTheHour) {
    nodes3d::Node3D sky = tree->add({});
    nodes3d::Node3D turned = tree->add({.rotation = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.9F)});
    static_cast<void>(tree->add(turned, {}).addComponent(graphics().getLightType(), {{"skyBody", "sun"}}));
    static_cast<void>(tree->add({}).addComponent(graphics().getLightType(), {{"skyBody", "moon"}}));
    static_cast<void>(tree->add({}).addComponent(graphics().getLightType(), {{"skyBody", "none"}}));
    nodes::Component time = sky.addComponent(graphics().getTimeOfDayType(), {{"hour", 9.0}, {"moonAge", 3.0}});
    for (const lighting3d::TimeOfDay3D::Options& moment : {lighting3d::TimeOfDay3D::Options{.hour = 9.0F, .moonAge = 3.0F}, lighting3d::TimeOfDay3D::Options{.hour = 12.0F, .day = 79.5F, .latitude = 0.0F, .moonAge = 3.0F}}) {
        time.set("hour", core::Variant::fromNumber(moment.hour));
        time.set("day", core::Variant::fromNumber(moment.day));
        time.set("latitude", core::Variant::fromNumber(moment.latitude));
        app.frames(1);
        const lighting3d::TimeOfDay3D expected(moment);
        ASSERT_EQ(world->getLights().size(), 3U);
        EXPECT_LT(math::Vec3::distance(world->getLights()[0].direction, expected.getSunDirection()), 1e-3F);
        EXPECT_LT(math::Vec3::distance(world->getLights()[1].direction, expected.getMoonDirection()), 1e-3F);
        EXPECT_EQ(world->getLights()[2].direction, math::Vec3::forward());
        EXPECT_TRUE(math::Quat::approximately(sky.getWorldRotation(), expected.getStarRotation(), 1e-4F));
    }

    EXPECT_EQ(app.engine().getError(), nullptr);
}

// A day of 24 seconds passes an hour in a second, and midnight takes the day and the moon on.
TEST_F(TimeOfDayComponent3DTest, RunsThroughMidnightIntoTheNextDay) {
    nodes::Component time = tree->add({}).addComponent(graphics().getTimeOfDayType(), {{"hour", 23.5}, {"day", 100.0}, {"moonAge", 29.0}, {"dayLength", 24.0}});
    app.frames(60);
    EXPECT_NEAR(time.get("hour").getNumber(), 0.5, 0.03);
    EXPECT_EQ(time.get("day").getNumber(), 101.0);
    EXPECT_NEAR(time.get("moonAge").getNumber(), 0.4694, 1e-3);
    EXPECT_THROW(time.set("dayLength", core::Variant::fromNumber(-1.0)), std::invalid_argument);
}

} // namespace haylen::graphics3d
