#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "2d/physics/ContractBackend2D.hpp"
#include "2d/physics/LentBackend2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/Grabber2D.hpp"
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
        explicit Scene(const std::shared_ptr<box2d::Backend2D>& physics) : world({}, physics) {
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

    // A yard whose parts move on every kind of setting that an app changes while a world runs: a crate that slides into a post, a crate at rest, a door on a hinge that its motor turns, a lamp on a spring, a tray of two boxes that falls, a body that lands on a one-way platform, wind on a barrel, a hand over a ball, and a walker and a guard who walk against a low beam. Every body takes part in the hash, so a setting that a state left out shows in it.
    struct Yard {
        explicit Yard(const std::shared_ptr<Backend2D>& physics) : world({}, physics) {
            static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({6000.0F, 40.0F}), .position = {0.0F, 20.0F}}));
            crate = world.addBody({.shape = box({32.0F, 32.0F}), .position = {-260.0F, -16.0F}, .linearVelocity = {380.0F, 0.0F}});
            post = world.addBody({.shape = box({32.0F, 64.0F}), .position = {-150.0F, -32.0F}});
            resting = world.addBody({.shape = box({38.0F, 38.0F}), .position = {-500.0F, -19.0F}, .sleepEnabled = false});
            barrel = world.addBody({.shape = box({32.0F, 32.0F}), .material = {.friction = 0.1F}, .position = {1100.0F, -16.0F}});

            door = world.addBody({.shape = box({64.0F, 10.0F}), .position = {200.0F, -200.0F}});
            hinge = world.addJoint(Joint2D::Type::Hinge, door, std::nullopt, {.point = {168.0F, -200.0F}, .motor = {.state = Joint2D::MotorState::Velocity, .targetVelocity = 2.0F, .maxTorque = 1.0e9F}});
            const Body2D lamp = world.addBody({.shape = box({20.0F, 20.0F}), .position = {400.0F, -150.0F}, .linearVelocity = {120.0F, 0.0F}});
            rope = world.addJoint(Joint2D::Type::Distance, lamp, std::nullopt, {.point = {400.0F, -150.0F}, .secondPoint = math::Vec2{400.0F, -250.0F}, .spring = {.frequency = 3.0F, .damping = 0.3F}});

            const CollisionShape2D::Compound pair{.children = {{.shape = box({40.0F, 12.0F}), .position = {-32.0F, 0.0F}}, {.shape = box({40.0F, 12.0F}), .position = {32.0F, 0.0F}}}};
            tray = world.addBody({.shape = CollisionShape2D::make(pair), .position = {600.0F, -40.0F}});
            platform = world.addBody({.type = Body2D::Type::Static, .shape = box({120.0F, 8.0F}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {800.0F, -100.0F}});
            static_cast<void>(world.addBody({.shape = box({20.0F, 20.0F}), .position = {800.0F, -122.0F}}));
            ball = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{12.0F}), .position = {-800.0F, -12.0F}});

            wind = std::make_unique<ForceField2D>(world, ForceField2D::Options{.kind = ForceField2D::Kind::Directional, .position = {1100.0F, -50.0F}, .size = {300.0F, 200.0F}, .strength = 300.0F, .direction = {1.0F, 0.0F}});
            hand = std::make_unique<Grabber2D>(world, Grabber2D::Options{.pickRadius = 8.0F});
            for (const float x : {1550.0F, 1850.0F}) {
                static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({40.0F, 20.0F}), .position = {x, -66.0F}}));
            }

            walker = std::make_unique<Character2D>(world, Character2D::Options{.shape = standing, .position = {1500.0F, -38.0F}});
            guard = std::make_unique<RigidCharacter2D>(world, RigidCharacter2D::Options{.shape = standing, .position = {1800.0F, -37.0F}, .friction = 0.0F});
        }

        [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
            return CollisionShape2D::make(CollisionShape2D::Box{size});
        }

        // The place of a character is the middle of its shape, so the low shapes keep their feet where the tall ones had them.
        [[nodiscard]] static std::shared_ptr<const CollisionShape2D> capsule(float top) {
            return CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, top}, .second = {0.0F, 24.0F}, .radius = 12.0F});
        }

        void run(int steps) {
            for (int step = 0; step < steps; ++step) {
                static_cast<void>(walker->move({3.0F, 4.0F}));
                guard->setVelocity({180.0F, guard->getVelocity().y});
                world.step(kStep);
            }
        }

        PhysicsWorld2D world;
        std::shared_ptr<const CollisionShape2D> standing = capsule(-24.0F);
        std::shared_ptr<const CollisionShape2D> crouched = capsule(8.0F);
        Body2D crate;
        Body2D post;
        Body2D resting;
        Body2D barrel;
        Body2D door;
        Body2D tray;
        Body2D platform;
        Body2D ball;
        Joint2D hinge;
        Joint2D rope;
        std::unique_ptr<ForceField2D> wind;
        std::unique_ptr<Grabber2D> hand;
        std::unique_ptr<Character2D> walker;
        std::unique_ptr<RigidCharacter2D> guard;
    };

    // Something that the app does between a save and a restore, which has to show in the steps after it.
    struct Change {
        std::string_view name;
        std::function<void(Yard&)> apply;
    };

    static const std::vector<Change>& changes();

    // Saves the yard, plays on, goes back over each change and expects the steps after every restore to reach the hash that they reached after the save.
    static void goBackOverEveryChange(const std::shared_ptr<Backend2D>& physics) {
        constexpr int kChanged = 20;
        constexpr int kAhead = 40;
        Yard yard(physics);
        yard.run(5);
        PhysicsWorld2D::State state;
        yard.world.save(state);
        const std::uint64_t saved = yard.world.computeStateHash();
        yard.run(kChanged);
        const std::uint64_t unchanged = yard.world.computeStateHash();
        yard.run(kAhead - kChanged);
        const std::uint64_t ahead = yard.world.computeStateHash();

        for (const Change& change : changes()) {
            yard.world.restore(state);
            change.apply(yard);
            yard.run(kChanged);
            EXPECT_NE(yard.world.computeStateHash(), unchanged) << "Nothing followed from a change of " << change.name << ".";

            yard.world.restore(state);
            EXPECT_EQ(yard.world.computeStateHash(), saved) << "After a change of " << change.name << ".";
            yard.run(kAhead);
            EXPECT_EQ(yard.world.computeStateHash(), ahead) << "After a change of " << change.name << ".";
        }
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

const std::vector<PhysicsWorldState2DTest::Change>& PhysicsWorldState2DTest::changes() {
    // clang-format off
    static const std::vector<Change>& list = *new std::vector<Change>{
        {"the shape of a character", [](Yard& yard) { ASSERT_TRUE(yard.walker->switchShape(yard.crouched)); }},
        {"the shape of a rigid character", [](Yard& yard) { ASSERT_TRUE(yard.guard->switchShape(yard.crouched)); }},
        {"the slope of a rigid character", [](Yard& yard) { yard.guard->setMaxSlopeAngle(0.1F); }},
        {"the shape of a body", [](Yard& yard) { yard.crate.setShape(CollisionShape2D::make(CollisionShape2D::Circle{16.0F})); }},
        {"the shape of a body at rest to one of several parts", [](Yard& yard) { yard.resting.setShape(CollisionShape2D::make(CollisionShape2D::Compound{.children = {{.shape = Yard::box({20.0F, 38.0F}), .position = {-9.0F, 0.0F}}, {.shape = Yard::box({18.0F, 10.0F}), .position = {40.0F, 0.0F}}}})); }},
        {"a shape of several parts to one", [](Yard& yard) { yard.tray.setShape(Yard::box({30.0F, 30.0F})); }},
        {"the children of a compound", [](Yard& yard) { yard.tray.removeChild(0); }},
        {"a child more of a compound", [](Yard& yard) { static_cast<void>(yard.tray.addChild({.shape = Yard::box({10.0F, 60.0F}), .position = {60.0F, 0.0F}})); }},
        {"a mass", [](Yard& yard) { yard.post.setMass(2000.0F); }},
        {"a center of mass", [](Yard& yard) { yard.door.setCenterOfMass({20.0F, 4.0F}); }},
        {"a friction", [](Yard& yard) { yard.crate.setMaterial({.friction = 0.0F}); }},
        {"a restitution", [](Yard& yard) { yard.post.setMaterial({.restitution = 1.0F}); }},
        {"a density", [](Yard& yard) { yard.post.setMaterial({.density = 30.0F}); }},
        {"a one-way platform", [](Yard& yard) { yard.platform.setMaterial({.oneWay = math::Vec2{0.0F, 1.0F}}); }},
        {"a filter", [](Yard& yard) { yard.post.setFilter({.mask = 0}); }},
        {"a sensor", [](Yard& yard) { yard.post.setSensor(true); }},
        {"a type", [](Yard& yard) { yard.post.setType(Body2D::Type::Static); }},
        {"a damping", [](Yard& yard) { yard.crate.setLinearDamping(4.0F); }},
        {"a gravity scale", [](Yard& yard) { yard.crate.setGravityScale(-0.5F); }},
        {"a locked axis", [](Yard& yard) { yard.crate.setMotionLocks({.x = true}); }},
        {"a body that takes no part", [](Yard& yard) { yard.post.setEnabled(false); }},
        {"a motor", [](Yard& yard) { yard.hinge.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = -3.0F, .maxTorque = 1.0e9F}); }},
        {"the friction of a hinge without a motor", [](Yard& yard) {
            yard.hinge.setMotor({});
            yard.hinge.setFriction(1.0e9F);
        }},
        {"the limits of a hinge", [](Yard& yard) { yard.hinge.setLimits(-0.1F, 0.1F); }},
        {"a joint that is off", [](Yard& yard) { yard.hinge.setEnabled(false); }},
        {"the length of a joint", [](Yard& yard) { yard.rope.setRestLength(40.0F); }},
        {"the spring of a joint", [](Yard& yard) { yard.rope.setSpring({.frequency = 9.0F, .damping = 1.0F}); }},
        {"what a hand holds", [](Yard& yard) {
            ASSERT_TRUE(yard.hand->grab({-800.0F, -12.0F}).has_value());
            yard.hand->moveTo({-800.0F, -90.0F});
        }},
        {"a force field", [](Yard& yard) { yard.wind->setStrength(-300.0F); }},
        {"the gravity", [](Yard& yard) { yard.world.setGravity({0.0F, 200.0F}); }},
        {"the steps of the solver", [](Yard& yard) { yard.world.setSubSteps(1); }},
        {"the contact rules", [](Yard& yard) { yard.world.setContactRules({.materials = {{.first = 1, .friction = 0.0F}}}); }},
    };
    // clang-format on
    return list;
}

// The players of a match with rollback go back over whatever happened in the steps that they play again, such as a player who crouched or a crate that turned to ice, so a state holds every setting of the world and not only where its bodies stand.
TEST_F(PhysicsWorldState2DTest, GoesBackOverEverythingThatTheAppChanges) {
    goBackOverEveryChange(backend);
}

// A backend of a plugin gets the shapes, the materials and the filters back through its own functions before it takes its state.
TEST_F(PhysicsWorldState2DTest, GoesBackOverTheSameChangesThroughTheContractOfPlugins) {
    Shapes2DService shapes;
    LentBackend2D lent(backend, shapes, nullptr);
    goBackOverEveryChange(std::make_shared<ContractBackend2D>(lent.getClient(), shapes));
}

// What the simulation keeps beside its solver comes back too: the shape and the events that a body answers with, the children that its contacts name and the body in the hand.
TEST_F(PhysicsWorldState2DTest, AnswersWithTheSettingsOfTheSave) {
    Yard yard(backend);
    ASSERT_TRUE(yard.hand->grab({-800.0F, -12.0F}).has_value());
    yard.tray.removeChild(0);
    static_cast<void>(yard.tray.addChild({.shape = Yard::box({40.0F, 12.0F}), .position = {-32.0F, 0.0F}}));
    yard.run(5);
    PhysicsWorld2D::State state;
    yard.world.save(state);
    const std::shared_ptr<const CollisionShape2D> tray = yard.tray.getShape();
    const math::Vec2 target = yard.hand->getTarget();

    yard.hand->release();
    yard.tray.setShape(Yard::box({30.0F, 30.0F}));
    yard.crate.setEvents({.contact = false, .persist = true, .sleep = true});
    yard.world.setContactRules({.ignoredCategories = {{.first = 1, .second = 1}}});
    yard.run(5);

    yard.world.restore(state);
    EXPECT_EQ(yard.tray.getShape(), tray);
    EXPECT_EQ(yard.crate.getEvents(), Body2D::Events{});
    ASSERT_TRUE(yard.hand->isHolding());
    EXPECT_EQ(yard.hand->getBody(), yard.ball);
    EXPECT_EQ(yard.hand->getTarget(), target);

    yard.hand->moveTo({-800.0F, -100.0F});
    yard.run(60);
    EXPECT_NEAR(yard.ball.getPosition().y, -100.0F, 5.0F);
    std::vector<std::optional<std::uint32_t>> children;
    for (const ContactEvent2D& contact : yard.tray.getContacts()) {
        children.push_back(contact.firstShape);
    }

    std::ranges::sort(children);
    EXPECT_EQ(children, (std::vector<std::optional<std::uint32_t>>{0, 1}));

    yard.hand->release();
    EXPECT_FALSE(yard.hand->isHolding());
}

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
    ASSERT_TRUE(hero.switchShape(crouched));
    play(hero, scene, 20);
    PhysicsWorld2D::State low;
    scene.world.save(low);
    play(hero, scene, 40);
    const std::uint64_t ahead = scene.world.computeStateHash();

    scene.world.restore(standing);
    EXPECT_EQ(hero.getShape()->getKind(), CollisionShape2D::Kind::Capsule);
    EXPECT_EQ(hero.getBody().getMass(), 70.0F);
    ASSERT_TRUE(hero.switchShape(crouched));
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
    static constexpr std::string_view kOtherWorld = "The state of the 2D physics world was saved from a world that holds other bodies or joints, or other characters, vehicles, force fields, fluids or grabbers. Restore it into a world that holds the same ones, made in the same order.";
    struct Case {
        std::string_view name{};
        void (*change)(Scene& scene, PhysicsWorld2D::State& state) = nullptr;
        std::string_view sentence{};
    };

    // clang-format off
    static constexpr std::array<Case, 3> kCases{{
        {"a body more", [](Scene& scene, PhysicsWorld2D::State&) { static_cast<void>(scene.world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .position = {500.0F, 0.0F}})); }, kOtherWorld},
        {"a joint more", [](Scene& scene, PhysicsWorld2D::State&) { static_cast<void>(scene.world.addJoint(Joint2D::Type::Hinge, scene.crates.front(), std::nullopt)); }, kOtherWorld},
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
    const std::size_t drops = water.getCount();

    change();
    play(60);
    const std::uint64_t ahead = scene.world.computeStateHash();
    const math::Vec2 walked = walker.getPosition();

    scene.world.restore(state);
    EXPECT_EQ(scene.world.computeStateHash(), saved);
    EXPECT_EQ(car.getForward(), 0.0F);
    EXPECT_EQ(fan.getOptions().strength, 50.0F);
    EXPECT_EQ(water.getCount(), drops);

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
