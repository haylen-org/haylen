#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

#include "PilotPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/Users.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The action maps that plugins of any language make, share and hear through `haylen.input.ActionMaps`.
class ActionMapsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        engine = &fixture.engine();
        actions = ActionMapsClient(engine->findObject(core::Names::intern(ActionMapsClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
        pilot = engine->findObject(core::Names::intern(TEST_PILOT_SERVICE));
        ASSERT_NE(pilot.table, nullptr);
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] const TestPilotTable& getPilot() const {
        return *static_cast<const TestPilotTable*>(pilot.table);
    }

    // Plays a frame in which the key goes down or up.
    void turn(platform::Event::Type type, Key key) {
        engine->postInput({.type = type, .key = key});
        fixture.frames(1);
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-pilot", .entry = &haylen_plugin_c_pilot}}}};
    core::Engine* engine = nullptr;
    ActionMapsClient actions;
    core::LifetimesClient lifetimes;
    HaylenOwner owner{};
    HaylenObject pilot{};
};

TEST_F(ActionMapsServiceTest, APluginOfCHearsAndReadsTheActionsOfItsOwnMap) {
    bool firing = false;
    turn(platform::Event::Type::KeyDown, Key::F);
    fixture.frames(2);
    EXPECT_EQ(getPilot().getPresses(pilot.self), 1U);
    EXPECT_EQ(getPilot().getReleases(pilot.self), 0U);
    ASSERT_EQ(getPilot().isFiring(pilot.self, &firing, nullptr), HAYLEN_RESULT_OK);
    EXPECT_TRUE(firing);

    turn(platform::Event::Type::KeyUp, Key::F);
    EXPECT_EQ(getPilot().getReleases(pilot.self), 1U);
    ASSERT_EQ(getPilot().isFiring(pilot.self, &firing, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FALSE(firing);

    // A map that the plugin let go of tells nothing more, and its handle is stale.
    ASSERT_EQ(getPilot().land(pilot.self, nullptr), HAYLEN_RESULT_OK);
    turn(platform::Event::Type::KeyDown, Key::F);
    EXPECT_EQ(getPilot().getPresses(pilot.self), 1U);
    EXPECT_EQ(getPilot().isFiring(pilot.self, &firing, nullptr), HAYLEN_RESULT_STALE);
}

// The recording holds one step with the action down, so the map reads it as down while the keyboard rests, until the playback moves past that step.
TEST_F(ActionMapsServiceTest, APluginOfCRecordsAndReplaysTheStepsOfItsMap) {
    bool firing = false;
    bool finished = false;
    turn(platform::Event::Type::KeyDown, Key::F);
    fixture.frames(2);
    ASSERT_EQ(getPilot().record(pilot.self, nullptr), HAYLEN_RESULT_OK);
    turn(platform::Event::Type::KeyUp, Key::F);
    fixture.frames(2);
    ASSERT_EQ(getPilot().isFiringInStep(pilot.self, &firing, nullptr), HAYLEN_RESULT_OK);
    ASSERT_FALSE(firing);

    ASSERT_EQ(getPilot().replay(pilot.self, nullptr), HAYLEN_RESULT_OK);
    fixture.frames(2);
    ASSERT_EQ(getPilot().isFiringInStep(pilot.self, &firing, nullptr), HAYLEN_RESULT_OK);
    EXPECT_TRUE(firing);

    ASSERT_EQ(getPilot().advance(pilot.self, &finished, nullptr), HAYLEN_RESULT_OK);
    EXPECT_TRUE(finished);
    fixture.frames(2);
    ASSERT_EQ(getPilot().isFiringInStep(pilot.self, &firing, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FALSE(firing);
}

// The handle 0 is the default map of the app, and the handle of a user reaches the map that the user holds, each with its own devices.
TEST_F(ActionMapsServiceTest, APluginReachesTheMapsOfTheAppAndOfItsUsers) {
    ActionMaps& maps = engine->getService<ActionMaps>();
    const std::shared_ptr<ActionMap> seat = maps.create({.keyboard = false, .mouse = false, .gamepads = ActionMap::Devices::Gamepads::None});
    core::LifetimeSource player;
    const std::uint32_t user = maps.getUsers().add(seat, {}, engine->getService<Input>(), player.getLifetime()).id;
    const HaylenHandle handle = actions.fromUser(user, owner);
    const core::Variant jump = core::Variant::fromMap({{"name", core::Variant::fromString("jump")}, {"type", core::Variant::fromString("button")}, {"bindings", core::Variant::fromList({core::Variant::fromString("key:space")})}});
    actions.define(0, jump);
    actions.define(handle, jump);
    turn(platform::Event::Type::KeyDown, Key::Space);
    EXPECT_TRUE(maps.getDefault()->isPressed("jump"));
    EXPECT_TRUE(actions.getAction(0, "jump").pressed);
    EXPECT_NE(seat->findAction("jump"), nullptr);
    EXPECT_FALSE(actions.getAction(handle, "jump").pressed);

    // The default map belongs to the app, so no plugin lets go of it.
    try {
        actions.release(0);
        FAIL() << "The default map was released.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::input
