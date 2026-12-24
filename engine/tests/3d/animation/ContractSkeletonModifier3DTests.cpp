#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "FollowBonePlugin.h"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Phase.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation3d {

// Plugins of every language add kinds of skeleton modifiers through `haylen.animation3d.SkeletonModifiers3D`, such as the kind of a plugin of C that moves a bone toward the target of the modifier.
class ContractSkeletonModifier3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Animation3DPlugin& plugin() {
        return app.engine().getService<Animation3DPlugin>();
    }

    // Makes a modifier of the kind of the plugin that moves the bone by a meter per second.
    [[nodiscard]] std::shared_ptr<SkeletonModifier3D> make(const core::Json& bone) {
        const core::Json description{{"kind", "c-follow-bone.follow"}, {"bone", bone}, {"speed", 1.0}};
        return plugin().getSkeletonModifiers().make(core::JsonReader(description, "the test"));
    }

    // The place of the hand along the x axis of its character, as of the last update.
    [[nodiscard]] static float handOf(const Animator3D& animator) {
        return animator.getPose()->getModelMatrices()[0].getTranslation().x;
    }

    // A modifier of the app that moves nothing, keeps the skeleton that it is bound to and fails once it is told to.
    class Witness final : public SkeletonModifier3D {
      public:
        void bind(const Skeleton3D& skeleton) override {
            bound = &skeleton;
        }
        void apply(ModifierPose3D&) override {
            if (fails) {
                throw std::runtime_error("The witness failed.");
            }
        }

        const Skeleton3D* bound = nullptr;
        bool fails = false;
    };

    // A modifier that an app still holds once the engine stopped and the plugin went.
    std::shared_ptr<SkeletonModifier3D> follow;

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-follow-bone", .entry = &haylen_plugin_c_follow_bone}}}};
};

TEST_F(ContractSkeletonModifier3DTest, APluginMovesABoneTowardTheTargetAndRollsItBack) {
    const std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const nodes3d::Node3D character = world->getTree<nodes3d::NodeTree3D>()->add({.name = "Character", .position = {2.0F, 0.0F, 0.0F}});
    Animator3D animator(character.addComponent(plugin().getAnimatorType()));
    animator.setSkeleton(std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Hand"}}));
    const auto witness = std::make_shared<Witness>();
    animator.addModifier("witness", witness);
    follow = make("Hand");
    follow->setTarget({.transform = {.position = {3.0F, 0.0F, 0.0F}}});
    animator.addModifier("follow", follow);
    core::StatePart<Animator3D> part(animator);

    app.frames(30, 1.0 / 60.0);
    const float middle = handOf(animator);
    EXPECT_NEAR(middle, 0.5F, 0.04F);
    EXPECT_TRUE(follow->isMoving());
    part.save(0);

    app.frames(60, 1.0 / 60.0);
    EXPECT_NEAR(handOf(animator), 1.0F, 1e-5F);
    EXPECT_FALSE(follow->isMoving());

    part.restore(0);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(handOf(animator), middle + 1.0F / 60.0F, 1e-4F);

    // A description without a bone and a bone that the skeleton lacks reach the app in the words of the plugin.
    EXPECT_THROW(static_cast<void>(make(nullptr)), core::ContractError);
    try {
        animator.addModifier("tail", make("Tail"));
        FAIL() << "The animator took a modifier of a bone that its skeleton lacks.";
    } catch (const core::ContractError& failure) {
        EXPECT_STREQ(failure.what(), "The skeleton lacks the bone \"Tail\" that the modifier moves.");
    }

    // A skeleton that the modifier of the plugin refuses leaves every modifier bound to the one that the animator keeps.
    EXPECT_THROW(animator.setSkeleton(std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Tail"}})), core::ContractError);
    EXPECT_EQ(witness->bound, animator.getSkeleton().get());

    // A modifier that fails gives the pose back as the clips wrote it, also when no clip wrote it in the update.
    EXPECT_GT(handOf(animator), 0.1F);
    witness->fails = true;
    character.getTree().getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);
    EXPECT_THROW(plugin().update(app.engine(), {}), std::runtime_error);
    EXPECT_NEAR(handOf(animator), 0.0F, 1e-5F);
}

} // namespace haylen::animation3d
