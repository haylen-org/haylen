#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/ModifierPose2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Phase.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::animation2d {

// Runs the skeleton modifiers of 2D animators in the frames of an engine, over a skeleton whose body hangs an arm of two bones.
class SkeletonModifier2DTest : public ::testing::Test {
  protected:
    static constexpr float kQuarterTurn = std::numbers::pi_v<float> * 0.5F;
    static constexpr const char* kBareSkeleton = R"({"atlas": "hero.json", "bones": [{"name": "root"}]})";

    // A modifier of a test that moves one bone, through a function, and counts its updates, which it saves. It refuses a skeleton with the error that a modifier of a plugin fails with.
    class Mover final : public SkeletonModifier2D {
      public:
        using Move = std::function<void(ModifierPose2D& pose, std::size_t bone)>;

        Mover(std::string name, Move function) : boneName(std::move(name)), move(std::move(function)) {}

        void bind(const Skeleton2D& skeleton) override {
            const std::optional<std::size_t> found = skeleton.findBone(boneName);
            if (!found) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The skeleton lacks the bone \"{}\".", boneName));
            }

            bone = *found;
            bound = &skeleton;
        }
        void apply(ModifierPose2D& pose) override {
            ++updates;
            move(pose, bone);
        }
        [[nodiscard]] bool isMoving() const override {
            return swings;
        }
        void reset() override {
            ++resets;
        }
        void save(std::vector<float>& values) const override {
            values.assign(1, updates);
        }
        void restore(std::span<const float> values) override {
            updates = values.front();
        }

        float updates = 0.0F;
        int resets = 0;
        bool swings = false;
        const Skeleton2D* bound = nullptr;

      private:
        std::string boneName;
        Move move;
        std::size_t bone = 0;
    };

    [[nodiscard]] Animator2D addAnimator(const nodes2d::Node2D& node, const core::Json& options = core::Json::object()) {
        Animator2D animator(node.addComponent(app.engine().getService<Animation2DPlugin>().getAnimatorType(), options));
        animator.setSkeleton(test::SkeletonFiles::load(app.engine().getGraphics()));
        return animator;
    }

    // The place in the space of the skeleton of a bone of the pose that an animator shows.
    [[nodiscard]] static nodes2d::NodePlacement2D placeOf(const Animator2D& animator, std::string_view bone) {
        const std::shared_ptr<Pose2D>& pose = animator.getPose();
        return nodes2d::NodePlacement2D::of(pose->getBoneWorld(pose->findBone(bone).value()));
    }

    static void expectNear(math::Vec2 value, math::Vec2 expected) {
        EXPECT_NEAR(value.x, expected.x, 0.001F);
        EXPECT_NEAR(value.y, expected.y, 0.001F);
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
};

// Every update starts from what the clips wrote, so a modifier that adds to a bone never piles up, the next modifier starts from what the one before left, and the pose is the one of the clips once the last one leaves.
TEST_F(SkeletonModifier2DTest, RunsInOrderOverThePoseOfTheClips) {
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    const math::Vec2 rest = placeOf(animator, "body").position;
    // clang-format off
    const Mover::Move raise = [](ModifierPose2D& pose, std::size_t bone) {
        nodes2d::NodePlacement2D place = pose.getTransform(bone);
        place.position.y -= 10.0F;
        pose.setTransform(bone, place);
    };
    const Mover::Move halve = [](ModifierPose2D& pose, std::size_t bone) {
        nodes2d::NodePlacement2D place = pose.getTransform(bone);
        place.position.y *= 0.5F;
        pose.setTransform(bone, place);
    };
    // clang-format on
    animator.addModifier("raise", std::make_shared<Mover>("body", raise));
    animator.addModifier("halve", std::make_shared<Mover>("body", halve));
    app.frames(3);
    expectNear(placeOf(animator, "body").position, {rest.x, (rest.y - 10.0F) * 0.5F});
    EXPECT_EQ(animator.getModifiers(), (std::vector<std::string>{"raise", "halve"}));

    animator.removeModifier("halve");
    animator.fadeModifier("raise", 0.5F);
    app.frames(1);
    expectNear(placeOf(animator, "body").position, {rest.x, rest.y - 5.0F});
    EXPECT_FLOAT_EQ(animator.getModifierWeight("raise"), 0.5F);

    // A copy of the character takes no modifiers along, so it stands as the clips pose it.
    const nodes2d::Node2D twin = tree->find("Hero").clone();
    expectNear(placeOf(Animator2D(twin.findComponent(app.engine().getService<Animation2DPlugin>().getAnimatorType())), "body").position, rest);

    animator.removeModifier("raise");
    expectNear(placeOf(animator, "body").position, rest);
}

// A character that a game put away and shows elsewhere starts its cape from where it stands now, instead of swinging it over the way between, also after a rollback to a moment while it was away.
TEST_F(SkeletonModifier2DTest, StartsAnewOnceItsNodeIsBack) {
    nodes2d::Node2D hero = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(hero, {{"clip", "wave"}});
    const auto cape = std::make_shared<Mover>("body", [](ModifierPose2D&, std::size_t) {});
    animator.addModifier("cape", cape);
    app.frames(2);
    EXPECT_EQ(cape->resets, 0);

    hero.setEnabled(false);
    app.frames(2);
    Animator2D::State away;
    animator.save(away);
    hero.setEnabled(true);
    app.frames(2);
    EXPECT_EQ(cape->resets, 1);
    animator.restore(away);
    app.frames(2);
    EXPECT_EQ(cape->resets, 2);

    hero.setScale({0.0F, 0.0F});
    app.frames(2);
    hero.setScale({1.0F, 1.0F});
    app.frames(2);
    EXPECT_EQ(cape->resets, 3);
}

// The space of the skeleton is the one of the node, so a mirrored and turned character reaches a node of the world with the same bone, and what hangs from the bone follows it.
TEST_F(SkeletonModifier2DTest, ReachesANodeOfTheWorldFromAMirroredCharacter) {
    const nodes2d::Node2D hero = tree->add({.name = "Hero", .position = {200.0F, 100.0F}, .rotation = 0.3F, .scale = {-2.0F, 2.0F}});
    const nodes2d::Node2D ball = tree->add({.name = "Ball", .position = {150.0F, 60.0F}});
    Animator2D animator = addAnimator(hero);
    // clang-format off
    const auto follow = std::make_shared<Mover>("lower", [target = ball](ModifierPose2D& pose, std::size_t bone) {
        nodes2d::NodePlacement2D place = pose.getModelTransform(bone);
        place.position = pose.resolve({.node = target}).position;
        pose.setModelTransform(bone, place);
    });
    // clang-format on
    animator.addModifier("follow", follow);
    app.frames(1);
    expectNear(hero.toWorld(placeOf(animator, "lower").position), {150.0F, 60.0F});

    // A turn keeps the place of the bone and carries what hangs from it.
    animator.removeModifier("follow");
    const math::Vec2 shoulder = placeOf(animator, "upper").position;
    const math::Vec2 elbow = placeOf(animator, "lower").position;
    animator.addModifier("turn", std::make_shared<Mover>("upper", [](ModifierPose2D& pose, std::size_t bone) { pose.rotateModel(bone, -kQuarterTurn); }));
    app.frames(1);
    expectNear(placeOf(animator, "upper").position, shoulder);
    const math::Vec2 arm = elbow - shoulder;
    expectNear(placeOf(animator, "lower").position, shoulder + math::Vec2{arm.y, -arm.x});
}

// An app that redraws on change draws on while a modifier swings, and a repeated update allocates nothing.
TEST_F(SkeletonModifier2DTest, AsksForFramesWhileItMovesAndAllocatesNothing) {
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    const auto sway = std::make_shared<Mover>("body", [](ModifierPose2D& pose, std::size_t bone) { pose.rotateModel(bone, 0.1F); });
    animator.addModifier("sway", sway, 0.5F);
    app.frames(2);

    Animation2DPlugin& plugin = app.engine().getService<Animation2DPlugin>();
    nodes::ComponentStore& store = tree->getComponents();
    animator.setPaused(true);
    app.frames(1);
    EXPECT_FALSE(store.isAnimating());
    sway->swings = true;
    app.frames(1);
    EXPECT_TRUE(store.isAnimating());

    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        store.run(nodes::Phase::Update, 0.01F);
        plugin.update(app.engine(), {});
        allocations = tracker.getAllocations();
    }
    EXPECT_EQ(allocations, 0U);
}

// A skeleton that lacks a bone of a modifier leaves the animator as it was, a modifier serves one animator, and one that fails leaves the pose of the clips.
TEST_F(SkeletonModifier2DTest, LeavesTheAnimatorAsItWasWhenItFails) {
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    const std::shared_ptr<const Skeleton2D> skeleton = animator.getSkeleton();
    const auto base = std::make_shared<Mover>("root", [](ModifierPose2D&, std::size_t) {});
    animator.addModifier("base", base);
    // clang-format off
    bool broken = false;
    const auto lift = std::make_shared<Mover>("body", [&broken](ModifierPose2D& pose, std::size_t bone) {
        pose.setTransform(bone, {.position = {0.0F, -500.0F}});
        if (broken) {
            throw std::runtime_error("The lift broke.");
        }
    });
    // clang-format on
    animator.addModifier("lift", lift);
    EXPECT_THROW(animator.setSkeleton(test::SkeletonFiles::load(app.engine().getGraphics(), kBareSkeleton)), core::ContractError);
    EXPECT_EQ(animator.getSkeleton(), skeleton);
    EXPECT_EQ(base->bound, skeleton.get());
    EXPECT_THROW(animator.addModifier("tail", std::make_shared<Mover>("tail", [](ModifierPose2D&, std::size_t) {})), core::ContractError);
    EXPECT_THROW(animator.addModifier("lift", std::make_shared<Mover>("body", [](ModifierPose2D&, std::size_t) {})), std::invalid_argument);
    EXPECT_THROW(addAnimator(tree->add({.name = "Twin"})).addModifier("lift", lift), std::invalid_argument);

    // The pose goes back to the clips also when none of them wrote it in the update, after the modifiers moved it in the one before.
    const math::Vec2 before = placeOf(animator, "body").position;
    app.frames(1);
    expectNear(placeOf(animator, "body").position, {0.0F, -500.0F});
    broken = true;
    tree->getComponents().run(nodes::Phase::Update, 0.01F);
    EXPECT_THROW(app.engine().getService<Animation2DPlugin>().update(app.engine(), {}), std::runtime_error);
    expectNear(placeOf(animator, "body").position, before);
}

// A rollback takes back the weight and what a modifier keeps, and refuses a state of other modifiers.
TEST_F(SkeletonModifier2DTest, RollsBackWithTheAnimator) {
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    const auto count = std::make_shared<Mover>("body", [](ModifierPose2D&, std::size_t) {});
    animator.addModifier("count", count);
    app.frames(2);
    Animator2D::State state;
    animator.save(state);
    const float updates = count->updates;
    const std::uint64_t hash = animator.computeStateHash();

    animator.fadeModifier("count", 0.0F, 10.0F);
    app.frames(3);
    EXPECT_NE(animator.computeStateHash(), hash);
    animator.restore(state);
    EXPECT_FLOAT_EQ(count->updates, updates);
    EXPECT_FLOAT_EQ(animator.getModifierWeight("count"), 1.0F);
    EXPECT_EQ(animator.computeStateHash(), hash);

    animator.removeModifier("count");
    EXPECT_THROW(animator.restore(state), std::invalid_argument);
}

} // namespace haylen::animation2d
