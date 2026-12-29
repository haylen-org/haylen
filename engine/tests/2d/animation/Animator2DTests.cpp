#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/animation/BlendNodeProvider.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Phase.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/VectorExpectations.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation2d {

class Animator2DTest : public ::testing::Test {
  protected:
    static constexpr float kQuarterTurn = std::numbers::pi_v<float> * 0.5F;

    [[nodiscard]] std::shared_ptr<const Skeleton2D> hero() {
        return test::SkeletonFiles::load(app.engine().getGraphics());
    }

    [[nodiscard]] Animator2D addAnimator(const nodes2d::Node2D& node, const core::Json& options = core::Json::object()) {
        return Animator2D(node.addComponent(plugin().getAnimatorType(), options));
    }

    // The component of an animator, whose properties and removal a test changes.
    [[nodiscard]] static nodes::Component componentOf(const Animator2D& animator) {
        return animator.getComponent();
    }

    [[nodiscard]] Animation2DPlugin& plugin() {
        return app.engine().getService<Animation2DPlugin>();
    }

    // Moves the animators of a tree alone and hands out what they keyed, as a frame does.
    void update(nodes2d::NodeTree2D& tree, float seconds) {
        tree.getComponents().gatherQuestions(*plugin().getAnimatorType(), nodes::Phase::Update, seconds);
        plugin().getAnimatorType()->startPhase(nodes::Phase::Update, seconds);
        tree.getComponents().run(nodes::Phase::Update, seconds);
        plugin().getAnimatorType()->finishPhase(nodes::Phase::Update, seconds);
    }

    [[nodiscard]] std::shared_ptr<nodes2d::NodeTree2D> getTree() {
        return world->getTree<nodes2d::NodeTree2D>();
    }

    // The local pose of a bone of the pose of an animator, as of the last update.
    [[nodiscard]] static const Pose2D::BonePose& boneOf(const Animator2D& animator, std::string_view name) {
        const std::shared_ptr<Pose2D>& pose = animator.getPose();
        if (!pose) {
            throw std::runtime_error("The animator has no pose.");
        }

        const std::optional<std::size_t> bone = pose->findBone(name);
        if (!bone) {
            throw std::runtime_error("The skeleton has no bone \"" + std::string(name) + "\".");
        }

        return pose->getBonePose(*bone);
    }

    // A track of a plugin that keeps the last value an animator handed it.
    class Glow final : public animation::TrackProvider {
      public:
        void apply(const animation::TrackClient::Sample& sample) override {
            ++samples;
            node = sample.node;
            target = sample.target;
            value = sample.value;
            if (change) {
                std::exchange(change, {})();
            }
        }

        [[nodiscard]] math::Vec4 getRest(std::uint64_t, std::uint64_t, std::string_view) override {
            if (asked) {
                std::exchange(asked, {})();
            }

            return rest;
        }

        int samples = 0;
        std::uint64_t node = 0;
        std::string target;
        math::Vec4 value{};
        math::Vec4 rest{};

        // What the plugin changes while it takes the next value, and while it tells the next rest.
        std::function<void()> change;
        std::function<void()> asked;
    };

    // A blend node of a plugin that moves from the first layer to the second as the first number of the parameter goes from 0 to 1, or gives a weight past 1 once it is told to.
    class Stride final : public animation::BlendNodeProvider {
      public:
        void evaluate(const animation::BlendNodeClient::Step& step) override {
            if (change) {
                std::exchange(change, {})();
            }

            const varn::dataview::DataView view = varn::dataview::DataView::share(step.weights);
            const std::span<float> weights(reinterpret_cast<float*>(view.data()), step.count);
            weights[0] = 1.0F - step.parameter.x;
            weights[1] = overshoots ? 2.0F : step.parameter.x;
        }

        bool overshoots = false;

        // What the plugin changes while it weighs the next layers.
        std::function<void()> change;
    };

    // The result of a call of the contract, which is `HAYLEN_RESULT_OK` for a call that did not fail.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The engine keeps the entries of the owner 0 until it stops, so the providers outlive it.
    Glow glow;
    Stride stride;
    test::EngineFixture app;
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
};

TEST_F(Animator2DTest, PlaysTheClipItNamesOnThePoseOfItsSkeleton) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "wave"}});

    // The animator waits for a skeleton, and plays the clip it names once the skeleton holds it.
    EXPECT_FALSE(animator.isPlaying());
    EXPECT_EQ(animator.getPose(), nullptr);
    EXPECT_EQ(Animator2D::findPose(character), nullptr);
    animator.setSkeleton(hero());
    EXPECT_TRUE(animator.isPlaying());
    EXPECT_EQ(Animator2D::findPose(character), animator.getPose().get());
    app.frames(30, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.5F, 1e-3F);
    EXPECT_NEAR(animator.getTime(), 0.5F, 1e-3F);
    EXPECT_EQ(animator.getComponent().get("clip").getString(), "wave");

    // The properties of the component are those of the handle.
    componentOf(animator).set("speed", core::Variant::fromNumber(-1.0));
    EXPECT_EQ(animator.getSpeed(), -1.0F);
    componentOf(animator).set("paused", core::Variant::fromBool(true));
    app.frames(10, 1.0 / 60.0);
    EXPECT_NEAR(animator.getTime(), 0.5F, 1e-3F);

    // An empty name stops the animator, and a clip that the skeleton lacks is refused.
    animator.setClip("");
    EXPECT_FALSE(animator.isPlaying());
    EXPECT_THROW(animator.setClip("swim"), std::invalid_argument);
    animator.setSkeleton(nullptr);
    EXPECT_EQ(animator.getPose(), nullptr);
    EXPECT_THROW(animator.setClip("wave"), std::invalid_argument);
}

// A layer that shows nothing of its clip moves it without its events, while it still tells the end of its clip.
TEST_F(Animator2DTest, KeepsTheEventsOfALayerAtWeightZeroToItself) {
    Animator2D animator = addAnimator(getTree()->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    int heard = 0;
    int ended = 0;
    static_cast<void>(animator.onEvent([&heard](const animation::Event&) { ++heard; }));
    static_cast<void>(animator.onComplete([&ended](const animation::Event&) { ++ended; }));
    animator.addLayer("shown", {.clip = "wave", .loop = animation::Loop::Once});
    animator.addLayer("muted", {.clip = "wave", .weight = 0.0F, .loop = animation::Loop::Once});
    app.frames(90, 1.0 / 60.0);
    EXPECT_EQ(heard, 1);
    EXPECT_EQ(ended, 2);
}

TEST_F(Animator2DTest, ReportsTheEventsOfItsClipsAfterTheUpdatePhase) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    animator.setLoop(animation::Loop::Once);
    animator.setClip("wave");
    std::vector<std::string> heard;
    static_cast<void>(animator.onEvent([&heard](const animation::Event& event) { heard.push_back(event.name + ":" + event.data.at("foot").get<std::string>()); }));
    std::vector<std::string> ended;
    static_cast<void>(animator.onComplete([&ended](const animation::Event& event) { ended.push_back(event.name); }));

    // The listeners hear the event once the frame passes it, and the end once the clip that plays once reaches it.
    app.frames(40, 1.0 / 60.0);
    EXPECT_EQ(heard, (std::vector<std::string>{"step:left"}));
    EXPECT_TRUE(ended.empty());
    app.frames(40, 1.0 / 60.0);
    EXPECT_EQ(ended, (std::vector<std::string>{"wave"}));
    EXPECT_TRUE(animator.isFinished());

    // An animator that pauses as it hears an event, such as one that waits for the player on a step, hears it once.
    animator.setTime(0.0F);
    core::Connection pausing = animator.onEvent([&animator](const animation::Event&) { animator.setPaused(true); });
    app.frames(60, 1.0 / 60.0);
    EXPECT_EQ(heard.size(), 2U);
    pausing.disconnect();
    animator.setPaused(false);

    // A listener that takes the animator away ends the events of that animator.
    animator.setTime(0.0F);
    static_cast<void>(animator.onEvent([&animator](const animation::Event&) { componentOf(animator).remove(); }));
    app.frames(40, 1.0 / 60.0);
    EXPECT_FALSE(animator.isValid());
    EXPECT_EQ(heard.size(), 3U);
}

// Each layer mixes its clip over the clip of the animator and the layers under it by its weight, and a fade moves the weight evenly over its seconds.
TEST_F(Animator2DTest, MixesItsLayersOverItsClipByWeight) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "wave"}});
    animator.setSkeleton(hero());
    animator.addLayer("lift", {.clip = "lift", .weight = 0.5F, .loop = animation::Loop::Once});
    EXPECT_EQ(animator.getLayers(), (std::vector<std::string>{"lift"}));
    app.frames(70, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -37.0F});

    animator.fadeLayer("lift", 0.0F, 0.5F);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getLayerWeight("lift"), 0.25F, 1e-3F);
    animator.setPaused(true);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getLayerWeight("lift"), 0.25F, 1e-3F);
    animator.setPaused(false);
    app.frames(30, 1.0 / 60.0);
    EXPECT_EQ(animator.getLayerWeight("lift"), 0.0F);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -32.0F});

    // A clone keeps the layers, and a removed layer leaves the clip alone.
    const nodes2d::Node2D copy = character.clone();
    EXPECT_EQ(Animator2D(copy.findComponent(plugin().getAnimatorType())).getLayers(), animator.getLayers());
    animator.removeLayer("lift");
    EXPECT_TRUE(animator.getLayers().empty());
    EXPECT_TRUE(animator.isPlaying());
}

// A layer moves only the bones of its mask by their weights, with the slots on them, and a crossfade of the layer keeps to the mask too.
TEST_F(Animator2DTest, MovesOnlyTheBonesOfTheMaskOfALayerAndTheSlotsOnThem) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character);
    animator.setSkeleton(hero());
    animator.addLayer("arm", {.clip = "lift", .mask = {{"upper", 1.0F}}, .loop = animation::Loop::Once});
    animator.addLayer("half", {.clip = "lift", .weight = 0.0F, .mask = {{"body", 0.5F}}, .loop = animation::Loop::Once});
    app.frames(70, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -32.0F});

    animator.fadeLayer("half", 1.0F);
    app.frames(1, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -37.0F});

    // The flap hides the hand on the forearm and leaves the cape on the body at rest, also while it crossfades to the lift.
    animator.removeLayer("half");
    animator.removeLayer("arm");
    animator.addLayer("hand", {.clip = "flap", .mask = {{"lower", 1.0F}}});
    app.frames(40, 1.0 / 60.0);
    const std::shared_ptr<Pose2D>& pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    const Skeleton2D& skeleton = pose->getSkeleton();
    const std::size_t hand = *skeleton.findSlot("hand");
    const std::size_t cape = *skeleton.findSlot("cape");
    EXPECT_EQ(pose->getSlotPose(hand).attachment, nullptr);
    EXPECT_TRUE(std::ranges::all_of(pose->getSlotPose(cape).deform, [](float offset) { return offset == 0.0F; }));

    Animator2D::StateGraphTarget target(animator, "hand");
    target.play("lift", 0.0F, {.seconds = 0.5F});
    app.frames(15, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -32.0F});
    EXPECT_TRUE(std::ranges::all_of(pose->getSlotPose(cape).deform, [](float offset) { return offset == 0.0F; }));
}

TEST_F(Animator2DTest, SavesTheNameOfItsClipAndCopiesItsPoseToAClone) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "wave"}, {"speed", 0.5F}, {"loop", "pingPong"}});
    animator.setSkeleton(hero());
    animator.setTime(0.25F);
    const core::Json saved = tree->getComponents().save(character);
    EXPECT_EQ(saved, (core::Json{{"animator2d", {{"clip", "wave"}, {"time", 0.25F}, {"speed", 0.5F}, {"loop", "pingPong"}}}}));

    // A loaded animator gets its skeleton from the app again and starts at the saved time.
    const nodes2d::Node2D loadedNode = tree->add({.name = "Loaded"});
    tree->getComponents().load(loadedNode, saved, app.engine().getService<nodes::NodesPlugin>().getComponentTypes());
    Animator2D loaded(loadedNode.findComponent(plugin().getAnimatorType()));
    EXPECT_FALSE(loaded.isPlaying());
    loaded.setSkeleton(hero());
    EXPECT_NEAR(loaded.getTime(), 0.25F, 1e-6F);
    EXPECT_EQ(loaded.getLoop(), animation::Loop::PingPong);

    // The copy shares the skeleton, keeps a pose of its own and plays on from the time of the original.
    app.frames(15, 1.0 / 60.0);
    const nodes2d::Node2D copy = character.clone();
    Animator2D copied(copy.findComponent(plugin().getAnimatorType()));
    EXPECT_EQ(copied.getSkeleton(), animator.getSkeleton());
    EXPECT_NE(copied.getPose(), animator.getPose());
    EXPECT_NEAR(copied.getTime(), animator.getTime(), 1e-6F);
    EXPECT_NEAR(boneOf(copied, "upper").rotation, boneOf(animator, "upper").rotation, 1e-6F);
    copied.setPaused(true);
    app.frames(15, 1.0 / 60.0);
    EXPECT_GT(animator.getTime(), copied.getTime());
}

// A transition of a state graph crossfades: the clip of the state before plays on without its events and gives way to the new clip over the fade.
TEST_F(Animator2DTest, CrossfadesTheTransitionsOfAStateGraph) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    std::vector<std::string> heard;
    static_cast<void>(animator.onEvent([&heard](const animation::Event& event) { heard.push_back(event.name); }));

    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"lifting": false}, "initial": "wave", "states": {"wave": {"clip": "wave"}, "lift": {"clip": "lift"}}, "transitions": [{"from": "wave", "to": "lift", "when": "lifting", "fade": 0.5}]})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(animator));
    EXPECT_EQ(animator.getClip(), "wave");
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.75F, 1e-3F);

    // Two thirds of the way through the fade the wave, which reached 0.58, keeps a third of the arm, and its event passes unheard.
    player.setBoolean("lifting", true);
    player.update(0.0F);
    EXPECT_EQ(animator.getClip(), "lift");
    app.frames(20, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn - kQuarterTurn * (0.25F + 20.0F / 60.0F) / 3.0F, 1e-3F);
    EXPECT_TRUE(heard.empty());

    // Once the fade ends, the lift alone poses the arm, which it leaves at its rest.
    app.frames(20, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn, 1e-5F);
    EXPECT_EQ(animator.getLoop(), animation::Loop::Loop);
}

// A crossfade that starts before the one under it ended goes on from the pose that shows, however often it happens, on the clip of the animator and on a layer, so no update moves a bone farther than the clips and their fades do, and a rollback into two crossfades at once plays them again.
TEST_F(Animator2DTest, CrossfadesOutOfACrossfadeWithoutAJump) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    animator.setSkeleton(hero());
    Animator2D layered = addAnimator(tree->add({.name = "Rider"}));
    layered.setSkeleton(hero());
    layered.addLayer("arm", {.clip = "wave", .weight = 1.0F});
    const std::array<Animator2D*, 2> animators{&animator, &layered};

    for (std::size_t which = 0; which < animators.size(); ++which) {
        Animator2D& moving = *animators[which];
        Animator2D::StateGraphTarget target = which == 0 ? Animator2D::StateGraphTarget(moving) : Animator2D::StateGraphTarget(moving, "arm");
        core::StatePart<Animator2D> part(moving);
        std::vector<float> rotations;
        // clang-format off
        const auto step = [&](std::uint64_t index) {
            if (index == 15 || index == 33) {
                target.play("lift", 0.0F, {.seconds = 0.3F});
            } else if (index == 24 || (index > 40 && index < 60)) {
                target.play("wave", 0.0F, {.seconds = 0.3F});
            }

            tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);
            return boneOf(moving, "upper").rotation;
        };
        // clang-format on

        for (std::uint64_t index = 0; index < 90; ++index) {
            if (index == 40) {
                part.save(index);
            }

            rotations.push_back(step(index));
            const float moved = index == 0 ? 0.0F : std::abs(rotations[index] - rotations[index - 1]);
            EXPECT_LT(moved, 0.15F) << "Animator " << which << " at the update " << index << ".";
        }

        const std::uint64_t ahead = moving.computeStateHash();
        part.restore(40);
        for (std::uint64_t index = 40; index < 90; ++index) {
            ASSERT_EQ(step(index), rotations[index]) << "Animator " << which << " at the update " << index << ".";
        }
        EXPECT_EQ(moving.computeStateHash(), ahead);
    }
}

// A clip that turns at its ends and stands on its way back goes on that way as it fades out, on a layer too, and in a copy of its animator.
TEST_F(Animator2DTest, KeepsTheWayBackOfAClipThroughACrossfadeAndACopy) {
    const nodes2d::Node2D character = getTree()->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "lift"}, {"loop", "pingPong"}});
    animator.setSkeleton(hero());
    app.frames(75, 1.0 / 60.0);
    EXPECT_NEAR(animator.getTime(), 0.75F, 1e-3F);
    const nodes2d::Node2D copy = character.clone();
    const Animator2D copied(copy.findComponent(plugin().getAnimatorType()));

    // The lift moves the body by ten units over its second, so at its half on the way back, half a fade later, it lifts the body by half of five.
    Animator2D::StateGraphTarget target(animator);
    target.play("wave", 0.0F, {.seconds = 0.5F});
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "body").position.y, -34.5F, 2e-2F);
    EXPECT_NEAR(copied.getTime(), 0.5F, 1e-3F);

    Animator2D layered = addAnimator(getTree()->add({.name = "Rider"}), {{"clip", "wave"}});
    layered.setSkeleton(hero());
    layered.addLayer("seat", {.clip = "lift", .weight = 1.0F, .loop = animation::Loop::PingPong});
    app.frames(75, 1.0 / 60.0);
    Animator2D::StateGraphTarget seat(layered, "seat");
    seat.play("wave", 0.0F, {.seconds = 0.5F});
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(layered, "body").position.y, -34.5F, 2e-2F);
}

// A fade along an easing that starts slowly gives the new clip less of the pose early on, and a clip that plays once without holding its last pose lets go of it at its end.
TEST_F(Animator2DTest, FollowsTheCurveOfAFadeAndLetsGoOfAClipThatEndsWithoutHolding) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"lifting": false}, "initial": "wave", "states": {"wave": {"clip": "wave"}, "lift": {"clip": "lift"}}, "transitions": [{"from": "wave", "to": "lift", "when": "lifting", "fade": 0.5, "curve": "quadIn"}]})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(animator));
    app.frames(15, 1.0 / 60.0);
    player.setBoolean("lifting", true);
    player.update(0.0F);
    app.frames(20, 1.0 / 60.0);
    const float lift = 4.0F / 9.0F;
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn - kQuarterTurn * (0.25F + 20.0F / 60.0F) * (1.0F - lift), 1e-3F);

    animator.setClip("lift");
    animator.setLoop(animation::Loop::Once);
    app.frames(70, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -42.0F});
    animator.setHolding(false);
    app.frames(1, 1.0 / 60.0);
    test::VectorExpectations::expectNear(boneOf(animator, "body").position, {0.0F, -32.0F});
}

TEST_F(Animator2DTest, PlaysTheStatesOfAGraphOnALayer) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    animator.setSkeleton(hero());
    animator.addLayer("body", {.clip = "wave", .weight = 1.0F});
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"lifting": false}, "initial": "rest", "states": {"rest": {"clip": "flap"}, "lift": {"clip": "lift"}}, "transitions": [{"from": "rest", "to": "lift", "when": "lifting", "fade": 0.25}]})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(animator, "body"));
    player.setBoolean("lifting", true);
    player.update(0.0F);
    app.frames(45, 1.0 / 60.0);

    // The layer plays the lift over the wave of the animator, which plays on, and the flap that it faded from moves no bone.
    EXPECT_NEAR(boneOf(animator, "body").position.y, -39.5F, 1e-2F);
    EXPECT_EQ(animator.getClip(), "wave");
    EXPECT_THROW(static_cast<void>(animation::StateGraphPlayer(graph, std::make_shared<Animator2D::StateGraphTarget>(animator, "legs"))), std::invalid_argument);
}

// The clip of the animator blends trees, while a layer keeps one clip.
TEST_F(Animator2DTest, BlendsTheTreeOfAStateOnTheClipOfTheAnimatorAlone) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "lift"}});
    animator.setSkeleton(hero());
    animator.addLayer("body", {.clip = "wave", .weight = 0.0F});
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"lean": 0}, "states": {"stand": {"tree": {"node": "blend2", "inputs": ["wave", "lift"], "by": "lean"}}}})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(animator));

    // The tree takes the whole pose, so the animator lets go of its clip, and the wave of the tree poses the arm from its start.
    EXPECT_TRUE(animator.getClip().empty());
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.75F, 1e-3F);

    EXPECT_THROW(static_cast<void>(animation::StateGraphPlayer(graph, std::make_shared<Animator2D::StateGraphTarget>(animator, "body"))), std::invalid_argument);
}

// The trees of two graphs name their clips by the same places, so a graph that takes over from another plays its own clips.
TEST_F(Animator2DTest, PlaysTheClipsOfTheTreeOfAnotherGraph) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    const auto target = std::make_shared<Animator2D::StateGraphTarget>(animator);
    const animation::StateGraphPlayer before(std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"states": {"stand": {"tree": "wave"}}})"), "wave.animgraph"))), target);
    app.frames(15, 1.0 / 60.0);
    const animation::StateGraphPlayer after(std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"states": {"stand": {"tree": "lift"}}})"), "lift.animgraph"))), target);
    app.frames(30, 1.0 / 60.0);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn, 1e-3F);
    EXPECT_NEAR(boneOf(animator, "body").position.y, -37.0F, 1e-3F);
}

// A 2D clip differs from the rest pose, so an additive layer adds its turn over the clip under it, and the add node of a tree adds its clip by the weight of the node over the clip it blends.
TEST_F(Animator2DTest, AddsTheClipsOfAdditiveLayersAndTreesOverThePose) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D layered = addAnimator(tree->add({.name = "Layered"}), {{"clip", "wave"}});
    layered.setSkeleton(hero());
    layered.addLayer("again", {.clip = "wave", .mode = animation::LayerMode::Additive});

    Animator2D blended = addAnimator(tree->add({.name = "Blended"}));
    blended.setSkeleton(hero());
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"states": {"stand": {"tree": {"node": "add", "base": "wave", "additive": "lift", "weight": 0.5}}}})"), "graph.animgraph")));
    const animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(blended));
    app.frames(30, 1.0 / 60.0);

    // Half a second turns the arm an eighth of a turn from its rest, which the layer adds once more, so it points along the body.
    EXPECT_NEAR(boneOf(layered, "upper").rotation, 0.0F, 1e-3F);
    EXPECT_NEAR(boneOf(layered, "body").position.y, -32.0F, 1e-3F);

    // The lift moves the body up by five at half a second, which the node adds by half.
    EXPECT_NEAR(boneOf(blended, "upper").rotation, kQuarterTurn * 0.5F, 1e-3F);
    EXPECT_NEAR(boneOf(blended, "body").position.y, -34.5F, 1e-3F);
}

// The updates of an animator whose clips rest leave its pose alone, and pose it again once the time, a weight, the place of the pose or somebody else changed it.
TEST_F(Animator2DTest, PosesOnlyWhatChangedWhileItsClipsRest) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    animator.setSkeleton(hero());
    animator.addLayer("lift", {.clip = "lift", .weight = 0.0F});
    animator.setPaused(true);
    update(*tree, 0.1F);

    Pose2D& pose = *animator.getPose();
    const std::uint64_t rested = pose.getRevision();
    update(*tree, 0.1F);
    update(*tree, 0.1F);
    EXPECT_EQ(pose.getRevision(), rested);

    animator.setTime(0.5F);
    update(*tree, 0.1F);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.5F, 1e-3F);

    pose.getBonePose(*pose.findBone("upper")).rotation = 3.0F;
    update(*tree, 0.1F);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.5F, 1e-3F);

    animator.fadeLayer("lift", 1.0F, 0.0F);
    update(*tree, 0.1F);
    EXPECT_NEAR(boneOf(animator, "upper").rotation, kQuarterTurn * 0.5F, 1e-3F);
    const float under = pose.getBoneWorld(0).tx;
    pose.position.x += 10.0F;
    update(*tree, 0.1F);
    EXPECT_NEAR(pose.getBoneWorld(0).tx, under + 10.0F, 1e-3F);
}

TEST_F(Animator2DTest, UpdatesItsCrossfadesAndLayersWithoutAllocating) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "lift"}});
    animator.setSkeleton(hero());
    animator.addLayer("wave", {.clip = "wave", .mask = {{"upper", 1.0F}}});
    animator.fadeLayer("wave", 0.0F, 1.0F);
    Animator2D::StateGraphTarget target(animator);
    target.play("wave", 0.0F, {.seconds = 1.0F});
    tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 10; ++frame) {
        tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A simulation that rolls back takes the clip, its crossfade and the layers back to a step through the part of the animator, which poses the pose at it, and the steps after it reach the same state as the first time, while the part allocates nothing once it kept a state of every step.
// The speed moves evenly toward the speed of the change, a paused animator holds it, a clip that starts meanwhile takes it on, and setting the speed ends the change.
TEST_F(Animator2DTest, SlowsToAStopOverTheSecondsOfAChangeOfSpeed) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    animator.setSkeleton(hero());
    // clang-format off
    const auto run = [&tree](int updates) {
        for (int update = 0; update < updates; ++update) {
            tree->getComponents().run(nodes::Phase::Update, 0.05F);
        }
    };
    // clang-format on

    animator.fadeSpeed(0.0F, 0.5F);
    run(5);
    EXPECT_NEAR(animator.getSpeed(), 0.5F, 1e-3F);
    animator.setPaused(true);
    run(5);
    EXPECT_NEAR(animator.getSpeed(), 0.5F, 1e-3F);
    animator.setPaused(false);

    animator.setClip("lift");
    run(6);
    EXPECT_EQ(animator.getSpeed(), 0.0F);
    const float rest = animator.getTime();
    run(3);
    EXPECT_EQ(animator.getTime(), rest);

    animator.fadeSpeed(2.0F, 1.0F);
    animator.setSpeed(1.0F);
    run(3);
    EXPECT_EQ(animator.getSpeed(), 1.0F);
    EXPECT_THROW(animator.fadeSpeed(0.5F, -1.0F), std::invalid_argument);
}

TEST_F(Animator2DTest, RollsBackItsClipCrossfadeAndLayersThroughAPartOfTheSnapshots) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    Animator2D animator = addAnimator(tree->add({.name = "Hero"}), {{"clip", "wave"}});
    animator.setSkeleton(hero());
    animator.addLayer("flap", {.clip = "flap", .weight = 0.0F});
    Animator2D::StateGraphTarget target(animator);
    core::StatePart<Animator2D> part(animator);

    // clang-format off
    const auto step = [&](std::uint64_t index) {
        part.save(index);
        if (index == 3) {
            target.play("lift", 0.0F, {.seconds = 0.4F});
            animator.fadeLayer("flap", 1.0F, 0.3F);
            animator.fadeSpeed(-1.0F, 0.4F);
        }

        tree->getComponents().run(nodes::Phase::Update, 0.1F);
        return boneOf(animator, "upper").rotation;
    };
    // clang-format on

    std::vector<float> rotations;
    for (std::uint64_t index = 0; index < 9; ++index) {
        rotations.push_back(step(index));
    }
    const std::uint64_t ahead = animator.computeStateHash();

    // The step 5 lies inside the crossfade, whose wave the restore plays again by name.
    part.restore(5);
    EXPECT_EQ(animator.getClip(), "lift");
    EXPECT_EQ(boneOf(animator, "upper").rotation, rotations[4]);
    for (std::uint64_t index = 5; index < 9; ++index) {
        EXPECT_EQ(step(index), rotations[index]) << "Step " << index << ".";
    }
    EXPECT_EQ(animator.computeStateHash(), ahead);
    EXPECT_EQ(animator.getLayerWeight("flap"), 1.0F);

    const test::AllocationTracker tracker;
    for (std::uint64_t index = 7; index < 9; ++index) {
        part.restore(index);
        part.save(index);
    }
    EXPECT_EQ(tracker.getTotal(), 0U);

    // A state keeps the layers of its animator, so an animator with other layers refuses it.
    animator.removeLayer("flap");
    EXPECT_THROW(part.restore(8), std::invalid_argument);
}

// A step before a clip joined the blend of a tree comes back without that clip, so the players of a game with rollback agree on the state of the step.
TEST_F(Animator2DTest, RollsBackTheClipsThatJoinedATree) {
    Animator2D animator = addAnimator(getTree()->add({.name = "Hero"}));
    animator.setSkeleton(hero());
    Animator2D::StateGraphTarget target(animator);
    const animation::BlendTree::Leaf first{.clip = "wave", .weight = 1.0F, .key = 1};
    target.blend(std::span(&first, 1), 1.0F);
    core::StatePart<Animator2D> part(animator);
    part.save(0);
    const std::uint64_t alone = animator.computeStateHash();

    const std::array<animation::BlendTree::Leaf, 2> both{{{.clip = "lift", .weight = 0.5F, .key = 2}, {.clip = "wave", .weight = 0.5F, .key = 1}}};
    target.blend(both, 1.0F);
    app.frames(3, 1.0 / 60.0);
    part.restore(0);
    EXPECT_EQ(animator.computeStateHash(), alone);
}

TEST_F(Animator2DTest, RefusesWhatItCannotPlay) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character);
    EXPECT_THROW(animator.addLayer("wave", {.clip = "wave"}), std::invalid_argument);
    animator.setSkeleton(hero());
    animator.addLayer("wave", {.clip = "wave"});
    EXPECT_THROW(animator.addLayer("wave", {.clip = "wave"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("", {.clip = "wave"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("swim", {.clip = "swim"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("heavy", {.clip = "wave", .weight = 2.0F}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("tail", {.clip = "wave", .mask = {{"tail", 1.0F}}}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("strong", {.clip = "wave", .mask = {{"upper", 1.5F}}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(animator.getLayerWeight("swim")), std::invalid_argument);
    EXPECT_THROW(animator.fadeLayer("wave", 1.0F, -1.0F), std::invalid_argument);
    EXPECT_THROW(animator.fadeLayer("wave", 1.5F), std::invalid_argument);
    EXPECT_THROW(componentOf(animator).set("loop", core::Variant::fromString("twice")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(character.addComponent(plugin().getAnimatorType())), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tree->add({}).addComponent(plugin().getAnimatorType(), {{"time", -1.0F}})), std::invalid_argument);
    animator.setClip("wave");
    EXPECT_THROW(animator.setTime(2.0F), std::invalid_argument);

    // A saved time past the end of the clip leaves the animator without the skeleton, whole for another time.
    Animator2D loaded = addAnimator(tree->add({.name = "Loaded"}), {{"clip", "wave"}, {"time", 5.0F}});
    EXPECT_THROW(loaded.setSkeleton(hero()), std::invalid_argument);
    EXPECT_EQ(loaded.getSkeleton(), nullptr);
    loaded.setTime(0.5F);
    loaded.setSkeleton(hero());
    EXPECT_FLOAT_EQ(loaded.getTime(), 0.5F);
}

// A track of a plugin receives the value of its target that the clips and the layers of an animator mixed over its rest, once in every update, and a blend node of a plugin sets the weights of the layers it blends from the parameter of the animator, without allocating.
TEST_F(Animator2DTest, HandsTheTracksOfPluginsTheirValuesAndBlendsLayersThroughTheBlendNodesOfPlugins) {
    const animation::TracksClient tracks = app.engine().getClient<animation::TracksClient>();
    const animation::BlendNodesClient blendNodes = app.engine().getClient<animation::BlendNodesClient>();
    const std::shared_ptr<const Skeleton2D> glowing = test::SkeletonFiles::load(app.engine().getGraphics(), test::SkeletonFiles::kGlowingSkeleton);
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    const nodes2d::Node2D character = tree->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "idle"}});

    // A skeleton that keys a track that no plugin added is refused, and the animator stays as it was.
    EXPECT_EQ(resultOf([&] { animator.setSkeleton(glowing); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(animator.getPose(), nullptr);

    const HaylenHandle glowHandle = tracks.add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    blendNodes.add("test.stride", stride.getClient(), test::Owners::make(app.engine()));
    EXPECT_EQ(resultOf([&] { tracks.add("glow", glow.getClient(), test::Owners::make(app.engine())); }), HAYLEN_RESULT_INVALID);
    animator.setSkeleton(glowing);
    for (int frame = 0; frame < 5; ++frame) {
        update(*tree, 0.1F);
    }

    EXPECT_EQ(glow.samples, 5);
    EXPECT_EQ(glow.node, character.getKey());
    EXPECT_EQ(glow.target, "aura");
    EXPECT_NEAR(glow.value.x, 0.5F, 1e-5F);
    EXPECT_NEAR(glow.value.y, 0.25F, 1e-5F);
    EXPECT_NEAR(animator.getPose()->getChannel("test.glow", "aura").x, 0.5F, 1e-5F);
    EXPECT_THROW(static_cast<void>(animator.getPose()->getChannel("test.glow", "halo")), std::invalid_argument);

    // A clip that leaves the target unkeyed hands the track the rest that the track reported when the skeleton joined the animator.
    glow.rest = {3.0F, 0.0F, 0.0F, 0.0F};
    animator.setSkeleton(glowing);
    animator.setClip("still");
    update(*tree, 0.1F);
    EXPECT_FLOAT_EQ(glow.value.x, 3.0F);
    glow.rest = {};
    animator.setSkeleton(glowing);
    animator.setClip("idle");
    animator.setTime(0.5F);

    // The blend node sets the weights of its layers, so the walk shows three quarters over the idle and the run a quarter over both.
    animator.addLayer("walk", {.clip = "walk", .weight = 0.0F});
    animator.addLayer("run", {.clip = "run", .weight = 0.0F});
    EXPECT_THROW(animator.setBlend(Animator2D::Blend{.node = "test.stride", .layers = {"walk", "swim"}}), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { animator.setBlend(Animator2D::Blend{.node = "test.hop", .layers = {"walk"}}); }), HAYLEN_RESULT_NOT_FOUND);
    animator.setBlend(Animator2D::Blend{.node = "test.stride", .layers = {"walk", "run"}});
    animator.setBlendParameter({0.25F, 0.0F});
    animator.setPaused(true);
    update(*tree, 0.1F);
    EXPECT_FLOAT_EQ(animator.getLayerWeight("walk"), 0.75F);
    EXPECT_FLOAT_EQ(animator.getLayerWeight("run"), 0.25F);
    const float walked = 0.5F + (2.0F - 0.5F) * 0.75F;
    EXPECT_NEAR(glow.value.x, walked + (4.0F - walked) * 0.25F, 1e-5F);
    EXPECT_THROW(animator.removeLayer("run"), std::invalid_argument);
    {
        const test::AllocationTracker tracker;
        update(*tree, 0.1F);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    // A weight outside 0 to 1 stops the update with a sentence that names the blend node.
    stride.overshoots = true;
    EXPECT_THROW(update(*tree, 0.1F), std::logic_error);
    stride.overshoots = false;

    // A track that leaves its registry fails the animators that still play it at their next update.
    tracks.remove(glowHandle);
    EXPECT_THROW(update(*tree, 0.1F), std::logic_error);
    animator.setBlend(std::nullopt);
    animator.removeLayer("run");
    EXPECT_EQ(animator.getLayers(), std::vector<std::string>{"walk"});
}

// A character whose track fails, such as an aura whose effect is gone, reports the failure and keeps no other character from its glow.
TEST_F(Animator2DTest, HandsEveryTrackItsValueWhenOneFails) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    const std::shared_ptr<const Skeleton2D> glowing = test::SkeletonFiles::load(app.engine().getGraphics(), test::SkeletonFiles::kGlowingSkeleton);
    const std::shared_ptr<nodes2d::NodeTree2D> tree = getTree();
    std::vector<Animator2D> characters;
    for (const char* name : {"First", "Second"}) {
        Animator2D& animator = characters.emplace_back(addAnimator(tree->add({.name = name}), {{"clip", "idle"}}));
        animator.setSkeleton(glowing);
    }

    glow.change = [] { throw std::runtime_error("The aura is gone."); };
    EXPECT_EQ(resultOf([this, &tree] { update(*tree, 0.25F); }), HAYLEN_RESULT_FAILED);
    EXPECT_EQ(glow.samples, 2);
    EXPECT_EQ(glow.node, characters[1].getComponent().getNode().getKey());
    EXPECT_NEAR(glow.value.x, 0.25F, 1e-5F);
    update(*tree, 0.25F);
    EXPECT_EQ(glow.samples, 4);
}

// A track of a plugin may run code of the app, which may take the skeleton of the animator that hands it a value or remove an animator, and every other animator still moves.
TEST_F(Animator2DTest, LetsATrackOfAPluginChangeTheAnimatorThatPlaysIt) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    const std::shared_ptr<const Skeleton2D> glowing = test::SkeletonFiles::load(app.engine().getGraphics(), test::SkeletonFiles::kGlowingSkeleton);
    nodes2d::Node2D first = getTree()->add({.name = "First"});
    const nodes2d::Node2D second = getTree()->add({.name = "Second"});
    Animator2D leaving = addAnimator(first, {{"clip", "idle"}});
    Animator2D staying = addAnimator(second, {{"clip", "idle"}});
    leaving.setSkeleton(glowing);
    staying.setSkeleton(glowing);
    glow.change = [&leaving] { leaving.setSkeleton(nullptr); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(leaving.getPose(), nullptr);
    EXPECT_EQ(glow.node, second.getKey());

    leaving.setSkeleton(glowing);
    glow.change = [&first] { first.destroy(); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_FALSE(leaving.isValid());
    EXPECT_EQ(glow.node, second.getKey());
    EXPECT_NEAR(staying.getTime(), 2.0F / 60.0F, 1e-4F);
}

// A track of a plugin may run code of the app while it tells its rest too, so the clip that started meanwhile plays from the new skeleton, the skeleton given last stays, and an animator that went away takes none.
TEST_F(Animator2DTest, LetsARestStartAnotherClipOrRemoveTheAnimator) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    const std::shared_ptr<const Skeleton2D> glowing = test::SkeletonFiles::load(app.engine().getGraphics(), test::SkeletonFiles::kGlowingSkeleton);
    const std::shared_ptr<const Skeleton2D> plain = hero();
    nodes2d::Node2D character = getTree()->add({.name = "Hero"});
    Animator2D animator = addAnimator(character, {{"clip", "idle"}});
    animator.setSkeleton(glowing);
    glow.asked = [&animator] { animator.setClip("still"); };
    animator.setSkeleton(glowing);
    EXPECT_EQ(animator.getClip(), "still");
    EXPECT_TRUE(animator.isPlaying());

    glow.asked = [&animator, &plain] { animator.setSkeleton(plain); };
    animator.setSkeleton(glowing);
    EXPECT_EQ(animator.getPose()->getSkeletonPointer(), plain);

    glow.asked = [&character] { character.destroy(); };
    animator.setSkeleton(glowing);
    EXPECT_FALSE(animator.isValid());
}

// A blend node of a plugin may run code of the app too, which may remove the animator that asks it, and every other animator still blends.
TEST_F(Animator2DTest, LetsABlendNodeRemoveTheAnimatorThatAsksIt) {
    app.engine().getClient<animation::BlendNodesClient>().add("test.stride", stride.getClient(), test::Owners::make(app.engine()));
    std::vector<nodes2d::Node2D> characters;
    std::vector<Animator2D> animators;
    for (const char* name : {"First", "Second"}) {
        Animator2D& animator = animators.emplace_back(addAnimator(characters.emplace_back(getTree()->add({.name = name}))));
        animator.setSkeleton(hero());
        animator.addLayer("wave", {.clip = "wave", .weight = 0.0F});
        animator.addLayer("lift", {.clip = "lift", .weight = 0.0F});
        animator.setBlend(Animator2D::Blend{.node = "test.stride", .layers = {"wave", "lift"}});
        animator.setBlendParameter({0.25F, 0.0F});
    }

    stride.change = [&characters] { characters[0].destroy(); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(app.engine().getError(), nullptr);
    EXPECT_FALSE(animators[0].isValid());
    EXPECT_FLOAT_EQ(animators[1].getLayerWeight("wave"), 0.75F);
}

} // namespace haylen::animation2d
