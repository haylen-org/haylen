#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/BodyOccluders2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

TEST(BodyOccluders2DTest, BuildsOneOccluderPerPartAndJoinsChains) {
    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    // A body gives one occluder per part of its shape in its own space, and the segments of a chain join into one outline, closed for loops.
    PhysicsWorld2D world({.gravity = {}}, backend);
    const CollisionShape2D::Compound parts{{
        {.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 10.0F}})},
        {.shape = CollisionShape2D::make(CollisionShape2D::Circle{8.0F}), .position = {30.0F, 0.0F}},
        {.shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, 0.0F}, {0.0F, 40.0F}})},
        {.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{-10.0F, 0.0F}, {-30.0F, 0.0F}, 4.0F})},
    }};
    const Body2D body = world.addBody({.shape = CollisionShape2D::make(parts), .position = {50.0F, 60.0F}, .rotation = 0.5F});
    const std::vector<math::Vec2> chain{{0.0F, 100.0F}, {50.0F, 100.0F}, {100.0F, 120.0F}, {150.0F, 100.0F}, {200.0F, 90.0F}, {250.0F, 100.0F}};
    const Body2D ground = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{chain, false})});
    const CollisionShape2D::Chain square{{{0.0F, 0.0F}, {0.0F, 50.0F}, {50.0F, 50.0F}, {50.0F, 0.0F}}, true};
    const Body2D pit = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(square)});

    const std::vector<lighting2d::Occluder2D> shapes = BodyOccluders2D::build(world, body);
    ASSERT_EQ(shapes.size(), 4U);
    EXPECT_EQ(std::count_if(shapes.begin(), shapes.end(), [](const lighting2d::Occluder2D& occluder) { return occluder.closed; }), 3);

    for (const lighting2d::Occluder2D& occluder : shapes) {
        EXPECT_NEAR(occluder.position.x, 50.0F, 1e-3F);
        EXPECT_NEAR(occluder.rotation, 0.5F, 1e-3F);
        EXPECT_NO_THROW(occluder.validate());
    }

    const std::vector<lighting2d::Occluder2D> outline = BodyOccluders2D::build(world, ground);
    ASSERT_EQ(outline.size(), 1U);
    EXPECT_FALSE(outline[0].closed);
    EXPECT_EQ(outline[0].points.size(), chain.size());
    const std::vector<lighting2d::Occluder2D> loop = BodyOccluders2D::build(world, pit);
    ASSERT_EQ(loop.size(), 1U);
    EXPECT_TRUE(loop[0].closed);
    EXPECT_EQ(loop[0].points.size(), 4U);
}

} // namespace haylen::physics2d
