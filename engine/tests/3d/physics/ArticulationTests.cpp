#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/World.hpp"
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

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> box(math::Vec3 size) const {
        return backend.createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> capsule(float height, float radius) const {
        return backend.createShape({.geometry = CollisionShape3D::Capsule{.height = height, .radius = radius}});
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> sphere(float radius) const {
        return backend.createShape({.geometry = CollisionShape3D::Sphere{.radius = radius}});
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

    // The widest gap that a joint opened between the point it holds on its parent, or on the world, and the point it holds on its link, measured on the bodies of the world where the steps left them.
    [[nodiscard]] static float widestGap(const Articulation3D& articulation, const Articulation3D::Options& options) {
        float widest = 0.0F;
        for (std::size_t index = 0; index < options.links.size(); ++index) {
            const Articulation3D::Link& link = options.links[index];
            const Body::Transform body = articulation.getLink(index).getTransform();
            const math::Vec3 onLink = body.position + body.rotation.rotate(link.rotation.getInverse().rotate(link.point - link.position));
            math::Vec3 onParent = link.point;
            if (link.parent) {
                const Articulation3D::Link& above = options.links[*link.parent];
                const Body::Transform parent = articulation.getLink(*link.parent).getTransform();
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

    // Returns the sentence that making an articulation of the options throws, or an empty text when it makes one.
    static std::string refusal(World& world, const Articulation3D::Options& options) {
        try {
            const Articulation3D articulation(world, options);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    jolt::Backend backend;
};

TEST_F(Articulation3DTest, KeepsEveryJointOfLightLinksClosedUnderAHeavyLoadPulledSideways) {
    World world({}, backend);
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
    World world({}, backend);
    world.addBody({.type = Body::Type::Static, .shape = box({20.0F, 1.0F, 20.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.8F});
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
    const Body crate = world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {0.0F, 3.2F, 0.0F}, .mass = 60.0F});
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
    World world({}, backend);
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
    World world({}, backend);
    Articulation3D slide(world, {.links = {{.joint = Articulation3D::JointType::Prismatic, .shape = box({0.2F, 0.2F, 0.2F}), .position = {0.0F, 2.0F, 0.0F}, .mass = 5.0F, .point = {0.0F, 2.0F, 0.0F}, .lower = -0.4F}}});
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(slide.getJointPosition(0), -0.4F, 0.01F);
    EXPECT_NEAR(slide.getLink(0).getPosition().y, 1.6F, 0.01F);
    EXPECT_NEAR(slide.getJointVelocity(0), 0.0F, 0.05F);
}

TEST_F(Articulation3DTest, StepsAgainToTheSameHashFromASavedState) {
    World world({}, backend);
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
    World world({}, backend);
    world.setGravity({});
    Articulation3D articulation(world, {.links = {{.joint = Articulation3D::JointType::Spherical, .shape = box({0.1F, 1.0F, 0.1F}), .position = {10.0F, 4.5F, 0.0F}, .point = {10.0F, 5.0F, 0.0F}}}});
    world.shiftOrigin({8.0F, 0.0F, 0.0F});
    articulation.setJointAngularVelocity(0, {0.0F, 0.0F, 1.0F});
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
    }

    const Body::Transform link = articulation.getLink(0).getTransform();
    const math::Vec3 top = link.position + link.rotation.rotate({0.0F, 0.5F, 0.0F});
    EXPECT_NEAR((top - math::Vec3{2.0F, 5.0F, 0.0F}).getLength(), 0.0F, 1.0e-3F);
    EXPECT_GT(std::abs(link.position.x - 2.0F), 0.1F);
}

TEST_F(Articulation3DTest, OwnsItsLinksAndTakesThemOutWhenItGoes) {
    World world({}, backend);
    Articulation3D articulation(world, chain());
    Body link = articulation.getLink(3);
    EXPECT_EQ(articulation.getJointType(3), Articulation3D::JointType::Spherical);
    EXPECT_EQ(link.getType(), Body::Type::Kinematic);
    EXPECT_THROW(link.destroy(), std::logic_error);
    EXPECT_THROW(link.setType(Body::Type::Dynamic), std::logic_error);
    EXPECT_THROW(static_cast<void>(articulation.getJointPosition(3)), std::logic_error);
    EXPECT_THROW(static_cast<void>(articulation.getLink(13)), std::out_of_range);
    EXPECT_EQ(world.getStats().bodies, 13);

    articulation.destroy();
    EXPECT_FALSE(articulation.isValid());
    EXPECT_FALSE(link.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
    EXPECT_THROW(static_cast<void>(articulation.getJointRotation(0)), std::logic_error);
}

TEST_F(Articulation3DTest, RefusesOptionsWithSentencesThatNameThem) {
    World world({}, backend);
    const std::shared_ptr<const CollisionShape3D> shape = box({0.2F, 0.2F, 0.2F});
    EXPECT_EQ(refusal(world, {}), "A 3D articulation needs the option \"links\", the links of its tree from the root down.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}}, .substeps = 0}), "The \"substeps\" of a 3D articulation go from 1 to 16, and its \"iterations\" from 1 to 64.");
    EXPECT_EQ(refusal(world, {.links = {{.parent = 0, .shape = shape}}}), "The first link of a 3D articulation is its root, which has no \"parent\".");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}, {.shape = shape}}}), "Link 2 of a 3D articulation needs a \"parent\" listed before it, since only the first link is the root.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape}, {.parent = 0, .joint = Articulation3D::JointType::Free, .shape = shape}}}), "Link 2 of a 3D articulation has a \"free\" joint, which only the root takes.");
    EXPECT_EQ(refusal(world, {.links = {{.joint = Articulation3D::JointType::Fixed, .shape = shape, .lower = 0.0F}}}), "Link 1 of a 3D articulation has a \"fixed\" joint, which takes no limits, damping or stiffness.");
    EXPECT_EQ(refusal(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = shape, .swingLimit = 0.5F}}}), "Link 1 of a 3D articulation has a \"swingLimit\", which only a spherical joint takes.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = shape, .lower = 0.5F, .upper = -0.5F}}}), "Link 1 of a 3D articulation has a \"lower\" limit above its \"upper\" limit.");
    EXPECT_EQ(refusal(world, {.links = {{.shape = backend.createShape({.geometry = CollisionShape3D::Plane{}})}}}), "Link 1 of a 3D articulation needs a \"shape\" with a volume, such as a box, a capsule or a convex hull.");
    EXPECT_EQ(world.getStats().bodies, 0);
}

} // namespace haylen::physics3d
