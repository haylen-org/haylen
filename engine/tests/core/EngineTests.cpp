#include <gtest/gtest.h>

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
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/EmbeddingService.hpp"
#include "runtime/Process.hpp"
#include "runtime/ServiceWindow.hpp"
#include "runtime/headless/Device.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLog.hpp"
#include "support/RecordingScene.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

class EngineTest : public ::testing::Test {
  protected:
    // Fails in one hook of every frame, like a plugin with a bug in its bookkeeping.
    class FailingFramePlugin final : public Plugin {
      public:
        enum class Hook {
            Input,
            Overlay,
            EndFrame,
        };

        explicit FailingFramePlugin(Hook value) : failing(value) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.failing");
            definition.setName("Failing");
            definition.hook<&FailingFramePlugin::overlay>(Stages::kOverlay);
            definition.hook<&FailingFramePlugin::endFrame>(Stages::kEndFrame);
        }
        void start(Engine& engine) override {
            engine.getService<input::Input>().listen([this](const platform::Event&) { fail(Hook::Input, "input failed"); }, getLifetime());
        }
        void overlay(Engine&, const StageContext&) {
            fail(Hook::Overlay, "overlay failed");
        }
        void endFrame(Engine&, const StageContext&) {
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
    class FailingStartPlugin final : public Plugin {
      public:
        explicit FailingStartPlugin(int& stopCount) : stops(stopCount) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.failing-start");
            definition.setName("Failing start");
        }
        void start(Engine&) override {
            throw std::runtime_error("start failed");
        }
        void stop(Engine&) override {
            ++stops;
        }

      private:
        int& stops;
    };

    class CountingPlugin final : public Plugin {
      public:
        void define(PluginDefinition& definition) override {
            definition.setId("test.counting");
            definition.setName("Counting");
            definition.hook<&CountingPlugin::preUpdate>(Stages::kPreUpdate);
            definition.hook<&CountingPlugin::fixedUpdate>(Stages::kFixedUpdate);
            definition.hook<&CountingPlugin::update>(Stages::kUpdate);
            definition.hook<&CountingPlugin::render>(Stages::kRender);
            definition.hook<&CountingPlugin::ui>(Stages::kUi);
            definition.hook<&CountingPlugin::endFrame>(Stages::kEndFrame);
        }
        void start(Engine& engine) override {
            ++started;
            startedIn = engine.getPhase();
            engine.getService<input::Input>().listen([this](const platform::Event&) { ++events; }, getLifetime());
        }
        void stop(Engine&) override {
            ++stopped;
        }
        void preUpdate(Engine&, const StageContext&) {
            ++frames;
        }
        void fixedUpdate(Engine&, const StageContext&) {
            ++fixedSteps;
        }
        void update(Engine&, const StageContext&) {
            ++updates;
        }
        void render(Engine&, const StageContext&) {
            ++renders;
        }
        void ui(Engine&, const StageContext& context) {
            uiRenders += context.view->current ? 1 : 0;
        }
        void endFrame(Engine&, const StageContext&) {
            ++endedFrames;
        }

        int started = 0;
        std::optional<Engine::Phase> startedIn;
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
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>([&scene](Engine& engine) {
        engine.getService<SceneManager>().push(scene);
    }, [&plugin](PluginSet& set) {
        auto made = std::make_unique<CountingPlugin>();
        plugin = made.get();
        set.add(std::move(made));
    }));
    // clang-format on

    int timerCalls = 0;
    fixture.engine().getService<TimerScheduler>().after(0.05F, [&] { ++timerCalls; });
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

    platform::Event event;
    event.type = platform::Event::Type::KeyDown;
    event.key = input::Key::A;
    fixture.engine().handleEvent(event);
    EXPECT_TRUE(fixture.engine().getService<input::Input>().isKeyDown(input::Key::A));
    EXPECT_EQ(plugin->events, 0);

    // The listeners of the input and the top scene hear it in the input stage of the next frame.
    fixture.frames(1);
    EXPECT_EQ(plugin->events, 1);
    EXPECT_EQ(log.back(), "main:event");
}

// A dedicated server hands its app ticks as long as its tick rate says, whatever rate the app asks for, so few ticks hold as many steps as many do.
TEST_F(EngineTest, RunsEveryStepOfTheTicksThatTheRuntimePaces) {
    for (const int rate : {1, 4, 7, 60}) {
        CountingPlugin* plugin = nullptr;
        test::EngineFixture::Options options;
        // clang-format off
        options.pickFrameRate = [rate](int) {
            return rate;
        };
        test::EngineFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [&plugin](PluginSet& set) {
            auto made = std::make_unique<CountingPlugin>();
            plugin = made.get();
            set.add(std::move(made));
        }), std::move(options));
        // clang-format on
        ASSERT_NE(plugin, nullptr);

        fixture.engine().getWindow().setFrameRate(30);
        EXPECT_EQ(fixture.engine().getWindow().getFrameRate(), rate);
        // A server of 4 ticks plays a whole hour, so nothing adds up over a long match.
        const int seconds = rate == 4 ? 3600 : 10;
        fixture.frames(rate * seconds, 1.0 / rate);
        EXPECT_NEAR(plugin->fixedSteps, seconds * 60, 1) << rate;
        EXPECT_NEAR(fixture.engine().getClock().getElapsed(), seconds, 1e-6) << rate;
    }
}

// A plugin that fails to start leaves the plugins after it unstarted, and the frames that show the error screen never reach them.
TEST_F(EngineTest, KeepsShowingTheErrorOfAPluginThatFailedToStart) {
    test::EngineFixture fixture({{"haylen.json", R"({"localization": {"folder": "locale", "fallback": "de"}})"}, {"content/locale/en.json", "{}"}});
    ASSERT_NE(fixture.engine().getError(), nullptr);
    fixture.frames(3);
    EXPECT_TRUE(fixture.engine().isRunning());
    EXPECT_NE(fixture.engine().getError()->getMessage().find("localization.fallback"), std::string::npos);
}

TEST_F(EngineTest, TracksAppStatesFromPlatformEvents) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"appActive", "appInactive", "appBackground", "windowResized", "windowFocusLost", "windowFocusGained", "appQuitRequested"});

    engine.getService<input::Input>().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A}, engine.getService<graphics::Viewport>());
    engine.getService<input::VirtualInput>().setButton("jump", true);
    const int persisted = fixture.device().getPersistCount();

    for (const platform::Event::Type type : {platform::Event::Type::FocusLost, platform::Event::Type::FocusGained, platform::Event::Type::Suspended, platform::Event::Type::FocusGained, platform::Event::Type::Resumed, platform::Event::Type::Resized, platform::Event::Type::QuitRequested}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(log, (std::vector<std::string>{"windowFocusLost", "appInactive", "windowFocusGained", "appActive", "appBackground", "windowFocusGained", "appActive", R"(windowResized {"height":1080.0,"width":1920.0})", "appQuitRequested"}));
    EXPECT_FALSE(engine.getService<input::Input>().isKeyDown(input::Key::A));
    EXPECT_FALSE(engine.getService<input::VirtualInput>().isButtonDown("jump"));
    ASSERT_EQ(engine.getStorage().drain(), nullptr);
    EXPECT_EQ(fixture.device().getPersistCount(), persisted + 1) << "Going to the background makes the files of the app durable.";
    EXPECT_EQ(engine.getAppState(), Engine::AppState::Active);
}

TEST_F(EngineTest, TreatsInterruptionsAsInactiveTime) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    std::vector<std::string> states;
    const test::EventLog events(engine, states, {"appActive", "appInactive", "appBackground", "interruptionBegan", "interruptionEnded"});

    // A phone call keeps the app inactive even when its window gets the focus back, and going away and back keeps the interruption until it ends.
    for (const platform::Event::Type type : {platform::Event::Type::InterruptionBegan, platform::Event::Type::FocusLost, platform::Event::Type::FocusGained, platform::Event::Type::Suspended, platform::Event::Type::Resumed}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(engine.getAppState(), Engine::AppState::Inactive);
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    EXPECT_EQ(engine.getAppState(), Engine::AppState::Active);
    EXPECT_EQ(states, (std::vector<std::string>{"appInactive", "interruptionBegan", "appBackground", "appInactive", "appActive", "interruptionEnded"}));

    // An interruption that ends while the window has no focus leaves the app inactive until the focus returns.
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    EXPECT_EQ(engine.getAppState(), Engine::AppState::Inactive);
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    EXPECT_EQ(engine.getAppState(), Engine::AppState::Active);
}

TEST_F(EngineTest, ComesBackInactiveWhileTheWindowLacksTheFocus) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();

    // A dialog took the focus of the window before the app went to the background and still has it when the app comes back.
    for (const platform::Event::Type type : {platform::Event::Type::FocusLost, platform::Event::Type::Suspended, platform::Event::Type::Resumed}) {
        engine.handleEvent({.type = type});
    }

    EXPECT_EQ(engine.getAppState(), Engine::AppState::Inactive);
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    EXPECT_EQ(engine.getAppState(), Engine::AppState::Active);
}

TEST_F(EngineTest, PublishesTheNetwork) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"networkOnline", "networkOffline"});

    fixture.frames(1);

    // The network is unknown until the platform reports it, and the first report publishes the state the app starts in.
    EXPECT_EQ(engine.getNetworkState(), Engine::NetworkState::Unknown);

    for (const bool online : {true, true, false, false, true}) {
        engine.handleEvent({.type = platform::Event::Type::NetworkChanged, .online = online});
    }

    EXPECT_EQ(engine.getNetworkState(), Engine::NetworkState::Online);
    EXPECT_EQ(log, (std::vector<std::string>{"networkOnline", "networkOffline", "networkOnline"}));
}

TEST_F(EngineTest, PublishesWindowAndGamepadChanges) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"windowFullscreenChanged", "windowOrientationChanged", "windowSafeAreaChanged", "gamepadConnected", "gamepadDisconnected"});

    fixture.device().setGamepad(1, {.connected = true, .name = "Pad"});
    fixture.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{R"(gamepadConnected {"gamepad":2,"name":"Pad"})"}));

    log.clear();
    fixture.engine().getWindow().setFullscreen(true, [](const platform::SystemAnswer&) {});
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

TEST_F(EngineTest, KeepsHeldTouchesOnTheirScreenPointAcrossAResize) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    platform::Event began;
    began.type = platform::Event::Type::TouchBegan;
    began.touchCount = 1;
    began.touches[0] = {.id = 1, .position = {400.0F, 300.0F}, .changed = true};
    engine.handleEvent(began);
    fixture.frames(1);

    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    const math::Vec2 expected = engine.getService<graphics::Viewport>().toDesign({400.0F, 300.0F});
    ASSERT_EQ(engine.getService<input::Input>().getTouches().size(), 1U);
    EXPECT_NEAR(engine.getService<input::Input>().getTouches()[0].position.x, expected.x, 1e-3F);
    EXPECT_NEAR(engine.getService<input::Input>().getTouches()[0].position.y, expected.y, 1e-3F);
}

TEST_F(EngineTest, KeepsTheDesignOfAnAppOfOneOrientation) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "orientation": "landscape", "design": {"width": 1920, "height": 1080}})"}});
    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<graphics::Viewport>().getDesignSize(), math::Vec2(1920.0F, 1080.0F));
}

TEST_F(EngineTest, PausesTheGame) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    engine.getEvents().on<Engine::Paused>([&](const Engine::Paused&, EventBus::Event&) { log.emplace_back("event paused"); });
    engine.getEvents().on<Engine::Unpaused>([&](const Engine::Unpaused&, EventBus::Event&) { log.emplace_back("event unpaused"); });
    auto game = std::make_shared<test::RecordingScene>("game", log);
    engine.getService<SceneManager>().push(game);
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

// No frame is complete before the engine rendered one, so a splash screen never ends over a window that holds nothing yet.
TEST_F(EngineTest, CompletesNoFrameBeforeItRenderedOne) {
    test::EngineFixture fixture;
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
}

TEST_F(EngineTest, ReportsErrorsAndKeepsRendering) {
    std::vector<std::string> log;
    auto scene = std::make_shared<test::RecordingScene>("main", log);
    // clang-format off
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>([&](Engine& engine) {
        engine.getService<SceneManager>().push(scene);
    }));
    // clang-format on

    std::string reported;
    const ScopedConnection connection(fixture.engine().getEvents().on<Engine::AppErrorRaised>([&](const Engine::AppErrorRaised& raised, EventBus::Event&) { reported = raised.error.what(); }));
    fixture.frames(1);
    fixture.engine().reportError("first failure");
    fixture.engine().reportError("second failure");
    fixture.frames(3);

    EXPECT_EQ(reported, "first failure");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "first failure");
    EXPECT_EQ(scene->updates, 1);
    EXPECT_GT(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 0U);
}

// A job that failed never runs again, so its failure restarts the app in development instead of resuming it without the work of the job.
TEST_F(EngineTest, RestartsInsteadOfResumingAfterAJobFailed) {
    test::EngineFixture fixture;
    fixture.engine().getJobs().schedule([] { throw std::runtime_error("The map could not be generated."); });
    for (int frame = 0; frame < 600 && fixture.engine().getError() == nullptr; ++frame) {
        fixture.frames(1);
    }

    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The map could not be generated.");
    EXPECT_FALSE(fixture.engine().isErrorResumable());
}

TEST_F(EngineTest, TurnsStartupFailuresIntoErrors) {
    test::EngineFixture failing({}, std::make_unique<test::TestApplication>([](Engine&) { throw std::runtime_error("cannot start"); }));
    ASSERT_NE(failing.engine().getError(), nullptr);
    EXPECT_STREQ(failing.engine().getError()->what(), "cannot start");
}

TEST_F(EngineTest, ReportsFailuresOfPluginsInEveryHookOfAFrame) {
    for (const auto& [hook, message] : std::vector<std::pair<FailingFramePlugin::Hook, std::string_view>>{{FailingFramePlugin::Hook::Input, "input failed"}, {FailingFramePlugin::Hook::Overlay, "overlay failed"}, {FailingFramePlugin::Hook::EndFrame, "end of frame failed"}}) {
        test::EngineFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [failing = hook](PluginSet& set) { set.add(std::make_unique<FailingFramePlugin>(failing)); }));
        fixture.engine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A});
        fixture.frames(1);
        ASSERT_NE(fixture.engine().getError(), nullptr) << message;
        EXPECT_EQ(std::string_view(fixture.engine().getError()->what()), message);
    }
}

TEST_F(EngineTest, StartsItsPluginsOnce) {
    std::optional<Engine::Phase> startPhase;
    const CountingPlugin* plugin = nullptr;
    // clang-format off
    auto application = std::make_unique<test::TestApplication>([&startPhase](Engine& running) { startPhase = running.getPhase(); }, [&plugin](PluginSet& set) {
        auto made = std::make_unique<CountingPlugin>();
        plugin = made.get();
        set.add(std::move(made));
    });
    // clang-format on
    test::EngineFixture fixture({}, std::move(application));
    ASSERT_NE(plugin, nullptr);

    // The plugins start in the start of the engine and never as it is made, the start of the app runs as a lifecycle step, and a second start changes nothing.
    Engine& engine = fixture.engine();
    EXPECT_EQ(plugin->startedIn, Engine::Phase::Lifecycle);
    engine.start();
    EXPECT_EQ(plugin->started, 1);
    EXPECT_EQ(startPhase, Engine::Phase::Lifecycle);
    EXPECT_EQ(engine.getPhase(), Engine::Phase::Frame);
    engine.stop();
    EXPECT_EQ(plugin->stopped, 1);
}

TEST_F(EngineTest, StopsOnlyThePluginsThatStarted) {
    int stops = 0;
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [&stops](PluginSet& set) { set.add(std::make_unique<FailingStartPlugin>(stops)); }));
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "start failed");
    fixture.engine().stop();
    EXPECT_EQ(stops, 0);
}

TEST_F(EngineTest, ReportsRenderSubmissionFailures) {
    test::EngineFixture fixture;
    fixture.device().resize({20000.0F, 20000.0F});
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::DrawingScene>([](Engine& engine) { engine.getService<graphics2d::Renderer2D>().beginWorld(graphics2d::Camera2D{}, {.ambientLight = math::Color::black()}); }));
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("Texture dimensions exceed the device limit"), std::string::npos);

    fixture.device().resize({1024.0F, 768.0F});
    fixture.frames(1);
    EXPECT_GT(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 0U);
}

TEST_F(EngineTest, QuitStopsFramesAndAsksTheHost) {
    test::EngineFixture fixture;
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
    platform::headless::Device device(directory.getPath());
    platform::Process process(device.getRuntime());
    platform::EmbeddingService& embedding = process.getEmbedding();
    ASSERT_TRUE(embedding.launch(EmbeddingClient::Phase::Early));
    ASSERT_TRUE(embedding.launch(EmbeddingClient::Phase::Platform));
    Kernel& kernel = process.getKernel();
    const platform::LaunchStack launches;
    platform::ServiceWindow window(kernel, launches);
    const Engine::Setup setup{.kernel = kernel, .window = window, .launches = launches, .nativeOverlays = process.getNativeOverlays(), .systemState = process.getSystemState(), .nativeReplies = process.getNativeReplies(), .console = process.getConsoleRelay(), .bridgeHandlers = process.getBridgeHandlers(), .screenOpeners = process.getScreenOpeners(), .nativeLibraries = process.getNativeLibraries(), .pluginStreams = process.getPluginStreams(), .providedDisplays = process.getProvidedDisplays()};
    EXPECT_THROW(Engine(setup, std::make_unique<gpu::NullDevice>(), nullptr, AppConfig{}, std::make_unique<test::TestApplication>(nullptr), PluginSet(kernel)), std::invalid_argument);
    EXPECT_THROW(Engine(setup, std::make_unique<gpu::NullDevice>(), std::make_shared<io::MemoryPackage>("empty"), AppConfig{}, nullptr, PluginSet(kernel)), std::invalid_argument);
}

} // namespace haylen::core
