#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class SoftBody3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> make(const SoftBodyShape3D::Settings& settings) const {
        return backend->createSoftBodyShape(settings);
    }

    // A static floor whose top lies at a height of zero.
    void addFloor(PhysicsWorld3D& world) const {
        world.addBody({.type = Body3D::Type::Static, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}}), .position = {0.0F, -0.5F, 0.0F}});
    }

    // The positions of every vertex of the soft body in the world.
    [[nodiscard]] static std::vector<math::Vec3> positionsOf(const SoftBody3D& softBody) {
        std::vector<float> values(softBody.getVertexCount() * 3);
        softBody.readVertices(SoftBody3D::VertexData::Position, values);
        std::vector<math::Vec3> positions;
        for (std::size_t index = 0; index < softBody.getVertexCount(); ++index) {
            positions.push_back({values[index * 3], values[index * 3 + 1], values[index * 3 + 2]});
        }

        return positions;
    }

    // Returns the message of the exception of the type that the call throws, or an empty text when it throws none.
    template <typename Error, typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const Error& error) {
            return error.what();
        }

        return {};
    }

    // A cloth lies flat when it turns a quarter turn around `x`, its top edge toward `+z`.
    const math::Quat flat = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, math::Math::kPi * 0.5F);

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(SoftBody3DTest, HangsAClothFromItsPinnedEdgeWithoutStretchingIt) {
    PhysicsWorld3D world({}, backend);
    const SoftBody3D cloth = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::cloth({.columns = 11, .rows = 11, .pin = SoftBodyShape3D::Cloth::Pin::TopEdge})), .position = {0.0F, 2.0F, 0.0F}, .rotation = flat});
    EXPECT_EQ(cloth.getVertexCount(), 121U);
    EXPECT_EQ(world.getStats().softBodies, 1);
    EXPECT_EQ(world.getStats().bodies, 0);

    run(world, 300);
    const std::vector<math::Vec3> positions = positionsOf(cloth);
    for (std::size_t column = 0; column < 11; ++column) {
        EXPECT_NEAR(positions[column].y, 2.0F, 1.0e-4F);
        EXPECT_NEAR(positions[column].z, 0.5F, 1.0e-4F);
        EXPECT_TRUE(cloth.isPinned(static_cast<std::uint32_t>(column)));
    }

    for (std::size_t column = 110; column < 121; ++column) {
        EXPECT_GT(positions[column].y, 1.0F - 0.03F);
        EXPECT_LT(positions[column].y, 1.2F);
        EXPECT_TRUE(std::isfinite(positions[column].x));
    }
}

TEST_F(SoftBody3DTest, RestsASoftBoxOnTheFloorAndKeepsItsVolume) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const SoftBody3D box = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::box({.size = {1.0F, 1.0F, 1.0F}, .resolution = 4})), .position = {0.0F, 2.0F, 0.0F}});
    EXPECT_NEAR(box.getVolume(), 1.0F, 1.0e-3F);

    run(world, 240);
    const math::Box3D bounds = box.getBounds();
    EXPECT_GT(bounds.min.y, -0.05F);
    EXPECT_LT(bounds.min.y, 0.1F);
    EXPECT_GT(box.getVolume(), 0.8F);
}

TEST_F(SoftBody3DTest, FillsABalloonWithItsPressure) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    SoftBodyShape3D::Settings sphere = SoftBodyShape3D::Settings::sphere({.radius = 0.5F, .rings = 8, .segments = 16});
    sphere.stretchCompliance = 1.0e-3F;
    const std::shared_ptr<const SoftBodyShape3D> shape = make(sphere);
    const SoftBody3D balloon = world.addSoftBody({.shape = shape, .position = {-2.0F, 1.0F, 0.0F}, .pressure = 2000.0F});
    SoftBody3D limp = world.addSoftBody({.shape = shape, .position = {2.0F, 1.0F, 0.0F}});

    run(world, 240);
    EXPECT_GT(balloon.getVolume(), limp.getVolume() * 1.05F);
    EXPECT_GT(balloon.getBounds().min.y, -0.05F);

    limp.setPressure(2000.0F);
    EXPECT_FLOAT_EQ(limp.getPressure(), 2000.0F);
    EXPECT_TRUE(limp.isAwake());
}

// A ball of 20 kilograms whose pressure holds it round lands on a floor with friction, settles and falls asleep, where edges that cannot give would shake under the pressure and crawl along the floor.
TEST_F(SoftBody3DTest, RestsAPressurizedBallStillOnAFloorWithFriction) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    SoftBodyShape3D::Settings sphere = SoftBodyShape3D::Settings::sphere({.radius = 0.5F, .rings = 8, .segments = 16});
    sphere.mass = 20.0F;
    const SoftBody3D ball = world.addSoftBody({.shape = make(sphere), .position = {0.0F, 0.6F, 0.0F}, .pressure = 267.0F});

    run(world, 600);
    const math::Box3D settled = ball.getBounds();
    EXPECT_FALSE(ball.isAwake());
    EXPECT_GT(settled.max.y - settled.min.y, 0.85F);
    EXPECT_LT(std::abs(settled.getCenter().x), 0.5F);
    EXPECT_LT(std::abs(settled.getCenter().z), 0.5F);

    run(world, 120);
    EXPECT_EQ(ball.getBounds().getCenter(), settled.getCenter());
}

// A long curtain without tethers solved in one pass stretches under its weight but hangs straight under its rail, where quads split along one diagonal lean it 25 cm to one side.
TEST_F(SoftBody3DTest, HangsAStretchingCurtainStraightUnderItsRail) {
    PhysicsWorld3D world({}, backend);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::cloth({.width = 2.0F, .height = 4.0F, .columns = 9, .rows = 33, .pin = SoftBodyShape3D::Cloth::Pin::TopEdge});
    settings.tether = SoftBodyShape3D::Tether::None;
    settings.stretchCompliance = 1.0e-3F;
    const SoftBody3D curtain = world.addSoftBody({.shape = make(settings), .position = {0.0F, 8.0F, 0.0F}, .iterations = 1, .linearDamping = 0.5F});

    run(world, 480);
    const std::vector<math::Vec3> positions = positionsOf(curtain);
    float top = 0.0F;
    float bottom = 0.0F;
    for (std::size_t column = 0; column < 9; ++column) {
        top += positions[column].x / 9.0F;
        bottom += positions[32 * 9 + column].x / 9.0F;
    }

    EXPECT_LT(positions[32 * 9 + 4].y, 5.8F);
    EXPECT_LT(std::abs(bottom - top), 0.05F);
    EXPECT_NEAR(positions[9].x, -positions[17].x, 0.01F);
}

TEST_F(SoftBody3DTest, CatchesARigidBodyOnAClothPinnedAtItsCorners) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::cloth({.width = 2.0F, .height = 2.0F, .columns = 11, .rows = 11, .pin = SoftBodyShape3D::Cloth::Pin::Corners});
    EXPECT_EQ(settings.pinned, (std::vector<std::uint32_t>{0, 10, 110, 120}));
    settings.tetherStretch = 1.05F;
    const SoftBody3D trampoline = world.addSoftBody({.shape = make(settings), .position = {0.0F, 1.0F, 0.0F}, .rotation = flat, .iterations = 10, .linearDamping = 1.0F});
    const Body3D ball = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.25F}, .density = 50.0F}), .position = {0.0F, 2.0F, 0.0F}, .locks = {.x = true, .z = true}});

    // The cloth throws the ball up a few times before it rests, and it never lets the ball through. The ball moves up and down alone, since the solver relaxes the links of the cloth one after the other, which leans it by a few centimeters under the ball, and every bounce multiplies what the first one gives the ball to the side, with any friction.
    float lowest = ball.getPosition().y;
    for (int step = 0; step < 480; ++step) {
        world.step(kStep);
        lowest = std::min(lowest, ball.getPosition().y);
    }

    EXPECT_GT(lowest, 0.5F);
    EXPECT_LT(ball.getPosition().y, 1.25F);
    EXPECT_LT(positionsOf(trampoline)[60].y, 1.0F - 0.02F);

    // The queries of the world find rigid bodies alone, so a ray down through the cloth meets the ball.
    const math::Vec3 above = ball.getPosition() + math::Vec3{0.0F, 2.0F, 0.0F};
    const std::optional<RaycastHit3D> hit = world.raycast(math::Ray3D{above, {0.0F, -1.0F, 0.0F}, 10.0F});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->body, ball);
}

TEST_F(SoftBody3DTest, KeepsAnAttachedVertexOnItsMovingBody) {
    PhysicsWorld3D world({}, backend);
    SoftBody3D rope = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::rope({.from = {0.0F, 2.0F, 0.0F}, .to = {0.0F, 0.0F, 0.0F}, .segments = 10, .pinStart = false}))});
    Body3D hook = world.addBody({.type = Body3D::Type::Kinematic, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.2F, 0.2F, 0.2F}}}), .position = {0.0F, 2.1F, 0.0F}, .linearVelocity = {1.0F, 0.0F, 0.0F}});
    rope.attach(0, hook);
    EXPECT_TRUE(rope.isPinned(0));

    run(world, 60);
    const math::Vec3 held = positionsOf(rope)[0];
    EXPECT_NEAR(held.x, hook.getPosition().x, 0.02F);
    EXPECT_NEAR(held.y, 2.0F, 0.02F);
    EXPECT_GT(positionsOf(rope)[10].y, -0.1F);

    hook.remove();
    run(world, 30);
    const math::Vec3 left = positionsOf(rope)[0];
    run(world, 30);
    EXPECT_NEAR(math::Vec3::distance(positionsOf(rope)[0], left), 0.0F, 1.0e-4F);
    EXPECT_TRUE(rope.isPinned(0));
}

TEST_F(SoftBody3DTest, SleepsWhileItHangsFromABodyAtRest) {
    PhysicsWorld3D world({}, backend);
    SoftBody3D rope = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::rope({.from = {0.0F, 2.0F, 0.0F}, .to = {0.0F, 0.0F, 0.0F}, .segments = 10, .pinStart = false})), .linearDamping = 2.0F});
    Body3D hook = world.addBody({.type = Body3D::Type::Kinematic, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.2F, 0.2F, 0.2F}}}), .position = {0.0F, 2.1F, 0.0F}});
    rope.attach(0, hook);
    run(world, 600);
    EXPECT_FALSE(rope.isAwake());

    hook.setLinearVelocity({1.0F, 0.0F, 0.0F});
    run(world, 60);
    EXPECT_TRUE(rope.isAwake());
    EXPECT_NEAR(positionsOf(rope)[0].x, 1.0F, 0.02F);
}

TEST_F(SoftBody3DTest, MovesItsPinnedVerticesAndRefusesTheFreeOnes) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    SoftBody3D cloth = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::cloth({.columns = 5, .rows = 5, .pin = SoftBodyShape3D::Cloth::Pin::TopCorners}))});
    const std::array<std::uint32_t, 1> corner{4};
    const std::array<float, 3> target{1.0F, 0.5F, 0.0F};
    cloth.moveVertices(corner, target, 0.5F);
    run(world, 30);
    EXPECT_NEAR(math::Vec3::distance(positionsOf(cloth)[4], {1.0F, 0.5F, 0.0F}), 0.0F, 0.01F);

    const std::array<std::uint32_t, 1> free{12};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { cloth.moveVertices(free, target, 0.5F); }), "Only a pinned vertex of a 3D soft body moves to a target. Pin each vertex before it moves.");
    EXPECT_FALSE(refusal<std::out_of_range>([&] { cloth.setPinned(25, true); }).empty());

    cloth.setPinned(12, true);
    EXPECT_TRUE(cloth.isPinned(12));
    cloth.setPinned(4, false);
    EXPECT_FALSE(cloth.isPinned(4));
}

TEST_F(SoftBody3DTest, BlowsAHangingClothAlongTheWind) {
    PhysicsWorld3D world({}, backend);
    const SoftBody3D flag = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::cloth({.columns = 9, .rows = 9, .pin = SoftBodyShape3D::Cloth::Pin::TopEdge})), .position = {0.0F, 2.0F, 0.0F}});
    ForceField3D wind(world, {.kind = ForceField3D::Kind::Wind, .position = {0.0F, 2.0F, 0.0F}, .size = {4.0F, 4.0F, 4.0F}, .strength = 8.0F, .direction = {0.0F, 0.0F, 1.0F}, .airDrag = 2.0F});

    run(world, 120);
    float sum = 0.0F;
    const std::vector<math::Vec3> positions = positionsOf(flag);
    for (std::size_t column = 72; column < 81; ++column) {
        sum += positions[column].z;
    }

    EXPECT_GT(sum / 9.0F, 0.2F);
    EXPECT_GT(wind.getBodyCount(), 0U);
}

TEST_F(SoftBody3DTest, ReadsTheNormalsOfAFlatCloth) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const SoftBody3D cloth = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::cloth({.columns = 4, .rows = 4})), .position = {1.0F, 2.0F, 3.0F}});
    std::vector<float> normals(cloth.getVertexCount() * 3);
    cloth.readVertices(SoftBody3D::VertexData::Normal, normals);
    for (std::size_t index = 0; index < cloth.getVertexCount(); ++index) {
        EXPECT_NEAR(normals[index * 3 + 2], 1.0F, 1.0e-5F);
    }

    EXPECT_NEAR(positionsOf(cloth)[0].x, 0.5F, 1.0e-5F);
    EXPECT_NEAR(positionsOf(cloth)[0].y, 2.5F, 1.0e-5F);
    std::vector<float> few(3);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { cloth.readVertices(SoftBody3D::VertexData::Velocity, few); }), "The vertices of the 3D soft body take 48 floats, three for each vertex, and the values hold 3.");
}

TEST_F(SoftBody3DTest, SkinsAClothToTheJointsThatCarryIt) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::cloth({.columns = 3, .rows = 3});
    settings.inverseBinds = {math::Mat4::identity()};
    for (std::uint32_t vertex = 0; vertex < 9; ++vertex) {
        settings.skinned.push_back({.vertex = vertex, .weights = {{{.joint = 0, .weight = 1.0F}}}, .maxDistance = vertex < 3 ? 0.0F : 0.1F});
    }

    const std::shared_ptr<const SoftBodyShape3D> shape = make(settings);
    EXPECT_EQ(shape->getJointCount(), 1U);
    SoftBody3D cloth = world.addSoftBody({.shape = shape});
    const std::array<math::Mat4, 1> raised{math::Mat4::compose({0.0F, 1.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    cloth.skin(raised);
    EXPECT_NEAR(positionsOf(cloth)[0].y, 1.5F, 1.0e-4F);

    const std::array<math::Mat4, 1> moved{math::Mat4::compose({2.0F, 1.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    for (int step = 0; step < 60; ++step) {
        cloth.skin(moved);
        world.step(kStep);
    }

    EXPECT_NEAR(positionsOf(cloth)[0].x, 1.5F, 0.01F);
    EXPECT_NEAR(positionsOf(cloth)[8].x, 2.5F, 0.11F);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { cloth.skin({}); }), "The template of the 3D soft body skins its vertices to 1 joints, and the skin received 0 matrices.");

    std::array<math::Mat4, 1> broken{math::Mat4::identity()};
    broken[0].values[12] = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { cloth.skin(broken); }), "The matrices of the joints of a 3D soft body must hold finite numbers.");
}

TEST_F(SoftBody3DTest, RefusesTemplatesThatHoldNoSoftBody) {
    SoftBodyShape3D::Settings repeated{.vertices = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, .faces = {{0, 1, 1}}};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(make(repeated)); }), "The faces of a 3D soft body join different vertices, and one of them names a vertex twice.");

    SoftBodyShape3D::Settings far{.vertices = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, .edges = {{.first = 0, .second = 2}}};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(make(far)); }), "The edges of a 3D soft body name a vertex past the last of its 2 vertices.");

    SoftBodyShape3D::Settings untethered{.vertices = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, .tether = SoftBodyShape3D::Tether::Straight};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(make(untethered)); }), "A tether of a 3D soft body holds its vertices to its pinned vertices, so it needs a pinned vertex.");

    SoftBodyShape3D::Settings flatTetrahedron{.vertices = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}}, .tetrahedra = {{0, 1, 2, 3}}};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(make(flatTetrahedron)); }), "The tetrahedra of a 3D soft body hold a volume, and one of them lies flat.");
    EXPECT_FALSE(refusal<std::invalid_argument>([] { static_cast<void>(SoftBodyShape3D::Settings::cloth({.columns = 1})); }).empty());

    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addSoftBody({}); }), "A 3D soft body needs a template, the option \"shape\".");
}

TEST_F(SoftBody3DTest, InvalidatesItsHandleWithItselfAndItsWorld) {
    PhysicsWorld3D world({}, backend);
    const std::shared_ptr<const SoftBodyShape3D> shape = make(SoftBodyShape3D::Settings::rope({}));
    SoftBody3D rope = world.addSoftBody({.shape = shape});
    SoftBody3D other = world.addSoftBody({.shape = shape});
    std::vector<SoftBody3D> found;
    world.querySoftBodies({{-1.0F, -2.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, found);
    EXPECT_EQ(found.size(), 2U);

    rope.remove();
    EXPECT_FALSE(rope.isValid());
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(rope.getVolume()); }), "The 3D soft body was removed.");
    EXPECT_EQ(world.getStats().softBodies, 1);

    world.destroy();
    EXPECT_FALSE(other.isValid());
}

// Soft bodies with many awake vertices step on the workers of the world, and two runs of the same steps reach the same state.
TEST_F(SoftBody3DTest, StepsLargeClothOnTheWorkersAlikeInEveryRun) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    const std::shared_ptr<const SoftBodyShape3D> shape = make(SoftBodyShape3D::Settings::cloth({.width = 4.0F, .height = 4.0F, .columns = 41, .rows = 41, .pin = SoftBodyShape3D::Cloth::Pin::Corners}));
    std::vector<std::uint64_t> hashes;
    for (int attempt = 0; attempt < 2; ++attempt) {
        PhysicsWorld3D world({.threads = 4}, backend, &jobs);
        addFloor(world);
        world.addSoftBody({.shape = shape, .position = {0.0F, 2.0F, 0.0F}, .rotation = flat});
        world.addSoftBody({.shape = shape, .position = {6.0F, 2.0F, 0.0F}, .rotation = flat});
        world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.3F}, .density = 50.0F}), .position = {0.0F, 3.0F, 0.0F}});
        run(world, 60);
        EXPECT_EQ(world.getStats().stepThreads, 4);
        hashes.push_back(world.computeStateHash());
    }

    EXPECT_EQ(hashes[0], hashes[1]);
}

TEST_F(SoftBody3DTest, StepsAndReadsWithoutAllocating) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    SoftBody3D flag = world.addSoftBody({.shape = make(SoftBodyShape3D::Settings::cloth({.columns = 16, .rows = 16, .pin = SoftBodyShape3D::Cloth::Pin::LeftEdge})), .position = {0.0F, 2.0F, 0.0F}, .sleepEnabled = false});
    const Body3D pole = world.addBody({.type = Body3D::Type::Kinematic, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.1F, 2.0F, 0.1F}}}), .position = {-0.55F, 2.0F, 0.0F}, .linearVelocity = {0.0F, 0.0F, 0.2F}});
    flag.attach(0, pole);
    ForceField3D wind(world, {.kind = ForceField3D::Kind::Wind, .position = {0.0F, 2.0F, 0.0F}, .size = {6.0F, 6.0F, 6.0F}, .strength = 6.0F, .direction = {0.0F, 0.0F, 1.0F}});
    std::vector<float> values(flag.getVertexCount() * 3);
    run(world, 30);

    const test::AllocationTracker tracker;
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
        flag.readVertices(SoftBody3D::VertexData::Position, values);
        flag.readVertices(SoftBody3D::VertexData::Normal, values);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_GT(wind.getBodyCount(), 0U);
}

} // namespace haylen::physics3d
