#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CounterPlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppClient.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureSimulation.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/EmbeddedAppsClient.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/HostAppClient.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/Owners.hpp"
#include "support/PluginPackage.hpp"
#include "support/TestApplication.hpp"

namespace haylen::platform {

// An app runs another app inside it with an engine of its own, whose frames run inside its own frames, whose failures and quits stop the embedded app alone and which reaches no service of the window of the app around it.
class EmbeddedRuntimeTest : public ::testing::Test {
  protected:
    // The plugin of the embedded app, which runs what the test gives it as the app starts and in every update.
    class Child final : public core::Plugin {
      public:
        explicit Child(EmbeddedRuntimeTest& owner) : test(owner) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.child");
            definition.setName("Child");
            definition.hook<&Child::update>(core::Stages::kUpdate);
            if (test.onDefine) {
                test.onDefine(definition);
            }
        }
        void start(core::Engine& engine) override {
            if (test.onStart) {
                test.onStart(engine);
            }
        }
        void step(core::Engine&, const StageContext&) {
            test.onStep();
        }
        void update(core::Engine& engine, const StageContext&) {
            ++test.updates;
            if (test.onUpdate) {
                test.onUpdate(engine);
            }
        }

      private:
        EmbeddedRuntimeTest& test;
    };

    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> create(std::string_view manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child"})", const std::map<std::string, std::string>& files = {}) {
        EmbeddedRuntime::Options options;
        auto package = std::make_shared<io::MemoryPackage>("child", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
        for (const auto& [path, text] : files) {
            package->setFile(path, std::vector<std::uint8_t>(text.begin(), text.end()));
        }

        options.package = std::move(package);
        options.size = {320.0F, 180.0F};
        options.pixelDensity = 2.0F;
        // clang-format off
        options.createApplication = [this] {
            return std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) { set.add(std::make_unique<Child>(*this)); });
        };
        // clang-format on
        return app.engine().getService<EmbeddedRuntimesPlugin>().create(std::move(options));
    }

    [[nodiscard]] static std::shared_ptr<io::MemoryPackage> makePackage() {
        const std::string manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child"})";
        auto package = std::make_shared<io::MemoryPackage>("child");
        package->setFile("haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end()));
        return package;
    }

    // Lets the program play every app that names no application with the plugin of the test.
    void useProgramApplication() {
        // clang-format off
        app.engine().getKernel().getProgram().createApplication = [this] {
            return std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) { set.add(std::make_unique<Child>(*this)); });
        };
        // clang-format on
    }

    // The updates that the engine part of C counted in the engine of an embedded app that lists it.
    [[nodiscard]] static std::uint32_t getCounterUpdates(EmbeddedRuntime& runtime) {
        const HaylenObject counter = runtime.getEngine()->findObject(core::Names::intern(TEST_COUNTER_SERVICE));
        return static_cast<const TestCounterTable*>(counter.table)->getUpdates(counter.self);
    }

    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests"})"}}};
    std::function<void(core::PluginDefinition&)> onDefine;
    std::function<void(core::Engine&)> onStart;
    std::function<void(core::Engine&)> onUpdate;
    std::function<void()> onStep;
    int updates = 0;
};

TEST_F(EmbeddedRuntimeTest, RunsTheAppInsideTheFramesOfTheAppAroundIt) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Stopped);
    EXPECT_EQ(runtime->getTexture().getWidth(), 640);
    EXPECT_EQ(runtime->getTexture().getHeight(), 360);

    runtime->start();
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_TRUE(runtime->getEngine()->isEmbedded());
    EXPECT_FALSE(app.engine().isEmbedded());
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Running);

    app.frames(5);
    EXPECT_GE(updates, 4);
}

// An app that asks for 4 frames in a second hands the embedded app frames of a quarter of a second, whose every step it plays, also from a recording that another app plays at its own rate. A pause that nobody asked for stays bounded.
TEST_F(EmbeddedRuntimeTest, KeepsItsWholeTimeInAnAppOfFewFrames) {
    int steps = 0;
    onDefine = [](core::PluginDefinition& definition) { definition.hook<&Child::step>(core::Stages::kFixedUpdate); };
    onStep = [&steps] { ++steps; };
    app.engine().getWindow().setFrameRate(4);
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_EQ(runtime->getEngine()->getWindow().getFrameRate(), 4);
    app.frames(300 * 4, 0.25);
    EXPECT_NEAR(runtime->getEngine()->getClock().getElapsed(), 300.0, 0.5);
    EXPECT_NEAR(steps, 300 * 60, 30);

    const double before = runtime->getEngine()->getClock().getElapsed();
    app.frames(1, 60.0);
    EXPECT_LE(runtime->getEngine()->getClock().getElapsed() - before, 0.5);

    runtime->startRecording();
    app.frames(8, 0.25);
    const std::shared_ptr<EmbeddedRecording> recording = runtime->stopRecording();
    app.engine().getWindow().setFrameRate(std::nullopt);
    runtime->play(recording, [](bool) {});
    steps = 0;
    app.frames(8);
    EXPECT_NEAR(steps, 120, 1);
}

TEST_F(EmbeddedRuntimeTest, ReachesNoServiceOfTheWindowOfTheAppAroundIt) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    ASSERT_NE(runtime->getEngine(), nullptr);
    core::Engine& child = *runtime->getEngine();

    EXPECT_TRUE(app.engine().findClient<WindowClient>().isPresent());
    EXPECT_FALSE(child.findClient<WindowClient>().isPresent());
    EXPECT_EQ(app.engine().findService<EmbeddedHostPlugin>(), nullptr);
    EXPECT_NE(child.findService<EmbeddedHostPlugin>(), nullptr);
    EXPECT_FLOAT_EQ(child.getWindow().getPixelDensity(), 2.0F);
}

// A plugin that needs the window stops the embedded app with a sentence instead of calling a window that is not there, and one that works without it runs.
TEST_F(EmbeddedRuntimeTest, StopsAPluginThatRequiresAServiceOfTheWindow) {
    HaylenObject window{};
    auto need = core::PluginDefinition::Need::Required;
    onDefine = [&window, &need](core::PluginDefinition& definition) { definition.require(WindowClient::kName, window, need); };
    std::string message;
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->failed.connect([&message](const core::AppError& error, std::string_view) { message = error.getMessage(); });
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&message] { return !message.empty(); }));
    EXPECT_NE(message.find("The plugin \"test.child\" requires the service \"haylen.platform.Window\", which an embedded app does not reach."), std::string::npos) << message;
    EXPECT_EQ(updates, 0);
    EXPECT_EQ(app.engine().getError(), nullptr);

    need = core::PluginDefinition::Need::Optional;
    runtime->restart();
    ASSERT_TRUE(app.frameUntil([this] { return updates > 0; }));
    EXPECT_EQ(window.table, nullptr);
}

TEST_F(EmbeddedRuntimeTest, KeepsTheAppAroundItRunningWhenTheAppFails) {
    std::optional<std::string> phase;
    std::string message;
    // clang-format off
    onUpdate = [this](core::Engine&) {
        if (updates == 3) {
            throw std::runtime_error("The child failed.");
        }
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    // clang-format off
    runtime->failed.connect([&phase, &message](const core::AppError& error, std::string_view where) {
        phase = std::string(where);
        message = error.getMessage();
    });
    // clang-format on
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&phase] { return phase.has_value(); }));
    EXPECT_EQ(*phase, "frame");
    EXPECT_NE(message.find("The child failed."), std::string::npos);
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_NE(runtime->getEngine()->getError(), nullptr);
    EXPECT_EQ(app.engine().getError(), nullptr);
    EXPECT_TRUE(app.engine().isRunning());
}

TEST_F(EmbeddedRuntimeTest, ShowsTheReasonWhenItsManifestIsInvalid) {
    std::optional<core::AppError::Code> code;
    const std::shared_ptr<EmbeddedRuntime> runtime = create(R"({"name": "Test Child", "identifier": "com.haylen.app.child", "window": {"orientation": "sideways"}})");
    runtime->failed.connect([&code](const core::AppError& error, std::string_view) { code = error.getCode(); });
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&code] { return code.has_value(); }));
    EXPECT_EQ(*code, core::AppError::Code::Package);
    EXPECT_EQ(updates, 0);
}

// The application of the program plays an app whose options name none, and a program without one says what the app needs.
TEST_F(EmbeddedRuntimeTest, PlaysWithTheApplicationOfTheProgram) {
    useProgramApplication();
    const std::shared_ptr<EmbeddedRuntime> runtime = app.engine().getService<EmbeddedRuntimesPlugin>().create({.package = makePackage()});
    std::string message;
    runtime->failed.connect([&message](const core::AppError& error, std::string_view) { message = error.getMessage(); });
    runtime->start();
    app.frames(3);
    EXPECT_GE(updates, 1);
    EXPECT_EQ(message, "");

    runtime->stop();
    app.engine().getKernel().getProgram().createApplication = {};
    runtime->start();
    ASSERT_TRUE(app.frameUntil([&message] { return !message.empty(); }));
    EXPECT_NE(message.find("This program has no application that plays an embedded app."), std::string::npos) << message;
}

TEST_F(EmbeddedRuntimeTest, QuitsAloneWithItsStatus) {
    std::optional<std::uint8_t> status;
    onUpdate = [](core::Engine& engine) { engine.quit(3); };
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->quit.connect([&status](std::uint8_t value) { status = value; });
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&status] { return status.has_value(); }));
    EXPECT_EQ(*status, 3);
    EXPECT_EQ(runtime->getExitStatus(), 3);
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Stopped);
    EXPECT_EQ(runtime->getEngine(), nullptr);
    EXPECT_TRUE(app.engine().isRunning());
}

TEST_F(EmbeddedRuntimeTest, ExchangesMessagesWithTheApp) {
    std::optional<core::Json> answer;
    // clang-format off
    onStart = [](core::Engine& engine) {
        EmbeddedHostPlugin& host = engine.getService<EmbeddedHostPlugin>();
        host.messageReceived.connect([&host](std::string_view name, const core::Json& data) {
            if (name == "ping") {
                host.send("pong", data);
            }
        }, {.owner = host.getLifetime()});
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    // clang-format off
    runtime->messageReceived.connect([&answer](std::string_view name, const core::Json& data) {
        if (name == "pong") {
            answer = data;
        }
    });
    // clang-format on
    runtime->start();
    runtime->send("ping", core::Json{{"count", 2}});

    ASSERT_TRUE(app.frameUntil([&answer] { return answer.has_value(); }));
    EXPECT_EQ((*answer)["count"], 2);
}

// The app around it starts the app again as it hears one message, and still hears the other message of the first run.
TEST_F(EmbeddedRuntimeTest, RestartsAsTheAppAroundItHearsAMessage) {
    // clang-format off
    onUpdate = [this](core::Engine& engine) {
        if (updates == 2) {
            EmbeddedHostPlugin& host = engine.getService<EmbeddedHostPlugin>();
            host.send("again", {});
            host.send("score", 7);
        }
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    std::vector<std::pair<std::string, core::Json>> heard;
    // clang-format off
    runtime->messageReceived.connect([&runtime, &heard](std::string_view name, const core::Json& data) {
        heard.emplace_back(name, data);
        if (name == "again") {
            runtime->restart();
        }
    });
    // clang-format on
    runtime->start();

    ASSERT_TRUE(app.frameUntil([this] { return updates > 4; }));
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard.back().first, "score");
    EXPECT_EQ(heard.back().second, 7);
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Running);
}

// A plugin runs the app of a package that it keeps itself, hears what the app tells, shows its texture and talks to a plugin of the app, through the contract alone.
TEST_F(EmbeddedRuntimeTest, RunsForAPluginThroughTheContract) {
    useProgramApplication();
    HostAppClient host;
    // clang-format off
    onStart = [&host](core::Engine& engine) {
        host = engine.getClient<HostAppClient>();
        host.listen(core::ContractCallback::make<HostAppClient::Message>([&host](const HostAppClient::Message& message) { host.send("pong", message.data); }), test::Owners::make(engine));
    };
    std::vector<std::string> heard;
    const HaylenCallback listener = core::ContractCallback::make<EmbeddedAppsClient::Event>([&heard](const EmbeddedAppsClient::Event& event) {
        if (event.kind == EmbeddedAppsClient::EventKind::Message) {
            heard.push_back(std::string(event.name) + ' ' + std::string(event.data));
        } else if (event.kind == EmbeddedAppsClient::EventKind::Quit) {
            heard.emplace_back("quit");
        }
    });
    // clang-format on
    const std::shared_ptr<io::MemoryPackage> files = makePackage();
    test::PluginPackage package(*files);
    const auto apps = app.engine().getClient<EmbeddedAppsClient>();
    const HaylenHandle child = apps.open({.package = package.getClient(), .surface = {.size = {320.0F, 180.0F}, .pixelDensity = 2.0F}}, listener, 0);
    EXPECT_EQ(apps.getState(child).status, EmbeddedAppsClient::Status::Stopped);

    apps.start(child);
    apps.send(child, "ping", R"({"count":2})");
    ASSERT_TRUE(app.frameUntil([&heard] { return !heard.empty(); }));
    EXPECT_EQ(heard.front(), R"(pong {"count":2})");
    EXPECT_EQ(apps.getState(child).status, EmbeddedAppsClient::Status::Running);

    const auto textures = app.engine().getClient<graphics::TexturesClient>();
    const HaylenHandle texture = apps.getTexture(child, 0);
    EXPECT_EQ(textures.describe(texture).width, 640U);
    EXPECT_EQ(textures.describe(texture).height, 360U);
    textures.release(texture);

    onUpdate = [](core::Engine& engine) { engine.quit(3); };
    ASSERT_TRUE(app.frameUntil([&heard] { return heard.back() == "quit"; }));
    EXPECT_EQ(apps.getState(child).exitStatus, 3U);

    apps.close(child);
    EXPECT_EQ(package.getReleases(), 1);
    EXPECT_THROW(static_cast<void>(apps.getState(child)), core::ContractError);
}

TEST_F(EmbeddedRuntimeTest, RefusesTheOptionsOfAPluginThatNoAppRunsWith) {
    const auto apps = app.engine().getClient<EmbeddedAppsClient>();
    // clang-format off
    const auto refuse = [&apps](const EmbeddedAppsClient::Options& options) -> HaylenResult {
        try {
            static_cast<void>(apps.open(options, {}, 0));
        } catch (const core::ContractError& failure) {
            return failure.getResult();
        }

        return HAYLEN_RESULT_OK;
    };
    // clang-format on
    EXPECT_EQ(refuse({}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.path = "/no/such/app"}), HAYLEN_RESULT_NOT_FOUND);

    const std::shared_ptr<io::MemoryPackage> files = makePackage();
    test::PluginPackage package(*files);
    EXPECT_EQ(refuse({.package = package.getClient(), .executionBudget = 1e300}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.package = package.getClient(), .memoryBudget = 16777215}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.package = package.getClient(), .memoryBudget = 4294967297}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.package = package.getClient(), .bus = "missing"}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(package.getReleases(), 4);
}

// An app without native access gives none to the apps that it runs, whoever asks for it.
TEST_F(EmbeddedRuntimeTest, GivesNoNativeAccessThatTheAppAroundItLacks) {
    useProgramApplication();
    const std::shared_ptr<io::MemoryPackage> files = makePackage();
    test::PluginPackage package(*files);
    // clang-format off
    const auto reaches = [&package](core::Engine& around) {
        const auto apps = around.getClient<EmbeddedAppsClient>();
        const HaylenHandle opened = apps.open({.package = package.getClient(), .nativeAccess = true}, {}, 0);
        apps.start(opened);
        const bool native = around.getService<EmbeddedRuntimesPlugin>().getRuntimes().back()->getEngine()->hasNativeAccess();
        apps.close(opened);
        return native;
    };
    // clang-format on
    EXPECT_TRUE(reaches(app.engine()));

    const std::shared_ptr<EmbeddedRuntime> closed = create();
    closed->start();
    core::Engine& child = *closed->getEngine();
    EXPECT_FALSE(child.getClient<core::AppClient>().hasNativeAccess());
    EXPECT_FALSE(reaches(child));
}

TEST_F(EmbeddedRuntimeTest, HearsOnlyTheLinesOfTheApp) {
    std::vector<std::string> lines;
    // clang-format off
    onUpdate = [this](core::Engine&) {
        if (updates == 1) {
            core::Log::info("A line of the child.");
        }
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->logged.connect([&lines](const EmbeddedRuntime::LogLine& line) { lines.push_back(line.text); });
    runtime->start();

    core::Log::info("A line of the app around it.");
    app.frames(3);
    EXPECT_NE(std::ranges::find_if(lines, [](const std::string& line) { return line.find("A line of the child.") != std::string::npos; }), lines.end());
    EXPECT_EQ(std::ranges::find_if(lines, [](const std::string& line) { return line.find("A line of the app around it.") != std::string::npos; }), lines.end());

    // The app asks nothing of the screen, so its start warns of nothing.
    EXPECT_EQ(std::ranges::find_if(lines, [](const std::string& line) { return line.find("window.keepScreenOn") != std::string::npos; }), lines.end());
}

TEST_F(EmbeddedRuntimeTest, SendsTheAppToTheBackgroundWhilePaused) {
    int backgrounds = 0;
    // clang-format off
    onStart = [&backgrounds](core::Engine& engine) {
        engine.getEvents().on<core::Engine::AppBackground>([&backgrounds](const core::Engine::AppBackground&, core::EventBus::Event&) { ++backgrounds; });
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(2);

    runtime->setPaused(true);
    app.frames(2);
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Paused);
    EXPECT_EQ(backgrounds, 1);
}

TEST_F(EmbeddedRuntimeTest, KeepsAPausedAppInTheBackgroundWhenTheAppAroundItComesBack) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    runtime->setPaused(true);
    app.frames(2);
    app.engine().handleEvent({.type = Event::Type::Suspended});
    app.engine().handleEvent({.type = Event::Type::Resumed});
    app.frames(2);
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_EQ(runtime->getEngine()->getAppState(), core::Engine::AppState::Background);

    runtime->setPaused(false);
    app.frames(2);
    EXPECT_EQ(runtime->getEngine()->getAppState(), core::Engine::AppState::Active);
}

// The system knows only the app around it, so a paused app takes no load to its end, whatever that app declares.
TEST_F(EmbeddedRuntimeTest, HoldsTheLoadsOfAPausedAppBack) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create(R"({"name": "Test Child", "identifier": "com.haylen.app.child"})", {{"content/tracks.json", "[1]"}});
    runtime->start();
    runtime->setPaused(true);
    app.frames(2);
    ASSERT_TRUE(app.engine().isBackgroundAudio());
    const auto load = runtime->getEngine()->getAssets().holdAsync("json", "tracks.json", {});
    const auto ready = [&load] { return load.getState() == assets::LoadState::Ready; };
    EXPECT_FALSE(app.frameUntil(ready, std::chrono::milliseconds(300)));

    runtime->setPaused(false);
    EXPECT_TRUE(app.frameUntil(ready, std::chrono::seconds(20)));
}

TEST_F(EmbeddedRuntimeTest, ResizesTheWindowOfTheApp) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(1);

    runtime->resize({400.0F, 300.0F}, 1.0F, {});
    app.frames(1);
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_FLOAT_EQ(runtime->getEngine()->getWindow().getFramebufferSize().x, 400.0F);
    EXPECT_THROW(runtime->resize({10000.0F, 300.0F}, 1.0F, {}), std::invalid_argument);
}

// The app keeps every key that went down in it while it has the input of the player, and losing the input or the focus of the window releases them.
TEST_F(EmbeddedRuntimeTest, ReleasesTheInputOfTheAppWhenItLosesTheFocus) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    runtime->setFocused(true);
    runtime->handleEvent({.type = Event::Type::KeyDown, .key = input::Key::A});
    app.frames(2);
    ASSERT_NE(runtime->getEngine(), nullptr);
    const input::Input& keys = runtime->getEngine()->getService<input::Input>();
    EXPECT_TRUE(runtime->isFocused());
    EXPECT_TRUE(keys.isKeyDown(input::Key::A));

    app.engine().handleEvent({.type = Event::Type::FocusLost});
    app.frames(2);
    EXPECT_FALSE(keys.isKeyDown(input::Key::A));

    app.engine().handleEvent({.type = Event::Type::FocusGained});
    runtime->handleEvent({.type = Event::Type::KeyDown, .key = input::Key::B});
    app.frames(2);
    EXPECT_TRUE(keys.isKeyDown(input::Key::B));

    runtime->setFocused(false);
    app.frames(2);
    EXPECT_FALSE(runtime->isFocused());
    EXPECT_FALSE(keys.isKeyDown(input::Key::B));
}

// Every gamepad of the app around it is a gamepad of the app with its name, at rest until the app has the input of the player, and it leaves the app when it leaves the app around it.
TEST_F(EmbeddedRuntimeTest, HandsTheGamepadsToTheAppWhileItHasTheFocus) {
    app.frames(1);
    input::GamepadState pad{.connected = true, .name = "Pad"};
    pad.buttons[static_cast<std::size_t>(input::GamepadButton::South)] = true;
    app.device().setGamepad(0, pad);
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(3);
    ASSERT_NE(runtime->getEngine(), nullptr);
    const input::Input& gamepads = runtime->getEngine()->getService<input::Input>();
    EXPECT_TRUE(gamepads.getGamepad(0).connected);
    EXPECT_EQ(gamepads.getGamepad(0).name, "Pad");
    EXPECT_FALSE(gamepads.isGamepadDown(0, input::GamepadButton::South));

    runtime->setFocused(true);
    app.frames(2);
    EXPECT_TRUE(gamepads.isGamepadDown(0, input::GamepadButton::South));

    // A button that was let go and pressed again within a frame of the app around it is a new press of the app.
    const auto countPresses = [&gamepads] { return gamepads.getGamepad(0).presses[static_cast<std::size_t>(input::GamepadButton::South)]; };
    const std::uint32_t before = countPresses();
    ++pad.presses[static_cast<std::size_t>(input::GamepadButton::South)];
    app.device().setGamepad(0, pad);
    app.frames(2);
    EXPECT_EQ(countPresses(), before + 1);
    EXPECT_TRUE(gamepads.isGamepadDown(0, input::GamepadButton::South));

    app.device().setGamepad(0, input::GamepadState{});
    app.frames(3);
    EXPECT_FALSE(gamepads.getGamepad(0).connected);
}

// Each app has a number of its own, which finds it while its caller keeps it.
TEST_F(EmbeddedRuntimeTest, FindsEachAppByItsNumber) {
    std::shared_ptr<EmbeddedRuntime> first = create();
    const std::shared_ptr<EmbeddedRuntime> second = create();
    const std::uint64_t id = first->getId();
    EXPECT_NE(id, second->getId());

    const EmbeddedRuntimesPlugin& runtimes = app.engine().getService<EmbeddedRuntimesPlugin>();
    EXPECT_EQ(runtimes.find(id), first);
    EXPECT_EQ(runtimes.find(second->getId()), second);

    first.reset();
    EXPECT_EQ(runtimes.find(id), nullptr);
}

// The app around it hears the orientation of the app as it starts and what the app asks of its window once it changes.
TEST_F(EmbeddedRuntimeTest, ReportsWhatTheAppAsksOfItsWindow) {
    std::vector<std::string> titles;
    std::vector<Orientation> orientations;
    // clang-format off
    onUpdate = [this](core::Engine& engine) {
        if (updates == 2) {
            engine.getWindow().setTitle("Racer");
        }
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create(R"({"name": "Test Child", "identifier": "com.haylen.app.child", "orientation": "portrait"})");
    // clang-format off
    runtime->windowChanged.connect([&](const EmbeddedRuntime::WindowRequests& requests) {
        titles.push_back(requests.title);
        orientations.push_back(requests.orientation);
    });
    // clang-format on
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&titles] { return titles.size() == 2; }));
    app.frames(2);
    EXPECT_EQ(titles, (std::vector<std::string>{"", "Racer"}));
    EXPECT_EQ(orientations, (std::vector<Orientation>{Orientation::Portrait, Orientation::Portrait}));
    EXPECT_EQ(runtime->getWindowRequests().title, "Racer");
}

// The engine parts that the program has for its apps join the engine of an embedded app for the plugins that its `haylen.json` lists, one part for each engine, and stay out of an app that lists none.
TEST_F(EmbeddedRuntimeTest, AddsTheEnginePartsOfThePluginsThatTheAppLists) {
    app.engine().getKernel().getProgram().appPlugins = {core::AppPlugins::Entry{.id = "c-counter", .entry = &haylen_plugin_c_counter}};
    const std::string counter = R"({"contract": 1, "id": "c-counter", "name": "Counter", "version": "1.0.0", "description": "Counts the frames.", "platforms": ["macos"], "parts": {"lua": {}}})";
    const std::string manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child", "plugins": {"c-counter": {}}})";
    const std::shared_ptr<EmbeddedRuntime> listing = create(manifest, {{"plugins/c-counter/plugin.json", counter}});
    const std::shared_ptr<EmbeddedRuntime> plain = create();

    listing->start();
    plain->start();
    ASSERT_NE(listing->getEngine(), nullptr);
    ASSERT_NE(plain->getEngine(), nullptr);
    EXPECT_NE(listing->getEngine()->findObject(core::Names::intern(TEST_COUNTER_SERVICE)).table, nullptr);
    EXPECT_EQ(plain->getEngine()->findObject(core::Names::intern(TEST_COUNTER_SERVICE)).table, nullptr);

    // Another app that lists the same plugin counts its own frames, and its end leaves the part of the first one alone.
    const std::shared_ptr<EmbeddedRuntime> other = create(manifest, {{"plugins/c-counter/plugin.json", counter}});
    app.frames(3);
    other->start();
    ASSERT_NE(other->getEngine(), nullptr);
    app.frames(2);
    const std::uint32_t counted = getCounterUpdates(*listing);
    EXPECT_EQ(counted, getCounterUpdates(*other) + 3);

    other->stop();
    app.frames(2);
    EXPECT_EQ(getCounterUpdates(*listing), counted + 2);
}

// A recording plays the same frames again on the app that started again: the same seconds and the same input at the same moments, while the live input of the player waits outside.
TEST_F(EmbeddedRuntimeTest, PlaysARecordingOfItsInputBack) {
    struct Step {
        double seconds = 0.0;
        bool down = false;
        math::Vec2 mouse{};

        [[nodiscard]] bool operator==(const Step&) const = default;
    };

    std::vector<Step> steps;
    // clang-format off
    onUpdate = [&steps](core::Engine& engine) {
        const input::Input& input = engine.getService<input::Input>();
        steps.push_back({.seconds = engine.getClock().getUnscaledDelta(), .down = input.isKeyDown(input::Key::A), .mouse = input.getMouseFramebufferPosition()});
    };
    // clang-format on
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    runtime->setFocused(true);
    runtime->startRecording();
    EXPECT_TRUE(runtime->isRecording());
    app.frames(2);
    runtime->handleEvent({.type = Event::Type::KeyDown, .key = input::Key::A});
    runtime->handleEvent({.type = Event::Type::MouseMove, .position = {30.0F, 20.0F}});
    app.frames(3);
    runtime->handleEvent({.type = Event::Type::KeyUp, .key = input::Key::A});
    app.frames(2);
    const std::shared_ptr<EmbeddedRecording> recording = runtime->stopRecording();
    EXPECT_FALSE(runtime->isRecording());
    EXPECT_EQ(recording->getFrames().size(), 7U);
    const std::vector<Step> recorded = std::exchange(steps, {});

    runtime->restart();
    std::optional<bool> completed;
    runtime->play(recording, [&completed](bool value) { completed = value; });
    EXPECT_TRUE(runtime->isPlaying());
    runtime->handleEvent({.type = Event::Type::KeyDown, .key = input::Key::B});
    app.frames(6);
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_FALSE(runtime->getEngine()->getService<input::Input>().isKeyDown(input::Key::B));
    EXPECT_FALSE(completed.has_value());

    app.frames(1);
    EXPECT_EQ(completed, true);
    EXPECT_FALSE(runtime->isPlaying());
    EXPECT_EQ(steps, recorded);
}

TEST_F(EmbeddedRuntimeTest, StopsPlayingWithItsOwnerWithItsSizeAndWithTheApp) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    const auto recording = std::make_shared<EmbeddedRecording>(640, 360);
    for (int frame = 0; frame < 100; ++frame) {
        recording->add({.seconds = 1.0 / 60.0});
    }

    std::vector<bool> ends;
    const auto listener = [&ends](bool completed) { ends.push_back(completed); };
    runtime->start();
    {
        const core::LifetimeSource owner;
        runtime->play(recording, listener, owner.getLifetime());
        app.frames(1);
    }

    EXPECT_FALSE(runtime->isPlaying());
    app.frames(1);
    EXPECT_TRUE(ends.empty());

    core::LifetimeSource ended;
    const core::Lifetime gone = ended.getLifetime();
    ended.end();
    runtime->play(recording, listener, gone);
    EXPECT_FALSE(runtime->isPlaying());

    runtime->play(recording, listener);
    runtime->resize({320.0F, 180.0F}, 1.0F, {});
    app.frames(1);
    EXPECT_EQ(ends, std::vector<bool>{false});
    EXPECT_THROW(runtime->play(recording), std::invalid_argument);

    runtime->resize({320.0F, 180.0F}, 2.0F, {});
    runtime->play(recording, listener);
    runtime->stop();
    EXPECT_EQ(ends, (std::vector<bool>{false, false}));
    EXPECT_THROW(runtime->play(recording), std::logic_error);
}

TEST_F(EmbeddedRuntimeTest, RefusesARecordingThatChangedItsSize) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    EXPECT_THROW(runtime->startRecording(), std::logic_error);
    runtime->start();
    EXPECT_THROW(static_cast<void>(runtime->stopRecording()), std::logic_error);

    runtime->startRecording();
    EXPECT_THROW(runtime->startRecording(), std::logic_error);
    EXPECT_THROW(runtime->play(std::make_shared<EmbeddedRecording>(640, 360)), std::logic_error);
    runtime->resize({100.0F, 100.0F}, 1.0F, {});
    EXPECT_THROW(static_cast<void>(runtime->stopRecording()), std::logic_error);
    EXPECT_FALSE(runtime->isRecording());
}

// The gamepads play from the recording too, whatever gamepads the app around it has by then. The button goes down in the second frame, since an app hides the buttons that are down as it first reads the gamepads.
TEST_F(EmbeddedRuntimeTest, PlaysTheGamepadsOfARecording) {
    EmbeddedRecording::Gamepad pad{.slot = 0, .connected = true, .name = "Recorded pad"};
    const auto recording = std::make_shared<EmbeddedRecording>(640, 360);
    recording->add({.seconds = 0.01, .events = {{.type = Event::Type::FocusGained}}, .gamepads = {pad}});
    pad.buttons[static_cast<std::size_t>(input::GamepadButton::South)] = true;
    recording->add({.seconds = 0.01, .gamepads = {pad}});
    for (int frame = 0; frame < 8; ++frame) {
        recording->add({.seconds = 0.01});
    }

    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    runtime->play(recording);
    app.frames(4);
    ASSERT_NE(runtime->getEngine(), nullptr);
    const input::Input& gamepads = runtime->getEngine()->getService<input::Input>();
    EXPECT_EQ(gamepads.getGamepad(0).name, "Recorded pad");
    EXPECT_TRUE(gamepads.isGamepadDown(0, input::GamepadButton::South));

    app.frames(9);
    EXPECT_FALSE(runtime->isPlaying());
    EXPECT_FALSE(gamepads.getGamepad(0).connected);
}

TEST_F(EmbeddedRuntimeTest, RunsLinesOnTheConsoleOfTheApp) {
    EmbeddedRuntime::Options options;
    const std::string manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child"})";
    options.package = std::make_shared<io::MemoryPackage>("child", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
    options.console = true;
    options.createApplication = [] { return std::make_unique<test::TestApplication>(nullptr); };
    const std::shared_ptr<EmbeddedRuntime> runtime = app.engine().getService<EmbeddedRuntimesPlugin>().create(std::move(options));
    EXPECT_THROW(runtime->runCommand("timeScale", [](const debug::Console::Result&) {}), std::logic_error);
    runtime->start();

    std::optional<debug::Console::Result> answer;
    runtime->runCommand("timeScale 0.5", [&answer](const debug::Console::Result& result) { answer = result; });
    app.frames(2);
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(answer->ok) << answer->output;
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_DOUBLE_EQ(runtime->getEngine()->getClock().getTimeScale(), 0.5);
    EXPECT_DOUBLE_EQ(app.engine().getClock().getTimeScale(), 1.0);

    answer.reset();
    runtime->runCommand("timeScale", [&answer](const debug::Console::Result& result) { answer = result; });
    runtime->stop();
    ASSERT_TRUE(answer.has_value());
    EXPECT_FALSE(answer->ok);
}

// The commands of the app around it list its embedded apps and hand one of them a line.
TEST_F(EmbeddedRuntimeTest, AnswersTheCommandsOfTheAppAroundIt) {
    debug::Console& console = app.engine().getService<debug::DebugPlugin>().getConsole();
    EXPECT_EQ(console.run("runtimes").output, "The app runs no other app inside it.");

    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(1);
    EXPECT_NE(console.run("runtimes").output.find("running, 320 by 180 at 2"), std::string::npos) << console.run("runtimes").output;
    EXPECT_TRUE(console.run("runtime " + std::to_string(runtime->getId()) + " timeScale").ok);
    EXPECT_FALSE(console.run("runtime 9000 timeScale").ok);
}

// An app that ends lets go of every object that it made, and one that something outside it still holds is named.
TEST_F(EmbeddedRuntimeTest, NamesTheObjectsThatTheAppLeftBehind) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(3);
    runtime->stop();
    EXPECT_TRUE(runtime->getLeaks().empty()) << runtime->getLeaks().front().name;

    std::vector<debug::TrackedObject> held;
    debug::ObjectCounter& counter = *new debug::ObjectCounter("HeldByTheTest", debug::ObjectCounter::Kind::Native);
    onStart = [&held, &counter](core::Engine&) { held.emplace_back(counter); };
    runtime->start();
    EXPECT_TRUE(runtime->getLeaks().empty());
    runtime->stop();
    ASSERT_EQ(runtime->getLeaks().size(), 1U);
    EXPECT_EQ(runtime->getLeaks().front().name, "HeldByTheTest");
    EXPECT_EQ(runtime->getLeaks().front().count, 1U);
}

// The app around it updates though its window takes no frame, and the dispatches and steps of the embedded app still run on the GPU, once each.
TEST_F(EmbeddedRuntimeTest, RunsItsQueuedWorkWhileTheAppAroundItDrawsNothing) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    ASSERT_NE(runtime->getEngine(), nullptr);
    graphics::FrameComposer& composer = runtime->getEngine()->getFrameComposer();
    {
        graphics::TextureSimulation simulation(composer, {.shader = graphics::Shader::parse(test::MaterialShaders::read("simulation"), "shaders/simulation.shader"), .width = 4, .height = 4, .states = {{.name = "position"}, {.name = "velocity"}}});
        ASSERT_TRUE(app.frameUntil([&] { return simulation.isReady(composer); }));
        app.device().setTakingFrames(false);

        // A new simulation clears its images in the first frame that runs work, which the wait above only took when the pipelines were still compiling, so a first step draws what is left of them.
        simulation.step(composer);
        app.frames(2);

        const gpu::NullDevice& device = app.device().getGpu();
        const std::uint64_t committed = device.getCommittedFrames();
        simulation.step(composer);
        app.frames(1);
        EXPECT_EQ(device.getCommittedFrames(), committed + 1);
        EXPECT_EQ(device.getLastFrame().passes.size(), 2U);

        app.frames(3);
        EXPECT_EQ(device.getCommittedFrames(), committed + 1);
    }

    EXPECT_EQ(app.engine().getError(), nullptr);
    EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Running);
}

// Many apps start, play and end next to each other, and none of them leaves an object behind.
TEST_F(EmbeddedRuntimeTest, RunsManyAppsAgainAndAgain) {
    constexpr int kApps = 8;
    constexpr int kRounds = 3;
    std::vector<std::shared_ptr<EmbeddedRuntime>> runtimes;
    for (int index = 0; index < kApps; ++index) {
        runtimes.push_back(create());
    }

    for (int round = 0; round < kRounds; ++round) {
        updates = 0;
        for (const std::shared_ptr<EmbeddedRuntime>& runtime : runtimes) {
            runtime->start();
        }

        app.frames(4);
        EXPECT_GE(updates, kApps * 3);
        for (const std::shared_ptr<EmbeddedRuntime>& runtime : runtimes) {
            EXPECT_EQ(runtime->getState(), EmbeddedRuntime::State::Running);
            runtime->stop();
            EXPECT_TRUE(runtime->getLeaks().empty()) << runtime->getLeaks().front().name;
        }
    }
}

TEST_F(EmbeddedRuntimeTest, EndsWithTheEngineOfTheAppAroundIt) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->start();
    app.frames(1);

    app.restart();
    EXPECT_TRUE(runtime->isDestroyed());
    EXPECT_EQ(runtime->getEngine(), nullptr);
    EXPECT_THROW(runtime->start(), std::logic_error);
}

} // namespace haylen::platform
