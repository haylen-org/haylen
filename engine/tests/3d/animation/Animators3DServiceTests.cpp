#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "MotionsPlugin.h"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/3d/animation/Clips3DClient.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/3d/animation/Skeletons3DClient.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation3d {

// Plugins of every language reach the animators of the 3D nodes through `haylen.animation3d.Animators3D` and make the skeletons and the clips that they play, such as the motions of a plugin of C.
class Animators3DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        motionsObject = app.engine().findObject(core::Names::intern(TEST_MOTIONS_SERVICE));
        ASSERT_EQ(getMotions().animate(motionsObject.self, tree->getKey(), hero.getKey(), &failure), HAYLEN_RESULT_OK) << message;
    }

    [[nodiscard]] const TestMotionsTable& getMotions() const {
        return *static_cast<const TestMotionsTable*>(motionsObject.table);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static void collect(void* user, const void* item) {
        static_cast<std::vector<std::string>*>(user)->emplace_back(Skeleton3DClient::Bone::fromC(*static_cast<const HaylenAnimation3DSkeleton3DBone*>(item)).name);
    }

    // Returns the sentence of the failure of a call, or an empty text for one that worked.
    template <typename Call> [[nodiscard]] static std::string readFailure(Call&& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-motions", .entry = &haylen_plugin_c_motions}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D hero = tree->add({.name = "Hero"});
    Animator3D animator{hero.addComponent(app.engine().getService<Animation3DPlugin>().getAnimatorType(), {{"clip", "stand"}})};
    Animators3DClient animators = app.engine().getClient<Animators3DClient>();
    HaylenObject motionsObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Animators3DServiceTest, ACharacterWalksByTheClipThatAPluginMade) {
    ASSERT_EQ(getMotions().walk(motionsObject.self, tree->getKey(), hero.getKey(), 0.0F, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(36, 1.0 / 60.0);
    EXPECT_NEAR(hero.getPosition().z, 1.2F, 0.05F);
    EXPECT_NEAR(animators.getRootDelta(tree->getKey(), hero.getKey()).position.z, 2.0F / 60.0F, 1e-4F);
    EXPECT_EQ(getMotions().countSteps(motionsObject.self), 1U);

    std::vector<std::string> bones;
    animators.getBones(tree->getKey(), hero.getKey(), {.write = &collect, .user = &bones});
    EXPECT_EQ(bones, (std::vector<std::string>{"Hips", "Hand"}));

    // The read gives the pose that draws, whose hips stay over their rest while the node carries their motion.
    const varn::dataview::DataView view = varn::dataview::DataView::allocate(bones.size() * Pose3D::kTransformFloats * sizeof(float));
    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        animators.readPose(tree->getKey(), hero.getKey(), Animators3DClient::PoseSpace::Model, view.handle());
        allocations = tracker.getAllocations();
    }
    EXPECT_EQ(allocations, 0U);
    const core::FloatBuffer floats(view);
    const std::span<const float> hand = floats.getValues().subspan(Pose3D::kTransformFloats, Pose3D::kTransformFloats);
    const math::Vec3 shown = animator.getPose()->getModelMatrices()[1].getTranslation();
    EXPECT_NEAR(hand[0], shown.x, 1e-5F);
    EXPECT_NEAR(hand[1], shown.y, 1e-5F);
    EXPECT_NEAR(hand[2], shown.z, 1e-5F);
    EXPECT_NEAR(hand[1], 1.5F, 1e-5F);
    EXPECT_NEAR(hand[3], animator.getPose()->getLocalTransforms()[1].rotation.x, 1e-5F);
    EXPECT_GT(hand[3], 0.3F);
}

TEST_F(Animators3DServiceTest, APluginCrossfadesBetweenItsClips) {
    app.frames(5, 1.0 / 60.0);
    ASSERT_EQ(getMotions().walk(motionsObject.self, tree->getKey(), hero.getKey(), 0.5F, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(10, 1.0 / 60.0);
    EXPECT_EQ(animator.getClip(), "walk");
    EXPECT_TRUE(animator.isCrossfading());
    app.frames(30, 1.0 / 60.0);
    EXPECT_FALSE(animator.isCrossfading());

    EXPECT_NE(readFailure([&] { animators.crossfade(tree->getKey(), hero.getKey(), "swim", {.seconds = 0.2F}); }).find("swim"), std::string::npos);
    animators.removeClip(tree->getKey(), hero.getKey(), "walk");
    EXPECT_FALSE(animator.isPlaying());
}

// The speed moves evenly, so the clip advances by half of the time that the change takes and then stands still.
TEST_F(Animators3DServiceTest, APluginSlowsACharacterToAStop) {
    ASSERT_EQ(getMotions().walk(motionsObject.self, tree->getKey(), hero.getKey(), 0.0F, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(1, 1.0 / 60.0);
    const float start = animator.getTime();
    animators.fadeSpeed(tree->getKey(), hero.getKey(), 0.0F, 0.5F);
    app.frames(40, 1.0 / 60.0);
    EXPECT_NEAR(animator.getTime() - start, 0.25F, 0.02F);

    const float rest = animator.getTime();
    app.frames(10, 1.0 / 60.0);
    EXPECT_EQ(animator.getTime(), rest);
    EXPECT_FALSE(readFailure([&] { animators.fadeSpeed(tree->getKey(), hero.getKey(), 1.0F, -1.0F); }).empty());
}

TEST_F(Animators3DServiceTest, FailsInWordsForWhatItCannotMakeOrReach) {
    const nodes3d::Node3D stone = tree->add({.name = "Stone"});
    EXPECT_EQ(readFailure([&] { animators.setSkeleton(tree->getKey(), stone.getKey(), 0); }), std::format("The node {} holds no component of the type \"animator3d\". Add one to it first.", stone.getKey()));

    const auto skeletons = app.engine().getClient<Skeletons3DClient>();
    HaylenAnimation3DSkeleton3DBone tail = Skeleton3DClient::Bone::toC({.name = "Tail", .hasParent = true, .parent = 0, .rest = {.rotation = {}, .scale = {1.0F, 1.0F, 1.0F}}});
    EXPECT_FALSE(readFailure([&] { static_cast<void>(skeletons.create(0, {.bones = {&tail, 1}})); }).empty());

    // The root motion names the hips, which the new skeleton lacks, so the animator keeps the skeleton that it had.
    tail.hasParent = false;
    const HaylenHandle skeleton = skeletons.create(0, {.bones = {&tail, 1}});
    const auto before = animator.getSkeleton();
    EXPECT_NE(readFailure([&] { animators.setSkeleton(tree->getKey(), hero.getKey(), skeleton); }).find("Hips"), std::string::npos);
    EXPECT_EQ(animator.getSkeleton(), before);
    skeletons.release(skeleton);

    const auto clips = app.engine().getClient<Clips3DClient>();
    constexpr std::array<float, 2> times{0.0F, 1.0F};
    constexpr std::array<float, 3> few{0.0F, 1.0F, 0.0F};
    const HaylenAnimation3DClips3DTrack track = Clips3DClient::Track::toC({.target = "Hips", .property = "position", .type = Clips3DClient::KeyType::Vec3, .interpolation = animation::Interpolation::Linear, .times = times, .values = few});
    EXPECT_NE(readFailure([&] { static_cast<void>(clips.create(0, {.name = "broken", .tracks = {&track, 1}})); }).find("Hips"), std::string::npos);

    const varn::dataview::DataView small = varn::dataview::DataView::allocate(sizeof(float));
    EXPECT_NE(readFailure([&] { animators.readPose(tree->getKey(), hero.getKey(), Animators3DClient::PoseSpace::Local, small.handle()); }).find("ten for each bone"), std::string::npos);
}

} // namespace haylen::animation3d
