#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Event.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLog.hpp"

namespace haylen::core {

// The engine publishes every fact as a registered event type, which C++ hears by its type without converting anything.
class EngineEventsTest : public ::testing::Test {
  protected:
    void sendKeyboard(const math::Rect& frame) {
        fixture.engine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = frame});
    }

    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Events", "identifier": "com.haylen.events", "design": {"width": 960, "height": 540, "scaling": "fit"}})"}}};
};

TEST_F(EngineEventsTest, RegistersTheEventsItPublishes) {
    const TypeRegistry& types = fixture.engine().getTypes();
    for (const std::string_view name : {"appBackground", "windowResized", "sceneLoaded", "displayConnected", "outputShown", "batteryChanged", "accessibilitySettingsChanged", "assetLoaded", "contentUpdateReady", "guiMounted", "languageChanged", "webSocketConnected", "audioInterrupted", "breadcrumbAdded"}) {
        const TypeDescriptor* type = types.findEvent(name);
        ASSERT_NE(type, nullptr) << name;
        EXPECT_EQ(type->getCategory(), TypeDescriptor::Category::Event);
    }

    const TypeDescriptor& resized = types.get<Engine::WindowResized>();
    EXPECT_EQ(resized.getName(), "WindowResized");
    EXPECT_EQ(resized.getEventName(), "windowResized");
    EXPECT_NE(resized.findProperty("width"), nullptr);
}

TEST_F(EngineEventsTest, ListenersReadTheValuesOfTheEvent) {
    std::vector<std::string> log;
    const test::EventLog events(fixture.engine(), log, {"keyboardShown", "keyboardHidden"});
    fixture.frames(1);

    // The keyboard frame reaches the app in design units, and only changes are published.
    sendKeyboard({0.0F, 600.0F, 1920.0F, 480.0F});
    sendKeyboard({0.0F, 600.0F, 1920.0F, 480.0F});
    sendKeyboard({});
    EXPECT_EQ(log, (std::vector<std::string>{R"(keyboardShown {"height":240.0,"width":960.0,"x":0.0,"y":300.0})", "keyboardHidden"}));
}

// A frame that publishes events to the listeners of the engine and the app in C++ allocates nothing, once the frames before it settled.
TEST_F(EngineEventsTest, FramesThatPublishEventsAllocateNothing) {
    EventBus& bus = fixture.engine().getEvents();
    float covered = 0.0F;
    int hidden = 0;
    const ScopedConnection shown(bus.on<Engine::KeyboardShown>([&covered](const Engine::KeyboardShown& keyboard, EventBus::Event&) { covered += keyboard.height; }));
    const ScopedConnection gone(bus.on<Engine::KeyboardHidden>([&hidden](const Engine::KeyboardHidden&, EventBus::Event&) { ++hidden; }));

    for (int frame = 0; frame < 10; ++frame) {
        sendKeyboard({0.0F, 600.0F, 1920.0F, 480.0F});
        fixture.frames(1);
        sendKeyboard({});
        fixture.frames(1);
    }

    covered = 0.0F;
    hidden = 0;
    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 30; ++frame) {
        sendKeyboard({0.0F, 600.0F, 1920.0F, 480.0F});
        fixture.frames(1);
        sendKeyboard({});
        fixture.frames(1);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(covered, 30.0F * 240.0F);
    EXPECT_EQ(hidden, 30);
}

} // namespace haylen::core
