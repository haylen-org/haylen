#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RigidCharacter2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "support/AllocationTracker.hpp"
#include "support/Failure.hpp"

namespace haylen::physics2d {

class PhysicsWorldState2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // A world of a floor, a pile of crates that falls and settles, a plank that swings on a hinge and a body that drops through a one-way platform, which every test builds in the same order.
    struct Scene {
        explicit Scene(box2d::Backend2D& physics) : world({}, physics) {
            const auto box = [](math::Vec2 size) { return CollisionShape2D::make(CollisionShape2D::Box{size}); };
            static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({2000.0F, 40.0F}), .position = {0.0F, 420.0F}}));
            for (int index = 0; index < 6; ++index) {
                crates.push_back(world.addBody({.shape = box({32.0F, 32.0F}), .position = {6.0F * static_cast<float>(index % 2), 380.0F - 40.0F * static_cast<float>(index)}}));
            }

            const Body2D plank = world.addBody({.shape = box({80.0F, 10.0F}), .position = {240.0F, 200.0F}, .angularVelocity = 2.0F});
            static_cast<void>(world.addJoint(Joint2D::Type::Hinge, plank, std::nullopt, {.point = {200.0F, 200.0F}}));
            static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({120.0F, 8.0F}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {-300.0F, 300.0F}}));
            hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {-300.0F, 270.0F}, .locks = {.rotation = true}});
        }

        void run(int steps) {
            for (int step = 0; step < steps; ++step) {
                world.step(kStep);
            }
        }

        PhysicsWorld2D world;
        std::vector<Body2D> crates;
        Body2D hero;
    };

    box2d::Backend2D backend;
};

// The save falls while the body still drops through its platform, so the time it has left comes back with the state.
TEST_F(PhysicsWorldState2DTest, StepsFromARestoredStateToTheSameHashBitForBit) {
    Scene scene(backend);
    scene.run(25);
    scene.hero.dropThrough(0.2F);
    scene.run(5);
    PhysicsWorld2D::State state;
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
    types.add<core::Snapshots::ResimulationChanged>();
    core::FrameQueue queue;
    core::EventBus events(types, queue);
    core::Snapshots snapshots(events);
    Scene late(backend);
    core::StatePart<PhysicsWorld2D> part(late.world);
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

TEST_F(PhysicsWorldState2DTest, GoesBackOverTheShapesThatARigidCharacterSwitched) {
    const auto upright = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -44.0F}, .second = {0.0F, -12.0F}, .radius = 12.0F});
    const auto crouched = CollisionShape2D::make(CollisionShape2D::Polygon{{{-12.0F, -24.0F}, {12.0F, -24.0F}, {12.0F, 0.0F}, {-12.0F, 0.0F}}});
    Scene scene(backend);
    Scene other(backend);
    RigidCharacter2D hero(scene.world, {.shape = upright, .position = {-120.0F, 398.0F}});
    RigidCharacter2D twin(other.world, {.shape = upright, .position = {-120.0F, 398.0F}});
    scene.run(5);
    PhysicsWorld2D::State standing;
    scene.world.save(standing);

    // The hero stays low as it runs into the pile, and the state of that moment holds the low shape for this world and for another one.
    // clang-format off
    const auto play = [](RigidCharacter2D& character, Scene& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            character.setVelocity({200.0F, character.getVelocity().y});
            world.run(1);
        }
    };
    // clang-format on
    ASSERT_TRUE(hero.setShape(crouched));
    play(hero, scene, 20);
    PhysicsWorld2D::State low;
    scene.world.save(low);
    play(hero, scene, 40);
    const std::uint64_t ahead = scene.world.computeStateHash();

    scene.world.restore(standing);
    EXPECT_EQ(hero.getShape()->getKind(), CollisionShape2D::Kind::Capsule);
    EXPECT_EQ(hero.getBody().getMass(), 70.0F);
    ASSERT_TRUE(hero.setShape(crouched));
    play(hero, scene, 60);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);

    other.world.restore(low);
    EXPECT_EQ(twin.getShape()->getKind(), CollisionShape2D::Kind::Polygon);
    play(twin, other, 40);
    EXPECT_EQ(other.world.computeStateHash(), ahead);
}

TEST_F(PhysicsWorldState2DTest, RestoresIntoAnotherWorldBuiltInTheSameOrder) {
    Scene first(backend);
    Scene second(backend);
    first.run(45);
    PhysicsWorld2D::State state;
    first.world.save(state);

    second.world.restore(state);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    first.run(60);
    second.run(60);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    EXPECT_EQ(second.crates.back().getPosition(), first.crates.back().getPosition());
}

TEST_F(PhysicsWorldState2DTest, RefusesAStateThatDoesNotFitAndStaysAsItWas) {
    static constexpr std::string_view kOtherWorld = "The state of the 2D physics world was saved from a world that holds other bodies, shapes or joints, or whose bodies changed their materials, filters, sensor flags or events since the save. Restore it into a world that holds the same ones, made in the same order.";
    struct Case {
        std::string_view name{};
        void (*change)(Scene& scene, PhysicsWorld2D::State& state) = nullptr;
        std::string_view sentence{};
    };

    // clang-format off
    static constexpr std::array<Case, 3> kCases{{
        {"a body more", [](Scene& scene, PhysicsWorld2D::State&) { static_cast<void>(scene.world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .position = {500.0F, 0.0F}})); }, kOtherWorld},
        {"another material", [](Scene& scene, PhysicsWorld2D::State&) { scene.crates.front().setMaterial({.friction = 0.1F}); }, kOtherWorld},
        {"a state that no world saved", [](Scene&, PhysicsWorld2D::State& state) { state = PhysicsWorld2D::State{}; }, "No 2D physics world saved into this state. Save it with \"save\" before restoring it."},
    }};
    // clang-format on
    for (const Case& refused : kCases) {
        SCOPED_TRACE(refused.name);
        Scene scene(backend);
        PhysicsWorld2D::State state;
        scene.world.save(state);
        refused.change(scene, state);
        scene.run(5);
        const std::uint64_t now = scene.world.computeStateHash();

        EXPECT_EQ(test::Failure::describe([&] { scene.world.restore(state); }), refused.sentence);
        EXPECT_EQ(scene.world.computeStateHash(), now);
    }
}

TEST_F(PhysicsWorldState2DTest, EndsSavesAndRestoresOnceDestroyed) {
    Scene scene(backend);
    PhysicsWorld2D::State state;
    scene.world.save(state);
    scene.world.destroy();
    EXPECT_THROW(scene.world.save(state), std::logic_error);
    EXPECT_THROW(scene.world.restore(state), std::logic_error);
}

// The helpers keep a state of their own: a car that drives, a fan whose strength the app turns up, a fluid that the app pours more into and a character that walks. A restore brings each one back with the bodies, so the same changes after it reach the same hash.
TEST_F(PhysicsWorldState2DTest, BringsTheHelpersBackWithTheBodies) {
    Scene scene(backend);
    Vehicle2D car(scene.world, {.position = {200.0F, 360.0F}});
    ForceField2D fan(scene.world, {.kind = ForceField2D::Kind::Directional, .position = {0.0F, 300.0F}, .size = {300.0F, 200.0F}, .strength = 50.0F});
    Fluid2D water(scene.world, {.maxParticles = 300});
    ASSERT_GT(water.fill({.x = -560.0F, .y = 300.0F, .width = 60.0F, .height = 60.0F}), 0U);
    Character2D walker(scene.world, {.shape = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -12.0F}, .second = {0.0F, 12.0F}, .radius = 12.0F}), .position = {-120.0F, 370.0F}});
    // clang-format off
    const auto play = [&](int steps) {
        for (int step = 0; step < steps; ++step) {
            walker.move({2.0F, 4.0F});
            scene.world.step(kStep);
        }
    };
    const auto change = [&] {
        car.setForward(1.0F);
        fan.setStrength(400.0F);
        ASSERT_TRUE(water.spawn({-530.0F, 200.0F}));
    };
    // clang-format on

    play(20);
    PhysicsWorld2D::State state;
    scene.world.save(state);
    const std::uint64_t saved = scene.world.computeStateHash();
    const std::size_t drops = water.size();

    change();
    play(60);
    const std::uint64_t ahead = scene.world.computeStateHash();
    const math::Vec2 walked = walker.getPosition();

    scene.world.restore(state);
    EXPECT_EQ(scene.world.computeStateHash(), saved);
    EXPECT_EQ(car.getForward(), 0.0F);
    EXPECT_EQ(fan.getOptions().strength, 50.0F);
    EXPECT_EQ(water.size(), drops);

    change();
    play(60);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);
    EXPECT_EQ(walker.getPosition(), walked);
}

// A game that rolls back saves its world in every step, so a save into a state that kept its memory allocates nothing.
TEST_F(PhysicsWorldState2DTest, SavesIntoAStateThatKeptItsMemoryWithoutAllocating) {
    Scene scene(backend);
    Fluid2D water(scene.world, {.maxParticles = 100});
    ASSERT_GT(water.fill({.x = -560.0F, .y = 300.0F, .width = 40.0F, .height = 40.0F}), 0U);
    scene.run(240);
    PhysicsWorld2D::State state;
    scene.world.save(state);
    scene.world.save(state);

    const test::AllocationTracker tracker;
    scene.world.save(state);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A game that rolls back restores whichever of its recent states a late input names and steps from it, so restores that alternate between a state of a falling pile and a state of a settled one, whose sizes differ, allocate nothing once the world took each of them, and each restore gives its state back.
TEST_F(PhysicsWorldState2DTest, AlternatesRestoresBetweenStatesOfOtherSizesWithoutAllocating) {
    Scene scene(backend);
    Fluid2D water(scene.world, {.maxParticles = 100});
    ASSERT_GT(water.fill({.x = -560.0F, .y = 300.0F, .width = 40.0F, .height = 40.0F}), 0U);
    scene.run(5);
    PhysicsWorld2D::State falling;
    scene.world.save(falling);
    const std::uint64_t fallingHash = scene.world.computeStateHash();
    scene.run(235);
    scene.hero.dropThrough(0.2F);
    PhysicsWorld2D::State settled;
    scene.world.save(settled);
    const std::uint64_t settledHash = scene.world.computeStateHash();

    // clang-format off
    const auto restore = [&](const PhysicsWorld2D::State& state) {
        scene.run(3);
        const test::AllocationTracker tracker;
        scene.world.restore(state);
        return tracker.getTotal();
    };
    // clang-format on

    for (int round = 0; round < 3; ++round) {
        static_cast<void>(restore(falling));
        static_cast<void>(restore(settled));
    }

    for (int round = 0; round < 3; ++round) {
        EXPECT_EQ(restore(falling), 0U);
        EXPECT_EQ(scene.world.computeStateHash(), fallingHash);
        EXPECT_EQ(restore(settled), 0U);
        EXPECT_EQ(scene.world.computeStateHash(), settledHash);
    }
}

} // namespace haylen::physics2d
