#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/Raycast3D.hpp"
#include "haylen/3d/physics/ShapeCast3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/AllocationTracker.hpp"
#include "support/PhysicsQuery3DInputs.hpp"
#include "support/SchedulerPump.hpp"

namespace haylen::physics3d {

class PhysicsQuery3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr float kTolerance = 1.0e-4F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend->createShape({.geometry = std::move(geometry)});
    }

    // A floor whose top lies at zero, a hundred meters wide.
    Body3D addFloor(PhysicsWorld3D& world) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {100.0F, 1.0F, 100.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    }

    // A static crate of one meter whose center lies at the position.
    Body3D addCrate(PhysicsWorld3D& world, math::Vec3 position, CollisionFilter3D filter = {}) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = crate, .position = position, .filter = filter});
    }

    [[nodiscard]] static math::Ray3D down(math::Vec3 origin, float length = 20.0F) {
        return {.origin = origin, .direction = {0.0F, -1.0F, 0.0F}, .length = length};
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

    // The bytes of an input of `test::PhysicsQuery3DInputs`: the kind of the query and its floats.
    [[nodiscard]] static std::vector<std::uint8_t> bytesOf(std::uint8_t kind, std::initializer_list<float> values) {
        std::vector<std::uint8_t> bytes{kind};
        for (const float value : values) {
            const auto raw = std::bit_cast<std::array<std::uint8_t, sizeof(float)>>(value);
            bytes.insert(bytes.end(), raw.begin(), raw.end());
        }

        return bytes;
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    std::shared_ptr<const CollisionShape3D> crate = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
    std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.5F});
};

TEST_F(PhysicsQuery3DTest, FindsTheClosestSurfaceOfARayWithItsNormalDistanceAndFraction) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D box = addCrate(world, {0.0F, 2.0F, 0.0F});

    const std::optional<RaycastHit3D> hit = world.raycast(down({0.0F, 10.0F, 0.0F}));
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->body, box);
    EXPECT_NEAR(hit->hit.point.y, 2.5F, kTolerance);
    EXPECT_NEAR(hit->hit.distance, 7.5F, kTolerance);
    EXPECT_NEAR(hit->hit.fraction, 0.375F, kTolerance);
    EXPECT_NEAR(hit->hit.normal.y, 1.0F, kTolerance);
    EXPECT_FALSE(hit->shape);
}

// A ray measures the distance to a sphere exactly from any direction, so a laser that sweeps around it lands on its surface every time.
TEST_F(PhysicsQuery3DTest, HitsTheSurfaceOfASphereWhereGeometrySaysFromEveryDirection) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const math::Vec3 center{30.0F, -4.0F, 12.0F};
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Sphere{.radius = 2.0F}), .position = center});
    for (int step = 0; step < 64; ++step) {
        const float angle = static_cast<float>(step) * 0.0981747704F;
        const math::Vec3 origin = center + math::Vec3{std::cos(angle), 0.3F, std::sin(angle)} * 25.0F;
        const math::Vec3 offset = center + math::Vec3{0.0F, 0.5F, 0.0F} - origin;
        const std::optional<RaycastHit3D> hit = world.raycast({.origin = origin, .direction = offset.getNormalized(), .length = 50.0F});
        ASSERT_TRUE(hit);
        EXPECT_NEAR((hit->hit.point - center).getLength(), 2.0F, 1.0e-3F);
        EXPECT_NEAR((hit->hit.point - origin).getLength(), hit->hit.distance, 1.0e-3F);
        EXPECT_NEAR(math::Vec3::dot(hit->hit.normal, (hit->hit.point - center).getNormalized()), 1.0F, 1.0e-3F);
    }
}

TEST_F(PhysicsQuery3DTest, ReachesTheBodiesWithARayWithoutEndAndHitsNothingWithoutLength) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    addCrate(world, {0.0F, 2.0F, 0.0F});

    const std::optional<RaycastHit3D> endless = world.raycast(down({0.0F, 900.0F, 0.0F}, std::numeric_limits<float>::infinity()));
    ASSERT_TRUE(endless);
    EXPECT_NEAR(endless->hit.distance, 897.5F, 1.0e-2F);
    EXPECT_EQ(endless->hit.fraction, 0.0F);
    EXPECT_FALSE(world.raycast({.origin = {0.0F, 10.0F, 0.0F}, .direction = {0.0F, 1.0F, 0.0F}}));
    EXPECT_FALSE(world.raycast(down({0.0F, 2.0F, 0.0F}, 0.0F)));
}

TEST_F(PhysicsQuery3DTest, ListsEverySurfaceARayEntersFromItsStart) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    const Body3D box = addCrate(world, {0.0F, 2.0F, 0.0F});

    std::vector<RaycastHit3D> hits;
    world.raycastAll(down({0.0F, 10.0F, 0.0F}), hits);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].body, box);
    EXPECT_EQ(hits[1].body, floor);
    EXPECT_NEAR(hits[1].hit.distance, 10.0F, kTolerance);
    EXPECT_TRUE(world.raycastAny(down({0.0F, 10.0F, 0.0F})));
}

TEST_F(PhysicsQuery3DTest, FindsOnlyWhatTheMaskTakesSensorsWhenAskedAndNeverTheBodiesItIgnores) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    const Body3D box = addCrate(world, {0.0F, 2.0F, 0.0F}, {.category = 1U << 3});
    const Body3D zone = world.addBody({.type = Body3D::Type::Static, .shape = crate, .position = {0.0F, 5.0F, 0.0F}, .sensor = true});

    EXPECT_EQ(world.raycast(down({0.0F, 10.0F, 0.0F}))->body, box);
    EXPECT_EQ(world.raycast(down({0.0F, 10.0F, 0.0F}), {.mask = ~(1U << 3)})->body, floor);
    EXPECT_EQ(world.raycast(down({0.0F, 10.0F, 0.0F}), {.sensors = true})->body, zone);
    const std::vector<Body3D> ignored{box};
    EXPECT_EQ(world.raycast(down({0.0F, 10.0F, 0.0F}), {.ignore = ignored})->body, floor);
}

TEST_F(PhysicsQuery3DTest, NamesThePartOfACompoundThatARayHits) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const std::shared_ptr<const CollisionShape3D> chair = make(CollisionShape3D::StaticCompound{.children = {{.shape = crate, .position = {-2.0F, 0.0F, 0.0F}}, {.shape = crate, .position = {2.0F, 0.0F, 0.0F}}}});
    world.addBody({.type = Body3D::Type::Static, .shape = chair});

    const std::optional<RaycastHit3D> left = world.raycast(down({-2.0F, 5.0F, 0.0F}));
    const std::optional<RaycastHit3D> right = world.raycast(down({2.0F, 5.0F, 0.0F}));
    ASSERT_TRUE(left && right);
    EXPECT_EQ(left->shape, 0U);
    EXPECT_EQ(right->shape, 1U);
}

TEST_F(PhysicsQuery3DTest, CastsAShapeToTheFirstSurfaceAndHitsWhatItStartsInAtTheStart) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);

    const std::optional<RaycastHit3D> landing = world.castShape(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, -10.0F, 0.0F});
    ASSERT_TRUE(landing);
    EXPECT_EQ(landing->body, floor);
    EXPECT_NEAR(landing->hit.distance, 4.5F, 1.0e-3F);
    EXPECT_NEAR(landing->hit.fraction, 0.45F, 1.0e-3F);
    EXPECT_NEAR(landing->hit.normal.y, 1.0F, 1.0e-3F);
    EXPECT_NEAR(landing->hit.point.y, 0.0F, 1.0e-3F);

    const std::optional<RaycastHit3D> buried = world.castShape(*ball, {.position = {0.0F, 0.2F, 0.0F}}, {0.0F, -1.0F, 0.0F});
    ASSERT_TRUE(buried);
    EXPECT_EQ(buried->hit.fraction, 0.0F);
    EXPECT_FALSE(world.castShape(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {}));
    EXPECT_FALSE(world.castShape(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, 1.0F, 0.0F}));

    std::vector<RaycastHit3D> hits;
    addCrate(world, {0.0F, 2.0F, 0.0F});
    world.castShapeAll(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, -10.0F, 0.0F}, hits);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_LE(hits[0].hit.fraction, hits[1].hit.fraction);
    EXPECT_TRUE(world.castShapeAny(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, -10.0F, 0.0F}));
}

TEST_F(PhysicsQuery3DTest, MeasuresHowDeepAShapeOverlapsAndTheWayOut) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);

    std::vector<ShapeHit3D> hits;
    world.collideShape(*ball, {.position = {0.0F, 0.3F, 0.0F}}, hits);
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_EQ(hits[0].body, floor);
    EXPECT_NEAR(hits[0].depth, 0.2F, 1.0e-3F);
    EXPECT_NEAR(hits[0].normal.y, 1.0F, 1.0e-3F);

    std::vector<Body3D> bodies;
    world.overlapShape(*ball, {.position = {0.0F, 0.3F, 0.0F}}, bodies);
    EXPECT_EQ(bodies, std::vector<Body3D>{floor});
    world.overlapShape(*ball, {.position = {0.0F, 3.0F, 0.0F}}, bodies);
    EXPECT_TRUE(bodies.empty());
}

TEST_F(PhysicsQuery3DTest, FindsTheBodiesThatHoldAPointOrTouchASphereOrWhoseBoundsTouchABox) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D first = addCrate(world, {0.0F, 0.0F, 0.0F});
    const Body3D second = addCrate(world, {3.0F, 0.0F, 0.0F});
    const Body3D round = world.addBody({.type = Body3D::Type::Static, .shape = ball, .position = {10.0F, 0.0F, 0.0F}});

    std::vector<Body3D> bodies;
    world.queryPoint({0.2F, 0.2F, 0.2F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body3D>{first});
    world.querySphere({.center = {1.5F, 0.0F, 0.0F}, .radius = 1.1F}, bodies);
    EXPECT_EQ(bodies.size(), 2U);
    world.querySphere({.center = {0.0F, 0.0F, 0.0F}, .radius = 0.0F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body3D>{first});

    // The corner of the bounds of the sphere lies outside the sphere, which only the broad phase finds.
    world.queryBox({.min = {10.4F, 0.4F, 0.4F}, .max = {11.0F, 1.0F, 1.0F}}, bodies);
    EXPECT_EQ(bodies, std::vector<Body3D>{round});
    world.querySphere({.center = {10.7F, 0.7F, 0.7F}, .radius = 0.05F}, bodies);
    EXPECT_TRUE(bodies.empty());
    world.queryBox({.min = {-1.0F, -1.0F, -1.0F}, .max = {4.0F, 1.0F, 1.0F}}, bodies);
    EXPECT_EQ(bodies.size(), 2U);
    EXPECT_TRUE(second.isValid());
}

TEST_F(PhysicsQuery3DTest, RefusesValuesThatAQueryCannotTakeWithASentence) {
    PhysicsWorld3D world({}, backend);
    PhysicsWorld3D other({}, backend);
    const std::shared_ptr<const CollisionShape3D> floorMesh = make(CollisionShape3D::Plane{});
    const math::Ray3D crooked{.origin = {}, .direction = {0.0F, -2.0F, 0.0F}};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.raycast(crooked)); }), "The direction of the ray of a 3D physics query must have a length of one. Make the ray with \"ray3d\" of \"haylen.math\", which scales its direction.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.raycast(down({0.0F, 2.0e6F, 0.0F}))); }), "The origin of a 3D physics query must be a point of finite numbers within a thousand kilometers of the origin.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.raycast(down({}, std::nanf("")))); }), "The length of the ray of a 3D physics query must be a number of zero or more, or \"math.huge\" for a ray without end.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.castShape(*floorMesh, {}, {0.0F, -1.0F, 0.0F})); }), "A 3D physics query takes a shape with a volume, and a plane has none. Give the query a convex shape or a compound of convex shapes.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.castShape(*ball, {}, {0.0F, -3.0e6F, 0.0F})); }), "The motion of a shape of a 3D physics query must be a vector of finite numbers no longer than two thousand kilometers.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(world.castShape(*ball, {.rotation = {0.0F, 0.0F, 0.0F, 2.0F}}, {0.0F, -1.0F, 0.0F})); }), "The rotation of a 3D physics query must be a quaternion of length one.");

    std::vector<Body3D> bodies;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.queryBox({.min = {1.0F, 0.0F, 0.0F}, .max = {}}, bodies); }), "The box of a 3D physics query must have its smallest corner at or below its largest corner on every axis.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.querySphere({.center = {}, .radius = -1.0F}, bodies); }), "The radius of the sphere of a 3D physics query must be a number from 0 to a thousand kilometers.");
    const Body3D stranger = other.addBody({.type = Body3D::Type::Static, .shape = crate});
    const std::vector<Body3D> ignored{stranger};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.queryPoint({}, bodies, {.ignore = ignored}); }), "The bodies that a 3D physics query ignores must be live bodies of its world.");

    world.destroy();
    EXPECT_THROW(static_cast<void>(world.raycast(down({}))), std::logic_error);
}

// The queries reuse the lists they fill and the storage of the world, so a frame that asks again what it asked before allocates nothing.
TEST_F(PhysicsQuery3DTest, AnswersQueriesAgainWithoutAllocating) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D box = addCrate(world, {0.0F, 2.0F, 0.0F});
    std::vector<RaycastHit3D> hits;
    std::vector<ShapeHit3D> overlaps;
    std::vector<Body3D> bodies;
    const std::vector<Body3D> ignored{box};
    RayBatch3D batch;
    batch.resize(16);
    for (std::size_t index = 0; index < batch.size(); ++index) {
        batch.setRay(index, down({static_cast<float>(index) * 0.1F, 10.0F, 0.0F}));
    }

    // clang-format off
    const auto ask = [&] {
        static_cast<void>(world.raycast(down({0.0F, 10.0F, 0.0F}), {.ignore = ignored}));
        world.raycastAll(down({0.0F, 10.0F, 0.0F}), hits);
        static_cast<void>(world.castShape(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, -10.0F, 0.0F}));
        world.castShapeAll(*ball, {.position = {0.0F, 5.0F, 0.0F}}, {0.0F, -10.0F, 0.0F}, hits);
        world.collideShape(*ball, {.position = {0.0F, 0.3F, 0.0F}}, overlaps);
        world.overlapShape(*ball, {.position = {0.0F, 0.3F, 0.0F}}, bodies);
        world.queryPoint({0.0F, 2.0F, 0.0F}, bodies);
        world.querySphere({.center = {0.0F, 2.0F, 0.0F}, .radius = 1.0F}, bodies);
        world.queryBox({.min = {-1.0F, -1.0F, -1.0F}, .max = {1.0F, 3.0F, 1.0F}}, bodies);
        world.raycastBatch(batch);
    };
    // clang-format on
    ask();

    const test::AllocationTracker tracker;
    ask();
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(PhysicsQuery3DTest, CastsABatchOfRaysAndMovesThemThroughFloats) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    PhysicsWorld3D world({}, backend, &jobs);
    addFloor(world);
    addCrate(world, {0.0F, 2.0F, 0.0F});

    RayBatch3D batch;
    batch.resize(1000);
    std::vector<float> rays(batch.size() * RayBatch3D::kRayFloats);
    for (std::size_t index = 0; index < batch.size(); ++index) {
        const float x = static_cast<float>(index % 100) * 0.04F - 2.0F;
        const float values[] = {x, 10.0F, 0.0F, 0.0F, -1.0F, 0.0F, 20.0F};
        std::copy(std::begin(values), std::end(values), rays.begin() + static_cast<std::ptrdiff_t>(index * RayBatch3D::kRayFloats));
    }

    batch.writeRays(rays);
    world.raycastBatch(batch);
    std::vector<float> hits(batch.size() * RayBatch3D::kHitFloats);
    batch.readHits(hits);
    for (std::size_t index = 0; index < batch.size(); ++index) {
        const float x = batch.getRay(index).origin.x;
        const float expected = std::abs(x) <= 0.5F ? 7.5F : 10.0F;
        ASSERT_EQ(hits[index * RayBatch3D::kHitFloats], 1.0F);
        EXPECT_NEAR(hits[index * RayBatch3D::kHitFloats + 1], expected, kTolerance);
        EXPECT_NEAR(batch.getHit(index)->hit.distance, expected, kTolerance);
    }

    EXPECT_EQ(refusal<std::invalid_argument>([&] { batch.writeRays(std::vector<float>(6)); }), "The rays of a ray batch take seven floats for each ray: the origin, the direction and the length.");
    EXPECT_EQ(refusal<std::length_error>([&] { batch.resize(RayBatch3D::kMaxRays + 1); }), "A ray batch holds at most 1048576 rays.");
}

// The end of the owner of a batch drops the answer alone, so the batch still ends its cast and takes changes again.
TEST_F(PhysicsQuery3DTest, DropsTheAnswerOfABatchWhoseOwnerEnded) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    PhysicsWorld3D world({}, backend, &jobs);
    addFloor(world);
    auto batch = std::make_shared<RayBatch3D>();
    batch->resize(1);
    batch->setRay(0, down({0.0F, 10.0F, 0.0F}));

    bool answered = false;
    core::LifetimeSource owner;
    world.raycastBatchAsync(batch, {}, [&answered] { answered = true; }, owner.getLifetime());
    owner.end();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&batch] { return !batch->isCasting(); }));
    EXPECT_FALSE(answered);
    EXPECT_TRUE(batch->getHit(0));
}

// A batch in the background reads the world while frames go on, and a call that changes the world first ends those reads, so the batch sees the world as it was when it began.
TEST_F(PhysicsQuery3DTest, CastsABatchInTheBackgroundThatAChangeOfTheWorldWaitsFor) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    PhysicsWorld3D world({}, backend, &jobs);
    addFloor(world);
    Body3D box = addCrate(world, {0.0F, 2.0F, 0.0F});

    auto batch = std::make_shared<RayBatch3D>();
    batch->resize(4000);
    for (std::size_t index = 0; index < batch->size(); ++index) {
        batch->setRay(index, down({0.0F, 10.0F, 0.0F}));
    }

    bool done = false;
    world.raycastBatchAsync(batch, {}, [&done] { done = true; });
    EXPECT_TRUE(batch->isCasting());
    EXPECT_EQ(refusal<std::logic_error>([&] { batch->setRay(0, down({})); }), "A 3D physics world casts the ray batch now, so it takes no change until the cast ends.");
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(batch->getHit(0)); }), "A 3D physics world casts the ray batch now, so its hits are ready once the cast ends.");
    box.remove();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&done] { return done; }));

    EXPECT_FALSE(batch->isCasting());
    for (std::size_t index = 0; index < batch->size(); ++index) {
        ASSERT_TRUE(batch->getHit(index));
        EXPECT_NEAR(batch->getHit(index)->hit.distance, 7.5F, kTolerance);
    }

    PhysicsWorld3D lonely({}, backend);
    EXPECT_EQ(refusal<std::logic_error>([&] { lonely.raycastBatchAsync(batch, {}, [] {}); }), "A 3D physics world casts a ray batch in the background only with the job system of the engine.");
}

TEST_F(PhysicsQuery3DTest, KeepsTheHitOfARayCastAfterEveryStepAndMovesItWithItsBody) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    Body3D walker = world.addBody({.type = Body3D::Type::Kinematic, .shape = crate, .position = {0.0F, 3.0F, 0.0F}});
    Raycast3D feet(world, {.body = walker, .origin = {0.0F, -0.5F, 0.0F}, .length = 10.0F});
    EXPECT_FALSE(feet.getHit());

    world.step(kStep);
    ASSERT_TRUE(feet.getHit());
    EXPECT_EQ(feet.getHit()->body, floor);
    EXPECT_NEAR(feet.getHit()->hit.distance, 2.5F, 1.0e-3F);

    walker.setPosition({0.0F, 6.0F, 0.0F});
    feet.update();
    EXPECT_NEAR(feet.getHit()->hit.distance, 5.5F, 1.0e-3F);
    feet.setLength(1.0F);
    world.step(kStep);
    EXPECT_FALSE(feet.getHit());

    EXPECT_EQ(refusal<std::invalid_argument>([&] { feet.setDirection({}); }), "The direction of a ray cast must be a vector of finite numbers that is not zero.");

    // The body may end inside a step, such as a crate that shatters, so the steps go on and only the app that casts again hears of it.
    feet.setLength(10.0F);
    world.step(kStep);
    ASSERT_TRUE(feet.getHit());
    walker.remove();
    world.step(kStep);
    EXPECT_FALSE(feet.getHit());
    EXPECT_EQ(refusal<std::logic_error>([&] { feet.update(); }), "The body that a ray cast moves with was removed. Remove the ray cast with its body.");
}

TEST_F(PhysicsQuery3DTest, KeepsTheHitOfAShapeCastAfterEveryStep) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    ShapeCast3D probe(world, {.shape = ball, .position = {0.0F, 5.0F, 0.0F}, .motion = {0.0F, -10.0F, 0.0F}});

    world.step(kStep);
    ASSERT_TRUE(probe.getHit());
    EXPECT_EQ(probe.getHit()->body, floor);
    EXPECT_NEAR(probe.getHit()->hit.distance, 4.5F, 1.0e-3F);

    probe.setEnabled(false);
    world.step(kStep);
    EXPECT_FALSE(probe.getHit());
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ShapeCast3D(world, {})); }), "A shape cast needs a shape.");
}

TEST_F(PhysicsQuery3DTest, KeepsCastingOnceABodyThatItIgnoresIsGone) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    Body3D guard = world.addBody({.type = Body3D::Type::Static, .shape = crate, .position = {0.0F, 2.0F, 0.0F}});
    Raycast3D ray(world, {.origin = {0.0F, 5.0F, 0.0F}, .length = 10.0F, .ignore = {guard}});
    ShapeCast3D probe(world, {.shape = ball, .position = {0.0F, 5.0F, 0.0F}, .motion = {0.0F, -10.0F, 0.0F}, .ignore = {guard}});
    guard.remove();
    world.step(kStep);
    ASSERT_TRUE(ray.getHit());
    EXPECT_EQ(ray.getHit()->body, floor);
    ASSERT_TRUE(probe.getHit());
    EXPECT_EQ(probe.getHit()->body, floor);
    EXPECT_TRUE(ray.getOptions().ignore.empty());
}

// The values that a script could hand a query either reach the backend as a query it answers or meet a sentence, and never a trap of the physics.
TEST_F(PhysicsQuery3DTest, AnswersOrRefusesHostileQueriesWithASentence) {
    const float infinity = std::numeric_limits<float>::infinity();
    const float notANumber = std::numeric_limits<float>::quiet_NaN();

    EXPECT_FALSE(test::PhysicsQuery3DInputs::run(bytesOf(0, {0.0F, 30.0F, 0.0F, 0.0F, -1.0F, 0.0F, infinity})));
    EXPECT_FALSE(test::PhysicsQuery3DInputs::run(bytesOf(2, {-1.0e6F, 1.0e6F, -1.0e6F, 1.0F, -1.0F, 1.0F, 3.0e38F})));
    EXPECT_FALSE(test::PhysicsQuery3DInputs::run(bytesOf(3 + 8, {0.0F, 10.0F, 0.0F, 0.0F, -2.0e6F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F})));
    EXPECT_FALSE(test::PhysicsQuery3DInputs::run(bytesOf(5 + 48, {-20.0F, 0.0F, -20.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F})));
    EXPECT_FALSE(test::PhysicsQuery3DInputs::run(bytesOf(6 + 128, {0.0F, 6.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0e6F})));
    EXPECT_EQ(test::PhysicsQuery3DInputs::run(bytesOf(0, {notANumber, 0.0F, 0.0F, 0.0F, -1.0F, 0.0F, 1.0F})), "The origin of a 3D physics query must be a point of finite numbers within a thousand kilometers of the origin.");
    EXPECT_EQ(test::PhysicsQuery3DInputs::run(bytesOf(1, {0.0F, 0.0F, 0.0F, infinity, 0.0F, 0.0F, 1.0F})), "The direction of the ray of a 3D physics query must have a length of one. Make the ray with \"ray3d\" of \"haylen.math\", which scales its direction.");
    EXPECT_EQ(test::PhysicsQuery3DInputs::run(bytesOf(3 + 40, {0.0F, 10.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F})), "A 3D physics query takes a shape with a volume, and a plane has none. Give the query a convex shape or a compound of convex shapes.");
    EXPECT_EQ(test::PhysicsQuery3DInputs::run(bytesOf(4, {0.0F, 10.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F})), "The rotation of a 3D physics query must be a quaternion of length one.");
    EXPECT_EQ(test::PhysicsQuery3DInputs::run(bytesOf(7, {1.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F})), "The box of a 3D physics query must have its smallest corner at or below its largest corner on every axis.");
}

} // namespace haylen::physics3d
