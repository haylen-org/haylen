#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Ui.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Process.hpp"
#include "runtime/ServiceWindow.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EventLog.hpp"
#include "support/LuaFixture.hpp"
#include "support/RecordingScene.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::core {

class EngineTest : public ::testing::Test {
  protected:
    // Fails in one hook of every frame, like a plugin with a bug in its bookkeeping.
    class FailingFramePlugin final : public haylen::core::Plugin {
      public:
        enum class Hook {
            Input,
            Overlay,
            EndFrame,
        };

        explicit FailingFramePlugin(Hook value) : failing(value) {}

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("test.failing");
            definition.setName("Failing");
            definition.hook<&FailingFramePlugin::overlay>(haylen::core::Stages::kOverlay);
            definition.hook<&FailingFramePlugin::endFrame>(haylen::core::Stages::kEndFrame);
        }
        void start(haylen::core::Engine& engine) override {
            engine.getService<haylen::input::Input>().listen([this](const haylen::platform::Event&) { fail(Hook::Input, "input failed"); }, getLifetime());
        }
        void overlay(haylen::core::Engine&, const StageContext&) {
            fail(Hook::Overlay, "overlay failed");
        }
        void endFrame(haylen::core::Engine&, const StageContext&) {
            fail(Hook::EndFrame, "end of frame failed");
        }

      private:
        void fail(Hook hook, const char* message) const {
            if (hook == failing) {
                throw std::runtime_error(message);
            }
        }

        Hook failing;
    };

    // Fails to start, and counts the stops it receives, which a plugin that never started must not get.
    class FailingStartPlugin final : public haylen::core::Plugin {
      public:
        explicit FailingStartPlugin(int& stopCount) : stops(stopCount) {}

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("test.failing-start");
            definition.setName("Failing start");
        }
        void start(haylen::core::Engine&) override {
            throw std::runtime_error("start failed");
        }
        void stop(haylen::core::Engine&) override {
            ++stops;
        }

      private:
        int& stops;
    };

    class CountingPlugin final : public haylen::core::Plugin {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            using Stages = haylen::core::Stages;
            definition.setId("test.counting");
            definition.setName("Counting");
            definition.hook<&CountingPlugin::preUpdate>(Stages::kPreUpdate);
            definition.hook<&CountingPlugin::fixedUpdate>(Stages::kFixedUpdate);
            definition.hook<&CountingPlugin::update>(Stages::kUpdate);
            definition.hook<&CountingPlugin::render>(Stages::kRender);
            definition.hook<&CountingPlugin::ui>(Stages::kUi);
            definition.hook<&CountingPlugin::endFrame>(Stages::kEndFrame);
        }
        void start(haylen::core::Engine& engine) override {
            ++started;
            startedIn = engine.getPhase();
            engine.getService<haylen::input::Input>().listen([this](const haylen::platform::Event&) { ++events; }, getLifetime());
        }
        void stop(haylen::core::Engine&) override {
            ++stopped;
        }
        void preUpdate(haylen::core::Engine&, const StageContext&) {
            ++frames;
        }
        void fixedUpdate(haylen::core::Engine&, const StageContext&) {
            ++fixedSteps;
        }
        void update(haylen::core::Engine&, const StageContext&) {
            ++updates;
        }
        void render(haylen::core::Engine&, const StageContext&) {
            ++renders;
        }
        void ui(haylen::core::Engine&, const StageContext& context) {
            uiRenders += context.view->current ? 1 : 0;
        }
        void endFrame(haylen::core::Engine&, const StageContext&) {
            ++endedFrames;
        }

        int started = 0;
        std::optional<haylen::core::Engine::Phase> startedIn;
        int stopped = 0;
        int events = 0;
        int frames = 0;
        int fixedSteps = 0;
        int updates = 0;
        int renders = 0;
        int uiRenders = 0;
        int endedFrames = 0;
    };
};

TEST_F(EngineTest, DrivesPluginsScenesAndTimers) {
    std::vector<std::string> log;
    auto scene = std::make_shared<test::RecordingScene>("main", log);
    CountingPlugin* plugin = nullptr;

    // clang-format off
    test::LuaFixture fixture({}, std::make_unique<test::TestApplication>([&scene](haylen::core::Engine& engine) {
        engine.getService<haylen::core::SceneManager>().push(scene);
    }, [&plugin](haylen::core::PluginSet& set) {
        auto made = std::make_unique<CountingPlugin>();
        plugin = made.get();
        set.add(std::move(made));
    }));
    // clang-format on

    int timerCalls = 0;
    fixture.engine().getService<haylen::core::TimerScheduler>().after(0.05F, [&] { ++timerCalls; });
    fixture.frames(6, 1.0 / 60.0);

    EXPECT_EQ(log, (std::vector<std::string>{"main:load", "main:enter", "main:enterTransitionFinished"}));
    EXPECT_EQ(scene->updates, 6);
    EXPECT_EQ(scene->renders, 6);
    EXPECT_EQ(scene->uiRenders, 6);
    EXPECT_GE(scene->fixedSteps, 5);
    EXPECT_EQ(timerCalls, 1);
    ASSERT_NE(plugin, nullptr);
    EXPECT_EQ(plugin->started, 1);
    EXPECT_EQ(plugin->frames, 6);
    EXPECT_EQ(plugin->updates, 6);
    EXPECT_EQ(plugin->renders, 6);
    EXPECT_EQ(plugin->uiRenders, 6);
    EXPECT_EQ(plugin->endedFrames, 6);
    EXPECT_GE(plugin->fixedSteps, 5);
    EXPECT_EQ(fixture.engine().getClock().getFrameIndex(), 6U);
    EXPECT_GT(fixture.engine().getFrameComposer().getStats().passes, 0U);

    haylen::platform::Event event;
    event.type = haylen::platform::Event::Type::KeyDown;
    event.key = haylen::input::Key::A;
    fixture.engine().handleEvent(event);
    EXPECT_TRUE(fixture.engine().getService<haylen::input::Input>().isKeyDown(haylen::input::Key::A));
    EXPECT_EQ(plugin->events, 0);

    // The listeners of the input and the top scene hear it in the input stage of the next frame.
    fixture.frames(1);
    EXPECT_EQ(plugin->events, 1);
    EXPECT_EQ(log.back(), "main:event");
}

// The frame loop reuses its storage, so only the scripts allocate, through the allocator of Lua.
TEST_F(EngineTest, SteadyFramesAllocateNothing) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        box = {x = 0}
        require('haylen.scene').push({update = function(self, dt) box.x = box.x + dt end, render = function() end})
        require('haylen.timer').every(0.01, function() end)
        require('haylen.tween').to(box, 100, {x = 5})
    )");
    // clang-format on

    fixture.frames(10);
    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A plugin that fails to start leaves the plugins after it unstarted, and the frames that show the error screen never reach them.
TEST_F(EngineTest, KeepsShowingTheErrorOfAPluginThatFailedToStart) {
    test::LuaFixture fixture({{"haylen.json", R"({"localization": {"folder": "locale", "fallback": "de"}})"}, {"content/locale/en.json", "{}"}});
    ASSERT_NE(fixture.engine().getError(), nullptr);
    fixture.frames(3);
    EXPECT_TRUE(fixture.engine().isRunning());
    EXPECT_NE(fixture.engine().getError()->getMessage().find("localization.fallback"), std::string::npos);
}

TEST_F(EngineTest, TracksAppStatesFromPlatformEvents) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"appActive", "appInactive", "appBackground", "windowResized", "windowFocusLost", "windowFocusGained", "appQuitRequested"});

    engine.getService<haylen::input::Input>().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::A}, engine.getService<haylen::graphics::Viewport>());
    engine.getService<haylen::input::VirtualInput>().setButton("jump", true);
    const int persisted = fixture.device().getPersistCount();

    for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::FocusLost, haylen::platform::Event::Type::FocusGained, haylen::platform::Event::Type::Suspended, haylen::platform::Event::Type::FocusGained, haylen::platform::Event::Type::Resumed, haylen::platform::Event::Type::Resized, haylen::platform::Event::Type::QuitRequested}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(log, (std::vector<std::string>{"windowFocusLost", "appInactive", "windowFocusGained", "appActive", "appBackground", "windowFocusGained", "appActive", R"(windowResized {"height":1080.0,"width":1920.0})", "appQuitRequested"}));
    EXPECT_FALSE(engine.getService<haylen::input::Input>().isKeyDown(haylen::input::Key::A));
    EXPECT_FALSE(engine.getService<haylen::input::VirtualInput>().isButtonDown("jump"));
    ASSERT_EQ(engine.getStorage().drain(), nullptr);
    EXPECT_EQ(fixture.device().getPersistCount(), persisted + 1) << "Going to the background makes the files of the app durable.";
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Active);
}

TEST_F(EngineTest, TreatsInterruptionsAsInactiveTime) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    std::vector<std::string> states;
    const test::EventLog events(engine, states, {"appActive", "appInactive", "appBackground", "interruptionBegan", "interruptionEnded"});

    // A phone call keeps the app inactive even when its window gets the focus back, and going away and back keeps the interruption until it ends.
    for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::InterruptionBegan, haylen::platform::Event::Type::FocusLost, haylen::platform::Event::Type::FocusGained, haylen::platform::Event::Type::Suspended, haylen::platform::Event::Type::Resumed}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Inactive);
    engine.handleEvent({.type = haylen::platform::Event::Type::InterruptionEnded});
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Active);
    EXPECT_EQ(states, (std::vector<std::string>{"appInactive", "interruptionBegan", "appBackground", "appInactive", "appActive", "interruptionEnded"}));

    // An interruption that ends while the window has no focus leaves the app inactive until the focus returns.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    engine.handleEvent({.type = haylen::platform::Event::Type::InterruptionBegan});
    engine.handleEvent({.type = haylen::platform::Event::Type::InterruptionEnded});
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Inactive);
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Active);
}

TEST_F(EngineTest, ComesBackInactiveWhileTheWindowLacksTheFocus) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();

    // A dialog took the focus of the window before the app went to the background and still has it when the app comes back.
    for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::FocusLost, haylen::platform::Event::Type::Suspended, haylen::platform::Event::Type::Resumed}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Inactive);
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Active);
}

TEST_F(EngineTest, PublishesTheNetwork) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"networkOnline", "networkOffline"});

    fixture.frames(1);

    // The network is unknown until the platform reports it, and the first report publishes the state the app starts in.
    EXPECT_EQ(engine.getNetworkState(), haylen::core::Engine::NetworkState::Unknown);

    for (const bool online : {true, true, false, false, true}) {
        engine.handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = online});
    }

    EXPECT_EQ(engine.getNetworkState(), haylen::core::Engine::NetworkState::Online);
    EXPECT_EQ(log, (std::vector<std::string>{"networkOnline", "networkOffline", "networkOnline"}));
}

TEST_F(EngineTest, PublishesWindowAndGamepadChanges) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"windowFullscreenChanged", "windowOrientationChanged", "windowSafeAreaChanged", "gamepadConnected", "gamepadDisconnected"});

    fixture.device().setGamepad(1, {.connected = true, .name = "Pad"});
    fixture.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{R"(gamepadConnected {"gamepad":2,"name":"Pad"})"}));

    log.clear();
    fixture.engine().getWindow().setFullscreen(true, [](const haylen::platform::SystemAnswer&) {});
    fixture.device().setSafeAreaInsets({.top = 108.0F});
    fixture.device().setGamepad(1, {});
    fixture.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{R"(windowFullscreenChanged {"fullscreen":true})", R"(windowSafeAreaChanged {"height":972.0,"width":1920.0,"x":0.0,"y":108.0})", R"(gamepadDisconnected {"gamepad":2,"name":"Pad"})"}));

    log.clear();
    fixture.device().setSafeAreaInsets({});
    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    ASSERT_EQ(log.size(), 2U);
    EXPECT_EQ(log[0], R"(windowOrientationChanged {"orientation":"portrait"})");
    EXPECT_EQ(log[1].rfind("windowSafeAreaChanged", 0), 0U);
}

// A window without area, such as a canvas that its page hides, draws nothing, lays nothing out and hands no size to the GPU device or to the UI, while the app runs on, and draws at the right size once it has an area again.
TEST_F(EngineTest, DrawsNothingWhileTheWindowHasNoArea) {
    test::LuaFixture fixture({{"source/main.lua", "count = 0 sizes = {} require('haylen.events').on('windowResized', function(event) sizes[#sizes + 1] = string.format('%dx%d', event.width, event.height) end) require('haylen.ui').mount(require('haylen.ui').column{require('haylen.ui').button{text = 'Play'}}) require('haylen.scene').push({update = function() count = count + 1 end})"}});
    haylen::core::Engine& engine = fixture.engine();
    const haylen::ui::Backend& ui = engine.getService<haylen::ui::Ui>().getBackend();
    fixture.frames(2);
    const std::uint64_t drawnFrames = ui.getFrame();
    const haylen::math::Rect2D mapped = engine.getService<haylen::graphics::Viewport>().getPixelRect();
    const std::string before = fixture.lua("return count");

    fixture.device().resize({0.0F, 0.0F});
    fixture.frames(3);
    EXPECT_FALSE(engine.isDrawing());
    EXPECT_EQ(ui.getFrame(), drawnFrames);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelRect(), mapped);
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize().width, 1920);
    EXPECT_EQ(fixture.lua("return #sizes"), "0");
    EXPECT_EQ(fixture.lua("return count - " + before), "3");

    fixture.device().resize({1280.0F, 720.0F});
    fixture.frames(1);
    EXPECT_TRUE(engine.isDrawing());
    EXPECT_EQ(ui.getFrame(), drawnFrames + 1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelRect().getSize(), (haylen::math::Vec2{1280.0F, 720.0F}));
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize().width, 1280);
    EXPECT_EQ(fixture.lua("return table.concat(sizes, ',')"), "1280x720");
}

TEST_F(EngineTest, KeepsHeldTouchesOnTheirScreenPointAcrossAResize) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Event began;
    began.type = haylen::platform::Event::Type::TouchBegan;
    began.touchCount = 1;
    began.touches[0] = {.id = 1, .position = {400.0F, 300.0F}, .changed = true};
    engine.handleEvent(began);
    fixture.frames(1);

    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    const haylen::math::Vec2 expected = engine.getService<haylen::graphics::Viewport>().toDesign({400.0F, 300.0F});
    ASSERT_EQ(engine.getService<haylen::input::Input>().getTouches().size(), 1U);
    EXPECT_NEAR(engine.getService<haylen::input::Input>().getTouches()[0].position.x, expected.x, 1e-3F);
    EXPECT_NEAR(engine.getService<haylen::input::Input>().getTouches()[0].position.y, expected.y, 1e-3F);
}

// An app of any orientation turns its design with the screen, so a phone turned on its side keeps the size of the design units and lays out wide.
TEST_F(EngineTest, TurnsTheDesignOfAnAppOfAnyOrientationWithTheScreen) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "orientation": "any", "design": {"width": 440, "height": 956, "scaling": "expand"}})"}});
    haylen::core::Engine& engine = fixture.engine();
    fixture.device().resize({1320.0F, 2868.0F});
    fixture.frames(1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getDesignSize(), haylen::math::Vec2(440.0F, 956.0F));
    const haylen::math::Vec2 portrait = engine.getService<haylen::graphics::Viewport>().getPixelsPerUnit();

    fixture.device().resize({2868.0F, 1320.0F});
    fixture.frames(1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getDesignSize(), haylen::math::Vec2(956.0F, 440.0F));
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelsPerUnit(), portrait);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getVisibleRect(), haylen::math::Rect2D(0.0F, 0.0F, 956.0F, 440.0F));
    EXPECT_EQ(fixture.lua("local width, height = require('haylen.viewport').designSize() return width .. ' ' .. height"), "956.0 440.0");
}

TEST_F(EngineTest, KeepsTheDesignOfAnAppOfOneOrientation) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "orientation": "landscape", "design": {"width": 1920, "height": 1080}})"}});
    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics::Viewport>().getDesignSize(), haylen::math::Vec2(1920.0F, 1080.0F));
}

TEST_F(EngineTest, HaltsUpdatesByTheLifecycleOptions) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lifecycle": {"halt": "inactive", "muteOnFocusLoss": true}})"}});
    haylen::core::Engine& engine = fixture.engine();
    EXPECT_EQ(engine.getLifecycle().halt, haylen::core::AppConfig::Lifecycle::Halt::Inactive);
    int ticks = 0;
    engine.getService<haylen::core::TimerScheduler>().every(0.05F, [&] { ++ticks; });

    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    EXPECT_TRUE(engine.isHalted());
    EXPECT_TRUE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    EXPECT_FALSE(engine.getService<haylen::audio::Audio>().getMixer().isBusMuted(haylen::audio::Mixer::kMaster)) << "What the app saves of its mute stays its own choice.";
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.audio').outputMuted()) .. ' ' .. tostring(require('haylen.audio').busMuted('master'))"), "true false");
    fixture.frames(5);
    EXPECT_EQ(ticks, 0);

    // Coming back does not jump the clock by the time the app was away.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    EXPECT_FALSE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    fixture.frames(1, 10.0);
    EXPECT_EQ(ticks, 0);
    fixture.frames(1, 0.06);
    EXPECT_EQ(ticks, 1);

    engine.handleEvent({.type = haylen::platform::Event::Type::Suspended});
    EXPECT_TRUE(engine.isHalted());
    const std::uint64_t passes = engine.getService<haylen::graphics2d::Renderer2D>().getStats().passes;
    fixture.frames(3);
    EXPECT_EQ(engine.getService<haylen::graphics2d::Renderer2D>().getStats().passes, passes);
    engine.setLifecycle({.halt = haylen::core::AppConfig::Lifecycle::Halt::Never});
    EXPECT_FALSE(engine.isHalted());
    fixture.frames(1, 0.06);
    fixture.frames(1, 0.06);
    EXPECT_EQ(ticks, 2);
    engine.handleEvent({.type = haylen::platform::Event::Type::Resumed});
    EXPECT_FALSE(engine.isHalted());
}

// The storage and the preferences become durable for an app that the platform may end in the background, also when a listener of the event failed. The preferences commit once the I/O pool reached their write, and the storage commits on the I/O pool after every write queued before it.
TEST_F(EngineTest, MakesSavedDataDurableInTheBackgroundEvenWhenAListenerFails) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.events').on('appBackground', function() require('haylen.preferences').set('progress', 3) error('the save broke') end)");
    const int persisted = fixture.device().getPersistCount();
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_EQ(fixture.device().getPersistCount(), persisted + 2);
    EXPECT_NE(fixture.engine().getStorage().readText("preferences.json").find("\"progress\": 3"), std::string::npos);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("the save broke"), std::string_view::npos);
}

TEST_F(EngineTest, PausesTheGame) {
    std::vector<std::string> log;
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    engine.getEvents().on<haylen::core::Engine::Paused>([&](const haylen::core::Engine::Paused&, haylen::core::EventBus::Event&) { log.emplace_back("event paused"); });
    engine.getEvents().on<haylen::core::Engine::Unpaused>([&](const haylen::core::Engine::Unpaused&, haylen::core::EventBus::Event&) { log.emplace_back("event unpaused"); });
    auto game = std::make_shared<test::RecordingScene>("game", log);
    engine.getService<haylen::core::SceneManager>().push(game);
    fixture.frames(1);

    engine.setPaused(true);
    engine.setPaused(true);
    EXPECT_TRUE(engine.isPaused());
    const int fixedBefore = game->fixedSteps;
    fixture.frames(3);
    EXPECT_EQ(game->updates, 1);
    EXPECT_EQ(game->fixedSteps, fixedBefore);
    EXPECT_EQ(game->renders, 4);

    engine.setPaused(false);
    fixture.frames(1);
    EXPECT_EQ(game->updates, 2);
    EXPECT_EQ(log, (std::vector<std::string>{"game:load", "game:enter", "game:enterTransitionFinished", "game:paused", "event paused", "game:unpaused", "event unpaused"}));
}

TEST_F(EngineTest, ReportsLowMemoryToTheApp) {
    test::LuaFixture fixture({{"content/kept.json", "{}"}, {"content/dropped.json", "[]"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const auto kept = assets.load<std::shared_ptr<const haylen::core::Json>>("json", "kept.json");
    static_cast<void>(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "dropped.json"));
    EXPECT_EQ(assets.getCachedCount(), 1U);

    std::vector<haylen::platform::Event::MemoryLevel> warnings;
    const haylen::core::ScopedConnection lowMemory(fixture.engine().getEvents().on<haylen::core::Engine::AppLowMemory>([&](const haylen::core::Engine::AppLowMemory& memory, haylen::core::EventBus::Event&) { warnings.push_back(memory.level); }));
    // clang-format off
    fixture.runLua(R"(
        levels = {}
        require('haylen.events').on('appLowMemory', function(data) levels[#levels + 1] = 'app ' .. data.level end)
    )");
    // clang-format on

    fixture.frames(1);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory, .memoryLevel = haylen::platform::Event::MemoryLevel::Warning});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory, .memoryLevel = haylen::platform::Event::MemoryLevel::Critical});
    EXPECT_EQ(warnings, (std::vector<haylen::platform::Event::MemoryLevel>{haylen::platform::Event::MemoryLevel::Warning, haylen::platform::Event::MemoryLevel::Critical}));
    EXPECT_EQ(fixture.lua("return table.concat(levels, ', ')"), "app warning, app critical");
    EXPECT_EQ(assets.releaseUnused(), 0U) << "The warning already pruned the entries of released assets.";
}

TEST_F(EngineTest, PublishesTheLinksThatOpenTheApp) {
    // The link that launched the process waits until the main script of the app listens.
    test::LuaFixture fixture({{"source/main.lua", "links = {} require('haylen.events').on('linkOpened', function(link) links[#links + 1] = link.url end)"}}, nullptr, {.link = "island://open?map=harbor"});
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=peak");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(links, ', ')"), "island://open?map=harbor, island://open?map=cave, island://open?map=peak");
}

// A file of a type that the app declares arrives as its URL with the links, and the app hears its path apart from them.
TEST_F(EngineTest, PublishesTheFilesThatOpenTheAppApartFromTheLinks) {
    // clang-format off
    const std::string main = R"(
        opened = {}
        local events = require('haylen.events')
        events.on('fileOpened', function(file) opened[#opened + 1] = file.path .. ' ' .. file.name end)
        events.on('linkOpened', function(link) opened[#opened + 1] = link.url end))";
    // clang-format on
    test::LuaFixture fixture({{"source/main.lua", main}}, nullptr, {.link = "file:///levels/My%20Level.level"});
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(opened, ', ')"), "/levels/My Level.level My Level.level, island://open?map=cave");
}

// The files of one drop reach the app that plays together, with the point where they fell in design units, also an app that another app launched.
TEST_F(EngineTest, PublishesTheFilesDroppedOnTheWindowTogether) {
    const std::string main = "drops = {} require('haylen.events').on('filesDropped', function(drop) drops[#drops + 1] = drop end)";
    test::LuaFixture fixture({{"source/main.lua", main}});
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}, {"source/main.lua", main}});
    fixture.frames(1);

    const haylen::graphics::Viewport& viewport = fixture.engine().getService<haylen::graphics::Viewport>();
    haylen::platform::Process::getCurrent().getSystemState().reportFileDrop({.paths = {"/levels/My Level.level", "/levels/art"}, .position = viewport.toFramebuffer({40.0F, 30.0F})});
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isLaunched());
    EXPECT_EQ(fixture.lua("return #drops"), "1");
    EXPECT_EQ(fixture.lua("local files = drops[1].files return table.concat({#files, files[1].path, files[1].name, files[2].name}, ', ')"), "2, /levels/My Level.level, My Level.level, art");
    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f', drops[1].x, drops[1].y)"), "40 30");
}

// The schemes of the links belong to the app that the process installed, so a link ends a launched app and waits for the app that launched it.
TEST_F(EngineTest, EndsALaunchedAppForTheLinksOfTheAppThatLaunchedIt) {
    const std::string main = "links = {} require('haylen.events').on('linkOpened', function(event) links[#links + 1] = event.url end)";
    test::LuaFixture fixture({{"source/main.lua", main}});
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}, {"source/main.lua", main}});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #links"), "0");

    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isLaunched());
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #links") == "1"; }));
    EXPECT_EQ(fixture.lua("return links[1]"), "island://open?map=cave");
    EXPECT_TRUE(haylen::platform::Process::getCurrent().getSystemState().getLinks().take().empty());
}

// No frame is complete before the engine rendered one, so a splash screen never ends over a window that holds nothing yet.
TEST_F(EngineTest, CompletesNoFrameBeforeItRenderedOne) {
    test::LuaFixture fixture;
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
}

TEST_F(EngineTest, ReportsErrorsAndKeepsRendering) {
    std::vector<std::string> log;
    auto scene = std::make_shared<test::RecordingScene>("main", log);
    // clang-format off
    test::LuaFixture fixture({}, std::make_unique<test::TestApplication>([&](haylen::core::Engine& engine) {
        engine.getService<haylen::core::SceneManager>().push(scene);
    }));
    // clang-format on

    std::string reported;
    const haylen::core::ScopedConnection connection(fixture.engine().getEvents().on<haylen::core::Engine::AppErrorRaised>([&](const haylen::core::Engine::AppErrorRaised& raised, haylen::core::EventBus::Event&) { reported = raised.error.what(); }));
    fixture.frames(1);
    fixture.engine().reportError("first failure");
    fixture.engine().reportError("second failure");
    fixture.frames(3);

    EXPECT_EQ(reported, "first failure");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "first failure");
    EXPECT_EQ(scene->updates, 1);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 0U);
}

// A Lua file that does not compile stops the app with the code `syntax`, whether the engine loads it, a `require` of the app does or the app raises the message of that failure again.
TEST_F(EngineTest, NamesTheKindAndThePhaseOfErrors) {
    {
        test::LuaFixture fixture({{"source/main.lua", "local broken = "}});
        EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "startup");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("file"), "source/main.lua");
    }
    {
        test::LuaFixture fixture({{"source/main.lua", "require('haylen.scene').push({update = function() require('broken') end})"}, {"source/broken.lua", "return {"}});
        fixture.frames(2);
        EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "frame");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("file"), "source/broken.lua");
    }
    test::LuaFixture fixture({{"source/main.lua", "local ok, message = pcall(require, 'broken') error(message, 0)"}, {"source/broken.lua", "return {"}});
    EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
}

TEST_F(EngineTest, NamesThePhaseOfErrorsAfterAStartThatFailed) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen.timer').after(0, function() error('later', 0) end)\nerror('first', 0)"}});
    EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "startup");

    fixture.engine().recover();
    fixture.frames(3);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "later");
    EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "frame");
}

// A job that failed never runs again, so its failure restarts the app in development instead of resuming it without the work of the job.
TEST_F(EngineTest, RestartsInsteadOfResumingAfterAJobFailed) {
    test::LuaFixture fixture;
    fixture.engine().getJobs().schedule([] { throw std::runtime_error("The map could not be generated."); });
    for (int frame = 0; frame < 600 && fixture.engine().getError() == nullptr; ++frame) {
        fixture.frames(1);
    }

    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The map could not be generated.");
    EXPECT_FALSE(fixture.engine().isErrorResumable());
}

TEST_F(EngineTest, HandsTheErrorThatStoppedTheAppToTheHost) {
    test::LuaFixture fixture({{"source/main.lua", "local function explode()\n    error('the island sank')\nend\nexplode()"}});
    ASSERT_EQ(fixture.device().getErrorReports().size(), 1U);
    const haylen::core::Json& report = fixture.device().getErrorReports().front();
    EXPECT_EQ(report.at("message"), "the island sank");
    EXPECT_EQ(report.at("file"), "source/main.lua");
    EXPECT_EQ(report.at("line"), 2);
    EXPECT_NE(report.at("traceback").get<std::string>().find("source/main.lua:2"), std::string::npos);
    ASSERT_FALSE(report.at("frames").empty());
    EXPECT_EQ(report.at("frames").at(1), (haylen::core::Json{{"source", "source/main.lua"}, {"line", 2}, {"function", "local 'explode'"}, {"kind", "script"}}));
    EXPECT_EQ(report.at("code"), "runtime");
    EXPECT_EQ(report.at("phase"), "startup");
    EXPECT_EQ(report, fixture.engine().getErrorRecord());

    // Only the error that the error screen shows reaches the platform.
    fixture.engine().reportError("a later failure");
    EXPECT_EQ(fixture.device().getErrorReports().size(), 1U);
}

TEST_F(EngineTest, TurnsStartupFailuresIntoErrors) {
    test::LuaFixture failing({}, std::make_unique<test::TestApplication>([](haylen::core::Engine&) { throw std::runtime_error("cannot start"); }));
    ASSERT_NE(failing.engine().getError(), nullptr);
    EXPECT_STREQ(failing.engine().getError()->what(), "cannot start");
}

TEST_F(EngineTest, ReportsFailuresOfPluginsInEveryHookOfAFrame) {
    for (const auto& [hook, message] : std::vector<std::pair<FailingFramePlugin::Hook, std::string_view>>{{FailingFramePlugin::Hook::Input, "input failed"}, {FailingFramePlugin::Hook::Overlay, "overlay failed"}, {FailingFramePlugin::Hook::EndFrame, "end of frame failed"}}) {
        test::LuaFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [failing = hook](haylen::core::PluginSet& set) { set.add(std::make_unique<FailingFramePlugin>(failing)); }));
        fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::A});
        fixture.frames(1);
        ASSERT_NE(fixture.engine().getError(), nullptr) << message;
        EXPECT_EQ(std::string_view(fixture.engine().getError()->what()), message);
    }
}

TEST_F(EngineTest, StartsItsPluginsOnce) {
    std::optional<haylen::core::Engine::Phase> startPhase;
    const CountingPlugin* plugin = nullptr;
    // clang-format off
    auto application = std::make_unique<test::TestApplication>([&startPhase](haylen::core::Engine& running) { startPhase = running.getPhase(); }, [&plugin](haylen::core::PluginSet& set) {
        auto made = std::make_unique<CountingPlugin>();
        plugin = made.get();
        set.add(std::move(made));
    });
    // clang-format on
    test::LuaFixture fixture({}, std::move(application));
    ASSERT_NE(plugin, nullptr);

    // The plugins start in the start of the engine and never as it is made, the start of the app runs as a lifecycle step, and a second start changes nothing.
    haylen::core::Engine& engine = fixture.engine();
    EXPECT_EQ(plugin->startedIn, haylen::core::Engine::Phase::Lifecycle);
    engine.start();
    EXPECT_EQ(plugin->started, 1);
    EXPECT_EQ(startPhase, haylen::core::Engine::Phase::Lifecycle);
    EXPECT_EQ(engine.getPhase(), haylen::core::Engine::Phase::Frame);
    engine.stop();
    EXPECT_EQ(plugin->stopped, 1);
}

TEST_F(EngineTest, ReportsFailuresOfListenersWhenNativeUiCoversTheApp) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.events').on('appInactive', function() error('the cover broke', 0) end)");
    fixture.device().getNativeOverlays().coverApp();
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the cover broke");
    EXPECT_EQ(fixture.engine().getAppState(), haylen::core::Engine::AppState::Inactive);
}

TEST_F(EngineTest, StopsOnlyThePluginsThatStarted) {
    int stops = 0;
    test::LuaFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [&stops](haylen::core::PluginSet& set) { set.add(std::make_unique<FailingStartPlugin>(stops)); }));
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "start failed");
    fixture.engine().stop();
    EXPECT_EQ(stops, 0);
}

TEST_F(EngineTest, ShowsErrorsOfAsyncTasksWithTheirStack) {
    test::LuaFixture fixture({{"source/scenes/loader.lua", "return function()\n    require('async').sleep(1):await()\n    error('the island failed to load')\nend"}});
    fixture.runLua("require('async').spawn(require('scenes.loader'))");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_EQ(error.getMessage(), "the island failed to load");
    EXPECT_EQ(error.getFile(), "source/scenes/loader.lua");
    EXPECT_EQ(error.getLine(), 3);

    // The task shows its own frames only, without the native entry of Varn that runs it, and the task function, which native code calls, shows where it is defined.
    ASSERT_EQ(error.getFrames().size(), 2U);
    EXPECT_EQ(error.getFrames()[0].source, "[C]");
    EXPECT_EQ(error.getFrames()[0].function, "global 'error'");
    EXPECT_EQ(error.getFrames()[0].kind, haylen::core::AppError::Frame::Kind::Native);
    EXPECT_EQ(error.getFrames()[1].source, "source/scenes/loader.lua");
    EXPECT_EQ(error.getFrames()[1].line, 3);
    EXPECT_EQ(error.getFrames()[1].function, "function <source/scenes/loader.lua:1>");
    EXPECT_EQ(error.getFrames()[1].kind, haylen::core::AppError::Frame::Kind::Script);
    ASSERT_FALSE(fixture.device().getErrorReports().empty());
    EXPECT_EQ(fixture.device().getErrorReports().back(), fixture.engine().getErrorRecord());
    EXPECT_NE(fixture.lua("require('async').spawn(3)").find("bad argument #1 to 'spawn' (function expected, got number)"), std::string::npos);
}

TEST_F(EngineTest, BoundsThePollOfTheEventLoopByTheFrameTime) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        steps = 0
        for task = 1, 2000 do
            async.spawn(function()
                while true do
                    steps = steps + 1
                    async.yield():await()
                end
            end)
        end
    )");
    // clang-format on

    // Tasks that always hand the loop back would keep an unbounded poll running for ever, so each frame takes what its budget allows and leaves the rest ready.
    const auto started = std::chrono::steady_clock::now();
    fixture.frames(1);
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(1));
    const haylen::core::Engine::EventLoopPoll& polled = fixture.engine().getEventLoopPoll();
    EXPECT_EQ(polled.budget, std::chrono::nanoseconds(4166666));
    EXPECT_TRUE(polled.ran);
    EXPECT_TRUE(polled.pending);
    EXPECT_EQ(polled.idleMilliseconds, 0);
    const std::string first = fixture.lua("return steps");
    EXPECT_TRUE(fixture.frameUntil([&] { return fixture.lua("return steps") != first; }));
    EXPECT_EQ(fixture.lua("local loop = require('haylen.debug').stats().eventLoop return string.format('%.3f %s %s %d', loop.budget, loop.ran, loop.pending, loop.idle)"), "4.167 true true 0");

    // The budget is a quarter of the frame time, never less than 1 millisecond and never more than 8.
    fixture.frames(1, 1.0);
    EXPECT_EQ(fixture.engine().getEventLoopPoll().budget, std::chrono::milliseconds(8));
    fixture.frames(1, 0.001);
    EXPECT_EQ(fixture.engine().getEventLoopPoll().budget, std::chrono::milliseconds(1));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EngineTest, KeepsRunningWhileEveryRejectionIsObservedOrHandled) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        local bridge = require('haylen.bridge')
        local cancellation = require('haylen').newCancellation()
        local function failing(message)
            return async.promise(function()
                async.sleep(1):await()
                error(message, 0)
            end)
        end
        caught = failing('A failure that does not matter.'):catch(function(message) return 'caught ' .. message end)
        abandoned = bridge.callAsync('store.slow', nil, {cancel = cancellation})
        cancellation:cancel()
        async.spawn(function()
            local results = async.allSettled({failing('First.'), failing('Second.')}):await()
            settled = tostring(results[1].ok) .. ' ' .. results[2].error
            recovered = caught:await()
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(recovered ~= nil)") == "true"; }));
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return settled .. ' | ' .. recovered"), "false Second. | caught A failure that does not matter.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A raised table describes its failure, so a cancellation never reaches the error screen, and any other code shows its message.
TEST_F(EngineTest, ShowsTheFailuresOfRaisedTablesExceptCancellations) {
    test::LuaFixture fixture;
    fixture.runLua("require('async').promise(function() error({code = 'cancelled', message = 'The download stopped.'}) end)");
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("require('async').promise(function() error({code = 'broken', message = 'The download broke.', data = {retry = 2}}) end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(fixture.engine().getError()->getMessage(), "A promise rejected, and nothing awaited or caught it. The download broke.");
}

// A request that the app cancelled, alone or inside a combinator, and a wait on a listener that it closed end by its own decision, so nothing stops the app when nobody awaits them.
TEST_F(EngineTest, KeepsTheNetworkCallsThatTheAppEndedOffTheErrorScreen) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async, http, socket = require('async'), require('http'), require('socket')
        closed = false
        async.spawn(function()
            local listener = socket.tcp.listen('127.0.0.1', 0):await()
            local controller = http.client.controller()
            local options = {url = 'http://127.0.0.1:' .. listener.port .. '/', controller = controller}
            http.client.request(options)
            async.all({http.client.request(options)})
            async.sleep(20):await()
            controller:cancel()
            listener:close()

            local idle = socket.tcp.listen('127.0.0.1', 0):await()
            idle:accept()
            idle:close()
            closed = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return closed") == "true"; }));
    fixture.frames(5);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EngineTest, StopsTheAppWhenARejectionOfNativeCodeIsNotObserved) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen.jobs').spawn(function() error('The job that nobody awaits failed.', 0) end)"}});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_TRUE(fixture.engine().getError()->getMessage().starts_with("A promise rejected, and nothing awaited or caught it. The job that nobody awaits failed.")) << fixture.engine().getError()->getMessage();
}

TEST_F(EngineTest, ReportsRenderSubmissionFailures) {
    test::LuaFixture fixture;
    fixture.device().resize({20000.0F, 20000.0F});
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([](haylen::core::Engine& engine) { engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(haylen::graphics2d::Camera2D{}, {.ambientLight = haylen::math::Color::black()}); }));
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("Texture dimensions exceed the device limit"), std::string::npos);

    fixture.device().resize({1024.0F, 768.0F});
    fixture.frames(1);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 0U);
}

TEST_F(EngineTest, QuitStopsFramesAndAsksTheHost) {
    test::LuaFixture fixture;
    EXPECT_TRUE(fixture.engine().isRunning());
    fixture.engine().quit();
    EXPECT_FALSE(fixture.engine().isRunning());
    EXPECT_TRUE(fixture.device().isQuitRequested());

    const std::uint64_t before = fixture.engine().getClock().getFrameIndex();
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getClock().getFrameIndex(), before);
}

// The engine checks its parts before anything, in a process where no other engine runs.
TEST_F(EngineTest, ConstructorRejectsMissingParts) {
    const test::TemporaryDirectory directory;
    haylen::platform::headless::Device device(directory.getPath());
    haylen::platform::Process process(device.getRuntime());
    haylen::platform::EmbeddingService& embedding = process.getEmbedding();
    ASSERT_TRUE(embedding.launch(haylen::core::EmbeddingClient::Phase::Early));
    ASSERT_TRUE(embedding.launch(haylen::core::EmbeddingClient::Phase::Platform));
    haylen::core::Kernel& kernel = process.getKernel();
    const haylen::platform::LaunchStack launches;
    haylen::platform::ServiceWindow window(kernel, launches);
    const haylen::core::Engine::Setup setup{.kernel = kernel, .window = window, .launches = launches, .nativeOverlays = process.getNativeOverlays(), .systemState = process.getSystemState(), .nativeReplies = process.getNativeReplies(), .console = process.getConsoleRelay(), .bridgeHandlers = process.getBridgeHandlers(), .screenOpeners = process.getScreenOpeners(), .nativeLibraries = process.getNativeLibraries(), .pluginStreams = process.getPluginStreams(), .providedDisplays = process.getProvidedDisplays()};
    EXPECT_THROW(haylen::core::Engine(setup, std::make_unique<haylen::gpu::NullDevice>(), nullptr, haylen::core::AppConfig{}, std::make_unique<lua::Application>(), haylen::core::PluginSet(kernel)), std::invalid_argument);
    EXPECT_THROW(haylen::core::Engine(setup, std::make_unique<haylen::gpu::NullDevice>(), std::make_shared<haylen::io::MemoryPackage>("empty"), haylen::core::AppConfig{}, nullptr, haylen::core::PluginSet(kernel)), std::invalid_argument);
}

} // namespace haylen::lua::core
