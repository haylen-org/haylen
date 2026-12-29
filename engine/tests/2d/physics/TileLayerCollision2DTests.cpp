#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <numeric>
#include <utility>
#include <variant>
#include <vector>

#include "2d/physics/TileLayerCollision2D.hpp"
#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class TileLayerCollision2DTest : public ::testing::Test {
  protected:
    static constexpr float kCell = 32.0F;

    // Returns the outlines of the body sorted by their signed area, holes first.
    [[nodiscard]] std::vector<Body2D::Outline> outlines() const {
        std::vector<Body2D::Outline> result = floor.getOutlines();
        std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) { return math::Geometry2D::signedArea(lhs.points) < math::Geometry2D::signedArea(rhs.points); });
        return result;
    }

    // Returns the kinds of the children of the compound of the body, in their order.
    [[nodiscard]] std::vector<CollisionShape2D::Kind> kinds() const {
        std::vector<CollisionShape2D::Kind> result;
        const std::shared_ptr<const CollisionShape2D> shape = floor.getShape();
        if (!shape) {
            return result;
        }

        for (const CollisionShape2D::Child& child : std::get<CollisionShape2D::Compound>(shape->getGeometry()).children) {
            result.push_back(child.shape->getKind());
        }

        return result;
    }

    // Returns the shapes of the children of the compound of the body.
    [[nodiscard]] std::vector<const CollisionShape2D*> shapes() const {
        std::vector<const CollisionShape2D*> result;
        for (const CollisionShape2D::Child& child : std::get<CollisionShape2D::Compound>(floor.getShape()->getGeometry()).children) {
            result.push_back(child.shape.get());
        }

        return result;
    }

    // Returns the area that the outlines of the body fill, where holes subtract, and fails for an outline that does not close.
    [[nodiscard]] float filledArea() const {
        float area = 0.0F;
        for (const Body2D::Outline& outline : floor.getOutlines()) {
            EXPECT_TRUE(outline.closed);
            area += math::Geometry2D::signedArea(outline.points);
        }

        return area;
    }

    void fillRow(int row, int first, int last) {
        for (int column = first; column <= last; ++column) {
            collision.setCell(column, row, {.full = true});
        }
    }

    box2d::Backend2D backend;
    PhysicsWorld2D world{{}, backend};
    Body2D floor = world.addBody({.type = Body2D::Type::Static});
    TileLayerCollision2D collision{floor, 1, {}, {kCell, kCell}};
};

TEST_F(TileLayerCollision2DTest, BodiesSlideAcrossTheJointsOfMergedTiles) {
    // A box sliding over a floor of one box per tile catches on the first joint, and over the merged floor it keeps its speed.
    PhysicsWorld2D separate{{}, backend};
    const std::shared_ptr<const CollisionShape2D> tile = CollisionShape2D::make(CollisionShape2D::Box{{kCell, kCell}});
    CollisionShape2D::Compound tiles;
    for (int column = -5; column < 100; ++column) {
        tiles.children.push_back({.shape = tile, .position = {static_cast<float>(column) * kCell + kCell * 0.5F, 10.0F * kCell + kCell * 0.5F}});
    }

    static_cast<void>(separate.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(std::move(tiles))}));
    fillRow(10, -5, 99);
    collision.update();

    const std::shared_ptr<const CollisionShape2D> crate = CollisionShape2D::make(CollisionShape2D::Box{{30.0F, 30.0F}});
    for (PhysicsWorld2D* space : {&separate, &world}) {
        const Body2D box = space->addBody({.shape = crate, .material = {.friction = 0.0F}, .position = {0.0F, 10.0F * kCell - 15.0F}, .linearVelocity = {600.0F, 0.0F}, .locks = {.rotation = true}});

        for (int step = 0; step < 120; ++step) {
            space->step(1.0F / 60.0F);
        }

        EXPECT_EQ(box.getLinearVelocity().x > 599.0F, space == &world);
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

    const std::vector<Body2D::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 3U);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[0].points), -kCell * kCell, 0.1F);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[1].points), kCell * kCell, 0.1F);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[2].points), 9.0F * kCell * kCell, 0.1F);

    for (const Body2D::Outline& loop : loops) {
        EXPECT_TRUE(loop.closed);
        EXPECT_EQ(loop.points.size(), 4U);
    }

    // The loop around the hole holds a ball thrown inside it.
    PhysicsWorld2D space({.gravity = {}}, backend);
    Body2D ground = space.addBody({.type = Body2D::Type::Static});
    TileLayerCollision2D ring(ground, 1, {}, {kCell, kCell});
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            ring.setCell(column, row, {.full = row != 1 || column != 1});
        }
    }

    ring.update();
    const Body2D ball = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{4.0F}), .material = {.restitution = 1.0F}, .position = {kCell * 1.5F, kCell * 1.5F}, .linearVelocity = {900.0F, 400.0F}});

    for (int step = 0; step < 120; ++step) {
        space.step(1.0F / 60.0F);
        const math::Rect2D hole{kCell, kCell, kCell, kCell};
        EXPECT_TRUE(hole.contains(ball.getPosition()));
    }
}

TEST_F(TileLayerCollision2DTest, CellsTouchingAtACornerKeepSeparateLoops) {
    collision.setCell(0, 0, {.full = true});
    collision.setCell(1, 1, {.full = true});
    collision.update();
    const std::vector<Body2D::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 2U);
    EXPECT_EQ(loops[0].points.size(), 4U);
    EXPECT_EQ(loops[1].points.size(), 4U);
}

TEST_F(TileLayerCollision2DTest, SplitsAndJoinsOutlinesWhenCellsChange) {
    fillRow(4, 0, 9);
    collision.update();
    EXPECT_TRUE(world.raycast(math::Ray2D::between({5.5F * kCell, 3.0F * kCell}, {5.5F * kCell, 6.0F * kCell})).has_value());

    // Digging a cell splits the floor into two loops and opens a gap that rays pass.
    collision.setCell(5, 4, {});
    collision.update();
    EXPECT_EQ(floor.getOutlines().size(), 2U);
    EXPECT_FALSE(world.raycast(math::Ray2D::between({5.5F * kCell, 3.0F * kCell}, {5.5F * kCell, 6.0F * kCell})).has_value());

    // Filling it again joins them, and a cell on top grows the same loop.
    collision.setCell(5, 4, {.full = true});
    collision.setCell(2, 3, {.full = true});
    collision.update();
    const std::vector<Body2D::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 1U);
    EXPECT_EQ(loops[0].points.size(), 8U);
}

TEST_F(TileLayerCollision2DTest, MergesSlopesWithTheGround) {
    // A slope rising to the right on top of a floor of three cells becomes one outline, so a body walks from the floor up the slope without meeting a joint.
    fillRow(1, 0, 2);
    collision.setCell(1, 0, {.outlines = {{{kCell, kCell}, {kCell * 2.0F, 0.0F}, {kCell * 2.0F, kCell}}}});
    collision.update();
    const std::vector<Body2D::Outline> loops = outlines();
    ASSERT_EQ(loops.size(), 1U);
    EXPECT_EQ(loops[0].points.size(), 7U);
    EXPECT_NEAR(math::Geometry2D::signedArea(loops[0].points), 3.5F * kCell * kCell, 0.1F);

    // A lone triangle has too few corners for a loop and stays a polygon.
    collision.setCell(8, 0, {.outlines = {{{8.0F * kCell, kCell}, {9.0F * kCell, 0.0F}, {9.0F * kCell, kCell}}}});
    collision.update();
    std::vector<Body2D> found;
    world.queryPoint({8.8F * kCell, 0.8F * kCell}, found);
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found.front(), floor);
    EXPECT_EQ(kinds(), (std::vector{CollisionShape2D::Kind::Chain, CollisionShape2D::Kind::Polygon}));
}

// A wide floor with a sensor at each end and pillars between them keeps every shape in its place while the player digs in its middle, whatever the order in which the shapes joined the body.
TEST_F(TileLayerCollision2DTest, KeepsTheShapesOfTheOtherCellsWhileOneIsDug) {
    const CollisionShape2D::Child sensor{.shape = CollisionShape2D::make(CollisionShape2D::Box{{kCell, kCell}}), .sensor = true};
    // clang-format off
    const auto placeSensor = [&](int column) {
        CollisionShape2D::Child placed = sensor;
        placed.position = {(static_cast<float>(column) + 0.5F) * kCell, 0.5F * kCell};
        collision.setCell(column, 0, {.parts = {placed}});
    };
    // clang-format on
    placeSensor(0);
    fillRow(9, 0, 40);
    for (int column = 2; column < 40; column += 4) {
        collision.setCell(column, 4, {.full = true});
    }

    collision.update();
    placeSensor(40);
    collision.update();

    collision.setCell(20, 9, {});
    collision.setCell(6, 4, {});
    collision.update();
    placeSensor(0);
    collision.setCell(0, 0, {});
    collision.update();

    // clang-format off
    const auto holds = [&](int column, int row) {
        std::vector<Body2D> found;
        world.queryRect({(static_cast<float>(column) + 0.25F) * kCell, (static_cast<float>(row) - 0.25F) * kCell, kCell * 0.5F, kCell * 0.5F}, found);
        return !found.empty();
    };
    // clang-format on
    EXPECT_FALSE(holds(6, 4));
    EXPECT_FALSE(holds(20, 9));
    EXPECT_TRUE(holds(19, 9));
    EXPECT_TRUE(holds(21, 9));
    for (int column = 10; column < 40; column += 4) {
        EXPECT_TRUE(holds(column, 4)) << column;
    }

    const std::vector<CollisionShape2D::Kind> kept = kinds();
    EXPECT_EQ(std::ranges::count(kept, CollisionShape2D::Kind::Box), 1);

    // The floor right of the hole reaches over the line between two blocks, where its outline is cut into two chains.
    EXPECT_EQ(std::ranges::count(kept, CollisionShape2D::Kind::Chain), 12);
}

// Ground full of small caves takes one new shape for a tile that the player digs, and the shapes of the other caves stay with their contacts.
TEST_F(TileLayerCollision2DTest, KeepsTheOutlinesThatADugTileLeavesAsTheyWere) {
    constexpr int kSide = 21;
    for (int row = 0; row < kSide; ++row) {
        for (int column = 0; column < kSide; ++column) {
            if (row % 4 != 2 || column % 4 != 2) {
                collision.setCell(column, row, {.full = true});
            }
        }
    }

    collision.update();
    const std::vector<const CollisionShape2D*> before = shapes();
    ASSERT_EQ(before.size(), 26U);

    collision.setCell(8, 8, {});
    collision.update();
    const std::vector<const CollisionShape2D*> after = shapes();
    EXPECT_EQ(after.size(), 27U);
    EXPECT_EQ(std::ranges::count_if(before, [&after](const CollisionShape2D* shape) { return std::ranges::find(after, shape) != after.end(); }), 26);

    // A tile next to a cave makes that cave larger, which takes the place of its shape alone.
    collision.setCell(7, 6, {});
    collision.update();
    const std::vector<const CollisionShape2D*> wider = shapes();
    EXPECT_EQ(wider.size(), 27U);
    EXPECT_EQ(std::ranges::count_if(after, [&wider](const CollisionShape2D* shape) { return std::ranges::find(wider, shape) != wider.end(); }), 26);
}

// A dug tile costs the blocks that it touches, however large the ground is.
TEST_F(TileLayerCollision2DTest, TracesOnlyTheBlocksAroundAChangedCell) {
    for (int row = 0; row < 200; ++row) {
        fillRow(row, 0, 199);
    }

    EXPECT_GE(collision.update(), 49U);
    EXPECT_EQ(collision.update(), 0U);
    EXPECT_NEAR(filledArea() / (kCell * kCell), 40000.0F, 0.1F);

    collision.setCell(100, 100, {});
    EXPECT_EQ(collision.update(), 1U);
    collision.setCell(127, 110, {});
    EXPECT_EQ(collision.update(), 2U);
    collision.setCell(128, 128, {});
    EXPECT_EQ(collision.update(), 4U);
    EXPECT_NEAR(filledArea() / (kCell * kCell), 39997.0F, 0.1F);
}

// Ground of tiles, slopes and caves without an order comes out as closed outlines of its whole area, whatever lines between the blocks they pass, and stays so while tiles come and go.
TEST_F(TileLayerCollision2DTest, JoinsTheOutlinesOfTheBlocksIntoTheWholeGround) {
    constexpr int kSide = 80;
    math::Random random(7);
    std::vector<float> areas(static_cast<std::size_t>(kSide) * kSide, 0.0F);
    // clang-format off
    const auto change = [&](int column, int row) {
        const auto corner = math::Vec2{static_cast<float>(column), static_cast<float>(row)} * kCell;
        const int kind = random.range(0, 9);
        TileLayerCollision2D::Cell cell;
        float area = 0.0F;
        if (kind < 5) {
            cell.full = true;
            area = 1.0F;
        } else if (kind < 8) {
            cell.outlines.push_back({corner + math::Vec2{0.0F, kCell}, corner + math::Vec2{kCell, kind == 5 ? 0.0F : kCell * 0.5F}, corner + math::Vec2{kCell, kCell}});
            area = kind == 5 ? 0.5F : 0.25F;
        }

        collision.setCell(column - kSide / 2, row - kSide / 2, {});
        for (math::Polygon2D::Outline& outline : cell.outlines) {
            for (math::Vec2& point : outline) {
                point -= math::Vec2{kSide / 2, kSide / 2} * kCell;
            }
        }
        collision.setCell(column - kSide / 2, row - kSide / 2, std::move(cell));
        areas[static_cast<std::size_t>(row) * kSide + static_cast<std::size_t>(column)] = area;
    };
    // clang-format on
    for (int row = 0; row < kSide; ++row) {
        for (int column = 0; column < kSide; ++column) {
            change(column, row);
        }
    }

    for (int round = 0; round < 12; ++round) {
        collision.update();
        EXPECT_NEAR(filledArea() / (kCell * kCell), std::accumulate(areas.begin(), areas.end(), 0.0F), 0.5F) << round;
        for (int count = 0; count < 20; ++count) {
            change(random.range(0, kSide - 1), random.range(0, kSide - 1));
        }
    }
}

// The crates that sleep on a long ground sleep on without a word while the player digs far from them, and only what stands near the hole hears it.
TEST_F(TileLayerCollision2DTest, LeavesWhatRestsFarFromADugTileAsleep) {
    for (int row = 10; row < 14; ++row) {
        fillRow(row, 0, 199);
    }
    collision.update();
    const std::vector<Body2D::Outline> whole = outlines();
    ASSERT_EQ(whole.size(), 1U);
    EXPECT_TRUE(whole.front().closed);

    std::vector<Body2D> crates;
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{24.0F, 24.0F}});
    for (const int column : {10, 80, 100, 150, 190}) {
        crates.push_back(world.addBody({.shape = box, .position = {(static_cast<float>(column) + 0.5F) * kCell, 10.0F * kCell - 13.0F}}));
    }
    for (int step = 0; step < 180; ++step) {
        world.step(1.0F / 60.0F);
    }
    ASSERT_EQ(world.getActiveBodyCount(), 0U);

    std::vector<std::uint64_t> told;
    collision.setCell(100, 10, {});
    collision.update();
    for (int step = 0; step < 60; ++step) {
        world.step(1.0F / 60.0F);
        for (const ContactEvent2D& contact : world.getContactBegins()) {
            told.insert(told.end(), {contact.first.getId(), contact.second.getId()});
        }
    }

    EXPECT_GT(crates[2].getPosition().y, 10.0F * kCell);
    for (const std::size_t far : {std::size_t{0}, std::size_t{1}, std::size_t{3}, std::size_t{4}}) {
        EXPECT_FALSE(crates[far].isAwake()) << far;
        EXPECT_EQ(std::ranges::count(told, crates[far].getId()), 0) << far;
    }
}

TEST_F(TileLayerCollision2DTest, RemovesTheSeparateChildrenOfACellThatChanges) {
    const CollisionShape2D::Child sensor{.shape = CollisionShape2D::make(CollisionShape2D::Box{{kCell, kCell}}), .position = {kCell * 0.5F, kCell * 0.5F}, .sensor = true};
    collision.setCell(0, 0, {.parts = {sensor}});
    collision.update();
    EXPECT_EQ(kinds(), std::vector{CollisionShape2D::Kind::Box});
    collision.setCell(0, 0, {.full = true});
    collision.update();
    EXPECT_EQ(kinds(), std::vector{CollisionShape2D::Kind::Chain});
}

} // namespace haylen::physics2d
