#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "CapePlugin.h"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/animation/Skeleton2DClient.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation2d {

// Plugins of every language reach the animators of the 2D nodes through `haylen.animation2d.Animators2D` and add kinds of skeleton modifiers through `haylen.animation2d.SkeletonModifiers2D`, such as the capes of a plugin of C.
class Animators2DServiceTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kBoneFloats = 5;

    void SetUp() override {
        animator.setSkeleton(test::SkeletonFiles::load(app.engine().getGraphics()));
        capesObject = app.engine().findObject(core::Names::intern(TEST_CAPES_SERVICE));
    }

    // Dresses the hero through the plugin, whose cape turns toward the wind.
    [[nodiscard]] HaylenResult dress(std::uint64_t node) {
        const auto& capes = *static_cast<const TestCapesTable*>(capesObject.table);
        return capes.dress(capesObject.self, tree->getKey(), node, wind.getKey(), &failure);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static void collect(void* user, const void* item) {
        static_cast<std::vector<std::string>*>(user)->emplace_back(Skeleton2DClient::Bone::fromC(*static_cast<const HaylenAnimation2DSkeleton2DBone*>(item)).name);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-capes", .entry = &haylen_plugin_c_capes}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D hero = tree->add({.name = "Hero"});
    nodes2d::Node2D wind = tree->add({.name = "Wind", .position = {-1000.0F, -22.0F}});
    Animator2D animator{hero.addComponent(app.engine().getService<Animation2DPlugin>().getAnimatorType(), {{"clip", "wave"}})};
    Animators2DClient animators = app.engine().getClient<Animators2DClient>();
    HaylenObject capesObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Animators2DServiceTest, APluginDressesACharacterAndReadsItsPose) {
    ASSERT_EQ(dress(hero.getKey()), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(animator.getLayers(), std::vector<std::string>{"cape"});
    EXPECT_EQ(animator.getModifiers(), std::vector<std::string>{"cape"});
    app.frames(35, 1.0 / 60.0);
    EXPECT_EQ(static_cast<const TestCapesTable*>(capesObject.table)->countSteps(capesObject.self), 1U);

    std::vector<std::string> bones;
    animators.getBones(tree->getKey(), hero.getKey(), {.write = &collect, .user = &bones});
    EXPECT_EQ(bones, (std::vector<std::string>{"root", "body", "upper", "lower", "aim"}));

    // The read gives the pose that draws, with the bone that the modifier of the plugin turned toward the wind.
    const varn::dataview::DataView view = varn::dataview::DataView::allocate(bones.size() * kBoneFloats * sizeof(float));
    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        animators.readPose(tree->getKey(), hero.getKey(), Animators2DClient::PoseSpace::Model, view.handle());
        allocations = tracker.getAllocations();
    }
    EXPECT_EQ(allocations, 0U);
    const core::FloatBuffer floats(view);
    const std::span<const float> lower = floats.getValues().subspan(3 * kBoneFloats, kBoneFloats);
    const nodes2d::NodePlacement2D shown = nodes2d::NodePlacement2D::of(animator.getPose()->getBoneWorld(3));
    EXPECT_FLOAT_EQ(lower[0], shown.position.x);
    EXPECT_FLOAT_EQ(lower[2], shown.rotation);
    EXPECT_NEAR(std::cos(lower[2]), -1.0F, 0.01F);

    animators.fadeModifier(tree->getKey(), hero.getKey(), "cape", 0.0F, 0.0F);
    EXPECT_FLOAT_EQ(animators.getModifierWeight(tree->getKey(), hero.getKey(), "cape"), 0.0F);
    animators.removeModifier(tree->getKey(), hero.getKey(), "cape");
    animators.removeLayer(tree->getKey(), hero.getKey(), "cape");
    EXPECT_TRUE(animator.getModifiers().empty());
    EXPECT_TRUE(animator.getLayers().empty());
}

// What a modifier of a plugin keeps rolls back with its animator.
TEST_F(Animators2DServiceTest, AModifierOfAPluginRollsBackWithItsAnimator) {
    ASSERT_EQ(dress(hero.getKey()), HAYLEN_RESULT_OK) << message;
    core::StatePart<Animator2D> part(animator);
    part.save(0);
    const std::uint64_t hash = animator.computeStateHash();
    app.frames(5, 1.0 / 60.0);
    EXPECT_NE(animator.computeStateHash(), hash);
    part.restore(0);
    EXPECT_EQ(animator.computeStateHash(), hash);
}

TEST_F(Animators2DServiceTest, FailsInWordsForWhatItCannotReach) {
    EXPECT_EQ(dress(wind.getKey()), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(message, std::format("The node {} holds no component of the type \"animator2d\". Add one to it first.", wind.getKey()));

    ASSERT_EQ(dress(hero.getKey()), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(dress(hero.getKey()), HAYLEN_RESULT_INVALID);
    EXPECT_NE(message.find("holds a layer named \"cape\" already."), std::string::npos) << message;

    const varn::dataview::DataView small = varn::dataview::DataView::allocate(sizeof(float));
    try {
        animators.readPose(tree->getKey(), hero.getKey(), Animators2DClient::PoseSpace::Local, small.handle());
        FAIL() << "A pose went into a view that is too small.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::animation2d
