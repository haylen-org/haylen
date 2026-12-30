#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::physics3d {

class Articulation3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr math::Vec3 kHook{0.0F, 5.5F, 0.0F};
    static constexpr float kLinkLength = 0.3F;
    static constexpr float kLoadRadius = 0.25F;
    static constexpr float kSpringFrequency = 2.0F;

    // How far a body at rest stands from the ground at most, besides the slop that every body of the world may sink into it.
    static constexpr float kRestTolerance = 1.0e-3F;

    // How far a body at rest may move up or down in a second, which tells a rest within the slop from a slow sink.
    static constexpr float kStillTolerance = 1.0e-4F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> box(math::Vec3 size) const {
        return backend->createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> capsule(float height, float radius) const {
        return backend->createShape({.geometry = CollisionShape3D::Capsule{.height = height, .radius = radius}});
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> sphere(float radius) const {
        return backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = radius}});
    }

    // Twelve links of 0.2 kilograms hang from a spherical joint to the world and hold a load of 20 kilograms on a spherical joint, a hundred times the mass of a link.
    [[nodiscard]] Articulation3D::Options chain() const {
        Articulation3D::Options options;
        for (std::size_t index = 0; index < 12; ++index) {
            const float top = kHook.y - kLinkLength * static_cast<float>(index);
            const std::optional<std::size_t> parent = index == 0 ? std::nullopt : std::optional(index - 1);
            options.links.push_back({.parent = parent, .shape = box({0.06F, kLinkLength, 0.06F}), .position = {0.0F, top - kLinkLength * 0.5F, 0.0F}, .mass = 0.2F, .point = {0.0F, top, 0.0F}});
        }

        const float bottom = kHook.y - kLinkLength * 12.0F;
        options.links.push_back({.parent = 11, .shape = sphere(kLoadRadius), .position = {0.0F, bottom - kLoadRadius, 0.0F}, .mass = 20.0F, .point = {0.0F, bottom, 0.0F}});
        return options;
    }

    // The widest gap that a joint opened between the point it holds on its parent, or on the world, and the point it holds on its link, measured on the bodies of the world where the steps left them. A free root holds to nothing, so it has no gap.
    [[nodiscard]] static float widestGap(const Articulation3D& articulation, const Articulation3D::Options& options) {
        float widest = 0.0F;
        for (std::size_t index = 0; index < options.links.size(); ++index) {
            const Articulation3D::Link& link = options.links[index];
            if (link.joint == Articulation3D::JointType::Free) {
                continue;
            }

            const Body3D::Transform body = articulation.getLink(index).getTransform();
            const math::Vec3 onLink = body.position + body.rotation.rotate(link.rotation.getInverse().rotate(link.point - link.position));
            math::Vec3 onParent = link.point;
            if (link.parent) {
                const Articulation3D::Link& above = options.links[*link.parent];
                const Body3D::Transform parent = articulation.getLink(*link.parent).getTransform();
                onParent = parent.position + parent.rotation.rotate(above.rotation.getInverse().rotate(link.point - above.position));
            }

            widest = std::max(widest, (onLink - onParent).getLength());
        }

        return widest;
    }

    // The angle between the axis of a spherical joint where it started and where its joint turned it.
    [[nodiscard]] static float swingOf(const Articulation3D& articulation, std::size_t index, math::Vec3 axis) {
        const math::Vec3 turned = articulation.getJointRotation(index).rotate(axis);
        return std::acos(std::clamp(math::Vec3::dot(axis, turned), -1.0F, 1.0F));
    }

    // A flat box of 20 kilograms on a free root, which falls on the ground from where it starts.
    [[nodiscard]] Articulation3D::Options slab(float height, bool sleepEnabled) const {
        return {.links = {{.joint = Articulation3D::JointType::Free, .shape = box({1.2F, 0.2F, 0.8F}), .position = {0.0F, height, 0.0F}, .mass = 20.0F}}, .sleepEnabled = sleepEnabled};
    }

    // Floats a boat of 100 kilograms in water twice as dense as it, which holds it half under, alone or with a crane of 25 kilograms that sinks it a quarter of its height deeper, and returns the height where it settles.
    [[nodiscard]] float floatBoat(bool loaded) {
        PhysicsWorld3D world({}, backend);
        Body3D boat = world.addBody({.shape = box({4.0F, 1.0F, 2.0F}), .mass = 100.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
        world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&boat](float seconds) { boat.applyBuoyancy({.buoyancy = 2.0F, .linearDrag = 2.0F, .angularDrag = 1.0F}, seconds); });
        std::optional<Articulation3D> crane;
        if (loaded) {
            Articulation3D::Options options{.parent = boat};
            options.links.push_back({.joint = Articulation3D::JointType::Fixed, .shape = box({0.2F, 2.0F, 0.2F}), .position = {0.0F, 1.5F, 0.0F}, .mass = 15.0F, .point = {0.0F, 0.5F, 0.0F}});
            options.links.push_back({.parent = 0, .joint = Articulation3D::JointType::Revolute, .shape = box({0.2F, 1.0F, 0.2F}), .position = {0.0F, 3.0F, 0.0F}, .mass = 10.0F, .point = {0.0F, 2.5F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 20.0F, .stiffness = 400.0F});
            crane.emplace(world, options);
        }

        for (int step = 0; step < 600; ++step) {
            world.step(kStep);
        }

        return boat.getPosition().y;
    }

    // How far the end of an arm of one meter stands from the point of the wall that holds it.
    [[nodiscard]] static float gapOnWall(const Articulation3D& arm, const Body3D& wall) {
        const Body3D::Transform link = arm.getLink(0).getTransform();
        const math::Vec3 onLink = link.position + link.rotation.rotate({-0.5F, 0.0F, 0.0F});
        return (onLink - (wall.getPosition() + wall.getRotation().rotate({0.5F, 0.0F, 0.0F}))).getLength();
    }

    // Holds a plank of 5 kilograms by its left end to the world with a joint of the type, a hinge without room to turn, carries an arm of 150 kilograms that swings on its spring at the right end, and returns the most that the right end dropped.
    [[nodiscard]] float sagUnderArm(Joint3D::Type type) {
        PhysicsWorld3D world({}, backend);
        Body3D plank = world.addBody({.shape = box({2.0F, 0.2F, 1.0F}), .mass = 5.0F});
        Joint3D::Options holding{.point = {-1.0F, 0.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}};
        if (type == Joint3D::Type::Hinge) {
            holding.lower = 0.0F;
            holding.upper = 0.0F;
        }

        world.addJoint(type, plank, std::nullopt, holding);
        Articulation3D::Options options{.parent = plank};
        options.links.push_back({.joint = Articulation3D::JointType::Fixed, .shape = box({0.2F, 1.0F, 0.2F}), .position = {0.9F, 0.6F, 0.0F}, .mass = 100.0F, .point = {0.9F, 0.1F, 0.0F}});
        options.links.push_back({.parent = 0, .joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.2F, 0.2F}), .position = {1.4F, 1.2F, 0.0F}, .mass = 50.0F, .point = {0.9F, 1.2F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 50.0F, .stiffness = 2000.0F});
        const Articulation3D arm(world, options);
        float drop = 0.0F;
        for (int step = 0; step < 300; ++step) {
            world.step(kStep);
            const Body3D::Transform transform = plank.getTransform();
            drop = std::max(drop, -(transform.position + transform.rotation.rotate({1.0F, 0.0F, 0.0F})).y);
        }

        return drop;
    }

    // Hangs a box of 1 kilogram that carries an arm of 49 kilograms from the world on a distance joint of one length, whose spring has the frequency of the fixture and the damping, and returns the height of the box after each of the steps.
    [[nodiscard]] std::vector<float> bounceOnSpring(float damping, int steps) {
        PhysicsWorld3D world({}, backend);
        Body3D carrier = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 3.0F, 0.0F}, .mass = 1.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
        const Joint3D::Spring spring{.mode = Joint3D::SpringMode::Frequency, .frequency = kSpringFrequency, .damping = damping};
        world.addJoint(Joint3D::Type::Distance, carrier, std::nullopt, {.point = {0.0F, 3.5F, 0.0F}, .secondPoint = math::Vec3{0.0F, 5.0F, 0.0F}, .lower = 1.5F, .upper = 1.5F, .limitSpring = spring});
        const Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Fixed, .shape = box({0.5F, 0.5F, 0.5F}), .position = {0.0F, 2.25F, 0.0F}, .mass = 49.0F, .point = {0.0F, 2.5F, 0.0F}}}, .parent = carrier});
        std::vector<float> heights;
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
            heights.push_back(carrier.getPosition().y);
        }

        return heights;
    }

    // Hangs a crane of 10 kilograms that carries an arm of 30 kilograms from a pulley against a counterweight of the mass, and returns how far the crane and the counterweight rose in a second.
    [[nodiscard]] std::pair<float, float> liftOnPulley(float counterweight) {
        PhysicsWorld3D world({}, backend);
        Body3D crane = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {-1.0F, 3.0F, 0.0F}, .mass = 10.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
        Body3D weight = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {1.0F, 3.0F, 0.0F}, .mass = counterweight, .linearDamping = 0.0F, .angularDamping = 0.0F});
        world.addJoint(Joint3D::Type::Pulley, crane, weight, {.point = {-1.0F, 3.5F, 0.0F}, .secondPoint = math::Vec3{1.0F, 3.5F, 0.0F}, .fixedPoint = {-1.0F, 6.0F, 0.0F}, .secondFixedPoint = {1.0F, 6.0F, 0.0F}});
        const Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Fixed, .shape = box({0.5F, 0.5F, 0.5F}), .position = {-1.0F, 2.25F, 0.0F}, .mass = 30.0F, .point = {-1.0F, 2.5F, 0.0F}}}, .parent = crane});
        for (int step = 0; step < 60; ++step) {
            world.step(kStep);
        }

        return {crane.getPosition().y - 3.0F, weight.getPosition().y - 3.0F};
    }

    static void addGround(PhysicsWorld3D& world, const std::shared_ptr<const CollisionShape3D>& shape) {
        world.addBody({.type = Body3D::Type::Static, .shape = shape, .position = {0.0F, -0.5F, 0.0F}, .friction = 0.8F});
    }

    // Returns the sentence that making an articulation of the options throws, or an empty text when it makes one.
    static std::string refusal(PhysicsWorld3D& world, const Articulation3D::Options& options) {
        try {
            const Articulation3D articulation(world, options);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(Articulation3DTest, KeepsEveryJointOfLightLinksClosedUnderAHeavyLoadPulledSideways) {
    PhysicsWorld3D world({}, backend);
    const Articulation3D::Options options = chain();
    Articulation3D articulation(world, options);
    const std::size_t load = options.links.size() - 1;
    float widest = 0.0F;
    for (int step = 0; step < 240; ++step) {
        if (step >= 30 && step < 150) {
            articulation.applyForce(load, {4.0F * 20.0F * math::Math::kStandardGravity, 0.0F, 0.0F});
        }

        world.step(kStep);
        widest = std::max(widest, widestGap(articulation, options));
    }

    const math::Vec3 loadPosition = articulation.getLink(load).getPosition();
    ASSERT_TRUE(loadPosition.isFinite());
    EXPECT_LT(widest, 1.0e-3F);
    EXPECT_GT(std::abs(loadPosition.x), 1.0F);
    EXPECT_LT((loadPosition - kHook).getLength(), kLinkLength * 12.0F + kLoadRadius + 1.0e-3F);
}

TEST_F(Articulation3DTest, CatchesARagdollOnTheGroundUnderACrateWithinTheLimitsOfItsJoints) {
    PhysicsWorld3D world({}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = box({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.8F});
    const math::Vec3 up{0.0F, 1.0F, 0.0F};
    const float lift = 0.6F;
    Articulation3D::Options options;
    options.links.push_back({.joint = Articulation3D::JointType::Free, .shape = box({0.3F, 0.2F, 0.2F}), .position = {0.0F, 1.0F + lift, 0.0F}, .mass = 10.0F});
    options.links.push_back({.parent = 0, .shape = box({0.32F, 0.35F, 0.2F}), .position = {0.0F, 1.3F + lift, 0.0F}, .mass = 15.0F, .point = {0.0F, 1.1F + lift, 0.0F}, .axis = up, .lower = -0.4F, .upper = 0.4F, .swingLimit = 0.5F, .damping = 2.0F});
    options.links.push_back({.parent = 1, .shape = sphere(0.11F), .position = {0.0F, 1.6F + lift, 0.0F}, .mass = 4.0F, .point = {0.0F, 1.48F + lift, 0.0F}, .axis = up, .swingLimit = 0.6F, .damping = 1.0F});
    for (const float side : {-0.1F, 0.1F}) {
        options.links.push_back({.parent = 0, .shape = capsule(0.6F, 0.07F), .position = {side, 0.5F + lift, 0.0F}, .mass = 8.0F, .point = {side, 0.9F + lift, 0.0F}, .axis = up, .lower = -0.3F, .upper = 0.3F, .swingLimit = 1.0F, .damping = 2.0F});
    }

    for (const float side : {-0.22F, 0.22F}) {
        options.links.push_back({.parent = 1, .shape = capsule(0.4F, 0.05F), .position = {side, 1.2F + lift, 0.0F}, .mass = 3.0F, .point = {side, 1.45F + lift, 0.0F}, .axis = up, .swingLimit = 1.2F, .damping = 1.0F});
    }

    Articulation3D ragdoll(world, options);
    const Body3D crate = world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {0.0F, 3.2F, 0.0F}, .mass = 60.0F});
    float widest = 0.0F;
    float deepest = 0.0F;
    for (int step = 0; step < 240; ++step) {
        world.step(kStep);
        widest = std::max(widest, widestGap(ragdoll, options));
        for (std::size_t index = 1; index < options.links.size(); ++index) {
            deepest = std::max(deepest, swingOf(ragdoll, index, up) - *options.links[index].swingLimit);
        }
    }

    EXPECT_LT(widest, 1.0e-3F);
    EXPECT_LT(deepest, 0.1F);
    for (std::size_t index = 0; index < options.links.size(); ++index) {
        const math::Vec3 position = ragdoll.getLink(index).getPosition();
        ASSERT_TRUE(position.isFinite());
        EXPECT_GT(position.y, 0.0F) << "Link " << index + 1 << " sank into the ground.";
    }

    EXPECT_LT(crate.getPosition().y, 2.5F);
    EXPECT_GT(crate.getPosition().y, 0.2F);
}

TEST_F(Articulation3DTest, DrivesItsJointsWithSpringsWithinTheirLimits) {
    PhysicsWorld3D world({}, backend);
    world.setGravity({});
    const std::shared_ptr<const CollisionShape3D> rod = box({1.0F, 0.1F, 0.1F});
    const math::Vec3 turn{0.0F, 0.0F, 1.0F};
    Articulation3D free(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = rod, .position = {0.5F, 0.0F, 0.0F}, .mass = 2.0F, .axis = turn, .damping = 10.0F, .stiffness = 50.0F}}});
    Articulation3D held(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = rod, .position = {0.5F, 0.0F, 3.0F}, .mass = 2.0F, .point = {0.0F, 0.0F, 3.0F}, .axis = turn, .upper = 0.5F, .damping = 10.0F, .stiffness = 50.0F}}});
    free.setJointTarget(0, 0.8F);
    held.setJointTarget(0, 0.8F);
    for (int step = 0; step < 240; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(free.getJointPosition(0), 0.8F, 0.02F);
    EXPECT_NEAR(held.getJointPosition(0), 0.5F, 0.02F);
    EXPECT_NEAR(free.getLink(0).getPosition().y, 0.5F * std::sin(0.8F), 0.02F);
}

TEST_F(Articulation3DTest, HoldsASlideAtItsLowerLimitUnderGravity) {
    PhysicsWorld3D world({}, backend);
    Articulation3D slide(world, {.links = {{.joint = Articulation3D::JointType::Prismatic, .shape = box({0.2F, 0.2F, 0.2F}), .position = {0.0F, 2.0F, 0.0F}, .mass = 5.0F, .point = {0.0F, 2.0F, 0.0F}, .lower = -0.4F}}});
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(slide.getJointPosition(0), -0.4F, 0.01F);
    EXPECT_NEAR(slide.getLink(0).getPosition().y, 1.6F, 0.01F);
    EXPECT_NEAR(slide.getJointVelocity(0), 0.0F, 0.05F);
}

// The top of the floor lies at the height 0 under a sensor that fills the way down to it, and a floor that moves starts once the box lies on it.
TEST_F(Articulation3DTest, RestsAFlatBoxStillOnTheContactsOfItsCorners) {
    struct Case {
        const char* name;
        Body3D::Type type;
        math::Vec3 velocity;
    };

    const std::array<Case, 3> cases{{{"ground", Body3D::Type::Static, {}}, {"platform that carries it aside", Body3D::Type::Kinematic, {0.5F, 0.0F, 0.0F}}, {"platform that lifts it", Body3D::Type::Kinematic, {0.0F, 0.5F, 0.0F}}}};
    for (const Case& given : cases) {
        SCOPED_TRACE(given.name);
        PhysicsWorld3D world({}, backend);
        world.addBody({.type = Body3D::Type::Static, .shape = box({20.0F, 0.1F, 20.0F}), .position = {0.0F, 0.2F, 0.0F}, .sensor = true});
        Body3D floor = world.addBody({.type = given.type, .shape = box({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.8F});
        const Articulation3D articulation(world, slab(0.4F, false));
        for (int step = 0; step < 120; ++step) {
            world.step(kStep);
        }

        if (given.type == Body3D::Type::Kinematic) {
            floor.setLinearVelocity(given.velocity);
        }

        for (int step = 0; step < 60; ++step) {
            world.step(kStep);
        }

        const math::Vec3 rest = articulation.getRootTransform().position - floor.getPosition();
        for (int step = 0; step < 60; ++step) {
            world.step(kStep);
        }

        const Body3D::Transform later = articulation.getRootTransform();
        const math::Vec3 place = later.position - floor.getPosition();
        const math::Vec3 up{0.0F, 1.0F, 0.0F};
        EXPECT_TRUE(articulation.isAwake());
        EXPECT_LE(place.y, 0.6F + kRestTolerance);
        EXPECT_GE(place.y, 0.6F - world.getPenetrationSlop() - kRestTolerance);
        EXPECT_NEAR(place.y, rest.y, kStillTolerance);
        EXPECT_LT((place - rest).getLength(), 1.0e-3F);
        EXPECT_GT(math::Vec3::dot(later.rotation.rotate(up), up), 0.9999F);
        EXPECT_LT(articulation.getRootAngularVelocity().getLength(), 0.01F);
        EXPECT_LT((articulation.getRootLinearVelocity() - given.velocity).getLength(), 0.01F);
    }
}

TEST_F(Articulation3DTest, RestsOnAnotherArticulationUntilBothFallAsleep) {
    PhysicsWorld3D world({}, backend);
    addGround(world, box({20.0F, 1.0F, 20.0F}));
    const Articulation3D lower(world, slab(0.2F, true));
    const Articulation3D upper(world, slab(0.6F, true));
    for (int step = 0; step < 240; ++step) {
        world.step(kStep);
    }

    const float slop = world.getPenetrationSlop();
    const float bottom = lower.getRootTransform().position.y;
    const float gap = upper.getRootTransform().position.y - bottom;
    EXPECT_FALSE(lower.isAwake());
    EXPECT_FALSE(upper.isAwake());
    EXPECT_LE(bottom, 0.1F + kRestTolerance);
    EXPECT_GE(bottom, 0.1F - slop - kRestTolerance);
    EXPECT_LE(gap, 0.2F + kRestTolerance);
    EXPECT_GE(gap, 0.2F - slop - kRestTolerance);
}

// The two links overlap where their joint holds them, and only the lower one reaches the ground.
TEST_F(Articulation3DTest, ReportsTheContactsOfItsLinksWithTheGroundButNotWithEachOther) {
    PhysicsWorld3D world({}, backend);
    addGround(world, box({20.0F, 1.0F, 20.0F}));
    Articulation3D::Options options = slab(0.15F, false);
    options.links.push_back({.parent = 0, .joint = Articulation3D::JointType::Fixed, .shape = box({0.4F, 0.4F, 0.4F}), .position = {0.0F, 0.35F, 0.0F}, .mass = 5.0F, .point = {0.0F, 0.25F, 0.0F}});
    const Articulation3D articulation(world, options);
    for (std::size_t index = 0; index < options.links.size(); ++index) {
        Body3D link = articulation.getLink(index);
        link.setCollideWithStatic(true);
    }

    std::vector<std::pair<Body3D, Body3D>> pairs;
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
        for (const ContactEvent3D& contact : world.getContactBegins()) {
            pairs.emplace_back(contact.first, contact.second);
        }
    }

    ASSERT_EQ(pairs.size(), 1U);
    EXPECT_TRUE(pairs.front().first == articulation.getLink(0) || pairs.front().second == articulation.getLink(0));
}

TEST_F(Articulation3DTest, FallsAsleepOnceStillAndWakesWhenSomethingReachesIt) {
    PhysicsWorld3D world({}, backend);
    addGround(world, box({20.0F, 1.0F, 20.0F}));
    Articulation3D articulation(world, slab(0.4F, true));
    for (int step = 0; step < 180 && articulation.isAwake(); ++step) {
        world.step(kStep);
    }

    ASSERT_FALSE(articulation.isAwake());
    const Body3D::Transform asleep = articulation.getRootTransform();
    articulation.applyForce(0, {0.0F, 2000.0F, 0.0F}, std::nullopt, {.wake = false});
    world.step(kStep);
    EXPECT_FALSE(articulation.isAwake());
    EXPECT_EQ(articulation.getRootTransform().position, asleep.position);

    const Body3D ball = world.addBody({.shape = sphere(0.2F), .position = {0.0F, 1.5F, 0.0F}, .mass = 5.0F});
    bool woke = false;
    for (int step = 0; step < 60 && !woke; ++step) {
        world.step(kStep);
        woke = articulation.isAwake();
    }

    EXPECT_TRUE(woke);
    EXPECT_GT(ball.getPosition().y, 0.2F);
    for (int step = 0; step < 240 && articulation.isAwake(); ++step) {
        world.step(kStep);
    }

    ASSERT_FALSE(articulation.isAwake());
    articulation.setRootLinearVelocity({1.0F, 0.0F, 0.0F});
    EXPECT_TRUE(articulation.isAwake());
}

TEST_F(Articulation3DTest, FallsOnceTheGroundItSleepsOnLeaves) {
    PhysicsWorld3D world({}, backend);
    Body3D ground = world.addBody({.type = Body3D::Type::Static, .shape = box({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}});
    const Articulation3D articulation(world, slab(0.2F, true));
    for (int step = 0; step < 180 && articulation.isAwake(); ++step) {
        world.step(kStep);
    }

    ASSERT_FALSE(articulation.isAwake());
    ground.remove();
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    EXPECT_LT(articulation.getRootTransform().position.y, -2.0F);
}

// A rollback goes back to a step before the target moved, so the arm drives to the target that it had then.
TEST_F(Articulation3DTest, RestoresTheTargetsOfItsJoints) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.1F, 0.1F}), .position = {0.5F, 2.0F, 0.0F}, .mass = 2.0F, .point = {0.0F, 2.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 10.0F, .stiffness = 400.0F}}});
    arm.setJointTarget(0, 0.5F);
    PhysicsWorld3D::State state;
    world.save(state);
    arm.setJointTarget(0, -0.5F);
    world.step(kStep);
    world.restore(state);
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(arm.getJointPosition(0), 0.5F, 0.02F);
}

TEST_F(Articulation3DTest, WakesWhenTheTargetOfAJointMoves) {
    PhysicsWorld3D world({}, backend);
    Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.1F, 0.1F}), .position = {0.5F, 2.0F, 0.0F}, .mass = 2.0F, .point = {0.0F, 2.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 10.0F, .stiffness = 400.0F}}});
    world.setGravity({});
    for (int step = 0; step < 60 && arm.isAwake(); ++step) {
        world.step(kStep);
    }

    ASSERT_FALSE(arm.isAwake());
    arm.setJointTarget(0, 0.5F);
    EXPECT_TRUE(arm.isAwake());
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(arm.getJointPosition(0), 0.5F, 0.02F);
}

TEST_F(Articulation3DTest, TurnsTheDynamicBodyItHangsFromAndKeepsTheirCenterOfMassStill) {
    PhysicsWorld3D world({}, backend);
    world.setGravity({});
    Body3D carrier = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 3.0F, 0.0F}, .mass = 4.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
    Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.1F, 0.1F}), .position = {1.0F, 3.0F, 0.0F}, .mass = 2.0F, .point = {0.5F, 3.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 1.0F, .stiffness = 20.0F}}, .parent = carrier});
    const math::Vec3 center = (carrier.getWorldCenter() * 4.0F + arm.getLink(0).getWorldCenter() * 2.0F) / 6.0F;
    arm.setJointTarget(0, 1.0F);
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    const Body3D::Transform held = carrier.getTransform();
    const Body3D::Transform link = arm.getLink(0).getTransform();
    const math::Vec3 onCarrier = held.position + held.rotation.rotate({0.5F, 0.0F, 0.0F});
    const math::Vec3 onLink = link.position + link.rotation.rotate({-0.5F, 0.0F, 0.0F});
    const math::Vec3 moved = (carrier.getWorldCenter() * 4.0F + arm.getLink(0).getWorldCenter() * 2.0F) / 6.0F;
    EXPECT_LT((onLink - onCarrier).getLength(), 1.0e-3F);
    EXPECT_GT(carrier.getAngularVelocity().getLength(), 0.1F);
    EXPECT_LT((moved - center).getLength(), 0.02F);
}

TEST_F(Articulation3DTest, FallsWithTheDynamicBodyItHangsFrom) {
    PhysicsWorld3D world({}, backend);
    Body3D carrier = world.addBody({.shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 20.0F, 0.0F}, .mass = 10.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
    Articulation3D load(world, {.links = {{.joint = Articulation3D::JointType::Spherical, .shape = sphere(0.3F), .position = {0.0F, 18.0F, 0.0F}, .mass = 5.0F, .point = {0.0F, 19.5F, 0.0F}}}, .parent = carrier});
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    const float seconds = 30.0F * kStep;
    const float gravity = world.getGravity().y;
    EXPECT_NEAR(carrier.getLinearVelocity().y, gravity * seconds, 0.05F);
    EXPECT_NEAR(load.getLink(0).getPosition().y - carrier.getPosition().y, -2.0F, 1.0e-3F);
    EXPECT_NEAR(carrier.getPosition().y, 20.0F + 0.5F * gravity * seconds * seconds, 0.05F);
}

TEST_F(Articulation3DTest, FloatsTheBoatThatCarriesItDeeperByItsWeight) {
    EXPECT_NEAR(floatBoat(false), 0.0F, 0.01F);
    EXPECT_NEAR(floatBoat(true), -0.125F, 0.02F);
}

TEST_F(Articulation3DTest, PressesTheBodyThatCarriesItOntoTheGroundWithItsWeight) {
    // A cart of 10 kilograms holds 30 kilograms on a fixed joint, so a push of half the friction of the whole cannot slide it, while it would slide a cart that pressed the ground with its own weight alone.
    PhysicsWorld3D world({}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = box({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.5F});
    Body3D cart = world.addBody({.shape = box({1.0F, 0.5F, 1.0F}), .position = {0.0F, 0.25F, 0.0F}, .mass = 10.0F, .friction = 0.5F});
    Articulation3D load(world, {.links = {{.joint = Articulation3D::JointType::Fixed, .shape = box({0.5F, 0.5F, 0.5F}), .position = {0.0F, 0.75F, 0.0F}, .mass = 30.0F, .point = {0.0F, 0.5F, 0.0F}}}, .parent = cart});
    const float push = 0.25F * 40.0F * math::Math::kStandardGravity;
    for (int step = 0; step < 60; ++step) {
        cart.applyForce({push, 0.0F, 0.0F});
        world.step(kStep);
    }

    EXPECT_LT(std::abs(cart.getPosition().x), 0.01F);
    EXPECT_NEAR(cart.getPosition().y, 0.25F, 0.02F);
    EXPECT_NEAR(load.getLink(0).getPosition().y - cart.getPosition().y, 0.5F, 1.0e-3F);
}

TEST_F(Articulation3DTest, SwingsBackWhenTheKinematicPlatformThatCarriesItStarts) {
    // A rod of one meter on a pivot at its top end turns at one and a half times the jump of the speed of the pivot over its length, and the platform moves as the app asked.
    PhysicsWorld3D world({}, backend);
    Body3D platform = world.addBody({.type = Body3D::Type::Kinematic, .shape = box({1.0F, 0.2F, 1.0F}), .position = {0.0F, 5.0F, 0.0F}});
    Articulation3D pendulum(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({0.1F, 1.0F, 0.1F}), .position = {0.0F, 4.4F, 0.0F}, .mass = 1.0F, .point = {0.0F, 4.9F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}}}, .parent = platform});
    platform.setLinearVelocity({2.0F, 0.0F, 0.0F});
    world.step(kStep);
    EXPECT_NEAR(pendulum.getJointVelocity(0), -3.0F, 0.3F);

    for (int step = 1; step < 60; ++step) {
        world.step(kStep);
    }

    const Body3D::Transform rod = pendulum.getLink(0).getTransform();
    const math::Vec3 top = rod.position + rod.rotation.rotate({0.0F, 0.5F, 0.0F});
    EXPECT_NEAR(platform.getPosition().x, 2.0F, 1.0e-3F);
    EXPECT_LT((top - (platform.getPosition() + math::Vec3{0.0F, -0.1F, 0.0F})).getLength(), 1.0e-3F);
}

TEST_F(Articulation3DTest, HoldsItsBaseOnAStaticBodyThatTheAppPlaces) {
    PhysicsWorld3D world({}, backend);
    Body3D wall = world.addBody({.type = Body3D::Type::Static, .shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 2.0F, 0.0F}});
    Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.1F, 0.1F}), .position = {1.0F, 2.0F, 0.0F}, .mass = 2.0F, .point = {0.5F, 2.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 0.5F}}, .parent = wall});
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    EXPECT_LT(arm.getJointPosition(0), -0.1F);
    EXPECT_LT(gapOnWall(arm, wall), 1.0e-3F);
    wall.setTransform({.position = {3.0F, 2.0F, 0.0F}});
    world.step(kStep);
    EXPECT_LT(gapOnWall(arm, wall), 1.0e-3F);
    EXPECT_EQ(wall.getPosition(), (math::Vec3{3.0F, 2.0F, 0.0F}));
}

TEST_F(Articulation3DTest, StandsStillWhileItsParentIsNotEnabledAndFollowsItOnceItIsBack) {
    for (const Body3D::Type type : {Body3D::Type::Static, Body3D::Type::Kinematic, Body3D::Type::Dynamic}) {
        SCOPED_TRACE(core::EnumNames<Body3D::Type>::name(type));
        PhysicsWorld3D world({}, backend);
        Body3D wall = world.addBody({.type = type, .shape = box({1.0F, 1.0F, 1.0F}), .position = {0.0F, 2.0F, 0.0F}, .mass = 50.0F, .gravityScale = 0.0F});
        Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({1.0F, 0.1F, 0.1F}), .position = {1.0F, 2.0F, 0.0F}, .mass = 2.0F, .point = {0.5F, 2.0F, 0.0F}, .axis = {0.0F, 0.0F, 1.0F}, .damping = 0.5F}}, .parent = wall});
        world.step(kStep);
        wall.setEnabled(false);
        world.step(kStep);
        const math::Vec3 left = arm.getLink(0).getPosition();
        for (int step = 0; step < 60; ++step) {
            world.step(kStep);
        }

        EXPECT_LT(math::Vec3::distance(arm.getLink(0).getPosition(), left), 1.0e-4F);
        wall.setTransform({.position = {3.0F, 2.0F, 0.0F}});
        wall.setEnabled(true);
        for (int step = 0; step < 30; ++step) {
            world.step(kStep);
        }

        EXPECT_LT(arm.getJointPosition(0), -0.1F);
        EXPECT_LT(gapOnWall(arm, wall), 1.0e-3F);
        EXPECT_NEAR(wall.getPosition().x, 3.0F, 0.5F);
    }
}

TEST_F(Articulation3DTest, HoldsAHeavyArmLevelOnAPlankThatAJointHolds) {
    EXPECT_LT(sagUnderArm(Joint3D::Type::Fixed), 2.0e-3F);
    EXPECT_LT(sagUnderArm(Joint3D::Type::Hinge), 2.0e-3F);
}

TEST_F(Articulation3DTest, HoldsAHeavyArmOnASpringAtTheFrequencyItAsksFor) {
    // The spring takes the mass of the whole tree, so the box and its arm bounce at the frequency of the spring and rest as far below the length of the joint as gravity stretches a spring of that frequency, while the mass of the box alone would let them sink fifty times as far and bounce seven times slower.
    const std::vector<float> free = bounceOnSpring(0.0F, 150);
    std::vector<std::size_t> lows;
    for (std::size_t index = 1; index + 1 < free.size(); ++index) {
        if (free[index] < free[index - 1] && free[index] <= free[index + 1]) {
            lows.push_back(index);
        }
    }

    ASSERT_GE(lows.size(), 3U);
    const float period = static_cast<float>(lows.back() - lows.front()) * kStep / static_cast<float>(lows.size() - 1);
    EXPECT_NEAR(period, 1.0F / kSpringFrequency, 0.04F);

    const float omega = math::Math::kTau * kSpringFrequency;
    const std::vector<float> damped = bounceOnSpring(1.0F, 180);
    EXPECT_NEAR(3.0F - damped.back(), math::Math::kStandardGravity / (omega * omega), 0.01F);
}

TEST_F(Articulation3DTest, HangsACraneOnAPulleyAgainstACounterweightOfTheWholeTree) {
    // The crane and its arm weigh 40 kilograms, so a counterweight of 40 holds them still, and one of 60 lifts them at a fifth of gravity as fast as it falls.
    const auto [still, held] = liftOnPulley(40.0F);
    EXPECT_LT(std::abs(still), 0.01F);
    EXPECT_LT(std::abs(held), 0.01F);

    const auto [rise, fall] = liftOnPulley(60.0F);
    EXPECT_NEAR(rise, 0.1F * math::Math::kStandardGravity, 0.05F);
    EXPECT_NEAR(rise, -fall, 0.01F);
}

TEST_F(Articulation3DTest, PlacesAndMovesAFreeRootThroughItsSetters) {
    PhysicsWorld3D world({}, backend);
    world.setGravity({});
    Articulation3D articulation(world, slab(1.0F, false));
    const math::Quat turned = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.5F);
    articulation.setRootTransform({.position = {3.0F, 2.0F, 0.0F}, .rotation = turned});
    EXPECT_LT((articulation.getLink(0).getPosition() - math::Vec3{3.0F, 2.0F, 0.0F}).getLength(), 1.0e-5F);
    articulation.setRootLinearVelocity({1.0F, 0.0F, 0.0F});
    articulation.setRootAngularVelocity({0.0F, 0.5F, 0.0F});
    EXPECT_LT((articulation.getRootLinearVelocity() - math::Vec3{1.0F, 0.0F, 0.0F}).getLength(), 1.0e-5F);
    EXPECT_LT((articulation.getRootAngularVelocity() - math::Vec3{0.0F, 0.5F, 0.0F}).getLength(), 1.0e-5F);
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(articulation.getRootTransform().position.x, 4.0F, 0.01F);
    EXPECT_NEAR(articulation.getLink(0).getPosition().x, 4.0F, 0.01F);

    // A place that no step holds leaves the tree where it stands.
    EXPECT_THROW(articulation.setRootTransform({.position = {2.0e12F, 0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_NEAR(articulation.getRootTransform().position.x, 4.0F, 0.01F);

    Articulation3D hinge(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box({0.2F, 0.2F, 0.2F}), .axis = {0.0F, 0.0F, 1.0F}}}});
    EXPECT_THROW(hinge.setRootTransform({}), std::logic_error);
    EXPECT_THROW(articulation.setRootLinearVelocity({std::nanf(""), 0.0F, 0.0F}), std::invalid_argument);
}

TEST_F(Articulation3DTest, StepsAgainToTheSameHashFromASavedState) {
    PhysicsWorld3D world({}, backend);
    Articulation3D articulation(world, chain());
    articulation.setJointRotation(0, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.6F));
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    WorldState3D state;
    world.save(state);
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    const std::uint64_t ahead = world.computeStateHash();
    const math::Quat turned = articulation.getJointRotation(0);
    world.restore(state);
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    EXPECT_EQ(world.computeStateHash(), ahead);
    EXPECT_EQ(articulation.getJointRotation(0), turned);
}

TEST_F(Articulation3DTest, MovesItsAnchorWithTheOriginOfTheWorld) {
    PhysicsWorld3D world({}, backend);
    world.setGravity({});
    Articulation3D articulation(world, {.links = {{.joint = Articulation3D::JointType::Spherical, .shape = box({0.1F, 1.0F, 0.1F}), .position = {10.0F, 4.5F, 0.0F}, .point = {10.0F, 5.0F, 0.0F}}}});
    world.shiftOrigin({8.0F, 0.0F, 0.0F});
    articulation.setJointAngularVelocity(0, {0.0F, 0.0F, 1.0F});
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    const Body3D::Transform link = articulation.getLink(0).getTransform();
    const math::Vec3 top = link.position + link.rotation.rotate({0.0F, 0.5F, 0.0F});
    EXPECT_NEAR((top - math::Vec3{2.0F, 5.0F, 0.0F}).getLength(), 0.0F, 1.0e-3F);
    EXPECT_GT(std::abs(link.position.x - 2.0F), 0.1F);
}

TEST_F(Articulation3DTest, OwnsItsLinksAndTakesThemOutWhenItGoes) {
    PhysicsWorld3D world({}, backend);
    Articulation3D articulation(world, chain());
    Body3D link = articulation.getLink(3);
    EXPECT_EQ(articulation.getJointType(3), Articulation3D::JointType::Spherical);
    EXPECT_EQ(link.getType(), Body3D::Type::Kinematic);
    EXPECT_THROW(link.remove(), std::logic_error);
    EXPECT_THROW(link.setType(Body3D::Type::Dynamic), std::logic_error);
    EXPECT_THROW(static_cast<void>(articulation.getJointPosition(3)), std::logic_error);
    EXPECT_THROW(static_cast<void>(articulation.getLink(13)), std::out_of_range);
    EXPECT_EQ(world.getStats().bodies, 13);

    articulation.remove();
    EXPECT_FALSE(articulation.isValid());
    EXPECT_FALSE(link.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
    EXPECT_THROW(static_cast<void>(articulation.getJointRotation(0)), std::logic_error);
}

TEST_F(Articulation3DTest, RefusesOptionsWithSentencesThatNameThem) {
    PhysicsWorld3D world({}, backend);
    const std::shared_ptr<const CollisionShape3D> shape = box({0.2F, 0.2F, 0.2F});
    EXPECT_EQ(refusal(world, {}), "A 3D articulation needs the option \"links\", the links of its tree from the root down.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}}, .substeps = 0}), "The \"substeps\" of a 3D articulation go from 1 to 16, and its \"iterations\" from 1 to 64.");
    EXPECT_EQ(refusal(world, {.links = {{.parent = 0, .shape = shape}}}), "The first link of a 3D articulation is its root, which has no \"parent\".");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}, {.shape = shape}}}), "Link 2 of a 3D articulation needs a \"parent\" listed before it, since only the first link is the root.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}, {.parent = 0, .joint = Articulation3D::JointType::Free, .shape = shape}}}), "Link 2 of a 3D articulation has a \"free\" joint, which only the root takes.");
    EXPECT_EQ(refusal(world, {.links = {{.joint = Articulation3D::JointType::Fixed, .shape = shape, .lower = 0.0F}}}), "Link 1 of a 3D articulation has a \"fixed\" joint, which takes no limits, damping or stiffness.");
    EXPECT_EQ(refusal(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = shape, .swingLimit = 0.5F}}}), "Link 1 of a 3D articulation has a \"swingLimit\", which only a spherical joint takes.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape, .lower = 0.5F, .upper = -0.5F}}}), "Link 1 of a 3D articulation has a \"lower\" limit above its \"upper\" limit.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = backend->createShape({.geometry = CollisionShape3D::Plane{}})}}}), "Link 1 of a 3D articulation needs a \"shape\" with a volume, such as a box, a capsule or a convex hull.");
    PhysicsWorld3D other({}, backend);
    const Body3D foreign = other.addBody({.shape = shape});
    const Body3D crate = world.addBody({.shape = shape, .position = {0.0F, 2.0F, 0.0F}});
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}}, .parent = foreign}), "The \"parent\" of a 3D articulation must be a live body of its world, which carries the root of the tree. A root that holds to the world needs no parent.");
    EXPECT_EQ(refusal(world, {.links = {{.joint = Articulation3D::JointType::Free, .shape = shape}}, .parent = crate}), "The root of a 3D articulation that hangs from a \"parent\" needs a joint to it, such as \"fixed\", \"revolute\" or \"spherical\", instead of \"free\".");
    EXPECT_EQ(world.getStats().bodies, 1);
}

} // namespace haylen::physics3d
