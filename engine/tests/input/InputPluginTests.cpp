#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The built-in plugin `haylen.input`, which owns the input of the player of an engine.
class InputPluginTest : public ::testing::Test {
  protected:
    static void press(core::Engine& engine, platform::Event::Type type) {
        engine.handleEvent({.type = type, .key = Key::A});
    }
};

// The app that hears that its window lost the focus or that it left the foreground finds nothing held anymore.
TEST_F(InputPluginTest, ReleasesWhatIsHeldBeforeTheAppHearsThatItLeftTheForeground) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    core::EventBus& events = engine.getEvents();
    std::vector<bool> held;
    const core::ScopedConnection focus(events.on<core::Engine::WindowFocusLost>([&engine, &held](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { held.push_back(engine.getService<input::Input>().isKeyDown(Key::A)); }));
    const core::ScopedConnection background(events.on<core::Engine::AppBackground>([&engine, &held](const core::Engine::AppBackground&, core::EventBus::Event&) { held.push_back(engine.getService<input::Input>().isKeyDown(Key::A)); }));

    press(engine, platform::Event::Type::KeyDown);
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    press(engine, platform::Event::Type::KeyDown);
    engine.handleEvent({.type = platform::Event::Type::Suspended});

    EXPECT_EQ(held, (std::vector<bool>{false, false}));
}

// An app that redraws on change draws every frame while a key is held, so what the key moves keeps moving, and settles once it is released.
TEST_F(InputPluginTest, AsksAnAppThatRedrawsOnChangeForTheFramesWhileSomethingIsHeld) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Input", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}});
    core::Engine& engine = fixture.engine();
    fixture.frames(core::Engine::kSettleFrames + 2);
    ASSERT_FALSE(engine.isDrawing());

    press(engine, platform::Event::Type::KeyDown);
    fixture.frames(core::Engine::kSettleFrames + 2);
    EXPECT_TRUE(engine.isDrawing());

    press(engine, platform::Event::Type::KeyUp);
    fixture.frames(core::Engine::kSettleFrames + 2);
    EXPECT_FALSE(engine.isDrawing());
}

// The input that the app posts reaches the state and the listeners at the start of the next frame, marked as posted, as the input of the platform does, and an event that is no input of the player is refused.
TEST_F(InputPluginTest, HandsTheInputThatTheAppPostsAtTheStartOfTheNextFrame) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const input::Input& input = engine.getService<input::Input>();
    core::LifetimeSource owner;
    std::vector<bool> heard;
    const core::ScopedConnection listener(engine.getService<input::Input>().listen([&heard](const platform::Event& event) { heard.push_back(event.posted); }, owner.getLifetime()));

    engine.postInput({.type = platform::Event::Type::KeyDown, .key = Key::A});
    EXPECT_FALSE(input.isKeyDown(Key::A));
    fixture.frames(1);
    EXPECT_TRUE(input.isKeyDown(Key::A));
    EXPECT_EQ(heard, (std::vector<bool>{true}));

    engine.postInput({.type = platform::Event::Type::KeyUp, .key = Key::A});
    fixture.frames(1);
    EXPECT_FALSE(input.isKeyDown(Key::A));
    EXPECT_THROW(engine.postInput({.type = platform::Event::Type::Resized}), std::invalid_argument);
}

} // namespace haylen::input
