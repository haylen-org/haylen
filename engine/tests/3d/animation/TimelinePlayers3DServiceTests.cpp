#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "GaitsPlugin.h"
#include "core/VariantJson.hpp"
#include "haylen/3d/animation/TimelinePlayers3DClient.hpp"
#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation3d {

// Plugins of every language make timelines through `haylen.animation3d.Timelines3D` and play them on the nodes of a stage through `haylen.animation3d.TimelinePlayers3D`, such as the scene of a plugin of C.
class TimelinePlayers3DServiceTest : public ::testing::Test {
  protected:
    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    // Keeps the name and the data of the last event that a player passed.
    static HaylenResult hear(void* user, const HaylenStruct* arguments, HaylenError*) {
        const auto moment = TimelinePlayers3DClient::Moment::fromC(*reinterpret_cast<const HaylenAnimation3DTimelinePlayers3DMoment*>(arguments));
        *static_cast<std::string*>(user) = std::string(moment.name) + " " + core::VariantJson::toJson(moment.data).dump();
        return HAYLEN_RESULT_OK;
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

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-gaits", .entry = &haylen_plugin_c_gaits}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D stage = tree->add({.name = "Stage"});
    nodes3d::Node3D lamp = stage.add({.name = "Lamp"});
    nodes3d::Node3D wide = stage.add({.name = "Wide"});
    nodes3d::Node3D close = stage.add({.name = "Close"});
    Timelines3DClient timelines = app.engine().getClient<Timelines3DClient>();
    TimelinePlayers3DClient players = app.engine().getClient<TimelinePlayers3DClient>();
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(TimelinePlayers3DServiceTest, TheSceneOfAPluginMovesTheNodesOfAStageAndTellsItsCuts) {
    const HaylenObject object = app.engine().findObject(core::Names::intern(TEST_GAITS_SERVICE));
    const auto& gaits = *static_cast<const TestGaitsTable*>(object.table);
    ASSERT_EQ(gaits.playScene(object.self, tree->getKey(), stage.getKey(), &failure), HAYLEN_RESULT_OK) << message;
    app.frames(5, 0.05);
    EXPECT_NEAR(lamp.getPosition().y, 0.25F, 1e-4F);
    EXPECT_EQ(gaits.getCamera(object.self), 0U);

    app.frames(8, 0.05);
    EXPECT_NEAR(lamp.getPosition().y, 0.65F, 1e-4F);
    EXPECT_EQ(gaits.getCamera(object.self), close.getKey());
}

TEST_F(TimelinePlayers3DServiceTest, AnEditorScrubsATimelineAndReplacesItWhileItPlays) {
    const HaylenHandle timeline = timelines.create(0, {.document = R"({"duration": 2, "events": [{"time": 1.5, "name": "bell", "data": {"volume": 0.5}}], "properties": [{"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, 0, 0]}, {"time": 2, "value": [2, 0, 0]}]}]})"});
    const HaylenHandle player = players.create(0, {.timeline = timeline, .tree = tree->getKey(), .root = stage.getKey()});
    std::string heard;
    players.listen(player, TimelinePlayers3DClient::Event::Event, {.invoke = &hear, .user = &heard, .release = nullptr}, 0);
    players.setTime(player, 1.0F);
    EXPECT_NEAR(lamp.getPosition().x, 1.0F, 1e-4F);

    // A timeline that names a node that the stage lacks changes nothing.
    EXPECT_NE(readFailure([&] { timelines.replace(timeline, {.document = R"({"duration": 2, "cameras": [{"time": 0, "node": "Crane"}]})"}); }).find("Crane"), std::string::npos);
    players.update(player, 0.6F);
    EXPECT_NEAR(lamp.getPosition().x, 1.6F, 1e-4F);
    EXPECT_EQ(heard, R"(bell {"volume":0.5})");

    timelines.replace(timeline, {.document = R"({"name": "drop", "duration": 1, "cameras": [{"time": 0, "node": "Wide"}], "properties": [{"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, -3, 0]}]}]})"});
    const TimelinePlayers3DClient::State state = players.getState(player);
    EXPECT_EQ(state.name, "drop");
    EXPECT_FLOAT_EQ(state.time, 1.0F);
    EXPECT_EQ(state.camera, wide.getKey());
    EXPECT_NEAR(lamp.getPosition().y, -3.0F, 1e-4F);
    EXPECT_NE(readFailure([&] { players.setTime(player, 1.5F); }).find("from 0 to 1 seconds"), std::string::npos);
}

} // namespace haylen::animation3d
