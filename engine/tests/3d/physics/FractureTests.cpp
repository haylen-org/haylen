#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/Fracture3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Plane3D.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::physics3d {

class PhysicsFracture3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> box(math::Vec3 size) const {
        return backend->createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    [[nodiscard]] static float volumeOf(const std::vector<Fracture3D::Piece>& pieces) {
        float volume = 0.0F;
        for (const Fracture3D::Piece& piece : pieces) {
            volume += piece.shape->getVolume();
        }

        return volume;
    }

    // The thinnest that a piece measures across one of its faces.
    [[nodiscard]] static float thicknessOf(const CollisionShape3D& shape) {
        const std::vector<math::Vec3> triangles = shape.getTriangles();
        float thinnest = std::numeric_limits<float>::max();
        for (std::size_t first = 0; first + 2 < triangles.size(); first += 3) {
            const math::Plane3D face = math::Plane3D::fromPoints(triangles[first], triangles[first + 1], triangles[first + 2]);
            float thickness = 0.0F;
            for (const math::Vec3& corner : triangles) {
                thickness = std::max(thickness, std::abs(face.getSignedDistance(corner)));
            }

            thinnest = std::min(thinnest, thickness);
        }

        return thinnest;
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // Lays a floor where crates fall from a height.
    void addFloor(PhysicsWorld3D& world) const {
        world.addBody({.type = Body3D::Type::Static, .shape = box({40.0F, 1.0F, 40.0F}), .position = {0.0F, -0.5F, 0.0F}});
    }

    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(PhysicsFracture3DTest, CutsABoxIntoPiecesThatFillItsVolume) {
    const auto crate = box({1.0F, 1.0F, 1.0F});
    const std::vector<Fracture3D::Piece> pieces = Fracture3D::cut(*backend, *crate, {0.1F, 0.2F, 0.0F}, 3, 7);
    ASSERT_GE(pieces.size(), 2U);
    EXPECT_NEAR(volumeOf(pieces), 1.0F, 0.01F);
    for (const Fracture3D::Piece& piece : pieces) {
        const math::Box3D bounds = piece.shape->getBounds();
        EXPECT_GE(bounds.min.x + piece.position.x, -0.501F);
        EXPECT_LE(bounds.max.y + piece.position.y, 0.501F);
    }

    const std::vector<Fracture3D::Piece> again = Fracture3D::cut(*backend, *crate, {0.1F, 0.2F, 0.0F}, 3, 7);
    ASSERT_EQ(again.size(), pieces.size());
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        EXPECT_EQ(again[index].position, pieces[index].position);
        EXPECT_EQ(again[index].shape->getVolume(), pieces[index].shape->getVolume());
    }
}

TEST_F(PhysicsFracture3DTest, SplitsAShapeIntoVoronoiCellsThatFillIt) {
    const auto slab = box({2.0F, 0.5F, 1.0F});
    const std::vector<Fracture3D::Piece> pieces = Fracture3D::splitVoronoi(*backend, *slab, 8, 3);
    ASSERT_GE(pieces.size(), 4U);
    ASSERT_LE(pieces.size(), 8U);
    EXPECT_NEAR(volumeOf(pieces), 1.0F, 0.02F);
}

// No half of a crate of 1 meter that a plane through its middle cuts reaches 0.9 meters from the plane, so every cut would leave a sliver.
TEST_F(PhysicsFracture3DTest, KeepsAPieceWholeWhenACutWouldLeaveASliver) {
    const auto crate = box({1.0F, 1.0F, 1.0F});
    const std::vector<Fracture3D::Piece> pieces = Fracture3D::cut(*backend, *crate, {0.0F, 0.0F, 0.0F}, 1, 1, 0.9F);
    ASSERT_EQ(pieces.size(), 1U);
    EXPECT_NEAR(pieces[0].shape->getVolume(), 1.0F, 0.01F);
}

// Two planes that meet at a small angle leave a wedge that reaches far from each of them and is thin all the same.
TEST_F(PhysicsFracture3DTest, LeavesNoWedgeThinnerThanTheLeastPiece) {
    const auto slab = box({2.4F, 0.3F, 1.2F});
    std::size_t made = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        const std::vector<Fracture3D::Piece> cut = Fracture3D::cut(*backend, *slab, {0.3F, 0.1F, 0.1F}, 4, seed);
        const std::vector<Fracture3D::Piece> cells = Fracture3D::splitVoronoi(*backend, *slab, 12, seed);
        made += cut.size();
        for (const std::vector<Fracture3D::Piece>* pieces : {&cut, &cells}) {
            for (const Fracture3D::Piece& piece : *pieces) {
                EXPECT_GE(thicknessOf(*piece.shape), 0.049F) << seed;
            }
        }
    }

    EXPECT_GT(made, 120U);
}

// A pane is thinner than the least piece from the start, so its pieces are as thick as the pane.
TEST_F(PhysicsFracture3DTest, BreaksAPaneThinnerThanTheLeastPiece) {
    const auto pane = box({1.0F, 1.0F, 0.02F});
    EXPECT_GE(Fracture3D::cut(*backend, *pane, {0.1F, 0.1F, 0.0F}, 3, 7).size(), 3U);

    const std::vector<Fracture3D::Piece> shards = Fracture3D::splitVoronoi(*backend, *pane, 8, 3);
    EXPECT_GE(shards.size(), 6U);
    for (const Fracture3D::Piece& shard : shards) {
        EXPECT_NEAR(thicknessOf(*shard.shape), 0.02F, 0.0005F);
    }
}

TEST_F(PhysicsFracture3DTest, BreaksABodyWhenAHitCarriesEnoughEnergy) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Fracture3D fracture(world, {});
    Body3D strong = world.addBody({.shape = box({0.6F, 0.6F, 0.6F}), .position = {-2.0F, 6.0F, 0.0F}});
    Body3D weak = world.addBody({.shape = box({0.6F, 0.6F, 0.6F}), .position = {2.0F, 6.0F, 0.0F}});
    const float mass = weak.getMass();
    fracture.addBody(strong, {.energy = 1.0e6F});
    fracture.addBody(weak, {.energy = 50.0F, .cuts = 3});

    std::vector<Fracture3D::Break> seen;
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
        seen.insert(seen.end(), fracture.getBreaks().begin(), fracture.getBreaks().end());
    }

    ASSERT_EQ(seen.size(), 1U);
    EXPECT_EQ(seen[0].body, weak);
    EXPECT_FALSE(weak.isValid());
    EXPECT_TRUE(strong.isValid());
    EXPECT_GE(seen[0].energy, 50.0F);
    EXPECT_NEAR(seen[0].point.y, 0.0F, 0.1F);
    ASSERT_GE(seen[0].pieces.size(), 2U);
    float pieceMass = 0.0F;
    for (const Body3D& piece : seen[0].pieces) {
        ASSERT_TRUE(piece.isValid());
        pieceMass += piece.getMass();
        EXPECT_NEAR(piece.getPosition().x, 2.0F, 0.6F);
    }

    EXPECT_NEAR(pieceMass, mass, mass * 0.02F);
    EXPECT_EQ(fracture.getPieceCount(), seen[0].pieces.size());
}

TEST_F(PhysicsFracture3DTest, ShattersAtOnceWithThePiecesItWasGiven) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Fracture3D fracture(world, {});
    const auto half = box({0.5F, 1.0F, 1.0F});
    Body3D crate = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 3.0F, 0.0F}, .linearVelocity = {1.0F, 0.0F, 0.0F}, .linearDamping = 0.0F, .gravityScale = 0.0F});
    fracture.addBody(crate, {.pieces = {{.shape = half, .position = {-0.25F, 0.0F, 0.0F}}, {.shape = half, .position = {0.25F, 0.0F, 0.0F}}}});

    const std::vector<Body3D> pieces = fracture.shatter(crate, {0.0F, 3.0F, 0.0F});
    ASSERT_EQ(pieces.size(), 2U);
    EXPECT_FALSE(crate.isValid());
    EXPECT_NEAR(pieces[0].getPosition().x, -0.25F, 1.0e-4F);
    EXPECT_NEAR(pieces[1].getPosition().x, 0.25F, 1.0e-4F);
    EXPECT_NEAR(pieces[1].getLinearVelocity().x, 1.0F, 1.0e-4F);
    EXPECT_EQ(fracture.getBreaks().size(), 1U);

    // The pieces of a crate that floats in space float on as it did.
    run(world, 60);
    EXPECT_NEAR(pieces[1].getPosition().y, 3.0F, 1.0e-3F);
}

// The world has room for one of the two pieces alone, and a body that leaves gives the second one its place.
TEST_F(PhysicsFracture3DTest, KeepsABodyBreakableThatFoundNoRoomToBreak) {
    PhysicsWorld3D world({.maxBodies = 3}, backend);
    Fracture3D fracture(world, {});
    const auto half = box({0.5F, 1.0F, 1.0F});
    Body3D crate = world.addBody({.shape = box({1.0F, 1.0F, 1.0F})});
    Body3D other = world.addBody({.shape = half, .position = {5.0F, 0.0F, 0.0F}});
    fracture.addBody(crate, {.pieces = {{.shape = half, .position = {-0.25F, 0.0F, 0.0F}}, {.shape = half, .position = {0.25F, 0.0F, 0.0F}}}});
    EXPECT_THROW(fracture.shatter(crate, {}), std::length_error);
    EXPECT_TRUE(crate.isValid());

    other.remove();
    EXPECT_EQ(fracture.shatter(crate, {}).size(), 2U);
}

// A hook of the app that ran before the fracture takes a ball away as it hits, which leaves the fracture a hit without its ball.
TEST_F(PhysicsFracture3DTest, PassesOverAHitWhoseBodyLeftInTheSameStep) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Body3D ball = world.addBody({.shape = box({0.2F, 0.2F, 0.2F}), .position = {0.0F, 2.0F, 0.0F}, .linearVelocity = {0.0F, -10.0F, 0.0F}});
    // clang-format off
    world.addStepHook(PhysicsWorld3D::StepPhase::After, [&world, &ball](float) {
        if (!world.getContactHits().empty() && ball.isValid()) {
            ball.remove();
        }
    });
    // clang-format on
    Fracture3D fracture(world, {});
    const Body3D crate = world.addBody({.shape = box({1.0F, 1.0F, 1.0F})});
    fracture.addBody(crate, {.energy = 1.0F});
    run(world, 30);
    EXPECT_FALSE(ball.isValid());
    EXPECT_TRUE(crate.isValid());
}

TEST_F(PhysicsFracture3DTest, KeepsNoMorePiecesThanItsLimitAndEndsThemByTime) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Fracture3D fracture(world, {.maxPieces = 3, .pieceLifetime = 0.5F});
    std::vector<Body3D> first;
    for (int index = 0; index < 2; ++index) {
        Body3D crate = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {3.0F * static_cast<float>(index), 3.0F, 0.0F}});
        fracture.addBody(crate, {.cuts = 2});
        const std::vector<Body3D> pieces = fracture.shatter(crate, crate.getPosition());
        if (index == 0) {
            first = pieces;
        }
    }

    world.step(kStep);
    EXPECT_LE(fracture.getPieceCount(), 3U);
    EXPECT_FALSE(first.front().isValid());
    run(world, 40);
    EXPECT_EQ(fracture.getPieceCount(), 0U);
}

// The pieces of a sensor are sensors, those of a body that is off are off, and the locks, the events and the sleep of the body hold for its pieces.
TEST_F(PhysicsFracture3DTest, GivesThePiecesTheFlagsOfTheirBody) {
    PhysicsWorld3D world({}, backend);
    Fracture3D fracture(world, {});
    Body3D ghost = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 4.0F, 0.0F}, .locks = {.z = true}, .sleepEnabled = false, .sensor = true, .events = {.sensor = true}});
    Body3D off = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {4.0F, 4.0F, 0.0F}});
    off.setEnabled(false);
    fracture.addBody(ghost, {.energy = 1.0F});
    fracture.addBody(off, {.energy = 1.0F});

    const std::vector<Body3D> passable = fracture.shatter(ghost, {0.1F, 4.0F, 0.0F});
    ASSERT_FALSE(passable.empty());
    for (const Body3D& piece : passable) {
        EXPECT_TRUE(piece.isSensor());
        EXPECT_TRUE(piece.getEvents().sensor);
        EXPECT_FALSE(piece.isSleepEnabled());
        EXPECT_TRUE(piece.getMotionLocks().z);
    }

    const std::vector<Body3D> resting = fracture.shatter(off, {4.1F, 4.0F, 0.0F});
    ASSERT_FALSE(resting.empty());
    run(world, 10);
    for (const Body3D& piece : resting) {
        EXPECT_FALSE(piece.isEnabled());
        EXPECT_GT(piece.getPosition().y, 3.0F);
    }
}

TEST_F(PhysicsFracture3DTest, ReadsThePiecesThatABakeWroteIntoAGltfFile) {
    core::Json json = core::Json::parse(io::Package::openFolder(test::GltfFiles::getFolder())->readAssetText("physics.gltf"));
    const std::size_t crate = 10;
    const std::size_t first = json["nodes"].size();
    for (const float x : {-0.3F, 0.3F}) {
        json["nodes"].push_back({{"mesh", json["nodes"][crate]["mesh"]}, {"translation", {x, 0.0F, 0.0F}}});
    }

    json["scenes"].push_back({{"name", "crate pieces"}, {"nodes", {first, first + 1}}, {"extras", {{"fracture", {{"node", crate}}}}}});
    const std::string text = json.dump();
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(std::vector<std::uint8_t>(text.begin(), text.end()), "models/physics.gltf");

    const std::vector<Fracture3D::Piece> pieces = Fracture3D::piecesFromGltf(*backend, document, crate);
    ASSERT_EQ(pieces.size(), 2U);
    EXPECT_FLOAT_EQ(pieces[0].position.x, -0.3F);
    EXPECT_EQ(pieces[1].shape->getKind(), CollisionShape3D::Kind::ConvexHull);
    EXPECT_EQ(refusal([&] { static_cast<void>(Fracture3D::piecesFromGltf(*backend, document, 0)); }), "The glTF file \"models/physics.gltf\" holds no pieces of the node 0. Bake them with \"haylen app bake fracture\".");
}

TEST_F(PhysicsFracture3DTest, RefusesWhatItCannotBreak) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Fracture3D fracture(world, {});
    const Body3D wall = world.addBody({.type = Body3D::Type::Static, .shape = box({1.0F, 1.0F, 1.0F})});
    const Body3D ball = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 4.0F, 0.0F}});
    const auto floor = backend->createShape({.geometry = CollisionShape3D::Mesh{.positions = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}}});

    EXPECT_EQ(refusal([&] { fracture.addBody(wall, {}); }), "A 3D fracture breaks live dynamic bodies of its own world.");
    EXPECT_EQ(refusal([&] { fracture.addBody(ball, {.energy = -1.0F}); }), "The \"energy\" that breaks a body must be a finite number of joules above zero.");
    EXPECT_EQ(refusal([&] { fracture.addBody(ball, {.cuts = 0}); }), "A body breaks by 1 to 8 \"cuts\".");
    EXPECT_EQ(refusal([&] { static_cast<void>(Fracture3D::cut(*backend, *floor, {}, 2, 1)); }), "A body breaks into cut pieces only with a solid convex shape, and a shape of the kind \"mesh\" is not one. Give the body its pieces, such as those of \"haylen app bake fracture\".");
    EXPECT_EQ(refusal([&] { static_cast<void>(fracture.shatter(ball, {})); }), "A 3D fracture shatters only the live bodies that it holds.");
    EXPECT_EQ(refusal([&] { Fracture3D other(world, {.maxPieces = 0}); }), "A 3D fracture keeps at least one piece, so \"maxPieces\" must be above zero.");
}

} // namespace haylen::physics3d
