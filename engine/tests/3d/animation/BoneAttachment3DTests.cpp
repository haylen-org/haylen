#include <gtest/gtest.h>

#include <memory>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation3d {

class BoneAttachment3DTest : public ::testing::Test {
  protected:
    // A character whose hand moves from one meter to two meters along x in one second, with a sword in its hand half a meter up from the bone.
    struct Character {
        nodes3d::Node3D root{};
        nodes3d::Node3D sword{};
        Animator3D animator;
    };

    static std::shared_ptr<const Clip3D> reach() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "reach", .tracks = std::move(tracks)}));
    }

    [[nodiscard]] Character addCharacter(nodes3d::NodeTree3D& tree) {
        nodes3d::Node3D root = tree.add({.name = "Character", .position = {10.0F, 0.0F, 0.0F}});
        Animator3D animator(root.addComponent(plugin().getAnimatorType(), {{"clip", "reach"}}));
        animator.setSkeleton(skeleton);
        animator.addClip(reach());
        nodes3d::Node3D sword = root.add({.name = "Sword"});
        static_cast<void>(sword.addComponent(plugin().getBoneAttachmentType(), {{"bone", "Hand"}, {"offsetPosition", {0.0F, 0.5F, 0.0F}}}));
        return {.root = std::move(root), .sword = std::move(sword), .animator = std::move(animator)};
    }

    [[nodiscard]] animation3d::Animation3DPlugin& plugin() {
        return app.engine().getService<animation3d::Animation3DPlugin>();
    }

    [[nodiscard]] std::shared_ptr<nodes3d::NodeTree3D> getTree() {
        return world->getTree<nodes3d::NodeTree3D>();
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, 1e-3F);
        EXPECT_NEAR(actual.y, expected.y, 1e-3F);
        EXPECT_NEAR(actual.z, expected.z, 1e-3F);
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<const Skeleton3D> skeleton = std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Root"}, {.name = "Hand", .parent = 0}});
};

TEST_F(BoneAttachment3DTest, FollowsItsBoneInTheWorldWithItsOffset) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const Character character = addCharacter(*tree);
    app.frames(30, 1.0 / 60.0);
    expectNear(character.sword.getWorldPosition(), {11.5F, 0.5F, 0.0F});

    // A node deeper under the animator lands at the same place through the space of its parent.
    nodes3d::Node3D holder = character.root.add({.name = "Holder", .position = {0.0F, 3.0F, 0.0F}, .scale = {2.0F, 2.0F, 2.0F}});
    nodes3d::Node3D shield = holder.add({.name = "Shield"});
    static_cast<void>(shield.addComponent(plugin().getBoneAttachmentType(), {{"bone", "Hand"}, {"offsetRotation", {0.0F, 0.0F, std::numbers::sqrt2_v<float> / 2.0F, std::numbers::sqrt2_v<float> / 2.0F}}}));
    app.frames(1, 1.0 / 60.0);
    expectNear(shield.getWorldPosition(), character.root.toWorld({1.0F + 31.0F / 60.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(math::Quat::approximately(shield.getWorldRotation(), math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, std::numbers::pi_v<float> / 2.0F), 1e-4F));

    // The animator turning with its node takes the sword along.
    nodes3d::Node3D root = character.root;
    root.setRotation(math::Quat::fromAxisAngle(math::Vec3::up(), std::numbers::pi_v<float>));
    app.frames(1, 1.0 / 60.0);
    expectNear(character.sword.getWorldPosition(), root.toWorld({1.0F + 32.0F / 60.0F, 0.5F, 0.0F}));
}

TEST_F(BoneAttachment3DTest, HidesWithABoneThatAClipScalesToZeroAndShowsAgainWithIt) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    Character character = addCharacter(*tree);
    std::vector<Track3D> tracks;
    tracks.push_back(Track3D({.target = "Hand", .property = "scale", .type = Track3D::Type::Vec3, .interpolation = animation::Interpolation::Step, .times = {0.0F, 0.5F}, .values = {0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F}}));
    character.animator.addClip(std::make_shared<const Clip3D>(Clip3D({.name = "draw", .tracks = std::move(tracks), .duration = 1.0F})));
    character.animator.setClip("draw");
    app.frames(10, 1.0 / 60.0);
    expectNear(character.sword.getScale(), {0.0F, 0.0F, 0.0F});

    app.frames(30, 1.0 / 60.0);
    expectNear(character.sword.getScale(), {1.0F, 1.0F, 1.0F});
}

TEST_F(BoneAttachment3DTest, StaysWhereItIsWithoutTheBone) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const Character character = addCharacter(*tree);
    nodes::Component attachment = character.sword.findComponent(plugin().getBoneAttachmentType());
    attachment.set("bone", core::Variant::fromString("Tail"));
    nodes3d::Node3D sword = character.sword;
    sword.setPosition({0.0F, 7.0F, 0.0F});
    app.frames(10, 1.0 / 60.0);
    expectNear(sword.getPosition(), {0.0F, 7.0F, 0.0F});

    // A node with no animator above it stays too, and the attachment follows once the bone is there.
    nodes3d::Node3D loose = tree->add({.name = "Loose", .position = {1.0F, 2.0F, 3.0F}});
    static_cast<void>(loose.addComponent(plugin().getBoneAttachmentType(), {{"bone", "Hand"}}));
    app.frames(1, 1.0 / 60.0);
    expectNear(loose.getPosition(), {1.0F, 2.0F, 3.0F});
    attachment.set("bone", core::Variant::fromString("Hand"));
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(sword.getWorldPosition().y, 0.5F, 1e-3F);

    EXPECT_EQ(attachment.save(), (core::Json{{"bone", "Hand"}, {"offsetPosition", {0.0F, 0.5F, 0.0F}}}));
    EXPECT_THROW(attachment.set("offsetPosition", core::Variant::fromVec2({1.0F, 2.0F})), std::invalid_argument);
    EXPECT_THROW(attachment.set("offsetRotation", core::Variant::fromQuat({.x = 0.0F, .y = 0.0F, .z = 0.0F, .w = 0.0F})), std::invalid_argument);
    EXPECT_THROW(attachment.set("length", core::Variant::fromNumber(2.0)), std::invalid_argument);
}

// A camera beside the character rides on the hand by the path of its node and takes the place alone, so it keeps its own turn and size.
TEST_F(BoneAttachment3DTest, FollowsABoneOfTheNodeItNamesWithTheChosenParts) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    Character character = addCharacter(*tree);
    character.root.setScale({2.0F, 2.0F, 2.0F});
    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F);
    nodes3d::Node3D rig = tree->add({.name = "Rig", .position = {0.0F, 4.0F, 0.0F}});
    nodes3d::Node3D camera = rig.add({.name = "Camera", .rotation = turned});
    static_cast<void>(camera.addComponent(plugin().getBoneAttachmentType(), {{"target", "Character"}, {"bone", "Hand"}, {"followRotation", false}, {"followScale", false}}));
    character.root.setRotation(math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, std::numbers::pi_v<float> / 2.0F));
    app.frames(30, 1.0 / 60.0);
    expectNear(camera.getWorldPosition(), {10.0F, 3.0F, 0.0F});
    EXPECT_TRUE(math::Quat::approximately(camera.getRotation(), turned, 1e-4F));
    expectNear(camera.getScale(), {1.0F, 1.0F, 1.0F});
}

// A clone of an animated character shares its skeleton and clips, poses its own copy of the pose from the time of the original, and its attachments follow the bones of the clone.
TEST_F(BoneAttachment3DTest, AClonedCharacterFollowsItsOwnPose) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const Character character = addCharacter(*tree);
    app.frames(15, 1.0 / 60.0);

    nodes3d::Node3D copy = character.root.clone();
    copy.setPosition({-10.0F, 0.0F, 0.0F});
    Animator3D copied(copy.findComponent(plugin().getAnimatorType()));
    EXPECT_EQ(copied.getSkeleton(), character.animator.getSkeleton());
    EXPECT_EQ(copied.getClips(), character.animator.getClips());
    EXPECT_NE(copied.getPose(), character.animator.getPose());
    copied.setPaused(true);
    app.frames(15, 1.0 / 60.0);

    expectNear(character.sword.getWorldPosition(), {11.5F, 0.5F, 0.0F});
    expectNear(copy.find("Sword").getWorldPosition(), {-8.75F, 0.5F, 0.0F});
}

} // namespace haylen::animation3d
