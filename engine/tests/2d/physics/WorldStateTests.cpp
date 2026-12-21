#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::physics2d {

class PhysicsWorldState2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // A world of a floor, a pile of crates that falls and settles, a plank that swings on a hinge and a body that drops through a one-way platform, which every test builds in the same order.
    struct Scene {
        explicit Scene(box2d::Backend2D& physics) : world({}, physics) {
            const auto box = [](math::Vec2 size) { return CollisionShape2D::make(CollisionShape2D::Box{size}); };
            (void)world.addBody({.type = Body2D::Type::Static, .shape = box({2000.0F, 40.0F}), .position = {0.0F, 420.0F}});
            for (int index = 0; index < 6; ++index) {
                crates.push_back(world.addBody({.shape = box({32.0F, 32.0F}), .position = {6.0F * static_cast<float>(index % 2), 380.0F - 40.0F * static_cast<float>(index)}}));
            }

            const Body2D plank = world.addBody({.shape = box({80.0F, 10.0F}), .position = {240.0F, 200.0F}, .angularVelocity = 2.0F});
            (void)world.addJoint(Joint2D::Type::Hinge, plank, std::nullopt, {.point = {200.0F, 200.0F}});
            (void)world.addBody({.type = Body2D::Type::Static, .shape = box({120.0F, 8.0F}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {-300.0F, 300.0F}});
            hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {-300.0F, 270.0F}, .locks = {.rotation = true}});
        }

        void run(int steps) {
            for (int step = 0; step < steps; ++step) {
                world.step(kStep);
            }
        }

        World2D world;
        std::vector<Body2D> crates;
        Body2D hero;
    };

    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    box2d::Backend2D backend;
};

// The save falls while the body still drops through its platform, so the time it has left comes back with the state.
TEST_F(PhysicsWorldState2DTest, StepsFromARestoredStateToTheSameHashBitForBit) {
    Scene scene(backend);
    scene.run(25);
    scene.hero.dropThrough(0.2F);
    scene.run(5);
    World2D::State state;
    scene.world.save(state);
    EXPECT_TRUE(state.isSaved());
    const std::uint64_t saved = scene.world.computeStateHash();

    scene.run(90);
    const std::uint64_t ahead = scene.world.computeStateHash();
    const math::Vec2 top = scene.crates.back().getPosition();
    const math::Vec2 dropped = scene.hero.getPosition();

    scene.world.restore(state);
    EXPECT_EQ(scene.world.computeStateHash(), saved);
    scene.run(90);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);
    EXPECT_EQ(scene.crates.back().getPosition(), top);
    EXPECT_EQ(scene.hero.getPosition(), dropped);
    EXPECT_GT(dropped.y, 300.0F);
}

// A command that reaches a world of the snapshots late, such as the push of a player whose message took three steps, makes it go back to the step before the command and play the steps again, which reach every hash of a world that had the command in time.
TEST_F(PhysicsWorldState2DTest, ReplaysALateCommandFromTheSnapshotsToTheHashesOfAWorldThatHadItInTime) {
    core::TypeRegistry types;
    core::FrameQueue queue;
    core::EventBus events(types, queue);
    core::Snapshots snapshots(events);
    Scene late(backend);
    core::StatePart<World2D> part(late.world);
    snapshots.add("physics2d", part.getClient());
    Scene timely(backend);

    constexpr std::uint64_t kCommandStep = 20;
    constexpr std::uint64_t kArrivalStep = 23;
    constexpr std::uint64_t kLastStep = 60;
    const math::Vec2 push{0.0F, -400.0F};
    std::vector<std::uint64_t> expected;
    for (std::uint64_t step = 0; step < kLastStep; ++step) {
        if (step == kCommandStep) {
            timely.crates.back().applyImpulse(push * timely.crates.back().getMass());
        }

        timely.run(1);
        expected.push_back(timely.world.computeStateHash());
    }

    for (std::uint64_t step = 0; step < kArrivalStep; ++step) {
        snapshots.save(step);
        late.run(1);
    }

    snapshots.restore(kCommandStep);
    snapshots.setResimulating(true);
    for (std::uint64_t step = kCommandStep; step < kLastStep; ++step) {
        if (step == kArrivalStep) {
            snapshots.setResimulating(false);
        }

        if (step == kCommandStep) {
            late.crates.back().applyImpulse(push * late.crates.back().getMass());
        }

        snapshots.save(step);
        late.run(1);
        EXPECT_EQ(late.world.computeStateHash(), expected[step]) << "Step " << step << ".";
    }

    snapshots.discard(kLastStep);
    EXPECT_FALSE(snapshots.hasStep(kCommandStep));
}

TEST_F(PhysicsWorldState2DTest, RestoresIntoAnotherWorldBuiltInTheSameOrder) {
    Scene first(backend);
    Scene second(backend);
    first.run(45);
    World2D::State state;
    first.world.save(state);

    second.world.restore(state);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    first.run(60);
    second.run(60);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    EXPECT_EQ(second.crates.back().getPosition(), first.crates.back().getPosition());
}

TEST_F(PhysicsWorldState2DTest, RefusesTheStateOfAWorldThatHoldsOtherBodiesAndStaysAsItWas) {
    Scene scene(backend);
    World2D::State state;
    scene.world.save(state);
    (void)scene.world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .position = {500.0F, 0.0F}});
    scene.run(5);
    const std::uint64_t now = scene.world.computeStateHash();

    EXPECT_EQ(refusal([&] { scene.world.restore(state); }), "The state of the 2D physics world was saved from a world that holds other bodies, shapes or joints, or whose bodies changed their materials, filters, sensor flags or events since the save. Restore it into a world that holds the same ones, made in the same order.");
    EXPECT_EQ(scene.world.computeStateHash(), now);
}

TEST_F(PhysicsWorldState2DTest, RefusesTheStateOfABodyWhoseMaterialChangedSince) {
    Scene scene(backend);
    World2D::State state;
    scene.world.save(state);
    scene.crates.front().setMaterial({.friction = 0.1F});

    EXPECT_FALSE(refusal([&] { scene.world.restore(state); }).empty());
}

TEST_F(PhysicsWorldState2DTest, RefusesAStateThatNoWorldSavedAndStaysAsItWas) {
    Scene scene(backend);
    scene.run(10);
    const std::uint64_t now = scene.world.computeStateHash();

    EXPECT_EQ(refusal([&] { scene.world.restore(World2D::State{}); }), "No 2D physics world saved into this state. Save it with \"save\" before restoring it.");
    EXPECT_EQ(scene.world.computeStateHash(), now);
}

TEST_F(PhysicsWorldState2DTest, EndsSavesAndRestoresOnceDestroyed) {
    Scene scene(backend);
    World2D::State state;
    scene.world.save(state);
    scene.world.destroy();
    EXPECT_THROW(scene.world.save(state), std::logic_error);
    EXPECT_THROW(scene.world.restore(state), std::logic_error);
}

} // namespace haylen::physics2d
