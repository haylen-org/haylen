#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "GaitsPlugin.h"
#include "MotionsPlugin.h"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::animation {

// Plugins of every language make state graphs through `haylen.animation.StateGraphs` and play them on the animators of both dimensions through `haylen.animation.StateGraphPlayers`, such as the gaits of a plugin of C.
class StateGraphPlayersServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        flat.setSkeleton(test::SkeletonFiles::load(app.engine().getGraphics(), kWalker));
        const HaylenObject motions = app.engine().findObject(core::Names::intern(TEST_MOTIONS_SERVICE));
        ASSERT_EQ(static_cast<const TestMotionsTable*>(motions.table)->animate(motions.self, solidTree->getKey(), solidHero.getKey(), &failure), HAYLEN_RESULT_OK) << message;

        gaitsObject = app.engine().findObject(core::Names::intern(TEST_GAITS_SERVICE));
        ASSERT_EQ(getGaits().playOn2D(gaitsObject.self, flatTree->getKey(), flatHero.getKey(), &failure), HAYLEN_RESULT_OK) << message;
        ASSERT_EQ(getGaits().playOn3D(gaitsObject.self, solidTree->getKey(), solidHero.getKey(), &failure), HAYLEN_RESULT_OK) << message;
    }

    [[nodiscard]] const TestGaitsTable& getGaits() const {
        return *static_cast<const TestGaitsTable*>(gaitsObject.table);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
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

    static constexpr const char* kWalker = R"({"atlas": "hero.json", "bones": [{"name": "root"}], "clips": {"stand": {"duration": 1}, "walk": {"duration": 1}}})";

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-motions", .entry = &haylen_plugin_c_motions}, {.id = "c-gaits", .entry = &haylen_plugin_c_gaits}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> flatTree = world->getTree<nodes2d::NodeTree2D>();
    std::shared_ptr<nodes3d::NodeTree3D> solidTree = world->getTree<nodes3d::NodeTree3D>();
    nodes2d::Node2D flatHero = flatTree->add({.name = "Hero"});
    nodes3d::Node3D solidHero = solidTree->add({.name = "Hero"});
    animation2d::Animator2D flat{flatHero.addComponent(app.engine().getService<animation2d::Animation2DPlugin>().getAnimatorType())};
    animation3d::Animator3D solid{solidHero.addComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType())};
    HaylenObject gaitsObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(StateGraphPlayersServiceTest, OneGraphOfAPluginMovesTheCharactersOfBothDimensions) {
    app.frames(2, 1.0 / 60.0);
    EXPECT_EQ(flat.getClip(), "stand");
    EXPECT_EQ(solid.getClip(), "stand");

    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 2.0, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    EXPECT_EQ(flat.getClip(), "walk");
    EXPECT_EQ(solid.getClip(), "walk");
    EXPECT_EQ(getGaits().countChanges(gaitsObject.self), 2U);

    // The way back takes the transition whose trigger never fired.
    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 0.0, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_EQ(getGaits().rest(gaitsObject.self, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    EXPECT_EQ(flat.getClip(), "stand");
    EXPECT_EQ(solid.getClip(), "stand");

    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 2.0, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 0.0, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_EQ(getGaits().halt(gaitsObject.self, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    EXPECT_EQ(flat.getClip(), "stand");
    EXPECT_EQ(solid.getClip(), "stand");
    EXPECT_EQ(getGaits().countChanges(gaitsObject.self), 8U);
}

TEST_F(StateGraphPlayersServiceTest, AGraphPlaysOnACharacterThatThePluginAnimatesByItself) {
    ASSERT_EQ(getGaits().playOnPuppet(gaitsObject.self, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    TestGaitsPuppet puppet{};
    getGaits().getPuppet(gaitsObject.self, &puppet);
    EXPECT_TRUE(puppet.stands);
    EXPECT_FLOAT_EQ(puppet.walk + puppet.run, 0.0F);

    // The tree of the state `go` hands the puppet its clips with their weights and the mask of the run.
    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 0.75, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(2, 1.0 / 60.0);
    getGaits().getPuppet(gaitsObject.self, &puppet);
    EXPECT_FLOAT_EQ(puppet.walk, 0.25F);
    EXPECT_FLOAT_EQ(puppet.run, 0.75F);
    EXPECT_FLOAT_EQ(puppet.arms, 0.5F);

    // The clip of the state `stand` comes in over the tree, whose weights end with the fade.
    ASSERT_EQ(getGaits().setSpeed(gaitsObject.self, 0.0, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(10, 0.05);
    getGaits().getPuppet(gaitsObject.self, &puppet);
    EXPECT_TRUE(puppet.stands);
    EXPECT_FLOAT_EQ(puppet.fadeSeconds, 0.25F);
    EXPECT_FLOAT_EQ(puppet.walk + puppet.run, 0.0F);
}

TEST_F(StateGraphPlayersServiceTest, FailsInWordsForWhatAGraphOrAPlayerCannotHold) {
    const auto graphs = app.engine().getClient<StateGraphsClient>();
    EXPECT_NE(readFailure([&] { static_cast<void>(graphs.create(0, {.document = R"({"states": {"stand": {"clip": "stand"}}, "transitions": [{"from": "stand", "to": "swim"}]})"})); }).find("transitions[0].to"), std::string::npos);

    const HaylenHandle graph = graphs.create(0, {.document = R"({"parameters": {"speed": 0}, "states": {"stand": {"clip": "stand"}, "swim": {"clip": "swim"}}})"});
    const auto animators = app.engine().getClient<animation2d::Animators2DClient>();
    EXPECT_EQ(readFailure([&] { static_cast<void>(animators.makeStateGraphPlayer(flatTree->getKey(), flatHero.getKey(), graph, "", 0)); }), "The state graph plays the clip \"swim\", which its target lacks.");
    graphs.release(graph);

    const HaylenHandle still = graphs.create(0, {.document = R"({"parameters": {"speed": 0}, "states": {"stand": {"clip": "stand"}}})"});
    const HaylenHandle player = animators.makeStateGraphPlayer(flatTree->getKey(), flatHero.getKey(), still, "", 0);
    graphs.release(still);
    const auto players = app.engine().getClient<StateGraphPlayersClient>();
    EXPECT_EQ(readFailure([&] { players.trigger(player, "leap"); }), "The state graph has no parameter \"leap\".");
    EXPECT_EQ(readFailure([&] { players.travel(player, "swim"); }), "The state graph has no state \"swim\".");
    EXPECT_FALSE(readFailure([&] { players.setParameter(player, "speed", core::Variant::fromString("fast")); }).empty());
    players.release(player);
}

} // namespace haylen::animation
