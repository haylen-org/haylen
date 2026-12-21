#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "2d/physics/TileLayerCollision2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::physics2d {

class TileLayerCollision2DTest : public ::testing::Test {
  protected:
    static constexpr float kCell = 32.0F;

    // Returns the outlines of the body sorted by their signed area, holes first.
    [[nodiscard]] std::vector<Shape::Outline> outlines() const {
        std::vector<Shape::Outline> result = floor.getOutlines();
        std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) { return math::Geometry2D::signedArea(lhs.points) < math::Geometry2D::signedArea(rhs.points); });
        return result;
    }

    void fillRow(int row, int first, int last) {
        for (int column = first; column <= last; ++column) {
            collision.setCell(column, row, {.full = true});
        }
    }

    PhysicsWorld2D world;
    Body2D floor = world.createBody({.type = Body2D::Type::Static});
    TileLayerCollision2D collision{floor, 1, {}, {kCell, kCell}, {}};
};

TEST_F(TileLayerCollision2DTest, BodiesSlideAcrossTheJointsOfMergedTiles) {
    // A box sliding over a floor of one box per tile catches on the first joint, and over the merged floor it keeps its speed.
    PhysicsWorld2D separate;
    Body2D tiles = separate.createBody({.type = Body2D::Type::Static});
    for (int column = -5; column < 100; ++column) {
        (void)tiles.addBox({kCell, kCell}, {.offset = {static_cast<float>(column) * kCell + kCell * 0.5F, 10.0F * kCell + kCell * 0.5F}});
    }

    fillRow(10, -5, 99);
    collision.update();

    for (PhysicsWorld2D* space : {&separate, &world}) {
        Body2D box = space->createBody({.position = {0.0F, 10.0F * kCell - 15.0F}, .velocity = {600.0F, 0.0F}, .locks = {.rotation = true}});
        (void)box.addBox({30.0F, 30.0F}, {.friction = 0.0F});

        for (int step = 0; step < 120; ++step) {
            space->step(1.0F / 60.0F);
        }

        EXPECT_EQ(box.getVelocity().x > 599.0F, space == &world);
    }
}

TEST_F(TileLayerCollision2DTest, MergesTouchingCellsAndTracesHoles) {
    // A ring of eight cells around an empty one gives a loop around the ring and a loop around the hole, and a lone cell gives its own loop.
    fillRow(0, 0, 2);
    collision.setCell(0, 1, {.full = true});
    collision.setCell(2, 1, {.full = true});
    fillRow(2, 0, 2);
    collision.setCell(6, 0, {.full = true});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 2U);

    const std::vector<Shape::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 3U);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[0].points), -kCell * kCell, 0.1F);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[1].points), kCell * kCell, 0.1F);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[2].points), 9.0F * kCell * kCell, 0.1F);

    for (const Shape::Outline& loop : loops) {
        EXPECT_TRUE(loop.closed);
        EXPECT_EQ(loop.points.size(), 4U);
    }

    // The loop around the hole holds a ball thrown inside it.
    PhysicsWorld2D space({.gravity = {}});
    Body2D ground = space.createBody({.type = Body2D::Type::Static});
    TileLayerCollision2D ring(ground, 1, {}, {kCell, kCell}, {});
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            ring.setCell(column, row, {.full = row != 1 || column != 1});
        }
    }

    ring.update();
    Body2D ball = space.createBody({.position = {kCell * 1.5F, kCell * 1.5F}, .velocity = {900.0F, 400.0F}});
    (void)ball.addCircle(4.0F, {.restitution = 1.0F});

    for (int step = 0; step < 120; ++step) {
        space.step(1.0F / 60.0F);
        const math::Rect hole{kCell, kCell, kCell, kCell};
        EXPECT_TRUE(hole.contains(ball.getPosition()));
    }
}

TEST_F(TileLayerCollision2DTest, CellsTouchingAtACornerKeepSeparateLoops) {
    collision.setCell(0, 0, {.full = true});
    collision.setCell(1, 1, {.full = true});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 1U);
    const std::vector<Shape::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 2U);
    EXPECT_EQ(loops[0].points.size(), 4U);
    EXPECT_EQ(loops[1].points.size(), 4U);
}

TEST_F(TileLayerCollision2DTest, SplitsAndJoinsRegionsWhenCellsChange) {
    fillRow(4, 0, 9);
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 1U);
    EXPECT_TRUE(world.raycast({5.5F * kCell, 3.0F * kCell}, {5.5F * kCell, 6.0F * kCell}).has_value());

    // Digging a cell splits the floor into two loops and opens a gap that rays pass.
    collision.setCell(5, 4, {});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 2U);
    EXPECT_EQ(floor.getOutlines().size(), 2U);
    EXPECT_FALSE(world.raycast({5.5F * kCell, 3.0F * kCell}, {5.5F * kCell, 6.0F * kCell}).has_value());

    // Filling it again joins them, and a cell on top grows the same loop.
    collision.setCell(5, 4, {.full = true});
    collision.setCell(2, 3, {.full = true});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 1U);
    const std::vector<Shape::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 1U);
    EXPECT_EQ(loops[0].points.size(), 8U);
}

TEST_F(TileLayerCollision2DTest, MergesSlopesWithTheGround) {
    // A slope rising to the right on top of a floor of three cells becomes one outline, so a body walks from the floor up the slope without meeting a joint.
    fillRow(1, 0, 2);
    collision.setCell(1, 0, {.outlines = {{{kCell, kCell}, {kCell * 2.0F, 0.0F}, {kCell * 2.0F, kCell}}}});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 1U);
    const std::vector<Shape::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 1U);
    EXPECT_EQ(loops[0].points.size(), 7U);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[0].points), 3.5F * kCell * kCell, 0.1F);

    // A lone triangle has too few corners for a loop and stays a polygon.
    collision.setCell(8, 0, {.outlines = {{{8.0F * kCell, kCell}, {9.0F * kCell, 0.0F}, {9.0F * kCell, kCell}}}});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 2U);
    ASSERT_EQ(world.queryPoint({8.8F * kCell, 0.8F * kCell}).size(), 1U);
    EXPECT_EQ(world.queryPoint({8.8F * kCell, 0.8F * kCell}).front().getKind(), Shape::Kind::Polygon);
}

TEST_F(TileLayerCollision2DTest, DestroysTheSeparateShapesOfACellThatChanges) {
    Shape sensor = floor.addBox({kCell, kCell}, {.sensor = true, .offset = {kCell * 0.5F, kCell * 0.5F}});
    collision.setCell(0, 0, {.shapes = {sensor}});
    collision.update();
    EXPECT_EQ(collision.getRegionCount(), 0U);
    EXPECT_TRUE(sensor.isValid());
    collision.setCell(0, 0, {.full = true});
    collision.update();
    EXPECT_FALSE(sensor.isValid());
    EXPECT_EQ(collision.getRegionCount(), 1U);
}

} // namespace haylen::physics2d
