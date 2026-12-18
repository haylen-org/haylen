#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/plugins/StoragePlugin.hpp"
#include "haylen/storage/Preferences.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLog.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// The engine publishes every fact as a registered event type, which C++ hears by its type without converting anything.
class EngineEventsTest : public ::testing::Test {
  protected:
    // Writes the type of every platform event that its hook hears.
    class Recorder final : public Plugin {
      public:
        explicit Recorder(std::vector<std::string>& entries) : log(entries) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.recorder");
            definition.setName("Recorder");
        }
        void start(Engine& engine) override {
            // clang-format off
            engine.getService<input::Input>().listen([this](const platform::Event& event) {
                ++events;
                log.emplace_back(std::ranges::find(platform::Event::kTypeNames, event.type, &std::pair<std::string_view, platform::Event::Type>::second)->first);
            }, getLifetime());
            // clang-format on
        }

        int events = 0;

      private:
        std::vector<std::string>& log;
    };

    void sendKeyboard(const math::Rect& frame) {
        fixture.engine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = frame});
    }

    std::vector<std::string> heard;
    Recorder* recorder = nullptr;
    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Events", "identifier": "com.haylen.app.events", "design": {"width": 960, "height": 540, "scaling": "fit"}})"}}, std::make_unique<test::TestApplication>(nullptr, [this](PluginSet& set) {
        auto made = std::make_unique<Recorder>(heard);
        recorder = made.get();
        set.add(std::move(made));
    })};
    // clang-format on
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

// The storage saves when the app goes to the background after the listeners of the app ran, so what they changed is saved with the rest, even when one of them failed.
TEST_F(EngineEventsTest, StorageSavesAfterTheListenersOfTheApp) {
    storage::Preferences& preferences = fixture.engine().getService<plugins::StoragePlugin>().getPreferences();
    // clang-format off
    const ScopedConnection saving(fixture.engine().getEvents().on<Engine::AppBackground>([&preferences](const Engine::AppBackground&, EventBus::Event&) {
        preferences.set("lastScreen", "shop");
        throw std::runtime_error("The listener of the app failed.");
    }));
    // clang-format on

    fixture.frames(1);
    fixture.engine().handleEvent({.type = platform::Event::Type::Suspended});
    EXPECT_FALSE(preferences.isDirty());
    EXPECT_EQ(preferences.get("lastScreen"), "shop");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The listener of the app failed.");
}

// The plugins and the scenes hear the input of the player through the input listeners in the input stage of the next frame, and every other fact through the bus as it happens.
TEST_F(EngineEventsTest, PluginsHearOnlyTheInputOfThePlayer) {
    const ScopedConnection hidden(fixture.engine().getEvents().on<Engine::WindowFocusLost>([this](const Engine::WindowFocusLost&, EventBus::Event&) { heard.emplace_back("windowFocusLost"); }));
    fixture.frames(1);
    heard.clear();
    ASSERT_NE(recorder, nullptr);
    recorder->events = 0;

    fixture.engine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A});
    fixture.engine().handleEvent({.type = platform::Event::Type::FocusLost});
    fixture.engine().handleEvent({.type = platform::Event::Type::LowMemory});
    fixture.engine().handleEvent({.type = platform::Event::Type::MouseEnter});
    EXPECT_EQ(heard, (std::vector<std::string>{"windowFocusLost"}));

    fixture.frames(1);
    EXPECT_EQ(heard, (std::vector<std::string>{"windowFocusLost", "keyDown", "mouseEnter"}));
    EXPECT_EQ(recorder->events, 2);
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
