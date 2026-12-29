#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/AnimatorGroup3D.hpp"
#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/LimitAngularVelocity3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/ScriptNode3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/animation/SpringBones3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/animation/TwoBoneIk3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/BlendNodeProvider.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Phase.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/SpinnerComponent3D.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation3d {

class Animator3DTest : public ::testing::Test {
  protected:
    // A clip of one second that moves the hinge from zero to one meter up, with an event in its middle.
    static std::shared_ptr<const Clip3D> rise(std::string name = "open") {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hinge", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = std::move(name), .tracks = std::move(tracks), .events = {{.time = 0.5F, .name = "middle"}}}));
    }

    // A clip of one second that moves the hand bone from one meter to two meters along x.
    static std::shared_ptr<const Clip3D> reach() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "reach", .tracks = std::move(tracks)}));
    }

    // A clip of a stride of the length that moves the hand bone from zero to one meter along x, the same distance whatever the length, as a walk and a run cover one stride.
    static std::shared_ptr<const Clip3D> pace(std::string name, float seconds) {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, seconds}, .values = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = std::move(name), .tracks = std::move(tracks)}));
    }

    // How far the hand of the pose of an animator of the arm reached along x, as of the last update.
    [[nodiscard]] static float reachOf(const Animator3D& animator) {
        const Pose3D* pose = animator.getPose();
        if (pose == nullptr) {
            throw std::runtime_error("The animator has no pose.");
        }

        return pose->getModelMatrices()[1].getTranslation().x;
    }

    // A clip of one second in which the root bone walks one meter forward a hand above the ground while it turns a quarter turn to the left, as a walk along a curve does.
    static std::shared_ptr<const Clip3D> curve() {
        const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kHalfPi);
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Root", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.1F, 0.0F, 0.0F, 0.1F, -1.0F}}));
        tracks.push_back(Track3D({.target = "Root", .property = "rotation", .type = Track3D::Type::Quat, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F, turned.x, turned.y, turned.z, turned.w}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "curve", .tracks = std::move(tracks)}));
    }

    // A clip that holds the root and the hand at one place, for the layers over the reach.
    static std::shared_ptr<const Clip3D> hold(std::string name, math::Vec3 place) {
        std::vector<Track3D> tracks;
        for (const char* bone : {"Root", "Hand"}) {
            tracks.push_back(Track3D({.target = bone, .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {place.x, place.y, place.z, place.x, place.y, place.z}}));
        }
        return std::make_shared<const Clip3D>(Clip3D({.name = std::move(name), .tracks = std::move(tracks)}));
    }

    // A clip of one second that moves the hand bone along x and keys the target `Aura` of the track `test.glow` of a plugin from 0 to 1, with keys of the type that it names.
    static std::shared_ptr<const Clip3D> glowing(std::string name = "glowing", Track3D::Type type = Track3D::Type::Number) {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}}));
        if (type == Track3D::Type::String) {
            tracks.push_back(Track3D({.target = "Aura", .property = "test.glow", .type = type, .interpolation = animation::Interpolation::Step, .times = {0.0F}, .strings = {"bright"}}));
        } else {
            tracks.push_back(Track3D({.target = "Aura", .property = "test.glow", .type = type, .times = {0.0F, 1.0F}, .values = {0.0F, 1.0F}}));
        }
        return std::make_shared<const Clip3D>(Clip3D({.name = std::move(name), .tracks = std::move(tracks)}));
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

    // A modifier of an app that takes itself out of its animator and then raises the foot by a meter.
    class LeavingModifier final : public SkeletonModifier3D {
      public:
        LeavingModifier(Animator3D holding, std::string held) : animator(std::move(holding)), name(std::move(held)) {}

        void bind(const Skeleton3D&) override {}

        void apply(ModifierPose3D& pose) override {
            animator.removeModifier(name);
            pose.setTransform(2, {.position = {0.0F, 1.0F, 0.0F}});
        }

      private:
        Animator3D animator;
        std::string name;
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

    // A leg that hangs from the hip a meter above the feet of its character, half a meter for the thigh and half for the shin.
    static std::shared_ptr<const Skeleton3D> leg() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Hip", .rest = {.position = {0.0F, 1.0F, 0.0F}}},
            {.name = "Knee", .parent = 0, .rest = {.position = {0.0F, -0.5F, 0.0F}}},
            {.name = "Foot", .parent = 1, .rest = {.position = {0.0F, -0.5F, 0.0F}}},
        });
    }

    // Where the foot of an animator of the leg stands in the space of its character, as of the last update.
    [[nodiscard]] static math::Vec3 footOf(const Animator3D& animator) {
        const Pose3D* pose = animator.getPose();
        if (pose == nullptr) {
            throw std::runtime_error("The animator has no pose.");
        }

        return pose->getModelMatrices()[2].getTranslation();
    }

    static std::shared_ptr<const Skeleton3D> arm() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Root"}, {.name = "Hand", .parent = 0}});
    }

    [[nodiscard]] Animator3D addAnimator(const nodes3d::Node3D& node, const core::Json& options = core::Json::object()) {
        return Animator3D(node.addComponent(plugin().getAnimatorType(), options));
    }

    // The component of an animator, whose properties and removal a test changes.
    [[nodiscard]] static nodes::Component componentOf(const Animator3D& animator) {
        return animator.getComponent();
    }

    [[nodiscard]] animation3d::Animation3DPlugin& plugin() {
        return app.engine().getService<animation3d::Animation3DPlugin>();
    }

    // Moves the animators of a tree alone and hands out what they keyed, as a frame does.
    void update(nodes3d::NodeTree3D& tree, float seconds) {
        tree.getComponents().gatherQuestions(*plugin().getAnimatorType(), nodes::Phase::Update, seconds);
        plugin().getAnimatorType()->startPhase(nodes::Phase::Update, seconds);
        tree.getComponents().run(nodes::Phase::Update, seconds);
        plugin().getAnimatorType()->finishPhase(nodes::Phase::Update, seconds);
    }

    [[nodiscard]] std::shared_ptr<nodes3d::NodeTree3D> getTree() {
        return world->getTree<nodes3d::NodeTree3D>();
    }

    // The engine keeps the entries of the owner 0 until it stops, so the providers outlive it.
    Glow glow;
    Stride stride;
    test::EngineFixture app;
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
};

TEST_F(Animator3DTest, PlaysTheClipItNamesOnTheNodesOfItsSubtree) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    const nodes3d::Node3D hinge = door.add({.name = "Hinge"});
    const nodes3d::Node3D outside = tree->add({.name = "Hinge"});
    Animator3D animator = addAnimator(door, {{"clip", "open"}});

    // The animator waits for the clip it names, and plays it once the clip joins it.
    EXPECT_FALSE(animator.isPlaying());
    animator.addClip(rise());
    EXPECT_TRUE(animator.isPlaying());
    app.frames(30, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, 0.5F, 1e-3F);
    EXPECT_NEAR(outside.getPosition().y, 0.0F, 1e-6F);
    EXPECT_NEAR(animator.getTime(), 0.5F, 1e-3F);
    EXPECT_EQ(animator.getComponent().get("clip").getString(), "open");

    // The properties of the component are those of the handle.
    componentOf(animator).set("speed", core::Variant::fromNumber(-1.0));
    EXPECT_EQ(animator.getSpeed(), -1.0F);
    componentOf(animator).set("paused", core::Variant::fromBool(true));
    app.frames(10, 1.0 / 60.0);
    EXPECT_NEAR(animator.getTime(), 0.5F, 1e-3F);

    // Removing the playing clip stops the animator, which keeps the name and plays the clip again once it returns.
    animator.removeClip("open");
    EXPECT_FALSE(animator.isPlaying());
    EXPECT_EQ(animator.getClip(), "open");
    animator.addClip(rise());
    EXPECT_TRUE(animator.isPlaying());
    EXPECT_TRUE(animator.isPaused());
}

TEST_F(Animator3DTest, MovesTheBonesOfItsSkeletonInItsPose) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    const nodes3d::Node3D hand = character.add({.name = "Hand"});
    Animator3D animator = addAnimator(character);
    EXPECT_EQ(animator.getPose(), nullptr);
    animator.setSkeleton(arm());
    ASSERT_NE(animator.getPose(), nullptr);
    animator.addClip(reach());
    animator.setClip("reach");
    app.frames(30, 1.0 / 60.0);

    // The track of a bone moves the bone of the pose, not a node of the same name.
    const Pose3D* pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    EXPECT_NEAR(pose->getModelMatrices()[1].getTranslation().x, 1.5F, 1e-3F);
    EXPECT_NEAR(hand.getPosition().x, 0.0F, 1e-6F);

    // Without the skeleton the same track moves the node.
    animator.setSkeleton(nullptr);
    EXPECT_EQ(animator.getPose(), nullptr);
    app.frames(6, 1.0 / 60.0);
    EXPECT_NEAR(hand.getPosition().x, 1.6F, 1e-3F);
}

// A crossfade between two clips it names shows any moment of the fade while the animator is paused, moves there again without allocating, and plays on to its end.
TEST_F(Animator3DTest, ShowsAnyMomentOfACrossfade) {
    Animator3D animator = addAnimator(getTree()->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(pace("walk", 1.0F));
    animator.addClip(pace("run", 2.0F));
    animator.setPaused(true);
    animator.crossfade("run", {.seconds = 2.0F, .elapsed = 0.5F, .time = 2.0F, .from = "walk", .fromTime = 0.0F});
    app.frames(2, 1.0 / 60.0);
    EXPECT_TRUE(animator.isCrossfading());
    EXPECT_TRUE(animator.isPaused());
    EXPECT_EQ(animator.getClip(), "run");
    EXPECT_NEAR(reachOf(animator), 0.25F, 1e-4F);

    const test::AllocationTracker tracker;
    animator.crossfade("run", {.seconds = 2.0F, .elapsed = 1.5F, .time = 1.0F, .from = "walk", .fromTime = 0.0F});
    EXPECT_EQ(tracker.getTotal(), 0U);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.375F, 1e-4F);

    animator.setPaused(false);
    app.frames(40, 1.0 / 60.0);
    EXPECT_FALSE(animator.isCrossfading());

    // A crossfade without a name leaves the clip that plays, and without seconds the clip starts at once.
    animator.crossfade("walk", {.seconds = 1.0F});
    EXPECT_TRUE(animator.isCrossfading());
    animator.crossfade("run", {});
    EXPECT_FALSE(animator.isCrossfading());
    EXPECT_THROW(animator.crossfade("swim", {}), std::invalid_argument);
    EXPECT_THROW(animator.crossfade("walk", {.seconds = -1.0F}), std::invalid_argument);
    EXPECT_THROW(animator.crossfade("walk", {.seconds = 1.0F, .elapsed = 2.0F}), std::invalid_argument);
    EXPECT_THROW(animator.crossfade("walk", {.seconds = 1.0F, .time = 1.5F}), std::invalid_argument);
    EXPECT_EQ(animator.getClip(), "run");
}

TEST_F(Animator3DTest, ReportsEventsAfterTheUpdateOfEveryAnimator) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    const nodes3d::Node3D hinge = door.add({.name = "Hinge"});
    Animator3D animator = addAnimator(door, {{"clip", "open"}, {"loop", "once"}});
    animator.addClip(rise());
    std::vector<std::string> heard;
    // clang-format off
    static_cast<void>(animator.onEvent([&heard, &hinge](const animation::Event& event) {
        heard.push_back(event.name + " at " + std::to_string(static_cast<int>(hinge.getPosition().y * 10.0F + 0.5F)));
    }));
    // clang-format on
    static_cast<void>(animator.onComplete([&heard](const animation::Event&) { heard.emplace_back("complete"); }));
    app.frames(40, 1.0 / 60.0);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0], "middle at 5");
    app.frames(40, 1.0 / 60.0);
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard[1], "complete");
    EXPECT_TRUE(animator.isFinished());

    // A listener that takes the animator away ends the events of that animator.
    animator.setTime(0.0F);
    static_cast<void>(animator.onEvent([&animator](const animation::Event&) { componentOf(animator).remove(); }));
    app.frames(40, 1.0 / 60.0);
    EXPECT_FALSE(animator.isValid());
    EXPECT_EQ(heard.size(), 3U);
}

TEST_F(Animator3DTest, SavesTheNameOfItsClipAndTheWayItPlays) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    static_cast<void>(door.add({.name = "Hinge"}));
    Animator3D animator = addAnimator(door, {{"clip", "open"}, {"speed", 0.5F}, {"loop", "pingPong"}});
    animator.addClip(rise());
    animator.setTime(0.25F);
    const core::Json saved = tree->getComponents().save(door);
    EXPECT_EQ(saved, (core::Json{{"animator3d", {{"clip", "open"}, {"time", 0.25F}, {"speed", 0.5F}, {"loop", "pingPong"}}}}));

    // A loaded animator gets its clips from the app again and starts at the saved time.
    const nodes3d::Node3D copy = tree->add({.name = "Copy"});
    const nodes3d::Node3D hinge = copy.add({.name = "Hinge"});
    tree->getComponents().load(copy, saved, app.engine().getService<nodes::NodesPlugin>().getComponentTypes());
    Animator3D loaded(copy.findComponent(plugin().getAnimatorType()));
    EXPECT_FALSE(loaded.isPlaying());
    loaded.addClip(rise());
    EXPECT_NEAR(loaded.getTime(), 0.25F, 1e-6F);
    EXPECT_EQ(loaded.getLoop(), animation::Loop::PingPong);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, 0.25F + 0.5F / 60.0F, 1e-3F);
}

TEST_F(Animator3DTest, CopiesItsClipsTimeAndSkeletonToAClone) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    const nodes3d::Node3D hinge = door.add({.name = "Hinge"});
    Animator3D animator = addAnimator(door, {{"clip", "open"}});
    animator.addClip(rise());
    animator.setSkeleton(arm());
    app.frames(15, 1.0 / 60.0);

    // The copy plays its own hinge from the time of the original, and shares the clip and the skeleton.
    const nodes3d::Node3D copy = door.clone();
    Animator3D copied(copy.findComponent(plugin().getAnimatorType()));
    EXPECT_EQ(copied.getClips(), animator.getClips());
    EXPECT_EQ(copied.getSkeleton(), animator.getSkeleton());
    EXPECT_NE(copied.getPose(), animator.getPose());
    EXPECT_NEAR(copied.getTime(), animator.getTime(), 1e-6F);
    copied.setPaused(true);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, 0.5F, 1e-3F);
    EXPECT_NEAR(copy.find("Hinge").getPosition().y, 0.25F, 1e-3F);
}

// The layers go over the clip in order: an override layer moves the bones of its mask toward its clip by its weight, an additive layer adds its clip, and the bones that no clip moves stand at their rest.
TEST_F(Animator3DTest, PutsItsLayersOverItsClipByWeightAndMask) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    animator.addClip(hold("lift", {0.0F, 1.0F, 0.0F}));
    animator.addClip(hold("wave", {0.0F, 0.0F, 1.0F}));
    animator.setClip("reach");
    animator.addLayer("lift", {.clip = "lift", .weight = 0.5F, .mask = {{"Hand", 1.0F}}});
    animator.addLayer("wave", {.clip = "wave", .mode = animation::LayerMode::Additive, .mask = {{"Hand", 0.5F}}});
    EXPECT_EQ(animator.getLayers(), (std::vector<std::string>{"lift", "wave"}));
    app.frames(30, 1.0 / 60.0);

    const Pose3D* pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    const math::Vec3 hand = pose->getLocalTransforms()[1].position;
    EXPECT_NEAR(hand.x, 0.75F, 1e-3F);
    EXPECT_NEAR(hand.y, 0.5F, 1e-3F);
    EXPECT_NEAR(hand.z, 0.5F, 1e-3F);
    EXPECT_NEAR(pose->getLocalTransforms()[0].position.getLength(), 0.0F, 1e-6F);

    // A fade moves the weight evenly over its seconds, and a paused animator holds it.
    animator.fadeLayer("lift", 0.0F, 0.5F);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getLayerWeight("lift"), 0.25F, 1e-3F);
    animator.setPaused(true);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getLayerWeight("lift"), 0.25F, 1e-3F);
    animator.setPaused(false);
    app.frames(30, 1.0 / 60.0);
    EXPECT_EQ(animator.getLayerWeight("lift"), 0.0F);

    // A clone keeps the layers, and a removed layer leaves the clip alone.
    const nodes3d::Node3D copy = character.clone();
    EXPECT_EQ(Animator3D(copy.findComponent(plugin().getAnimatorType())).getLayers(), animator.getLayers());
    animator.removeLayer("wave");
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(animator.getPose()->getLocalTransforms()[1].position.z, 0.0F, 1e-6F);
}

TEST_F(Animator3DTest, ChangesItsSpeedEvenlyAcrossItsClips) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    animator.addClip(hold("lift", {0.0F, 1.0F, 0.0F}));
    animator.setClip("reach");

    // The speed moves evenly toward the speed of the change, and a paused animator holds it.
    animator.fadeSpeed(0.0F, 0.5F);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getSpeed(), 0.5F, 1e-3F);
    animator.setPaused(true);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getSpeed(), 0.5F, 1e-3F);
    animator.setPaused(false);

    // A clip that starts while the speed changes takes the speed on, and the change ends at its speed.
    animator.setClip("lift");
    app.frames(30, 1.0 / 60.0);
    EXPECT_EQ(animator.getSpeed(), 0.0F);
    const float time = animator.getTime();
    app.frames(10, 1.0 / 60.0);
    EXPECT_EQ(animator.getTime(), time);

    // Setting the speed ends a change.
    animator.fadeSpeed(2.0F, 1.0F);
    animator.setSpeed(1.0F);
    app.frames(30, 1.0 / 60.0);
    EXPECT_EQ(animator.getSpeed(), 1.0F);
}

// A layer that shows nothing of its clip moves it without its events, so a run that is blended to nothing starts no sound of a step, while a layer at any weight tells the end of its clip.
TEST_F(Animator3DTest, KeepsTheEventsOfALayerAtWeightZeroToItself) {
    const nodes3d::Node3D character = getTree()->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    for (const char* name : {"walk", "run"}) {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F}}));
        animator.addClip(std::make_shared<const Clip3D>(Clip3D({.name = name, .tracks = std::move(tracks), .events = {{.time = 0.5F, .name = name}}})));
    }
    animator.setClip("reach");
    std::vector<std::string> heard;
    std::vector<std::string> ended;
    static_cast<void>(animator.onEvent([&heard](const animation::Event& event) { heard.push_back(event.name); }));
    static_cast<void>(animator.onComplete([&ended](const animation::Event& event) { ended.push_back(event.name); }));
    animator.addLayer("walk", {.clip = "walk", .weight = 1.0F, .loop = animation::Loop::Once});
    animator.addLayer("run", {.clip = "run", .weight = 0.0F, .loop = animation::Loop::Once});
    app.frames(90, 1.0 / 60.0);
    EXPECT_EQ(heard, (std::vector<std::string>{"walk"}));
    EXPECT_EQ(ended, (std::vector<std::string>{"walk", "run"}));
}

TEST_F(Animator3DTest, UpdatesItsLayersWithoutAllocating) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    animator.addClip(hold("wave", {0.0F, 0.0F, 1.0F}));
    animator.setClip("reach");
    animator.addLayer("wave", {.clip = "wave", .mode = animation::LayerMode::Additive});
    animator.fadeLayer("wave", 0.0F, 1.0F);
    tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 10; ++frame) {
        tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A simulation that rolls back takes the clip, the layers and their fades back to a step through the part of the animator, and the steps after it reach the same state as the first time, while the part allocates nothing once it kept a state of every step.
TEST_F(Animator3DTest, RollsBackItsClipLayersAndFadesThroughAPartOfTheSnapshots) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    animator.addClip(hold("lift", {0.0F, 1.0F, 0.0F}));
    animator.setClip("reach");
    animator.addLayer("lift", {.clip = "lift", .weight = 0.0F});
    core::StatePart<Animator3D> part(animator);

    constexpr float kStep = 1.0F / 60.0F;
    // clang-format off
    const auto run = [&](std::uint64_t first, std::uint64_t last) {
        for (std::uint64_t step = first; step < last; ++step) {
            part.save(step);
            if (step == 5) {
                animator.fadeLayer("lift", 1.0F, 0.25F);
                animator.fadeSpeed(-1.0F, 0.2F);
            }
            if (step == 12) {
                animator.setClip("lift");
            }

            tree->getComponents().run(nodes::Phase::Update, kStep);
        }
    };
    // clang-format on

    run(0, 20);
    const std::uint64_t ahead = animator.computeStateHash();
    const float time = animator.getTime();
    const float weight = animator.getLayerWeight("lift");
    EXPECT_EQ(animator.getClip(), "lift");

    part.restore(3);
    EXPECT_EQ(animator.getClip(), "reach");
    EXPECT_EQ(animator.getLayerWeight("lift"), 0.0F);
    run(3, 20);
    EXPECT_EQ(animator.computeStateHash(), ahead);
    EXPECT_EQ(animator.getTime(), time);
    EXPECT_EQ(animator.getLayerWeight("lift"), weight);

    const test::AllocationTracker tracker;
    for (std::uint64_t step = 14; step < 20; ++step) {
        part.restore(step);
        part.save(step);
    }
    EXPECT_EQ(tracker.getTotal(), 0U);

    // A state keeps the layers of its animator, so an animator with other layers refuses it.
    animator.removeLayer("lift");
    EXPECT_THROW(part.restore(19), std::invalid_argument);
}

// A step without a clip keeps how the next clip starts, so taking it back while a clip plays another way starts that clip again as the step would.
TEST_F(Animator3DTest, RollsBackHowTheNextClipStarts) {
    Animator3D animator = addAnimator(getTree()->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(reach());
    core::StatePart<Animator3D> part(animator);
    part.save(0);
    const std::uint64_t still = animator.computeStateHash();

    animator.setClip("reach");
    animator.setSpeed(2.0F);
    animator.setLoop(animation::Loop::PingPong);
    part.restore(0);
    EXPECT_FALSE(animator.isPlaying());
    EXPECT_EQ(animator.computeStateHash(), still);
    animator.setClip("reach");
    EXPECT_EQ(animator.getSpeed(), 1.0F);
    EXPECT_EQ(animator.getLoop(), animation::Loop::Loop);
}

// A crossfade that starts before the one under it ended goes on from the pose that shows, however often it happens, for the bones, the morph targets, the tracks of plugins and the nodes alike, so no update moves them farther than the fades do, and a rollback into two crossfades at once plays them again.
TEST_F(Animator3DTest, CrossfadesOutOfACrossfadeWithoutAJump) {
    const animation::TracksClient tracks = app.engine().getClient<animation::TracksClient>();
    tracks.add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    const nodes3d::Node3D lamp = character.add({.name = "Lamp"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());

    // Each clip holds the hand, the glow, the lamp and the smile at one place, so everything that moves comes from the fades, and the clip that rests keys none of them but the lamp.
    // clang-format off
    const auto still = [](std::string name, float place, bool keyed) {
        std::vector<Track3D> held;
        held.push_back(Track3D({.target = "Lamp", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {place, 0.0F, 0.0F, place, 0.0F, 0.0F}}));
        if (keyed) {
            held.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {place, 0.0F, 0.0F, place, 0.0F, 0.0F}}));
            held.push_back(Track3D({.target = "Aura", .property = "test.glow", .type = Track3D::Type::Number, .times = {0.0F, 1.0F}, .values = {place, place}}));
            held.push_back(Track3D({.target = "Lamp", .property = "weights", .type = Track3D::Type::Weights, .times = {0.0F, 1.0F}, .values = {place, place}}));
        }
        return std::make_shared<const Clip3D>(Clip3D({.name = std::move(name), .tracks = std::move(held)}));
    };
    const auto read = [&] {
        const std::span<const float> smile = animator.getMorphWeights(lamp);
        return std::array<float, 4>{reachOf(animator), glow.value.x, lamp.getPosition().x, smile.empty() ? 0.0F : smile[0]};
    };
    // clang-format on
    animator.addClip(still("rest", 0.0F, false));
    animator.addClip(still("run", 1.0F, true));
    animator.addClip(still("jump", 2.0F, true));
    animator.setClip("rest");
    update(*tree, 0.1F);

    // Every fade takes a second, so one that turns a value by the two units between the clips moves it by 0.2 in an update of a tenth, and those that go on under it add less the older they are.
    core::StatePart<Animator3D> part(animator);
    const std::array<std::string_view, 6> order{"run", "jump", "rest", "jump", "run", "rest"};
    std::vector<std::array<float, 4>> values{read()};
    // clang-format off
    const auto step = [&](std::uint64_t index) {
        if (index < 24 ? index % 4 == 0 : index < 44) {
            animator.crossfade(order[(index < 24 ? index / 4 : index) % order.size()], {.seconds = 1.0F});
        }

        update(*tree, 0.1F);
        return read();
    };
    // clang-format on
    for (std::uint64_t index = 0; index < 60; ++index) {
        if (index == 10) {
            static_cast<void>(part.save(index));
        }

        const std::array<float, 4> value = step(index);
        for (std::size_t kind = 0; kind < value.size(); ++kind) {
            EXPECT_LT(std::abs(value[kind] - values.back()[kind]), 0.3F) << "Value " << kind << " at the update " << index << ".";
        }
        values.push_back(value);
    }
    EXPECT_FALSE(animator.isCrossfading());

    const std::uint64_t ahead = animator.computeStateHash();
    part.restore(10);
    for (std::uint64_t index = 10; index < 60; ++index) {
        ASSERT_EQ(step(index), values[index + 1]) << "The update " << index << ".";
    }
    EXPECT_EQ(animator.computeStateHash(), ahead);
}

// A clip that turns at its ends and stands on its way back goes on that way as it fades out, and in a copy of its animator.
TEST_F(Animator3DTest, KeepsTheWayBackOfAClipThroughACrossfadeAndACopy) {
    const nodes3d::Node3D character = getTree()->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(pace("walk", 1.0F));
    animator.addClip(hold("stand", {}));
    animator.setLoop(animation::Loop::PingPong);
    animator.setClip("walk");
    app.frames(75, 1.0 / 60.0);
    EXPECT_NEAR(animator.getTime(), 0.75F, 1e-3F);
    const nodes3d::Node3D copy = character.clone();
    const Animator3D copied(copy.findComponent(plugin().getAnimatorType()));

    // Half a fade later, the walk stands at its half on its way back and keeps half of the hand.
    animator.crossfade("stand", {.seconds = 0.5F});
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.25F, 2e-3F);
    EXPECT_NEAR(copied.getTime(), 0.5F, 1e-3F);
}

// A tree that enters a fade gives its clips no weight in its first update, so the bones that no other clip moves rest.
TEST_F(Animator3DTest, RestsTheBonesThatOnlyATreeClipWithoutWeightMoves) {
    Animator3D animator = addAnimator(getTree()->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(hold("right", {1.0F, 0.0F, 0.0F}));
    animator.addClip(reach());
    Animator3D::StateGraphTarget target(animator);
    const animation::BlendTree::Mask hand{{"Hand", 1.0F}};
    const std::array<animation::BlendTree::Leaf, 2> leaves{{{.clip = "reach", .weight = 1.0F, .mask = &hand, .key = 1}, {.clip = "right", .weight = 0.0F, .key = 2}}};
    target.blend(leaves, 1.0F);
    app.frames(1, 1.0 / 60.0);
    const Pose3D* pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    EXPECT_EQ(pose->getModelMatrices()[0].getTranslation().x, 0.0F);
}

// A step before a clip joined the blend of a tree comes back without that clip, so the players of a game with rollback agree on the state of the step.
TEST_F(Animator3DTest, RollsBackTheClipsThatJoinedATree) {
    Animator3D animator = addAnimator(getTree()->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(pace("walk", 1.0F));
    animator.addClip(pace("run", 0.5F));
    Animator3D::StateGraphTarget target(animator);
    const animation::BlendTree::Leaf first{.clip = "walk", .weight = 1.0F, .key = 1};
    target.blend(std::span(&first, 1), 1.0F);
    core::StatePart<Animator3D> part(animator);
    part.save(0);
    const std::uint64_t alone = animator.computeStateHash();

    const std::array<animation::BlendTree::Leaf, 2> both{{{.clip = "run", .weight = 0.5F, .key = 2}, {.clip = "walk", .weight = 0.5F, .key = 1}}};
    target.blend(both, 1.0F);
    app.frames(3, 1.0 / 60.0);
    part.restore(0);
    EXPECT_EQ(animator.computeStateHash(), alone);
}

TEST_F(Animator3DTest, RefusesLayersItCannotPlay) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(reach());
    animator.addLayer("reach", {.clip = "reach", .mask = {{"Hand", 1.0F}}});
    EXPECT_THROW(animator.addLayer("reach", {.clip = "reach"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("", {.clip = "reach"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("wave", {.clip = "wave"}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("heavy", {.clip = "reach", .weight = 2.0F}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("tail", {.clip = "reach", .mask = {{"Tail", 1.0F}}}), std::invalid_argument);
    EXPECT_THROW(animator.addLayer("half", {.clip = "reach", .mask = {{"Hand", -1.0F}}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(animator.getLayerWeight("wave")), std::invalid_argument);
    EXPECT_THROW(animator.fadeLayer("reach", 1.0F, -1.0F), std::invalid_argument);
    EXPECT_THROW(animator.fadeLayer("reach", 1.5F), std::invalid_argument);

    // A skeleton without a bone of a mask is refused, and the animator keeps the one it had.
    const std::shared_ptr<const Skeleton3D> held = animator.getSkeleton();
    EXPECT_THROW(animator.setSkeleton(std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Root"}})), std::invalid_argument);
    EXPECT_EQ(animator.getSkeleton(), held);
}

TEST_F(Animator3DTest, WeighsItsLayersWithTheWeightsOfItsScriptNodes) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(hold("walk", {1.0F, 0.0F, 0.0F}));
    animator.addClip(hold("run", {0.0F, 0.0F, 1.0F}));
    animator.addLayer("walk", {.clip = "walk", .weight = 0.0F});
    animator.addLayer("run", {.clip = "run", .weight = 0.0F});

    float speed = 1.0F;
    int calls = 0;
    // clang-format off
    core::Connection connection = plugin().addScriptNode(animator, "gait", {.inputs = {"walk", "run"}, .evaluate = [&](float, std::span<float> weights) {
        ++calls;
        weights[0] = 3.0F - speed;
        weights[1] = speed;
    }});
    // clang-format on
    app.frames(1);
    EXPECT_EQ(calls, 1);

    // The layers override one after another, so the walk covers the pose fully and the run takes its share over the walk.
    EXPECT_EQ(animator.getLayerWeight("walk"), 1.0F);
    EXPECT_NEAR(animator.getLayerWeight("run"), 1.0F / 3.0F, 1e-5F);
    const Pose3D* pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    EXPECT_NEAR(pose->getLocalTransforms()[1].position.x, 2.0F / 3.0F, 1e-5F);
    EXPECT_NEAR(pose->getLocalTransforms()[1].position.z, 1.0F / 3.0F, 1e-5F);

    // The node runs once in every frame, before the animator samples, so the pose of the frame takes the new weights.
    speed = 3.0F;
    app.frames(1);
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(animator.getLayerWeight("walk"), 0.0F);
    EXPECT_EQ(animator.getLayerWeight("run"), 1.0F);
    EXPECT_NEAR(pose->getLocalTransforms()[1].position.x, 0.0F, 1e-5F);
    EXPECT_NEAR(pose->getLocalTransforms()[1].position.z, 1.0F, 1e-5F);

    // A disconnected node runs no more and leaves the layers with their last weights.
    connection.disconnect();
    app.frames(2);
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(animator.getLayerWeight("run"), 1.0F);
}

TEST_F(Animator3DTest, RefusesScriptNodesAndWeightsItCannotUse) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.addClip(rise());
    animator.addLayer("open", {.clip = "open"});
    animator.addLayer("shut", {.clip = "open"});
    animator.addLayer("swing", {.clip = "open", .mode = animation::LayerMode::Additive});
    // clang-format off
    const auto even = [](float, std::span<float> weights) {
        weights[0] = 1.0F;
        weights[1] = 1.0F;
    };
    // clang-format on
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "", {.inputs = {"open", "shut"}, .evaluate = even})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "door", {.evaluate = even})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "door", {.inputs = {"open", "slam"}, .evaluate = even})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "door", {.inputs = {"open", "open"}, .evaluate = even})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "door", {.inputs = {"open", "shut"}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(plugin().addScriptNode(animator, "door", {.inputs = {"open", "swing"}, .evaluate = even})), std::invalid_argument);

    // Weights that are all 0 stop the app with the name of the node.
    // clang-format off
    const core::Connection connection = plugin().addScriptNode(animator, "door", {.inputs = {"open", "shut"}, .evaluate = [](float, std::span<float> weights) {
        weights[0] = 0.0F;
        weights[1] = 0.0F;
    }});
    // clang-format on
    app.frames(1);
    const core::AppError* error = app.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(std::string(error->what()).find("\"door\""), std::string::npos);
    EXPECT_TRUE(connection.isConnected());
}

// A transition of a state graph crossfades: the clip of the state before plays on without its events and gives way to the new clip over the fade.
TEST_F(Animator3DTest, CrossfadesTheTransitionsOfAStateGraph) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    const nodes3d::Node3D hinge = door.add({.name = "Hinge"});
    Animator3D animator = addAnimator(door);
    std::vector<Track3D> tracks;
    tracks.push_back(Track3D({.target = "Hinge", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F}}));
    animator.addClip(rise());
    animator.addClip(std::make_shared<const Clip3D>(Clip3D({.name = "shut", .tracks = std::move(tracks)})));
    std::vector<std::string> heard;
    static_cast<void>(animator.onEvent([&heard](const animation::Event& event) { heard.push_back(event.name); }));

    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"closing": false}, "initial": "open", "states": {"open": {"clip": "open"}, "shut": {"clip": "shut"}}, "transitions": [{"from": "open", "to": "shut", "when": "closing", "fade": 0.5}]})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator3D::StateGraphTarget>(animator));
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, 0.25F, 1e-3F);

    // Two thirds of the way through the fade the opening, which reached 0.58, keeps a third of the hinge, and its event passes unheard.
    player.setBoolean("closing", true);
    player.update(0.0F);
    EXPECT_EQ(animator.getClip(), "shut");
    app.frames(20, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, (0.25F + 20.0F / 60.0F) / 3.0F, 1e-3F);
    EXPECT_TRUE(heard.empty());

    // A part of the snapshots takes the crossfade back to a step after it ended, and the frames after the step move the hinge as the first time.
    core::StatePart<Animator3D> part(animator);
    static_cast<void>(part.save(0));
    app.frames(5, 1.0 / 60.0);
    const float fading = hinge.getPosition().y;
    const std::uint64_t ahead = animator.computeStateHash();
    app.frames(15, 1.0 / 60.0);
    part.restore(0);
    app.frames(5, 1.0 / 60.0);
    EXPECT_EQ(hinge.getPosition().y, fading);
    EXPECT_EQ(animator.computeStateHash(), ahead);

    // Once the fade ends, the shut clip alone holds the hinge.
    app.frames(20, 1.0 / 60.0);
    EXPECT_NEAR(hinge.getPosition().y, 0.0F, 1e-5F);
    EXPECT_EQ(animator.getLoop(), animation::Loop::Loop);
}

TEST_F(Animator3DTest, CrossfadesAWalkIntoARunInStepAlongTheCurveOfTheTransition) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    Animator3D animator = addAnimator(tree->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(pace("walk", 1.0F));
    animator.addClip(pace("run", 0.5F));
    animator.addClip(hold("stand", {}));
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({"parameters": {"speed": 0}, "initial": "walk", "states": {"walk": {"clip": "walk"}, "run": {"clip": "run"}, "stand": {"clip": "stand"}}, "transitions": [{"from": "walk", "to": "run", "when": "speed > 2", "fade": 0.25, "curve": "sineInOut", "sync": true}, {"from": "run", "to": "stand", "when": "speed == 0", "fade": 0.5, "curve": "quadIn"}]})"), "graph.animgraph")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator3D::StateGraphTarget>(animator));
    app.frames(24, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.4F, 1e-3F);

    // The run enters at the share of the stride the walk reached and the walk follows it, so the hand moves on at the pace of the run through the whole fade, without a jump.
    player.setNumber("speed", 3.0F);
    player.update(0.0F);
    for (int frame = 1; frame <= 15; ++frame) {
        app.frames(1, 1.0 / 60.0);
        EXPECT_NEAR(reachOf(animator), 0.4F + static_cast<float>(frame) / 30.0F, 1e-3F);
    }

    // Halfway through a fade along an easing that starts slowly, the new clip holds a quarter of the pose.
    player.setNumber("speed", 0.0F);
    player.update(0.0F);
    app.frames(15, 1.0 / 60.0);
    const float running = std::fmod(0.9F + 15.0F / 30.0F, 1.0F);
    EXPECT_NEAR(reachOf(animator), running * 0.75F, 1e-3F);
}

// The clips of a blend tree weigh each part of each bone by their weights over the weights of the clips that move it, so the bones that a mask leaves out take the clips beside it whole.
TEST_F(Animator3DTest, BlendsTheClipsOfATreeByTheWeightsThatMoveEachBone) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    Animator3D animator = addAnimator(tree->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(hold("left", {-1.0F, 0.0F, 0.0F}));
    animator.addClip(hold("right", {1.0F, 0.0F, 0.0F}));
    // clang-format off
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(core::Json::parse(R"({
        "parameters": {"lean": 0.5},
        "states": {"stand": {"tree": {"node": "blend2", "inputs": ["left", {"node": "clip", "clip": "right", "mask": {"Hand": 1}}], "by": "lean"}}}
    })"), "graph.animgraph")));
    // clang-format on
    animation::StateGraphPlayer player(graph, std::make_shared<Animator3D::StateGraphTarget>(animator));
    app.frames(2, 1.0 / 60.0);

    // The root takes the left clip whole, while the hand takes both clips by halves, which meet at the root.
    const Pose3D* pose = animator.getPose();
    ASSERT_NE(pose, nullptr);
    EXPECT_NEAR(pose->getModelMatrices()[0].getTranslation().x, -1.0F, 1e-5F);
    EXPECT_NEAR(reachOf(animator), -1.0F, 1e-5F);
    EXPECT_TRUE(animator.getClip().empty());

    // The whole lean gives the hand to the right clip, while the root, which no clip of the lean moves, rests.
    player.setNumber("lean", 1.0F);
    player.update(1.0F / 60.0F);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(pose->getModelMatrices()[0].getTranslation().x, 0.0F, 1e-5F);
    EXPECT_NEAR(reachOf(animator), 1.0F, 1e-5F);
}

TEST_F(Animator3DTest, CarriesItsNodeByTheRootMotionUnderAScaledParentAndKeepsTheBoneOverItsRest) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    nodes3d::Node3D ground = tree->add({.name = "Ground"});
    ground.setScale({2.0F, 2.0F, 2.0F});
    const nodes3d::Node3D character = ground.add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    std::vector<Track3D> tracks;
    tracks.push_back(Track3D({.target = "Root", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.1F, 0.0F, 1.0F, 0.1F, 0.0F}}));
    animator.addClip(std::make_shared<const Clip3D>(Clip3D({.name = "walk", .tracks = std::move(tracks)})));
    animator.setRootMotion(Animator3D::RootMotion{.bone = "Root"});
    animator.setClip("walk");

    // Past the wrap of the loop, the node walked a meter and a half in the space of its parent, twice that in the world, while the bone stays over its rest at the height of the clip.
    app.frames(90, 1.0 / 60.0);
    EXPECT_NEAR(character.getPosition().x, 1.5F, 1e-3F);
    EXPECT_NEAR(character.getWorldPosition().x, 3.0F, 2e-3F);
    const math::Vec3 bone = animator.getPose()->getModelMatrices()[0].getTranslation();
    EXPECT_NEAR(bone.x, 0.0F, 1e-6F);
    EXPECT_NEAR(bone.y, 0.1F, 1e-6F);
    const Animator3D::RootDelta delta = animator.getRootDelta();
    EXPECT_NEAR(delta.position.x, 1.0F / 60.0F, 1e-4F);
    EXPECT_NEAR(delta.seconds, 1.0F / 60.0F, 1e-6F);

    // An animator that pauses right after its clip wrapped stays where it stands.
    float before = 0.0F;
    for (int frame = 0; frame < 60 && animator.getTime() >= before; ++frame) {
        before = animator.getTime();
        app.frames(1, 1.0 / 60.0);
    }
    ASSERT_LT(animator.getTime(), before);
    animator.setPaused(true);
    const float paused = character.getPosition().x;
    app.frames(10, 1.0 / 60.0);
    EXPECT_NEAR(character.getPosition().x, paused, 1e-6F);

    // A root motion that names a bone the skeleton lacks, and a skeleton without the bone, are refused.
    EXPECT_THROW(animator.setRootMotion(Animator3D::RootMotion{.bone = "Tail"}), std::invalid_argument);
    EXPECT_THROW(animator.setSkeleton(std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{{.name = "Hips"}})), std::invalid_argument);
}

TEST_F(Animator3DTest, TurnsItsNodeAlongTheCurveOfTheClipOrLeavesTheMotionToTheApp) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(curve());
    animator.setRootMotion(Animator3D::RootMotion{.bone = "Root"});
    animator.setClip("curve");

    // Each pass walks a meter along its heading and turns a quarter turn, so the second pass walks to the left of the first, and the bone keeps facing forward.
    app.frames(60, 1.0 / 60.0);
    EXPECT_NEAR(character.getPosition().x, 0.0F, 1e-3F);
    EXPECT_NEAR(character.getPosition().z, -1.0F, 1e-3F);
    app.frames(60, 1.0 / 60.0);
    EXPECT_NEAR(character.getPosition().x, -1.0F, 2e-3F);
    EXPECT_NEAR(character.getPosition().z, -1.0F, 2e-3F);
    EXPECT_NEAR(std::abs(math::Quat::dot(character.getRotation(), math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi))), 1.0F, 1e-4F);
    const math::Vec3 facing = animator.getPose()->getModelMatrices()[0].applyVector(math::Vec3::forward());
    EXPECT_NEAR(facing.z, -1.0F, 1e-4F);

    // An animator that leaves the node to the app keeps it in place and reports the motion of the update.
    const math::Vec3 before = character.getPosition();
    animator.setRootMotion(Animator3D::RootMotion{.bone = "Root", .moveNode = false});
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(character.getPosition(), before);
    EXPECT_NEAR(animator.getRootDelta().turn, math::Math::kHalfPi / 60.0F, 1e-4F);

    // An animator that stopped moves nothing, so an app that moves its character by the motion of every update stands still.
    animator.setClip("");
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(animator.getRootDelta().turn, 0.0F);
    EXPECT_EQ(animator.getRootDelta().position, math::Vec3{});
}

// The mirror image of a character walks the mirror image of its curve.
TEST_F(Animator3DTest, WalksTheCurveOfTheClipMirroredWithItsCharacter) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    std::vector<nodes3d::Node3D> walkers;
    std::vector<Animator3D> animators;
    for (const math::Vec3 mirror : {math::Vec3{1.0F, 1.0F, 1.0F}, math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, -1.0F}}) {
        Animator3D& animator = animators.emplace_back(addAnimator(walkers.emplace_back(tree->add({.scale = mirror}))));
        animator.setSkeleton(arm());
        animator.addClip(curve());
        animator.setRootMotion(Animator3D::RootMotion{.bone = "Root"});
        animator.setClip("curve");
    }

    app.frames(90, 1.0 / 60.0);
    for (std::size_t walker = 1; walker < walkers.size(); ++walker) {
        const math::Mat4 mirror = math::Mat4::compose({}, math::Quat::identity(), walkers[walker].getScale());
        EXPECT_TRUE(math::Mat4::approximately(walkers[walker].getWorldMatrix(), mirror * walkers[0].getWorldMatrix(), 1e-4F)) << walker;
    }
}

// A crowd moves its clips on the job system and shares the poses of the walkers in step, while its events reach the listeners in the order of the animators, and a frame of it allocates nothing.
TEST_F(Animator3DTest, MovesACrowdOnTheJobSystemWithItsEventsInTheOrderOfItsAnimators) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const std::shared_ptr<const Skeleton3D> skeleton = arm();
    std::vector<Track3D> tracks;
    tracks.push_back(Track3D({.target = "Hand", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F}}));
    const auto reach = std::make_shared<const Clip3D>(Clip3D({.name = "stride", .tracks = std::move(tracks), .events = {{.time = 0.25F, .name = "step"}}}));
    std::vector<Animator3D> crowd;
    std::vector<int> heard;
    for (int walker = 0; walker < 24; ++walker) {
        Animator3D& animator = crowd.emplace_back(addAnimator(tree->add({.name = "Walker" + std::to_string(walker)})));
        animator.setSkeleton(skeleton);
        animator.addClip(reach);
        animator.setClip("stride");
        if (walker % 2 == 1) {
            animator.setTime(0.5F);
        }
        static_cast<void>(animator.onEvent([&heard, walker](const animation::Event&) { heard.push_back(walker); }));
    }

    // The walkers that started together reach as far as each other, and only those that passed the step heard it, in their order.
    app.frames(18, 1.0 / 60.0);
    for (std::size_t walker = 0; walker < crowd.size(); ++walker) {
        EXPECT_NEAR(reachOf(crowd[walker]), walker % 2 == 0 ? 0.3F : 0.8F, 1e-3F);
    }
    EXPECT_EQ(heard, (std::vector<int>{0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22}));

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 10; ++frame) {
        tree->getComponents().run(nodes::Phase::Update, 1.0F / 60.0F);
    }
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(Animator3DTest, ControlsAGroupOfAnimatorsTogether) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    std::vector<Animator3D> members;
    for (const char* name : {"Lead", "Second", "Late"}) {
        Animator3D& animator = members.emplace_back(addAnimator(tree->add({.name = name})));
        animator.setSkeleton(arm());
        animator.addClip(pace("walk", 1.0F));
    }
    members[0].addClip(pace("run", 0.5F));
    members[1].addClip(pace("run", 0.5F));

    AnimatorGroup3D group;
    group.add(members[0]);
    group.add(members[1]);
    group.setClip("walk");
    group.setSpeed(2.0F);
    app.frames(15, 1.0 / 60.0);

    // A late animator joins the clip of the group at its time and speed, so the three move in step.
    group.add(members[2]);
    EXPECT_NEAR(members[2].getTime(), 0.5F, 1e-4F);
    app.frames(6, 1.0 / 60.0);
    for (const Animator3D& animator : members) {
        EXPECT_NEAR(reachOf(animator), 0.7F, 1e-3F);
    }

    // A clip that one animator lacks, a speed that is not finite and an animator of the group already change nothing.
    EXPECT_THROW(group.setClip("run"), std::invalid_argument);
    EXPECT_THROW(group.setSpeed(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    EXPECT_THROW(group.add(members[0]), std::invalid_argument);
    EXPECT_EQ(members[0].getClip(), "walk");
    EXPECT_EQ(group.getSpeed(), 2.0F);

    // A paused group holds every animator, and an animator whose component is gone leaves the group.
    group.setPaused(true);
    app.frames(6, 1.0 / 60.0);
    EXPECT_NEAR(group.getTime().value_or(0.0F), 0.7F, 1e-4F);
    componentOf(members[1]).remove();
    EXPECT_EQ(group.getAnimators().size(), 2U);
}

TEST_F(Animator3DTest, KeepsItsLayersInStepAndLetsGoOfClipsThatEndWithoutHolding) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    Animator3D animator = addAnimator(tree->add({.name = "Character"}));
    animator.setSkeleton(arm());
    animator.addClip(pace("walk", 1.0F));
    animator.addClip(pace("run", 0.5F));
    animator.setClip("walk");

    // A layer that syncs plays its run at the share of the stride of the walk, so it reaches as far as the walk does.
    animator.addLayer("run", {.clip = "run", .sync = true});
    app.frames(24, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.4F, 1e-3F);

    // A layer that plays once without holding leaves the hand to the walk once it ends.
    animator.removeLayer("run");
    animator.addLayer("once", {.clip = "run", .loop = animation::Loop::Once, .holding = false});
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.5F, 1e-3F);
    app.frames(30, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), std::fmod(0.4F + 45.0F / 60.0F, 1.0F), 1e-3F);

    // The clip of the animator that plays once holds its last pose, or leaves the bones at their rest without holding.
    animator.removeLayer("once");
    animator.setLoop(animation::Loop::Once);
    app.frames(60, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 1.0F, 1e-3F);
    animator.setHolding(false);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(reachOf(animator), 0.0F, 1e-6F);
    EXPECT_TRUE(animator.isFinished());
}

TEST_F(Animator3DTest, RefusesWhatItCannotPlay) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D door = tree->add({.name = "Door"});
    Animator3D animator = addAnimator(door);
    animator.addClip(rise());
    EXPECT_THROW(animator.addClip(rise()), std::invalid_argument);
    EXPECT_THROW(animator.addClip(rise("")), std::invalid_argument);
    EXPECT_THROW(animator.addClip(nullptr), std::invalid_argument);
    EXPECT_THROW(animator.setClip("close"), std::invalid_argument);
    EXPECT_THROW(componentOf(animator).set("loop", core::Variant::fromString("twice")), std::invalid_argument);
    EXPECT_THROW(componentOf(animator).set("speed", core::Variant::fromString("fast")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(animator.getComponent().get("volume")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(door.addComponent(plugin().getAnimatorType())), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tree->add({}).addComponent(plugin().getAnimatorType(), {{"time", -1.0F}})), std::invalid_argument);
    animator.setClip("open");
    EXPECT_THROW(animator.setTime(2.0F), std::invalid_argument);
    EXPECT_THROW(animator.fadeSpeed(std::numeric_limits<float>::infinity(), 1.0F), std::invalid_argument);
    EXPECT_THROW(animator.fadeSpeed(0.5F, -1.0F), std::invalid_argument);

    const nodes3d::Node3D wheel = tree->add({.name = "Wheel"});
    EXPECT_THROW(static_cast<void>(Animator3D(wheel.addComponent(std::make_shared<test::SpinnerComponent3D>(app.engine().getTypes())))), std::invalid_argument);
}

// A track of a plugin receives the value of its target that the clip of an animator keys, once in every update, blended toward its rest in a crossfade, and a blend node of a plugin sets the weights of the layers it blends from the parameter of the animator, without allocating.
TEST_F(Animator3DTest, HandsTheTracksOfPluginsTheirValuesAndBlendsLayersThroughTheBlendNodesOfPlugins) {
    const animation::TracksClient tracks = app.engine().getClient<animation::TracksClient>();
    const animation::BlendNodesClient blendNodes = app.engine().getClient<animation::BlendNodesClient>();
    const HaylenHandle glowHandle = tracks.add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    blendNodes.add("test.stride", stride.getClient(), test::Owners::make(app.engine()));

    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Hero"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(arm());
    animator.addClip(glowing());
    animator.addClip(hold("walk", {0.0F, 1.0F, 0.0F}));
    animator.addClip(hold("run", {0.0F, 0.0F, 1.0F}));
    animator.setClip("glowing");
    for (int frame = 0; frame < 5; ++frame) {
        update(*tree, 0.1F);
    }

    EXPECT_EQ(glow.samples, 5);
    EXPECT_EQ(glow.node, character.getKey());
    EXPECT_EQ(glow.target, "Aura");
    EXPECT_NEAR(glow.value.x, 0.5F, 1e-5F);
    EXPECT_EQ(glow.value.y, 0.0F);

    // A crossfade into a clip that leaves the target unkeyed blends it toward the rest that the track reports, and hands the track the rest once the fade ends.
    glow.rest = {2.0F, 0.0F, 0.0F, 0.0F};
    animator.setTime(0.0F);
    for (int frame = 0; frame < 5; ++frame) {
        update(*tree, 0.1F);
    }
    Animator3D::StateGraphTarget states(animator);
    states.play("walk", 0.0F, {.seconds = 1.0F});
    for (int frame = 0; frame < 2; ++frame) {
        update(*tree, 0.1F);
    }
    EXPECT_NEAR(glow.value.x, 0.96F, 1e-4F);
    for (int frame = 0; frame < 9; ++frame) {
        update(*tree, 0.1F);
    }
    EXPECT_FLOAT_EQ(glow.value.x, 2.0F);
    animator.setClip("glowing");

    // A clip that keys the track with words instead of numbers is refused.
    EXPECT_THROW(animator.addClip(glowing("glowingWords", Track3D::Type::String)), std::invalid_argument);
    EXPECT_EQ(animator.getClips().size(), 3U);

    // The blend node sets the weights of its layers, so the walk shows three quarters and the run a quarter.
    animator.addLayer("walk", {.clip = "walk", .weight = 0.0F});
    animator.addLayer("run", {.clip = "run", .weight = 0.0F});
    EXPECT_THROW(animator.setBlend(Animator3D::Blend{.node = "test.stride", .layers = {"walk", "swim"}}), std::invalid_argument);
    EXPECT_EQ(resultOf([&] { animator.setBlend(Animator3D::Blend{.node = "test.hop", .layers = {"walk"}}); }), HAYLEN_RESULT_NOT_FOUND);
    animator.setBlend(Animator3D::Blend{.node = "test.stride", .layers = {"walk", "run"}});
    animator.setBlendParameter({0.25F, 0.0F});
    animator.setPaused(true);
    update(*tree, 0.1F);
    EXPECT_FLOAT_EQ(animator.getLayerWeight("walk"), 0.75F);
    EXPECT_FLOAT_EQ(animator.getLayerWeight("run"), 0.25F);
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
TEST_F(Animator3DTest, HandsEveryTrackItsValueWhenOneFails) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    std::vector<Animator3D> characters;
    for (const char* name : {"First", "Second"}) {
        Animator3D& animator = characters.emplace_back(addAnimator(tree->add({.name = name})));
        animator.addClip(glowing());
        animator.setClip("glowing");
    }

    glow.change = [] { throw std::runtime_error("The aura is gone."); };
    EXPECT_EQ(resultOf([this, &tree] { update(*tree, 0.25F); }), HAYLEN_RESULT_FAILED);
    EXPECT_EQ(glow.samples, 2);
    EXPECT_EQ(glow.node, characters[1].getComponent().getNode().getKey());
    EXPECT_NEAR(glow.value.x, 0.25F, 1e-5F);
    update(*tree, 0.25F);
    EXPECT_EQ(glow.samples, 4);
}

// A track of a plugin may run code of the app and a clip may key the clip of its own animator, so an animator starts another clip or goes away while it hands out the values of an update.
TEST_F(Animator3DTest, LetsATrackAndAKeyedPropertyChangeTheAnimatorThatPlaysThem) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    std::vector<Track3D> auras;
    for (const char* target : {"The aura of the first hand", "The aura of the second hand"}) {
        auras.push_back(Track3D({.target = target, .property = "test.glow", .type = Track3D::Type::Number, .times = {0.0F, 1.0F}, .values = {1.0F, 1.0F}}));
    }
    const std::shared_ptr<const Clip3D> shining = std::make_shared<const Clip3D>(Clip3D({.name = "shining", .tracks = std::move(auras)}));

    nodes3d::Node3D hero = getTree()->add({.name = "Hero"});
    Animator3D animator = addAnimator(hero);
    animator.addClip(shining);
    animator.addClip(rise());
    animator.setClip("shining");
    glow.change = [&animator] { animator.setClip("open"); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(animator.getClip(), "open");
    EXPECT_EQ(glow.target, "The aura of the second hand");
    EXPECT_EQ(glow.samples, 2);

    // The targets of the clip that stopped go back to the rest that they had when it started, and an animator that goes away hands out nothing more.
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(glow.samples, 4);
    EXPECT_FLOAT_EQ(glow.value.x, 0.0F);
    animator.setClip("shining");
    glow.change = [&hero] { hero.destroy(); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_FALSE(animator.isValid());
    EXPECT_EQ(glow.samples, 5);

    std::vector<Track3D> choices;
    choices.push_back(Track3D({.target = "Door", .property = "animator3d.clip", .type = Track3D::Type::String, .interpolation = animation::Interpolation::Step, .times = {0.0F}, .strings = {"open"}}));
    choices.push_back(Track3D({.target = "Door", .property = "animator3d.paused", .type = Track3D::Type::Boolean, .interpolation = animation::Interpolation::Step, .times = {0.0F}, .values = {1.0F}}));
    Animator3D door = addAnimator(getTree()->add({.name = "Door"}));
    door.addClip(rise());
    door.addClip(std::make_shared<const Clip3D>(Clip3D({.name = "choose", .tracks = std::move(choices), .duration = 1.0F})));
    door.setClip("choose");
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(door.getClip(), "open");
    EXPECT_TRUE(door.isPaused());
}

// A track of a plugin may run code of the app while it tells its rest too, so the clip that started last plays, and an animator that went away starts nothing.
TEST_F(Animator3DTest, LetsARestStartAnotherClipOrRemoveTheAnimator) {
    app.engine().getClient<animation::TracksClient>().add("test.glow", glow.getClient(), test::Owners::make(app.engine()));
    nodes3d::Node3D hero = getTree()->add({.name = "Hero"});
    Animator3D animator = addAnimator(hero);
    animator.addClip(glowing());
    animator.addClip(glowing("burning"));
    animator.addClip(rise());
    glow.asked = [&animator] { animator.setClip("open"); };
    animator.setClip("glowing");
    EXPECT_EQ(animator.getClip(), "open");
    EXPECT_EQ(animator.getPlayingClip()->getName(), "open");
    update(*getTree(), 0.1F);
    EXPECT_EQ(glow.samples, 0);

    // A crossfade asks for the rests of both of its clips, and a transition of a state graph that lost its place leaves the clip that took it alone.
    animator.setClip("glowing");
    animator.setSpeed(0.5F);
    Animator3D::StateGraphTarget states(animator);
    // clang-format off
    glow.asked = [&animator] {
        animator.setClip("open");
        animator.setLoop(animation::Loop::Once);
    };
    // clang-format on
    states.play("burning", 0.5F, {.seconds = 1.0F});
    EXPECT_EQ(animator.getClip(), "open");
    EXPECT_FALSE(animator.isCrossfading());
    EXPECT_EQ(animator.getLoop(), animation::Loop::Once);
    EXPECT_FLOAT_EQ(animator.getTime(), 0.0F);

    glow.asked = [&hero] { hero.destroy(); };
    states.play("burning", 0.0F, {.seconds = 1.0F});
    EXPECT_FALSE(animator.isValid());
}

// A blend node of a plugin may run code of the app too, which may remove the animator that asks it, and every other animator still blends.
TEST_F(Animator3DTest, LetsABlendNodeRemoveTheAnimatorThatAsksIt) {
    app.engine().getClient<animation::BlendNodesClient>().add("test.stride", stride.getClient(), test::Owners::make(app.engine()));
    std::vector<nodes3d::Node3D> characters;
    std::vector<Animator3D> animators;
    for (const char* name : {"First", "Second"}) {
        Animator3D& animator = animators.emplace_back(addAnimator(characters.emplace_back(getTree()->add({.name = name}))));
        animator.addClip(rise("walk"));
        animator.addClip(rise("run"));
        animator.addLayer("walk", {.clip = "walk", .weight = 0.0F});
        animator.addLayer("run", {.clip = "run", .weight = 0.0F});
        animator.setBlend(Animator3D::Blend{.node = "test.stride", .layers = {"walk", "run"}});
        animator.setBlendParameter({0.25F, 0.0F});
    }

    stride.change = [&characters] { characters[0].destroy(); };
    app.frames(1, 1.0 / 60.0);
    EXPECT_EQ(app.engine().getError(), nullptr);
    EXPECT_FALSE(animators[0].isValid());
    EXPECT_FLOAT_EQ(animators[1].getLayerWeight("walk"), 0.75F);
}

TEST_F(Animator3DTest, MovesItsPoseThroughItsSkeletonModifiersByTheirWeights) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character", .position = {2.0F, 0.0F, 0.0F}});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    auto ik = std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Hip", .middle = "Knee", .end = "Foot", .pole = {0.0F, 0.0F, 1.0F}});
    ik->setTarget({.transform = {.position = {2.0F, 0.3F, 0.0F}}});
    animator.addModifier("leg", ik);
    EXPECT_EQ(animator.getModifiers(), std::vector<std::string>{"leg"});
    EXPECT_EQ(animator.findModifier("leg"), ik);

    // The target in the world reaches the modifier in the space of the character, without a clip that plays.
    app.frames(2, 1.0 / 60.0);
    EXPECT_NEAR(footOf(animator).x, 0.0F, 1e-3F);
    EXPECT_NEAR(footOf(animator).y, 0.3F, 1e-3F);

    // A target node moves the foot as the node moves, and the modifier never builds on what it wrote before.
    const nodes3d::Node3D ball = tree->add({.name = "Ball", .position = {2.0F, 0.4F, 0.1F}});
    ik->setTarget({.node = ball});
    app.frames(3, 1.0 / 60.0);
    EXPECT_NEAR(footOf(animator).y, 0.4F, 1e-3F);
    EXPECT_NEAR(footOf(animator).z, 0.1F, 1e-3F);

    // A weight fades the modifier out evenly, back to the pose of the clips.
    animator.fadeModifier("leg", 0.0F, 0.5F);
    app.frames(15, 1.0 / 60.0);
    EXPECT_NEAR(animator.getModifierWeight("leg"), 0.5F, 0.02F);
    app.frames(20, 1.0 / 60.0);
    EXPECT_EQ(animator.getModifierWeight("leg"), 0.0F);
    EXPECT_NEAR(footOf(animator).y, 0.0F, 1e-4F);

    // The last modifier that leaves gives the pose back as the clips wrote it.
    animator.fadeModifier("leg", 1.0F);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(footOf(animator).y, 0.4F, 1e-3F);
    animator.removeModifier("leg");
    EXPECT_NEAR(footOf(animator).y, 0.0F, 1e-4F);
    EXPECT_TRUE(animator.getModifiers().empty());
}

// A modifier of an app that raises the foot and takes itself out runs to its end over a pose that still stands, and the animator keeps the pose of its clips.
TEST_F(Animator3DTest, GivesThePoseBackOnceAModifierTakesItselfOut) {
    Animator3D animator = addAnimator(getTree()->add({.name = "Character"}));
    animator.setSkeleton(leg());
    animator.addModifier("step", std::make_shared<LeavingModifier>(animator, "step"));
    app.frames(2, 1.0 / 60.0);
    EXPECT_EQ(app.engine().getError(), nullptr);
    EXPECT_TRUE(animator.getModifiers().empty());
    EXPECT_NEAR(footOf(animator).y, 0.0F, 1e-6F);
}

TEST_F(Animator3DTest, ReachesATargetInTheWorldFromACharacterThatTurnsAndScalesUnevenly) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    nodes3d::Node3D character = tree->add({.name = "Character", .position = {2.0F, 0.0F, 0.0F}});
    const nodes3d::Node3D ball = character.add({.name = "Ball", .position = {0.0F, 0.3F, 0.1F}});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    auto ik = std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Hip", .middle = "Knee", .end = "Foot", .pole = {0.0F, 0.0F, 1.0F}});
    ik->setTarget({.node = ball});
    animator.addModifier("leg", ik);

    // The ball stays at one place in the space of the character, so the foot reaches it there however the character stands in the world.
    for (const math::Vec3 scale : {math::Vec3{1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, 1.1F, 1.0F}, math::Vec3{2.0F, 0.5F, 1.5F}}) {
        for (const float turn : {0.7F, 2.0F, 4.0F}) {
            character.setRotation(math::Quat::fromAxisAngle({0.2F, 1.0F, 0.1F}, turn));
            character.setScale(scale);
            app.frames(2, 1.0 / 60.0);
            EXPECT_NEAR(footOf(animator).x, 0.0F, 1e-3F) << scale.y << " " << turn;
            EXPECT_NEAR(footOf(animator).y, 0.3F, 1e-3F) << scale.y << " " << turn;
            EXPECT_NEAR(footOf(animator).z, 0.1F, 1e-3F) << scale.y << " " << turn;
        }
    }

    // A character scaled to zero has no place in the world to reach from, so its pose stays as the clips wrote it.
    character.setScale({0.0F, 0.0F, 0.0F});
    app.frames(2, 1.0 / 60.0);
    EXPECT_NEAR(footOf(animator).y, 0.0F, 1e-4F);
}

TEST_F(Animator3DTest, RollsBackTheWeightsAndTheStateOfItsModifiersThroughAPartOfTheSnapshots) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    animator.addModifier("calm", std::make_shared<LimitAngularVelocity3D>(LimitAngularVelocity3D::Settings{.bones = {"Knee"}, .maxSpeed = 1.0F}), 0.5F);
    core::StatePart<Animator3D> part(animator);

    app.frames(2, 1.0 / 60.0);
    part.save(0);
    const std::uint64_t saved = animator.computeStateHash();
    animator.fadeModifier("calm", 1.0F, 0.1F);
    app.frames(10, 1.0 / 60.0);
    EXPECT_EQ(animator.getModifierWeight("calm"), 1.0F);
    EXPECT_NE(animator.computeStateHash(), saved);

    part.restore(0);
    EXPECT_EQ(animator.getModifierWeight("calm"), 0.5F);
    EXPECT_EQ(animator.computeStateHash(), saved);

    // A state keeps the modifiers of its animator, so an animator with other modifiers refuses it.
    animator.removeModifier("calm");
    EXPECT_THROW(part.restore(0), std::invalid_argument);
}

// The bones of a tail stand still in the world as the origin of the tree moves, also once the animator takes back a state of before the move.
TEST_F(Animator3DTest, SwingsNoSpringBoneAsTheOriginMoves) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character", .position = {130.0F, 0.0F, 0.0F}});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    animator.addModifier("tail", std::make_shared<SpringBones3D>(SpringBones3D::Settings{.chains = {BoneChain3D("Hip", "Foot")}}));
    core::StatePart<Animator3D> part(animator);
    app.frames(3, 1.0 / 60.0);
    part.save(0);
    const math::Vec3 before = footOf(animator);

    tree->shiftOrigin({128.0, 0.0, -64.0});
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(math::Vec3::distance(footOf(animator), before), 0.0F, 1e-3F);

    part.restore(0);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(math::Vec3::distance(footOf(animator), before), 0.0F, 1e-3F);
}

// A character that a game put away and shows elsewhere hangs its tail from where it stands now, instead of whipping it over the way between, which nobody saw.
TEST_F(Animator3DTest, StartsItsSpringBonesAnewOnceItsNodeIsBack) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    animator.addModifier("tail", std::make_shared<SpringBones3D>(SpringBones3D::Settings{.chains = {BoneChain3D("Hip", "Foot")}}));
    app.frames(3, 1.0 / 60.0);
    const math::Vec3 hanging = footOf(animator);

    character.setEnabled(false);
    app.frames(3, 1.0 / 60.0);
    character.setPosition({50.0F, 0.0F, 0.0F});
    character.setEnabled(true);
    app.frames(1, 1.0 / 60.0);
    EXPECT_NEAR(math::Vec3::distance(footOf(animator), hanging), 0.0F, 1e-3F);
}

TEST_F(Animator3DTest, RefusesModifiersItCannotTake) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    const nodes3d::Node3D character = tree->add({.name = "Character"});
    Animator3D animator = addAnimator(character);
    animator.setSkeleton(leg());
    const auto make = [] { return std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Hip", .middle = "Knee", .end = "Foot"}); };

    EXPECT_THROW(animator.addModifier("", make()), std::invalid_argument);
    EXPECT_THROW(animator.addModifier("leg", nullptr), std::invalid_argument);
    EXPECT_THROW(animator.addModifier("leg", make(), 2.0F), std::invalid_argument);
    animator.addModifier("leg", make());
    EXPECT_THROW(animator.addModifier("leg", make()), std::invalid_argument);
    EXPECT_THROW(animator.fadeModifier("leg", 0.5F, -1.0F), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(animator.getModifierWeight("arm")), std::invalid_argument);

    // A modifier that names bones that the skeleton lacks stays out, and a skeleton without them leaves the animator as it was.
    EXPECT_THROW(animator.addModifier("arm", std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Shoulder", .middle = "Elbow", .end = "Hand"})), std::invalid_argument);
    EXPECT_EQ(animator.getModifiers(), std::vector<std::string>{"leg"});
    EXPECT_THROW(animator.setSkeleton(arm()), std::invalid_argument);
    EXPECT_EQ(animator.getSkeleton()->getBoneCount(), 3U);
}

// A modifier keeps the bones of the skeleton it is bound to, so a second animator waits until the first one lets it go.
TEST_F(Animator3DTest, KeepsAModifierToOneAnimatorAtATime) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = getTree();
    nodes3d::Node3D first = tree->add({.name = "First"});
    Animator3D holder = addAnimator(first);
    holder.setSkeleton(leg());
    Animator3D other = addAnimator(tree->add({.name = "Second"}));
    other.setSkeleton(leg());

    const auto ik = std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Hip", .middle = "Knee", .end = "Foot"});
    holder.addModifier("leg", ik);
    EXPECT_THROW(other.addModifier("leg", ik), std::invalid_argument);
    EXPECT_TRUE(other.getModifiers().empty());
    EXPECT_THROW(holder.addModifier("again", ik), std::invalid_argument);

    holder.removeModifier("leg");
    other.addModifier("leg", ik);
    EXPECT_EQ(other.findModifier("leg"), ik);
    EXPECT_THROW(holder.addModifier("leg", ik), std::invalid_argument);

    // An animator that ended lets its modifiers go as well.
    const auto left = std::make_shared<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = "Hip", .middle = "Knee", .end = "Foot"});
    holder.addModifier("leg", left);
    first.destroy();
    app.frames(1, 1.0 / 60.0);
    other.addModifier("left", left);
    EXPECT_EQ(other.getModifiers(), (std::vector<std::string>{"leg", "left"}));
}

TEST_F(Animator3DTest, OffersEveryKindOfModifierOfTheEngineByName) {
    const SkeletonModifiers3D& kinds = plugin().getSkeletonModifiers();
    for (const std::string_view kind : {"ccd", "convertTransform", "copyTransform", "fabrik", "footPlacement", "jacobian", "limitAngularVelocity", "limitRotation", "lookAt", "spline", "springBones", "trackedBody", "trackedFace", "trackedHand", "twistDistribution", "twoBone"}) {
        EXPECT_TRUE(kinds.has(kind)) << kind;
    }
}

} // namespace haylen::animation3d
