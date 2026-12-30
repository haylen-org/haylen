#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Explosion2D.hpp"
#include "haylen/2d/physics/Fracture2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Terrain2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"

namespace haylen::physics2d {

class Destruction2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    Body2D crate(math::Vec2 position, float size = 20.0F) {
        return world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{size, size}}), .position = position});
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
};

TEST_F(Destruction2DTest, TerrainBuildsChainsFromFilledShapes) {
    // A 512 by 256 area of 4 unit cells in chunks of 32 cells, filled below y = 102, between two rows of samples.
    Terrain2D terrain(world, {.columns = 129, .rows = 65, .cellSize = 4.0F});
    EXPECT_EQ(terrain.getChunkCount(), 8U);
    const std::vector<math::Vec2> floor{{0.0F, 102.0F}, {512.0F, 102.0F}, {512.0F, 256.0F}, {0.0F, 256.0F}};
    terrain.fill(floor);
    EXPECT_EQ(terrain.getDirtyChunkCount(), 8U);
    EXPECT_EQ(terrain.update(), 8U);
    EXPECT_EQ(terrain.update(), 0U);
    EXPECT_EQ(terrain.getBodies().size(), 8U);

    EXPECT_TRUE(terrain.isSolid({100.0F, 200.0F}));
    EXPECT_FALSE(terrain.isSolid({100.0F, 90.0F}));
    EXPECT_FALSE(terrain.isSolid({-10.0F, 200.0F}));
    EXPECT_EQ(terrain.getSample(10, 60), 255);
    EXPECT_EQ(terrain.getSample(10, 10), 0);

    // Outlines are simplified to few points and sit on the filled edge.
    float area = 0.0F;
    for (const std::vector<math::Vec2>& outline : terrain.getOutlines()) {
        EXPECT_GE(outline.size(), 4U);
        EXPECT_GT(math::Geometry2D::signedArea(outline), 0.0F);
        area += math::Geometry2D::signedArea(outline);

        for (const math::Vec2 point : outline) {
            EXPECT_GE(point.y, 101.9F);
        }
    }

    // The two upper corners sit on the edge of the grid, where samples are half covered, and lose a small triangle each, toward which the points between the hard samples beside them relax by less than half a cell.
    EXPECT_NEAR(area, 512.0F * 154.0F, 96.0F);

    // A ball dropped onto the ground comes to rest on its surface.
    const Body2D ball = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{8.0F}), .position = {100.0F, 50.0F}});
    simulate(2.0F);
    EXPECT_NEAR(ball.getPosition().y, 94.0F, 1.5F);
}

// A crate without friction slides over the ground of several chunks at its speed, since the edges between the chunks lie inside the ground.
TEST_F(Destruction2DTest, CratesSlideOverTheSeamsOfTheChunks) {
    Terrain2D terrain(world, {.columns = 257, .rows = 65, .cellSize = 4.0F});
    terrain.fill(std::vector<math::Vec2>{{0.0F, 102.0F}, {1024.0F, 102.0F}, {1024.0F, 256.0F}, {0.0F, 256.0F}});
    terrain.update();
    const Body2D box = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .material = {.friction = 0.0F}, .position = {60.0F, 91.5F}, .linearVelocity = {300.0F, 0.0F}});
    float highest = box.getPosition().y;
    for (int step = 0; step < 150; ++step) {
        world.step(1.0F / 60.0F);
        highest = std::min(highest, box.getPosition().y);
    }

    EXPECT_NEAR(box.getLinearVelocity().x, 300.0F, 3.0F);
    EXPECT_GT(highest, 90.5F);
    EXPECT_GT(box.getPosition().x, 780.0F);
}

TEST_F(Destruction2DTest, CarvingRebuildsOnlyTheChunksItTouches) {
    Terrain2D terrain(world, {.columns = 129, .rows = 65, .cellSize = 4.0F, .chunkSize = 32});
    std::vector<std::uint8_t> solid(129U * 65U, 0);
    std::fill(solid.begin() + 129 * 20, solid.end(), std::uint8_t{255});
    terrain.setSamples(solid);
    EXPECT_EQ(terrain.update(), 8U);
    const Body2D untouched = terrain.getBodies().back();

    // A crater inside the first chunk column.
    terrain.carve(math::Circle2D{{40.0F, 80.0F}, 20.0F});
    EXPECT_EQ(terrain.getDirtyChunkCount(), 1U);
    EXPECT_EQ(terrain.update(), 1U);
    EXPECT_FALSE(terrain.isSolid({40.0F, 90.0F}));
    EXPECT_TRUE(terrain.isSolid({40.0F, 110.0F}));
    EXPECT_TRUE(untouched.isValid());

    // A crater across a chunk edge changes both chunks, and their outlines still meet at the edge. The surface lies halfway between rows 19 and 20, at y = 78, so each crater also cuts a band 2 units deep above its center.
    terrain.carve(math::Circle2D{{128.0F, 80.0F}, 24.0F});
    EXPECT_EQ(terrain.update(), 2U);
    float area = 0.0F;
    for (const std::vector<math::Vec2>& outline : terrain.getOutlines()) {
        area += math::Geometry2D::signedArea(outline);
    }

    const float craters = 3.14159265F * (20.0F * 20.0F + 24.0F * 24.0F) * 0.5F + 4.0F * (20.0F + 24.0F);
    EXPECT_NEAR(area, 512.0F * (256.0F - 78.0F) - craters, craters * 0.1F);

    // A ball dropped into the crater falls below the untouched ground level.
    const Body2D ball = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{6.0F}), .position = {128.0F, 20.0F}});
    simulate(2.0F);
    EXPECT_GT(ball.getPosition().y, 85.0F);

    // Filling the crater back closes it.
    terrain.fill(math::Circle2D{{128.0F, 80.0F}, 30.0F});
    EXPECT_EQ(terrain.update(), 2U);
    EXPECT_TRUE(terrain.isSolid({128.0F, 90.0F}));
    EXPECT_THROW(terrain.setSamples(std::vector<std::uint8_t>(3)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(terrain.getSample(200, 0)), std::out_of_range);
    EXPECT_THROW(Terrain2D(world, {.columns = 1}), std::invalid_argument);
    EXPECT_THROW(Terrain2D(world, {.material = {.friction = -1.0F}}), std::invalid_argument);
}

// Hard samples put every point of an outline in the middle of the edge of a cell, so a gentle slope of them would trace as stairs half a cell high, and the outline relaxes into the slope instead, in its drawing and its collision alike.
TEST_F(Destruction2DTest, TerrainSmoothsTheStairsOfHardSamples) {
    constexpr int kColumns = 129;
    constexpr int kRows = 65;
    constexpr float kCell = 4.0F;
    Terrain2D terrain(world, {.columns = kColumns, .rows = kRows, .cellSize = kCell, .simplifyTolerance = 0.0F});
    std::vector<std::uint8_t> samples(static_cast<std::size_t>(kColumns * kRows));
    for (int row = 0; row < kRows; ++row) {
        for (int column = 0; column < kColumns; ++column) {
            samples[static_cast<std::size_t>(row * kColumns + column)] = static_cast<float>(row) > 20.0F + static_cast<float>(column) / 6.0F ? 255 : 0;
        }
    }

    terrain.setSamples(samples);
    terrain.update();

    // The slope runs along y = 80 + x / 6, and points near the edges of chunks keep where they were traced so neighboring chunks meet.
    float worst = 0.0F;
    for (const std::vector<math::Vec2>& outline : terrain.getOutlines()) {
        for (const math::Vec2 point : outline) {
            const float across = std::fmod(point.x, 32.0F * kCell);
            const float down = std::fmod(point.y, 32.0F * kCell);
            if (point.y < 200.0F && across > 3.0F * kCell && across < 29.0F * kCell && down > 3.0F * kCell && down < 29.0F * kCell) {
                worst = std::max(worst, std::fabs(point.y - (80.0F + point.x / 6.0F)));
            }
        }
    }

    EXPECT_GT(worst, 0.0F);
    EXPECT_LT(worst, kCell * 0.25F);
}

TEST_F(Destruction2DTest, TerrainExplosionsCarveAndPush) {
    Terrain2D terrain(world, {.columns = 65, .rows = 33, .cellSize = 8.0F});
    terrain.fill(std::vector<math::Vec2>{{0.0F, 128.0F}, {512.0F, 128.0F}, {512.0F, 256.0F}, {0.0F, 256.0F}});
    terrain.update();
    Body2D near = crate({200.0F, 110.0F});
    simulate(0.5F);

    const std::vector<Explosion2D::Hit> hits = terrain.explode({{180.0F, 140.0F}, 30.0F}, {.center = {180.0F, 140.0F}, .radius = 80.0F, .impulse = 800.0F});
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_EQ(hits.front().body, near);
    EXPECT_FALSE(terrain.isSolid({180.0F, 150.0F}));
    EXPECT_GT(near.getLinearVelocity().x, 0.0F);
    EXPECT_LT(near.getLinearVelocity().y, 0.0F);

    // A blast that is refused leaves the ground whole.
    EXPECT_THROW(terrain.explode({{400.0F, 200.0F}, 30.0F}, {.center = {400.0F, 200.0F}, .radius = 0.0F}), std::invalid_argument);
    EXPECT_THROW(terrain.explode({{400.0F, 200.0F}, 30.0F}, {.center = {std::nanf(""), 200.0F}, .radius = 60.0F}), std::invalid_argument);
    EXPECT_TRUE(terrain.isSolid({400.0F, 200.0F}));
}

TEST_F(Destruction2DTest, CarvedGroundKeepsItsBodiesWithWhatTheAppSetOnThem) {
    Terrain2D terrain(world, {.columns = 33, .rows = 33, .cellSize = 8.0F});
    terrain.fill(std::vector<math::Vec2>{{0.0F, 128.0F}, {256.0F, 128.0F}, {256.0F, 256.0F}, {0.0F, 256.0F}});
    terrain.update();
    Body2D ground = terrain.getBodies().front();
    PhysicsMaterial2D ice = ground.getMaterial();
    ice.friction = 0.05F;
    ground.setMaterial(ice);
    const Body2D box = crate({128.0F, 117.0F});
    simulate(3.0F);
    ASSERT_FALSE(box.isAwake());

    // The box that sleeps on the ground falls into the hole under it.
    terrain.carve({{128.0F, 140.0F}, 40.0F});
    terrain.update();
    EXPECT_EQ(terrain.getBodies().front(), ground);
    EXPECT_FLOAT_EQ(ground.getMaterial().friction, 0.05F);
    simulate(1.0F);
    EXPECT_GT(box.getPosition().y, 140.0F);

    // A chunk without ground has no body.
    terrain.carve({{128.0F, 128.0F}, 400.0F});
    terrain.update();
    EXPECT_TRUE(terrain.getBodies().empty());
    EXPECT_FALSE(ground.isValid());
}

TEST_F(Destruction2DTest, ExplosionsFadeWithDistanceAndHideBehindWalls) {
    world.setGravity({});
    Body2D close = crate({40.0F, 0.0F});
    Body2D far = crate({100.0F, -60.0F});
    Body2D behind = crate({0.0F, 80.0F});
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 10.0F}}), .position = {0.0F, 40.0F}}));

    const std::vector<Explosion2D::Hit> hits = Explosion2D::apply(world, {.center = {0.0F, 0.0F}, .radius = 200.0F, .impulse = 100.0F, .occlusion = true});
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_GT(close.getLinearVelocity().x, far.getLinearVelocity().x);
    EXPECT_GT(far.getLinearVelocity().x, 0.0F);
    EXPECT_TRUE(behind.getLinearVelocity().isZero());

    for (const Explosion2D::Hit& hit : hits) {
        EXPECT_LE(hit.impulse.getLength(), 100.0F);
    }

    // Without occlusion the crate behind the wall moves too, and without falloff every crate takes the full impulse.
    const std::vector<Explosion2D::Hit> open = Explosion2D::apply(world, {.center = {0.0F, 0.0F}, .radius = 200.0F, .impulse = 100.0F, .falloff = Explosion2D::Falloff::None});
    EXPECT_EQ(open.size(), 3U);

    for (const Explosion2D::Hit& hit : open) {
        EXPECT_NEAR(hit.impulse.getLength(), 100.0F, 1e-3F);
    }

    EXPECT_GT(behind.getLinearVelocity().y, 0.0F);

    EXPECT_THROW(static_cast<void>(Explosion2D::apply(world, {.radius = 0.0F})), std::invalid_argument);
}

TEST_F(Destruction2DTest, ExplosionsSeeThroughSensorsAndBodiesTheirFilterSkips) {
    world.setGravity({});
    const Body2D belowSensor = crate({0.0F, 80.0F});
    const Body2D aboveGlass = crate({0.0F, -80.0F});
    const std::shared_ptr<const CollisionShape2D> pane = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 10.0F}});
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = pane, .sensor = true, .position = {0.0F, 40.0F}}));
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = pane, .filter = {.category = 2}, .position = {0.0F, -40.0F}}));

    const std::vector<Explosion2D::Hit> hits = Explosion2D::apply(world, {.center = {0.0F, 0.0F}, .radius = 200.0F, .impulse = 100.0F, .occlusion = true, .mask = 1});
    EXPECT_EQ(hits.size(), 2U);
    EXPECT_GT(belowSensor.getLinearVelocity().y, 0.0F);
    EXPECT_LT(aboveGlass.getLinearVelocity().y, 0.0F);
}

TEST_F(Destruction2DTest, FracturesSplitShapesIntoCoveringPieces) {
    const std::vector<std::vector<math::Vec2>> square{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}};
    const auto pieces = Fracture2D::splitPolygon(square, {.pieces = 12, .impact = math::Vec2{20.0F, 30.0F}, .seed = 3, .minPieceArea = 0.0F});
    ASSERT_GE(pieces.size(), 10U);
    float area = 0.0F;
    for (const auto& piece : pieces) {
        area += math::Polygon2D::getArea(piece);
    }

    EXPECT_NEAR(area, 10000.0F, 1.0F);
    EXPECT_THROW(static_cast<void>(Fracture2D::splitPolygon(square, {.pieces = 0})), std::invalid_argument);
}

TEST_F(Destruction2DTest, ShatteringReplacesABodyWithMovingPieces) {
    world.setGravity({});
    Body2D box = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 40.0F}}), .material = {.density = 2.0F, .friction = 0.2F}, .position = {50.0F, 50.0F}, .rotation = 0.3F, .linearVelocity = {30.0F, 0.0F}});
    const float mass = box.getMass();
    const float rotation = box.getRotation();

    const std::vector<Body2D> fragments = Fracture2D::fracture(box, {.pieces = 6, .impact = math::Vec2{60.0F, 50.0F}, .seed = 9});
    EXPECT_FALSE(box.isValid());
    ASSERT_GE(fragments.size(), 4U);
    float total = 0.0F;
    for (const Body2D& fragment : fragments) {
        total += fragment.getMass();
        EXPECT_NEAR(fragment.getLinearVelocity().x, 30.0F, 1e-3F);
        EXPECT_NEAR(fragment.getRotation(), rotation, 5e-3F);
    }

    EXPECT_NEAR(total, mass, mass * 0.01F);

    Body2D round = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F})});
    EXPECT_TRUE(Fracture2D::fracture(round, {}).empty());
    EXPECT_TRUE(round.isValid());
    EXPECT_THROW(static_cast<void>(Fracture2D::fracture(box, {})), std::logic_error);

    // Pieces of a sliver are thinner than the simulation of the world holds, so the fracture gives none and leaves the sliver whole.
    Body2D sliver = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 0.5F}}), .position = {0.0F, 300.0F}});
    const std::size_t bodies = world.getBodyCount();
    EXPECT_TRUE(Fracture2D::fracture(sliver, {.pieces = 4}).empty());
    EXPECT_TRUE(sliver.isValid());
    EXPECT_EQ(world.getBodyCount(), bodies);
}

TEST_F(Destruction2DTest, PiecesStayOutOfTheSimulationOrPassableAsTheirBodyWas) {
    // The pieces of a body that is off stay off, those of a sensor stay sensors, and what a sensor part covers breaks into nothing.
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 40.0F}});
    Body2D off = world.addBody({.shape = box});
    off.setEnabled(false);
    Body2D ghost = world.addBody({.type = Body2D::Type::Kinematic, .shape = box, .sensor = true, .events = {.sensor = true}, .locks = {.rotation = true}, .sleepEnabled = false});
    Body2D watcher = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Compound{.children = {{.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}})}, {.shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 200.0F}}), .sensor = true}}})});
    const std::vector<Body2D> resting = Fracture2D::fracture(off, {.pieces = 4});
    ASSERT_FALSE(resting.empty());
    EXPECT_TRUE(std::ranges::none_of(resting, &Body2D::isEnabled));

    const std::vector<Body2D> passable = Fracture2D::fracture(ghost, {.pieces = 4});
    ASSERT_FALSE(passable.empty());
    for (const Body2D& piece : passable) {
        EXPECT_TRUE(piece.isSensor());
        EXPECT_TRUE(piece.getEvents().sensor);
        EXPECT_TRUE(piece.getMotionLocks().rotation);
        EXPECT_FALSE(piece.isSleepEnabled());
    }

    const std::vector<Body2D> solid = Fracture2D::fracture(watcher, {.pieces = 4});
    ASSERT_FALSE(solid.empty());
    for (const Body2D& piece : solid) {
        EXPECT_LT(piece.getBounds().width, 30.0F);
    }
}

TEST_F(Destruction2DTest, ShatteringIntoManyPiecesLeavesOutOnlySlivers) {
    // Thirty cells gathered around the impact meet in slivers thinner than the simulation of the world holds, which the fracture leaves out instead of failing, and the pieces keep nearly all the mass, short of slivers and of dust below the minimum area.
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{80.0F, 80.0F}});
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Body2D crate = world.addBody({.shape = box, .position = {0.0F, 0.0F}});
        const float mass = crate.getMass();
        const math::Vec2 impact{static_cast<float>(seed % 7) * 3.0F - 9.0F, static_cast<float>(seed % 5) * 4.0F - 8.0F};
        std::vector<Body2D> pieces;
        ASSERT_NO_THROW(pieces = Fracture2D::fracture(crate, {.pieces = 30, .impact = impact, .seed = seed})) << "Seed " << seed;
        EXPECT_FALSE(crate.isValid());
        EXPECT_GE(pieces.size(), 20U);
        float total = 0.0F;
        for (Body2D& piece : pieces) {
            total += piece.getMass();
            piece.remove();
        }

        EXPECT_GT(total, mass * 0.97F);
    }
}

} // namespace haylen::physics2d
