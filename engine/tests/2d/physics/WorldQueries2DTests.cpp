#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RayDebugDraw2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Raycast2D.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/Physics2DHelper.hpp"
#include "support/SchedulerPump.hpp"

namespace haylen::physics2d {

class WorldQueries2DTest : public ::testing::Test {
  protected:
    // Three thin posts along x at 100, 200 and 300, whose categories are 1, 2 and 1, and two mirrors of the category 4 at x = -400 and x = 400.
    struct Range {
        std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
        PhysicsWorld2D world;
        std::vector<Body2D> posts;
        Body2D leftMirror;
        Body2D rightMirror;

        explicit Range(core::JobSystem* jobs = nullptr) : world({.gravity = {}}, backend, jobs) {
            const std::shared_ptr<const CollisionShape2D> post = CollisionShape2D::make(CollisionShape2D::Box{{10.0F, 100.0F}});
            for (int index = 0; index < 3; ++index) {
                const CollisionFilter2D filter{.category = index == 1 ? 2U : 1U};
                posts.push_back(world.addBody({.type = Body2D::Type::Static, .shape = post, .filter = filter, .position = {100.0F * static_cast<float>(index + 1), 0.0F}}));
            }

            const std::shared_ptr<const CollisionShape2D> mirror = CollisionShape2D::make(CollisionShape2D::Box{{10.0F, 1000.0F}});
            leftMirror = world.addBody({.type = Body2D::Type::Static, .shape = mirror, .filter = {.category = 4}, .position = {-400.0F, 0.0F}});
            rightMirror = world.addBody({.type = Body2D::Type::Static, .shape = mirror, .filter = {.category = 4}, .position = {400.0F, 0.0F}});
        }
    };

    static constexpr float kTolerance = 0.5F;

    // The ray along x through every post to the right mirror.
    static constexpr math::Ray2D kAcross{.origin = {}, .direction = {1.0F, 0.0F}, .length = 1000.0F};

    // Returns the message of the exception of the type that the call throws, or an empty text when it throws none.
    template <typename Error, typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const Error& error) {
            return error.what();
        }

        return {};
    }

    // Casts five hundred rays of a fan of slopes in one batch, checks every hit against the same ray cast alone and returns the number of hits.
    static std::size_t castLikeOneByOne(Range& range) {
        RayBatch2D batch;
        batch.resize(500);
        for (std::size_t index = 0; index < batch.size(); ++index) {
            const float y = static_cast<float>(index) - 250.0F;
            batch.setRay(index, math::Ray2D::between({0.0F, y}, {1000.0F, y * 0.5F}));
        }

        range.world.raycastBatch(batch);
        std::size_t hits = 0;
        for (std::size_t index = 0; index < batch.size(); ++index) {
            const std::optional<RaycastHit2D>& hit = batch.getHit(index);
            const std::optional<RaycastHit2D> expected = range.world.raycast(batch.getRay(index));
            EXPECT_EQ(hit.has_value(), expected.has_value());
            if (hit && expected) {
                EXPECT_EQ(hit->body, expected->body);
                EXPECT_EQ(hit->hit.point, expected->hit.point);
                ++hits;
            }
        }

        return hits;
    }
};

TEST_F(WorldQueries2DTest, FindsTheClosestHitAnyHitAndEveryHitInOrder) {
    Range range;

    const std::optional<RaycastHit2D> closest = range.world.raycast(kAcross);
    ASSERT_TRUE(closest.has_value());
    EXPECT_EQ(closest->body, range.posts[0]);
    EXPECT_EQ(closest->shape, std::nullopt);
    EXPECT_NEAR(closest->hit.point.x, 95.0F, 0.1F);
    EXPECT_NEAR(closest->hit.normal.x, -1.0F, 1e-4F);
    EXPECT_NEAR(closest->hit.fraction, 0.095F, 1e-4F);
    EXPECT_NEAR(closest->hit.distance, 95.0F, 0.1F);

    std::vector<RaycastHit2D> hits;
    range.world.raycastAll(kAcross, hits);
    ASSERT_EQ(hits.size(), 4U);
    EXPECT_EQ(hits[0].body, range.posts[0]);
    EXPECT_EQ(hits[1].body, range.posts[1]);
    EXPECT_EQ(hits[2].body, range.posts[2]);
    EXPECT_EQ(hits[3].body, range.rightMirror);

    // Any hit answers a line of sight, which the mask can look through.
    EXPECT_TRUE(range.world.raycastAny(kAcross).has_value());
    EXPECT_FALSE(range.world.raycastAny(math::Ray2D::between({0.0F, 200.0F}, {300.0F, 200.0F})).has_value());
    EXPECT_FALSE(range.world.raycastAny(math::Ray2D::between({0.0F, 0.0F}, {300.0F, 0.0F}), {.mask = 4}).has_value());

    // A ray without end measures how far it went but no share of its length, and a ray of length zero hits nothing.
    const RaycastHit2D open = test::Physics2DHelper::requireHit(range.world.raycast({.origin = {1000.0F, 0.0F}, .direction = {-1.0F, 0.0F}}));
    EXPECT_EQ(open.body, range.rightMirror);
    EXPECT_NEAR(open.hit.distance, 595.0F, kTolerance);
    EXPECT_EQ(open.hit.fraction, 0.0F);
    EXPECT_FALSE(range.world.raycast({.origin = {}, .direction = {1.0F, 0.0F}, .length = 0.0F}).has_value());
}

// The mask, the sensors and the bodies to ignore pick what a query sees, whatever the parts collide with themselves.
TEST_F(WorldQueries2DTest, FindsWhatTheMaskTakesSensorsWhenAskedAndNoBodyItIgnores) {
    Range range;
    const Body2D zone = range.world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 100.0F}}), .sensor = true, .position = {50.0F, 0.0F}});

    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross)).body, range.posts[0]);
    const RaycastHit2D sensed = test::Physics2DHelper::requireHit(range.world.raycast(kAcross, {.sensors = true}));
    EXPECT_EQ(sensed.body, zone);
    EXPECT_NEAR(sensed.hit.point.x, 40.0F, 0.1F);
    std::vector<RaycastHit2D> hits;
    range.world.raycastAll(kAcross, hits, {.sensors = true});
    EXPECT_EQ(hits.size(), 5U);

    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross, {.mask = 2})).body, range.posts[1]);
    const std::vector<Body2D> near{range.posts[0], range.posts[1]};
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross, {.ignore = near})).body, range.posts[2]);
    const std::vector<Body2D> middle{range.posts[1]};
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross, {.mask = 6, .ignore = middle})).body, range.rightMirror);

    // A part that collides with nothing still answers queries, such as a decoration under a finger.
    range.posts[0].setFilter({.category = 1, .mask = 0});
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross)).body, range.posts[0]);
    std::vector<Body2D> bodies;
    range.world.queryPoint({100.0F, 0.0F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body2D>{range.posts[0]});

    // The mask of a query follows the category that a body changes to.
    range.posts[2].setFilter({.category = 8});
    EXPECT_EQ(range.posts[2].getFilter().category, 8U);
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross, {.mask = 8})).body, range.posts[2]);
    EXPECT_FALSE(range.world.raycast(kAcross, {.mask = 16}).has_value());

    // A ray that starts inside a body passes out of it.
    const RaycastHit2D outward = test::Physics2DHelper::requireHit(range.world.raycast(math::Ray2D::between({100.0F, 0.0F}, {1000.0F, 0.0F})));
    EXPECT_EQ(outward.body, range.posts[1]);
    EXPECT_NEAR(outward.hit.distance, 95.0F, kTolerance);
}

// The function `accept` sees the hits in order from the start, and it may cast again while it decides.
TEST_F(WorldQueries2DTest, AcceptsHitsInOrderFromTheStart) {
    Range range;

    std::vector<float> offered;
    // clang-format off
    const PhysicsQueryFilter2D mirrors{.accept = [&offered](const RaycastHit2D& hit) {
        offered.push_back(hit.hit.point.x);
        return hit.body.getFilter().category == 4;
    }};
    // clang-format on
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.raycast(kAcross, mirrors)).body, range.rightMirror);
    ASSERT_EQ(offered.size(), 4U);
    for (std::size_t index = 1; index < offered.size(); ++index) {
        EXPECT_LT(offered[index - 1], offered[index]);
    }

    std::vector<RaycastHit2D> hits;
    range.world.raycastAll(kAcross, hits, mirrors);
    EXPECT_EQ(hits.size(), 1U);
    const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{10.0F});
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.castShape(*ball, {}, {500.0F, 0.0F}, mirrors)).body, range.rightMirror);

    // Each hit counts the bodies behind it with a cast of its own, and only hits with two bodies behind pass.
    std::vector<RaycastHit2D> behind;
    // clang-format off
    const PhysicsQueryFilter2D crowded{.accept = [&range, &behind](const RaycastHit2D& hit) {
        range.world.raycastAll(math::Ray2D::between(hit.hit.point + math::Vec2{20.0F, 0.0F}, {1000.0F, 0.0F}), behind);
        return behind.size() >= 2;
    }};
    // clang-format on
    range.world.raycastAll(kAcross, hits, crowded);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].body, range.posts[0]);
    EXPECT_EQ(hits[1].body, range.posts[1]);
}

TEST_F(WorldQueries2DTest, SweepsShapesUntilTheyTouch) {
    Range range;
    const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{10.0F});
    const std::shared_ptr<const CollisionShape2D> crate = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 20.0F}});
    const std::shared_ptr<const CollisionShape2D> pill = CollisionShape2D::make(CollisionShape2D::Capsule{{-20.0F, 0.0F}, {20.0F, 0.0F}, 5.0F});
    const std::shared_ptr<const CollisionShape2D> wedge = CollisionShape2D::make(CollisionShape2D::Polygon{{{0.0F, -10.0F}, {30.0F, 0.0F}, {0.0F, 10.0F}}});
    const math::Vec2 motion{500.0F, 0.0F};

    const RaycastHit2D first = test::Physics2DHelper::requireHit(range.world.castShape(*ball, {}, motion));
    EXPECT_EQ(first.body, range.posts[0]);
    EXPECT_NEAR(first.hit.distance, 85.0F, kTolerance);
    EXPECT_NEAR(first.hit.fraction, 0.17F, 1e-3F);
    EXPECT_NEAR(first.hit.normal.x, -1.0F, 1e-3F);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(range.world.castShape(*crate, {}, motion)).hit.distance, 75.0F, kTolerance);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(range.world.castShape(*crate, {.rotation = std::numbers::pi_v<float> * 0.5F}, motion)).hit.distance, 85.0F, kTolerance);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(range.world.castShape(*pill, {}, motion)).hit.distance, 70.0F, kTolerance);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(range.world.castShape(*wedge, {}, motion)).hit.distance, 65.0F, kTolerance);
    EXPECT_EQ(test::Physics2DHelper::requireHit(range.world.castShape(*ball, {}, motion, {.mask = 2})).body, range.posts[1]);

    // A shape that passes over hits nothing, one that starts inside hits at once without a normal, and one that stays still hits nothing.
    EXPECT_FALSE(range.world.castShape(*ball, {.position = {0.0F, 200.0F}}, {300.0F, 0.0F}).has_value());
    const RaycastHit2D inside = test::Physics2DHelper::requireHit(range.world.castShape(*ball, {.position = {100.0F, 0.0F}}, {10.0F, 0.0F}));
    EXPECT_EQ(inside.body, range.posts[0]);
    EXPECT_EQ(inside.hit.fraction, 0.0F);
    EXPECT_TRUE(inside.hit.normal.isZero());
    EXPECT_FALSE(range.world.castShape(*ball, {}, {}).has_value());

    EXPECT_TRUE(range.world.castShapeAny(*ball, {}, motion).has_value());
    EXPECT_FALSE(range.world.castShapeAny(*ball, {}, {300.0F, 0.0F}, {.mask = 4}).has_value());
    std::vector<RaycastHit2D> hits;
    range.world.castShapeAll(*ball, {}, motion, hits);
    ASSERT_EQ(hits.size(), 4U);
    EXPECT_EQ(hits[2].body, range.posts[2]);
    EXPECT_EQ(hits[3].body, range.rightMirror);
    EXPECT_NEAR(hits[3].hit.distance, 385.0F, kTolerance);
}

TEST_F(WorldQueries2DTest, FindsTheBodiesThatShapesPointsAndAreasTouch) {
    Range range;
    const std::shared_ptr<const CollisionShape2D> swing = CollisionShape2D::make(CollisionShape2D::Box{{220.0F, 20.0F}});
    std::vector<Body2D> bodies;

    range.world.overlapShape(*swing, {.position = {200.0F, 0.0F}}, bodies);
    EXPECT_EQ(bodies.size(), 3U);
    range.world.overlapShape(*swing, {.position = {200.0F, 0.0F}, .rotation = std::numbers::pi_v<float> * 0.5F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body2D>{range.posts[1]});

    range.world.queryPoint({100.0F, 0.0F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body2D>{range.posts[0]});
    range.world.queryCircle({.center = {200.0F, 0.0F}, .radius = 10.0F}, bodies);
    EXPECT_EQ(bodies, std::vector<Body2D>{range.posts[1]});
    range.world.queryRect({90.0F, -10.0F, 220.0F, 20.0F}, bodies);
    EXPECT_EQ(bodies.size(), 3U);

    // A pick puts the body that holds the point first and the others nearest first.
    range.world.pick({240.0F, 0.0F}, 60.0F, bodies);
    EXPECT_EQ(bodies, (std::vector<Body2D>{range.posts[1], range.posts[2]}));
    range.world.pick({202.0F, 0.0F}, 100.0F, bodies);
    EXPECT_EQ(bodies, (std::vector<Body2D>{range.posts[1], range.posts[2], range.posts[0]}));
    range.world.pick({150.0F, 0.0F}, 0.0F, bodies);
    EXPECT_TRUE(bodies.empty());
}

// The bounces and fans of `math::Raycast2D` cast through a world, which reflects a laser between its mirrors.
TEST_F(WorldQueries2DTest, BouncesAndFansRaysThroughTheWorld) {
    Range range;
    const PhysicsQueryFilter2D mirrors{.mask = 4};
    std::vector<Body2D> struck;
    // clang-format off
    const auto cast = [&range, &mirrors, &struck](const math::Ray2D& ray) -> std::optional<math::RayHit2D> {
        const std::optional<RaycastHit2D> hit = range.world.raycast(ray, mirrors);
        if (!hit) {
            return std::nullopt;
        }

        struck.push_back(hit->body);
        return hit->hit;
    };
    // clang-format on

    std::vector<math::RayHit2D> hits;
    const math::Ray2D last = math::Raycast2D::bounce(math::Ray2D{{0.0F, 50.0F}, {1.0F, 0.0F}, 5000.0F}, 3, cast, hits);
    ASSERT_EQ(hits.size(), 4U);
    EXPECT_EQ(struck, (std::vector<Body2D>{range.rightMirror, range.leftMirror, range.rightMirror, range.leftMirror}));
    EXPECT_NEAR(hits[1].distance, 790.0F, kTolerance);
    EXPECT_NEAR(last.getEndPoint().x, -395.0F, kTolerance);
    const math::Ray2D open = math::Raycast2D::bounce(math::Ray2D{{0.0F, 50.0F}, {1.0F, 0.0F}, 1000.0F}, 5, cast, hits);
    EXPECT_EQ(hits.size(), 1U);
    EXPECT_NEAR(open.getEndPoint().x, -210.0F, kTolerance);

    std::vector<std::optional<RaycastHit2D>> fan;
    // clang-format off
    math::Raycast2D::fan({}, 0.0F, std::numbers::pi_v<float>, 5, 1000.0F, [&range, &mirrors](const math::Ray2D& ray) {
        return range.world.raycast(ray, mirrors);
    }, fan);
    // clang-format on
    ASSERT_EQ(fan.size(), 5U);
    EXPECT_FALSE(fan[0].has_value());
    EXPECT_EQ(test::Physics2DHelper::requireHit(fan[1]).body, range.rightMirror);
    EXPECT_EQ(test::Physics2DHelper::requireHit(fan[2]).body, range.rightMirror);
    EXPECT_FALSE(fan[4].has_value());
}

TEST_F(WorldQueries2DTest, CastsBatchesOnTheJobSystemLikeOneByOne) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    Range threaded(&jobs);
    EXPECT_GT(castLikeOneByOne(threaded), 100U);
    Range single;
    EXPECT_GT(castLikeOneByOne(single), 100U);

    RayBatch2D batch;
    batch.resize(2);
    const std::array<float, 10> rays{0.0F, 0.0F, 1.0F, 0.0F, 1000.0F, 0.0F, 200.0F, 1.0F, 0.0F, 300.0F};
    batch.writeRays(rays);
    single.world.raycastBatch(batch, {.mask = 4});
    EXPECT_EQ(test::Physics2DHelper::requireHit(batch.getHit(0)).body, single.rightMirror);
    single.world.raycastBatch(batch);
    std::array<float, 12> hits{};
    batch.readHits(hits);
    EXPECT_EQ(hits[0], 1.0F);
    EXPECT_NEAR(hits[1], 95.0F, 0.1F);
    EXPECT_NEAR(hits[2], 95.0F, 0.1F);
    EXPECT_NEAR(hits[4], -1.0F, 1e-4F);
    EXPECT_EQ(hits[6], 0.0F);

    EXPECT_EQ(refusal<std::invalid_argument>([&] { batch.writeRays(std::span<const float>(rays).first(9)); }), "The rays of a ray batch take five floats for each ray: the origin, the direction and the length.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { batch.readHits(std::span<float>(hits).first(11)); }), "The hits of a ray batch take six floats for each ray: whether it hit, the distance, the point and the normal.");
    EXPECT_EQ(refusal<std::out_of_range>([&] { static_cast<void>(batch.getRay(2)); }), "The ray batch holds no ray at that index.");
    EXPECT_EQ(refusal<std::out_of_range>([&] { batch.setRay(2, kAcross); }), "The ray batch holds no ray at that index.");
    EXPECT_EQ(refusal<std::length_error>([&] { batch.resize(RayBatch2D::kMaxRays + 1); }), "A ray batch holds at most 1048576 rays.");
}

// The end of the owner of a batch drops the answer alone, so the batch still ends its cast and takes changes again.
TEST_F(WorldQueries2DTest, DropsTheAnswerOfABatchWhoseOwnerEnded) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    Range range(&jobs);
    auto batch = std::make_shared<RayBatch2D>();
    batch->resize(1);
    batch->setRay(0, kAcross);

    bool answered = false;
    core::LifetimeSource owner;
    range.world.raycastBatchAsync(batch, {}, [&answered] { answered = true; }, owner.getLifetime());
    owner.end();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&batch] { return !batch->isCasting(); }));
    EXPECT_FALSE(answered);
    EXPECT_TRUE(batch->getHit(0));
}

TEST_F(WorldQueries2DTest, CastsABatchInTheBackgroundThatAChangeOfTheWorldWaitsFor) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    Range range(&jobs);
    auto batch = std::make_shared<RayBatch2D>();
    batch->resize(4000);
    for (std::size_t index = 0; index < batch->size(); ++index) {
        batch->setRay(index, kAcross);
    }

    bool done = false;
    range.world.raycastBatchAsync(batch, {}, [&done] { done = true; });
    EXPECT_TRUE(batch->isCasting());
    EXPECT_EQ(refusal<std::logic_error>([&] { batch->setRay(0, kAcross); }), "A 2D physics world casts the ray batch now, so it takes no change until the cast ends.");
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(batch->getHit(0)); }), "A 2D physics world casts the ray batch now, so its hits are ready once the cast ends.");

    // The first post goes only once every ray was cast, so every ray still hits it.
    range.posts[0].remove();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&done] { return done; }));
    EXPECT_FALSE(batch->isCasting());
    for (std::size_t index = 0; index < batch->size(); ++index) {
        EXPECT_NEAR(test::Physics2DHelper::requireHit(batch->getHit(index)).hit.distance, 95.0F, kTolerance);
    }

    // An empty batch ends at once, and a world without the job system casts no batch in the background.
    auto empty = std::make_shared<RayBatch2D>();
    bool emptyDone = false;
    range.world.raycastBatchAsync(empty, {}, [&emptyDone] { emptyDone = true; });
    EXPECT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&emptyDone] { return emptyDone; }));
    Range lonely;
    EXPECT_EQ(refusal<std::logic_error>([&] { lonely.world.raycastBatchAsync(batch, {}, [] {}); }), "A 2D physics world casts a ray batch in the background only with the job system of the engine.");
}

TEST_F(WorldQueries2DTest, RefusesValuesOutOfTheirRange) {
    Range range;
    PhysicsWorld2D other({.gravity = {}}, range.backend);
    const std::array<Body2D, 1> strangers{other.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Circle{1.0F})})};
    const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{10.0F});
    std::vector<Body2D> bodies;

    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(range.world.raycast({.origin = {}, .direction = {2.0F, 0.0F}, .length = 10.0F})); }), "The direction of the ray of a 2D physics query must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(range.world.raycast({.origin = {1.0e7F, 0.0F}, .direction = {1.0F, 0.0F}, .length = 10.0F})); }), "The origin of a 2D physics query must be a point of finite numbers within the hundred kilometers around the origin that a 2D world holds.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(range.world.raycast({.origin = {}, .direction = {1.0F, 0.0F}, .length = -1.0F})); }), "The length of the ray of a 2D physics query must be a number of zero or more, or \"math.huge\" for a ray without end.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(range.world.castShape(*ball, {.rotation = std::numeric_limits<float>::quiet_NaN()}, {1.0F, 0.0F})); }), "The rotation of a 2D physics query must be a finite number of radians.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(range.world.castShape(*ball, {}, {std::numeric_limits<float>::infinity(), 0.0F})); }), "The motion of a shape of a 2D physics query must be a vector of finite numbers no longer than two hundred kilometers.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { range.world.pick({}, -1.0F, bodies); }), "The radius of a 2D physics query must be a number from 0 to a hundred kilometers.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { range.world.queryPoint({}, bodies, {.ignore = strangers}); }), "The bodies that a 2D physics query ignores must be live bodies of its world.");

    RayBatch2D batch;
    batch.resize(1);
    const PhysicsQueryFilter2D accepting{.accept = [](const RaycastHit2D&) { return true; }};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { range.world.raycastBatch(batch, accepting); }), "A ray batch of a 2D world takes no \"accept\" function, since its rays run on the threads of the job system.");
    batch.setRay(0, {.origin = {}, .direction = {0.0F, 0.5F}, .length = 10.0F});
    EXPECT_EQ(refusal<std::invalid_argument>([&] { range.world.raycastBatch(batch); }), "The direction of the ray of a 2D physics query must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction.");
}

TEST_F(WorldQueries2DTest, AnswersQueriesAgainWithoutAllocating) {
    Range range;
    const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{10.0F});
    const std::shared_ptr<const CollisionShape2D> swing = CollisionShape2D::make(CollisionShape2D::Box{{220.0F, 20.0F}});
    const std::vector<Body2D> ignored{range.posts[1]};
    const PhysicsQueryFilter2D mirrors{.accept = [](const RaycastHit2D& hit) { return hit.body.getFilter().category == 4; }};
    std::vector<RaycastHit2D> hits;
    std::vector<Body2D> bodies;
    RayBatch2D batch;
    batch.resize(100);
    for (std::size_t index = 0; index < batch.size(); ++index) {
        batch.setRay(index, math::Ray2D::between({0.0F, static_cast<float>(index)}, {1000.0F, static_cast<float>(index)}));
    }

    // clang-format off
    const auto ask = [&] {
        static_cast<void>(range.world.raycast(kAcross, {.ignore = ignored}));
        static_cast<void>(range.world.raycast(kAcross, mirrors));
        range.world.raycastAll(kAcross, hits);
        static_cast<void>(range.world.castShape(*ball, {}, {500.0F, 0.0F}));
        range.world.castShapeAll(*ball, {}, {500.0F, 0.0F}, hits);
        range.world.overlapShape(*swing, {.position = {200.0F, 0.0F}}, bodies);
        range.world.queryPoint({100.0F, 0.0F}, bodies);
        range.world.queryCircle({.center = {200.0F, 0.0F}, .radius = 100.0F}, bodies);
        range.world.queryRect({90.0F, -10.0F, 220.0F, 20.0F}, bodies);
        range.world.pick({202.0F, 0.0F}, 100.0F, bodies);
        range.world.raycastBatch(batch);
    };
    // clang-format on
    ask();

    const test::AllocationTracker tracker;
    ask();
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(WorldQueries2DTest, DrawsRaysHitsAndNormalsForDebugging) {
    test::EngineFixture fixture;
    RayDebugDraw2D rays;

    // The first ray of a frame drops the rays of earlier frames that were never drawn.
    rays.add(1, {0.0F, 0.0F}, {100.0F, 0.0F}, std::nullopt);
    rays.add(1, {0.0F, 0.0F}, {100.0F, 0.0F}, std::nullopt);
    rays.add(2, {0.0F, 0.0F}, {100.0F, 0.0F}, std::nullopt);
    rays.add(2, {0.0F, 10.0F}, {100.0F, 10.0F}, RayDebugDraw2D::Hit{.point = {50.0F, 10.0F}, .normal = {-1.0F, 0.0F}});
    EXPECT_EQ(rays.size(), 2U);

    std::optional<RayDebugDraw2D::Hit> mark;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().push(std::make_shared<test::DrawingScene>([&rays, &mark](haylen::core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(haylen::graphics2d::Camera2D{});
        graphics2d::DebugDraw2D drawing(renderer, *engine.getService<haylen::text::FontLibrary>().getDefaultFamily(), {.layer = 10});
        rays.draw(drawing.getClient());
        RayDebugDraw2D::drawRay(drawing.getClient(), {0.0F, 20.0F}, {100.0F, 20.0F}, mark);
    }));
    // clang-format on

    // The collected rays draw once, and a hit adds its dot and normal to a plain ray.
    fixture.frames(1);
    const auto withCollected = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;
    EXPECT_EQ(rays.size(), 0U);
    fixture.frames(1);
    const auto missOnly = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;
    mark = RayDebugDraw2D::Hit{.point = {60.0F, 20.0F}, .normal = {-1.0F, 0.0F}};
    fixture.frames(1);
    EXPECT_GT(withCollected, missOnly);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, missOnly);
}

} // namespace haylen::physics2d
