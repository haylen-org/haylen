#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "haylen/2d/lighting/Occluder.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/BodyOccluders2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

TEST(BodyOccluders2DTest, BuildsOneOccluderPerShapeAndJoinsChains) {
    // A body gives one occluder per shape in its own space, and the segments of a chain join into one outline, closed for loops. Open chains leave their end points out of the collision, as Box2D uses them as ghost vertices.
    PhysicsWorld2D world({.gravity = {}});
    Body2D body = world.createBody({.position = {50.0F, 60.0F}, .rotation = 0.5F});
    body.addBox({20.0F, 10.0F});
    body.addCircle(8.0F, {.offset = {30.0F, 0.0F}});
    body.addSegment({0.0F, 0.0F}, {0.0F, 40.0F});
    body.addCapsule({-10.0F, 0.0F}, {-30.0F, 0.0F}, 4.0F);
    const std::vector<math::Vec2> chain{{0.0F, 100.0F}, {50.0F, 100.0F}, {100.0F, 120.0F}, {150.0F, 100.0F}, {200.0F, 90.0F}, {250.0F, 100.0F}};
    Body2D ground = world.createBody({.type = Body2D::Type::Static});
    ground.addChain(chain, false);
    Body2D pit = world.createBody({.type = Body2D::Type::Static});
    pit.addChain(std::vector<math::Vec2>{{0.0F, 0.0F}, {0.0F, 50.0F}, {50.0F, 50.0F}, {50.0F, 0.0F}}, true);

    const std::vector<lighting2d::Occluder> shapes = BodyOccluders2D::build(world, body);
    ASSERT_EQ(shapes.size(), 4U);
    EXPECT_EQ(std::count_if(shapes.begin(), shapes.end(), [](const lighting2d::Occluder& occluder) { return occluder.closed; }), 3);

    for (const lighting2d::Occluder& occluder : shapes) {
        EXPECT_NEAR(occluder.position.x, 50.0F, 1e-3F);
        EXPECT_NEAR(occluder.rotation, 0.5F, 1e-3F);
        EXPECT_NO_THROW(occluder.validate());
    }

    const std::vector<lighting2d::Occluder> outline = BodyOccluders2D::build(world, ground);
    ASSERT_EQ(outline.size(), 1U);
    EXPECT_FALSE(outline[0].closed);
    EXPECT_EQ(outline[0].points.size(), chain.size());
    const std::vector<lighting2d::Occluder> loop = BodyOccluders2D::build(world, pit);
    ASSERT_EQ(loop.size(), 1U);
    EXPECT_TRUE(loop[0].closed);
    EXPECT_EQ(loop[0].points.size(), 4U);
}

} // namespace haylen::physics2d
