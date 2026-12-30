#include <gtest/gtest.h>

#include <string>

#include "SketchPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/SettingsClient.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::input {

// The settings of the input that plugins of any language change for a while through `haylen.input.Settings`, and the gestures that they hear through `haylen.input.Recognizers`.
class SettingsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        engine = &fixture.engine();
        settings = SettingsClient(engine->findObject(core::Names::intern(SettingsClient::kName)));
        sketch = engine->findObject(core::Names::intern(TEST_SKETCH_SERVICE));
        ASSERT_NE(sketch.table, nullptr);
    }

    [[nodiscard]] const TestSketchTable& getSketch() const {
        return *static_cast<const TestSketchTable*>(sketch.table);
    }

    [[nodiscard]] TestSketchReading read() const {
        TestSketchReading reading{};
        getSketch().read(sketch.self, &reading);
        return reading;
    }

    // Holds a finger down for a fifth of a second, which only the sketch takes for a long press.
    void press() {
        platform::Event event{.type = platform::Event::Type::TouchBegan};
        event.touches[0] = {.id = 1, .position = {300.0F, 200.0F}, .changed = true};
        event.touchCount = 1;
        engine->handleEvent(event);
        fixture.frames(12);
        event.type = platform::Event::Type::TouchEnded;
        engine->handleEvent(event);
        fixture.frames(1);
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-sketch", .entry = &haylen_plugin_c_sketch}}}};
    core::Engine* engine = nullptr;
    SettingsClient settings;
    HaylenObject sketch{};
};

// A press of a fifth of a second is a tap of the app and a long press while the sketch is open, which stops hearing and gives the setting back as it closes.
TEST_F(SettingsServiceTest, APluginOfCHearsTheGesturesUnderItsOwnSettings) {
    ASSERT_EQ(getSketch().open(sketch.self, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FALSE(read().touched);
    press();
    TestSketchReading reading = read();
    EXPECT_EQ(reading.gestures, 1U);
    EXPECT_EQ(std::string(reading.type), "longPress");
    EXPECT_FLOAT_EQ(reading.position.x, 300.0F);
    EXPECT_FLOAT_EQ(reading.position.y, 200.0F);
    EXPECT_FLOAT_EQ(reading.longPressDuration, 0.1F);
    EXPECT_TRUE(reading.touched);

    getSketch().close(sketch.self);
    press();
    reading = read();
    EXPECT_EQ(reading.gestures, 1U);
    EXPECT_FLOAT_EQ(reading.longPressDuration, 0.5F);
}

// Two owners that set one setting hear the one added last, and what the app sets meanwhile answers once both ended.
TEST_F(SettingsServiceTest, TheSettingsAddedLastAnswerUntilTheirOwnerEnds) {
    Input& input = engine->getService<Input>();
    const auto lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    core::LifetimeSource scene;
    input.addSettings({.gamepadDeadZone = 0.3F, .scrollSpeed = 2.0F}, scene.getLifetime());
    const HaylenHandle added = settings.add({.hasGamepadDeadZone = true, .gamepadDeadZone = 0.5F, .hasTouchAsMouse = true, .touchAsMouse = true, .hasTouchResampling = true}, owner);
    EXPECT_FALSE(input.isTouchResampling());
    EXPECT_EQ(input.getGamepadDeadZone(), 0.5F);
    EXPECT_EQ(settings.getValues().scrollSpeed, 2.0F);
    EXPECT_TRUE(engine->getService<PointerEmulation>().isTouchAsMouse());

    input.setGamepadDeadZone(0.1F);
    EXPECT_EQ(settings.getValues().gamepadDeadZone, 0.5F);
    lifetimes.end(owner);
    EXPECT_EQ(input.getGamepadDeadZone(), 0.3F);
    EXPECT_FALSE(engine->getService<PointerEmulation>().isTouchAsMouse());
    EXPECT_TRUE(settings.getValues().touchResampling);
    scene.end();
    EXPECT_EQ(input.getGamepadDeadZone(), 0.1F);
    EXPECT_EQ(input.getScrollSpeed(), 1.0F);

    try {
        settings.remove(added);
        ADD_FAILURE() << "The settings of an owner that ended were removed.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }
}

// A number that a setter of the app refuses is refused here too, with the same sentence, and nothing of the call stays.
TEST_F(SettingsServiceTest, RefusesANumberOutsideTheRangeOfItsSetting) {
    try {
        settings.add({.hasScrollSpeed = true, .scrollSpeed = 3.0F, .gestures = {.hasTapMaxMovement = true, .tapMaxMovement = -1.0F}}, test::Owners::make(*engine));
        ADD_FAILURE() << "A tap took a negative movement.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string(error.what()).find("The gesture setting \"tapMaxMovement\" must be a finite number from 0."), std::string::npos);
    }

    EXPECT_EQ(settings.getValues().scrollSpeed, 1.0F);
}

} // namespace haylen::input
