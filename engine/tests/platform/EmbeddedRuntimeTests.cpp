#include <gtest/gtest.h>

#include <algorithm>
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

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "support/EngineFixture.hpp"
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
        }
        void start(core::Engine& engine) override {
            if (test.onStart) {
                test.onStart(engine);
            }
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

    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> create(std::string_view manifest = R"({"name": "Test Child", "identifier": "com.haylen.app.child"})") {
        EmbeddedRuntime::Options options;
        options.package = std::make_shared<io::MemoryPackage>("child", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", std::vector<std::uint8_t>(manifest.begin(), manifest.end())}});
        options.size = {320.0F, 180.0F};
        options.density = 2.0F;
        // clang-format off
        options.createApplication = [this] {
            return std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) { set.add(std::make_unique<Child>(*this)); });
        };
        // clang-format on
        return app.engine().getService<EmbeddedRuntimesPlugin>().create(std::move(options));
    }

    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests"})"}}};
    std::function<void(core::Engine&)> onStart;
    std::function<void(core::Engine&)> onUpdate;
    int updates = 0;
};

TEST_F(EmbeddedRuntimeTest, RunsTheAppInsideTheFramesOfTheAppAroundIt) {
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    EXPECT_EQ(runtime->getStatus(), EmbeddedRuntime::Status::Stopped);
    EXPECT_EQ(runtime->getTexture().getWidth(), 640);
    EXPECT_EQ(runtime->getTexture().getHeight(), 360);

    runtime->start();
    ASSERT_NE(runtime->getEngine(), nullptr);
    EXPECT_TRUE(runtime->getEngine()->isEmbedded());
    EXPECT_FALSE(app.engine().isEmbedded());
    EXPECT_EQ(runtime->getStatus(), EmbeddedRuntime::Status::Running);

    app.frames(5);
    EXPECT_GE(updates, 4);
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
    EXPECT_FLOAT_EQ(child.getWindow().getDpiScale(), 2.0F);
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

TEST_F(EmbeddedRuntimeTest, QuitsAloneWithItsStatus) {
    std::optional<std::uint8_t> status;
    onUpdate = [](core::Engine& engine) { engine.quit(3); };
    const std::shared_ptr<EmbeddedRuntime> runtime = create();
    runtime->quit.connect([&status](std::uint8_t value) { status = value; });
    runtime->start();

    ASSERT_TRUE(app.frameUntil([&status] { return status.has_value(); }));
    EXPECT_EQ(*status, 3);
    EXPECT_EQ(runtime->getExitStatus(), 3);
    EXPECT_EQ(runtime->getStatus(), EmbeddedRuntime::Status::Stopped);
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
    EXPECT_EQ(runtime->getStatus(), EmbeddedRuntime::Status::Paused);
    EXPECT_EQ(backgrounds, 1);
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
