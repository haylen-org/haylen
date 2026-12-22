#include <gtest/gtest.h>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/ActionSourceProvider.hpp"
#include "haylen/input/ActionSourcesClient.hpp"
#include "haylen/input/TriggerProvider.hpp"
#include "haylen/input/TriggersClient.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The triggers and the sources of actions that plugins add through the contract, which the default action map reads in the stage of the input.
class ContractActionsTest : public ::testing::Test {
  protected:
    // A trigger that presses the action at every second frame that its bindings are down, counting the frames in the number that the map keeps.
    class EveryOtherFrame final : public TriggerProvider {
      public:
        TriggerClient::Press press(const TriggerClient::Frame& frame) override {
            const double count = frame.bound ? frame.memory + 1.0 : 0.0;
            return {.down = frame.bound && static_cast<int>(count) % 2 == 0, .memory = count};
        }
    };

    // A pedal of a plugin, which reads the value that the test gives it.
    class Pedal final : public ActionSourceProvider {
      public:
        ActionSourceClient::Reading read() override {
            return {.value = value};
        }

        float value = 0.0F;
    };

    void SetUp() override {
        engine = &fixture.engine();
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    // The default map reads one action of the test.
    void define(const char* action) {
        engine->getService<ActionMaps>().getDefault()->load(core::Json{{"actions", core::Json::array({core::Json::parse(action)})}});
    }

    [[nodiscard]] const ActionMap& getActions() const {
        return *engine->getService<ActionMaps>().getDefault();
    }

    EveryOtherFrame trigger;
    Pedal pedal;
    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    core::LifetimesClient lifetimes;
    HaylenOwner owner{};
};

// The default map asks the trigger of a plugin in each frame, and a name without the id of a plugin or a name that another plugin takes is refused.
TEST_F(ContractActionsTest, ATriggerOfAPluginPressesTheActionsThatNameIt) {
    const TriggersClient triggers(engine->findObject(core::Names::intern(TriggersClient::kName)));
    const HaylenHandle handle = triggers.add("test.everyOtherFrame", trigger.getClient(), owner);
    define(R"({"name": "flicker", "type": "button", "bindings": ["key:a"], "trigger": {"type": "test.everyOtherFrame"}})");
    engine->postInput({.type = platform::Event::Type::KeyDown, .key = Key::A});
    fixture.frames(1);
    EXPECT_FALSE(getActions().isDown("flicker"));
    fixture.frames(1);
    EXPECT_TRUE(getActions().isDown("flicker"));
    fixture.frames(1);
    EXPECT_FALSE(getActions().isDown("flicker"));

    try {
        static_cast<void>(triggers.add("everyOtherFrame", trigger.getClient(), owner));
        ADD_FAILURE() << "A trigger without the id of its plugin was added.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }

    try {
        static_cast<void>(triggers.add("test.everyOtherFrame", trigger.getClient(), owner));
        ADD_FAILURE() << "A name that another trigger takes was added.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }

    triggers.remove(handle);
    define(R"({"name": "flicker", "type": "button", "bindings": ["key:a"]})");
    try {
        triggers.remove(handle);
        ADD_FAILURE() << "A trigger that left was removed again.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }
}

// The source of a plugin is read before the action map in each frame, until its owner ends.
TEST_F(ContractActionsTest, ASourceOfAPluginDrivesItsActionUntilItsOwnerEnds) {
    const ActionSourcesClient sources(engine->findObject(core::Names::intern(ActionSourcesClient::kName)));
    const HaylenString pedals{.data = "pedals", .size = 6};
    static_cast<void>(sources.add({.action = "brake", .layouts = {&pedals, 1}}, pedal.getClient(), owner));
    define(R"({"name": "brake", "type": "axis", "positive": ["<pedals>/brake"]})");
    pedal.value = 0.75F;
    fixture.frames(1);
    EXPECT_FLOAT_EQ(getActions().getValue("brake"), 0.75F);

    lifetimes.end(owner);
    owner = lifetimes.create({.parent = 0, .next = nullptr});
    fixture.frames(1);
    EXPECT_FLOAT_EQ(getActions().getValue("brake"), 0.0F);

    try {
        static_cast<void>(sources.add({.action = "", .layouts = {&pedals, 1}}, pedal.getClient(), owner));
        ADD_FAILURE() << "A source without an action was added.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::input
