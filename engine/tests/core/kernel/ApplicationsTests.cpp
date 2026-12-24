#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "TinyLanguage.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/ApplicationProvider.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/ApplicationsClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// The kinds of apps that language runtimes add to the process, and the apps of such a kind, which the player starts through the runtime of the plugin `c-tiny`, written in C.
class ApplicationsTest : public ::testing::Test {
  protected:
    // The counts of the runtime of the tiny language.
    struct TinyCounts {
        std::uint32_t starts = 0;
        std::uint32_t compiledStarts = 0;
        std::uint32_t stops = 0;
        std::uint32_t lines = 0;
        std::uint32_t reloads = 0;
        std::uint32_t halts = 0;
    };

    // A development server whose debugger client sets a breakpoint on the second line of the entry of a tiny app as soon as the app says hello and lets the app go on at every halt, the way an editor does through the development server of `haylen app run`.
    class DebuggingServer final {
      public:
        [[nodiscard]] std::string getUrl() const {
            return server.getUrl("ws", "/haylen/development?token=test");
        }

        // The messages of the debugger that reached the server, of the type `response` or `event`, with the command or the event of the name.
        [[nodiscard]] std::vector<Json> find(const std::string& type, const std::string& name) {
            const std::scoped_lock lock(mutex);
            std::vector<Json> found;
            for (const Json& message : debugMessages) {
                if (message.value("type", "") == type && message.value(type == "event" ? "event" : "command", "") == name) {
                    found.push_back(message);
                }
            }

            return found;
        }

        // Sends a batch with one file to the app that is connected, as a save on the machine of the developer does.
        void push(const std::string& path, const std::string& content) {
            const std::scoped_lock lock(mutex);
            if (connected != nullptr) {
                sendText(*connected, {{"type", "files"}, {"session", "run"}, {"revision", ++revision}, {"files", {{{"path", path}, {"size", content.size()}}}}, {"removed", Json::array()}});
                connected->send(test::LoopbackWebSocket::Opcode::Binary, content);
            }
        }

      private:
        void serve(test::LoopbackPeer& peer) {
            test::LoopbackWebSocket socket(peer);
            const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
            if (!request || !socket.accept(*request)) {
                return;
            }

            while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
                if (frame->opcode == test::LoopbackWebSocket::Opcode::Close) {
                    break;
                }

                receive(socket, Json::parse(frame->payload));
            }

            const std::scoped_lock lock(mutex);
            if (connected == &socket) {
                connected = nullptr;
            }
        }

        static void sendText(test::LoopbackWebSocket& socket, const Json& message) {
            socket.send(test::LoopbackWebSocket::Opcode::Text, message.dump());
        }

        void sendRequest(test::LoopbackWebSocket& socket, const std::string& command, Json arguments) {
            sendText(socket, {{"type", "debug"}, {"message", {{"seq", ++sequence}, {"type", "request"}, {"command", command}, {"arguments", std::move(arguments)}}}});
        }

        void receive(test::LoopbackWebSocket& socket, const Json& message) {
            const std::scoped_lock lock(mutex);
            const std::string type = message.value("type", "");
            if (type == "hello") {
                connected = &socket;
                sendRequest(socket, "setBreakpoints", {{"source", {{"path", "source/tiny/main.tiny"}}}, {"breakpoints", {{{"line", 2}}}}});
                return;
            }

            if (type != "debug") {
                return;
            }

            const Json& debug = message.at("message");
            debugMessages.push_back(debug);
            if (debug.value("event", "") == "stopped") {
                sendRequest(socket, "continue", {{"threadId", 1}});
            }
        }

        std::mutex mutex;
        std::vector<Json> debugMessages;
        test::LoopbackWebSocket* connected = nullptr;
        int sequence = 0;
        int revision = 0;
        test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
    };

    // The runtime of a language without a debugger, which gives only what every runtime needs.
    class QuietRuntime final : public ApplicationProvider {
      public:
        void start(std::span<const std::byte>, ApplicationClient::Form, const HaylenKernel*) override {}
        void stop() noexcept override {}
    };

    // The plugin of the process that adds the kind `quiet`.
    class QuietPlugin final : public Plugin {
      public:
        void define(PluginDefinition& definition) override {
            definition.setId("test.quiet");
            definition.setScope(PluginDefinition::Scope::Process);
            definition.require(ApplicationsClient::kName, applications);
        }

        void startProcess(Kernel&) override {
            ApplicationsClient(applications).add({.kind = "quiet", .entry = "source/quiet/main.quiet"}, runtime.getClient(), getOwner());
        }

      private:
        HaylenObject applications{};
        QuietRuntime runtime;
    };

    [[nodiscard]] static Applications::Factory makeFactory() {
        return [] { return std::make_unique<test::TestApplication>(nullptr); };
    }

    [[nodiscard]] static TinyCounts getCounts(const Engine& engine) {
        const HaylenObject tiny = engine.findObject(Names::intern(TEST_TINY_SERVICE));
        const auto& table = *static_cast<const TestTinyTable*>(tiny.table);
        return {.starts = table.getStarts(tiny.self), .compiledStarts = table.getCompiledStarts(tiny.self), .stops = table.getStops(tiny.self), .lines = table.getLines(tiny.self), .reloads = table.getReloads(tiny.self), .halts = table.getHalts(tiny.self)};
    }

    // The options of a fixture whose process runs the tiny language.
    [[nodiscard]] static test::EngineFixture::Options withTiny() {
        return {.processPlugins = [](PluginSet& set) { set.add("c-tiny", &haylen_plugin_c_tiny); }};
    }

    // The files of an app of the kind `tiny` whose entry holds the text.
    [[nodiscard]] static std::map<std::string, std::string> makeTinyApp(std::string entry) {
        return {{"haylen.json", R"({"kind": "tiny"})"}, {"source/tiny/main.tiny", std::move(entry)}};
    }
};

TEST_F(ApplicationsTest, AddsAKindUntilItsConnectionOrItsOwnerEnds) {
    Applications applications;
    LifetimeSource owner;
    Connection added = applications.add("csharp", makeFactory(), owner.getLifetime());
    EXPECT_TRUE(applications.has("csharp"));
    EXPECT_NE(applications.create("csharp"), nullptr);

    added.disconnect();
    EXPECT_FALSE(applications.has("csharp"));
    EXPECT_THROW(static_cast<void>(applications.create("csharp")), std::runtime_error);

    {
        LifetimeSource ending;
        applications.add("tiny2", makeFactory(), ending.getLifetime());
        EXPECT_TRUE(applications.has("tiny2"));
    }

    EXPECT_FALSE(applications.has("tiny2"));
}

TEST_F(ApplicationsTest, RefusesTheKindsOfTheProgramNamesThatAreNoKindAndAKindAddedTwice) {
    Applications applications;
    LifetimeSource owner;
    applications.add("tiny", makeFactory(), owner.getLifetime());

    EXPECT_THROW(applications.add(std::string(Applications::kLua), makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add(std::string(Applications::kCpp), makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add("Tiny", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add("2d", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add("c-sharp", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add("tiny", makeFactory(), owner.getLifetime()), std::invalid_argument);
    EXPECT_THROW(applications.add("basic", nullptr, owner.getLifetime()), std::invalid_argument);
}

TEST_F(ApplicationsTest, PlaysAnAppOfTheKindOfALanguageRuntimeThroughItsRuntime) {
    std::string logged;
    test::LogListener listener([&logged](Log::Level, std::string_view message) { logged += message; });
    test::EngineFixture fixture(makeTinyApp("log Hello from tiny\n\nlog Goodbye from tiny\n"), nullptr, withTiny());
    fixture.frames(2);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(logged.find("Hello from tiny"), std::string::npos);
    EXPECT_NE(logged.find("Goodbye from tiny"), std::string::npos);
    const TinyCounts first = getCounts(fixture.engine());
    EXPECT_EQ(first.starts, 1U);
    EXPECT_EQ(first.stops, 0U);
    EXPECT_EQ(first.lines, 2U);

    // A restart stops the app through its runtime and starts it again, while the runtime of the process stays.
    fixture.restart();
    fixture.frames(2);
    const TinyCounts second = getCounts(fixture.engine());
    EXPECT_EQ(second.starts, 2U);
    EXPECT_EQ(second.stops, 1U);
    EXPECT_EQ(second.lines, 4U);
}

// The tooling writes the code of the compiler of the runtime in place of the sources, which the engine starts when the package holds it, and the runtime refuses code that its compiler did not write.
TEST_F(ApplicationsTest, StartsTheCodeThatTheCompilerOfTheRuntimeWroteForTheEntry) {
    std::string logged;
    test::LogListener listener([&logged](Log::Level, std::string_view message) { logged += message; });
    std::map<std::string, std::string> files = makeTinyApp("log From the source\n");
    files["source/tiny/main.tinyc"] = "tinyc 1\nlog From the compiled code\n";
    {
        test::EngineFixture fixture(std::move(files), nullptr, withTiny());
        fixture.frames(2);

        EXPECT_EQ(fixture.engine().getError(), nullptr);
        EXPECT_NE(logged.find("From the compiled code"), std::string::npos);
        EXPECT_EQ(logged.find("From the source"), std::string::npos);
        EXPECT_EQ(getCounts(fixture.engine()).compiledStarts, 1U);
    }

    // The process of each fixture starts the runtime again, so the second one starts after the first one ended.
    test::EngineFixture uncompiled({{"haylen.json", R"({"kind": "tiny"})"}, {"source/tiny/main.tinyc", "log Not compiled\n"}}, nullptr, withTiny());
    uncompiled.frames(2);
    const AppError* error = uncompiled.engine().getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(error->getMessage().find("tinyc 1"), std::string::npos);
}

// A runtime that the program links in as a plugin of the process joins the process before any package opens, with the service that `haylen.json` chooses it for over another plugin of the process that provides the same, and the engine leaves that choice to the process.
TEST_F(ApplicationsTest, StartsTheRuntimeThatTheProgramLinksInForTheProcess) {
    static const std::array<std::string_view, 1> kChooses{TEST_TINY_SERVICE};
    static constexpr int kOtherTable = 0;
    std::map<std::string, std::string> files = makeTinyApp("log Hello from tiny\n");
    files["haylen.json"] = std::string(R"({"kind": "tiny", "engine": {"choose": {")") + TEST_TINY_SERVICE + R"(": "c-tiny"}}})";
    // clang-format off
    const auto other = [](PluginSet& set) {
        set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
            definition.setId("test.other-tiny");
            definition.setScope(PluginDefinition::Scope::Process);
            definition.provide(TEST_TINY_SERVICE, {&kOtherTable, nullptr});
        }));
    };
    // clang-format on

    test::EngineFixture fixture(std::move(files), nullptr, {.processPlugins = other, .appPlugins = {{.id = "c-tiny", .entry = &haylen_plugin_c_tiny, .scope = PluginDefinition::Scope::Process, .chooses = kChooses}}});
    fixture.frames(2);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getCounts(fixture.engine()).lines, 1U);
}

// A saved entry reaches the runtime, which runs it again in place without a restart, while another file of the folder of the entry waits for its next load.
TEST_F(ApplicationsTest, ReloadsTheSavedSourcesOfAnAppThroughItsRuntime) {
    test::EngineFixture fixture(makeTinyApp("log First\n"), nullptr, {.development = true, .processPlugins = withTiny().processPlugins});
    fixture.frames(2);
    Json report;
    const Connection reported = fixture.engine().getService<platform::HotReloadPlugin>().reloaded.connect([&report](const platform::HotReloadPlugin::Report& value) { report = value.toJson(); });

    const std::string saved = "log Saved\n";
    fixture.package().setFile("source/tiny/main.tiny", {saved.begin(), saved.end()});
    fixture.package().setFile("source/tiny/notes.tiny", {});
    const std::vector<std::string> changed{"source/tiny/main.tiny", "source/tiny/notes.tiny"};
    fixture.developmentSession().addChanges(changed, 1);
    fixture.frames(2);

    const TinyCounts counts = getCounts(fixture.engine());
    EXPECT_EQ(counts.starts, 1U);
    EXPECT_EQ(counts.reloads, 1U);
    EXPECT_EQ(counts.lines, 2U);
    std::map<std::string, std::string> changes;
    for (const Json& file : report.at("files")) {
        changes[file.at("path").get<std::string>()] = file.at("change").get<std::string>();
    }

    EXPECT_EQ(changes, (std::map<std::string, std::string>{{"source/tiny/main.tiny", "inPlace"}, {"source/tiny/notes.tiny", "nextLoad"}}));
    EXPECT_EQ(report.at("outcome"), "applied");
}

// The debugger client reaches the runtime through the development server: the runtime halts a saved entry at the line of a breakpoint, keeps the client responsive through the debug channel of the engine and goes on once the client says so.
TEST_F(ApplicationsTest, HaltsAnAppOfTheRuntimeAtABreakpointOfTheDebuggerClient) {
    DebuggingServer server;
    test::EngineFixture fixture(makeTinyApp("log One\n"), nullptr, {.developmentServer = server.getUrl(), .processPlugins = withTiny().processPlugins});
    ASSERT_TRUE(fixture.frameUntil([&] { return !server.find("response", "setBreakpoints").empty(); }));
    EXPECT_EQ(server.find("response", "setBreakpoints").front().at("body").at("breakpoints").at(0).at("line"), 2);

    server.push("source/tiny/main.tiny", "log One\nlog Two\n");
    ASSERT_TRUE(fixture.frameUntil([&] { return getCounts(fixture.engine()).reloads == 1; }));

    const std::vector<Json> stopped = server.find("event", "stopped");
    ASSERT_EQ(stopped.size(), 1U);
    EXPECT_EQ(stopped.front().at("body").at("line"), 2);
    EXPECT_EQ(getCounts(fixture.engine()).halts, 1U);
    EXPECT_EQ(getCounts(fixture.engine()).lines, 3U);

    // The app goes on as soon as it hears the client, and its answer travels meanwhile.
    ASSERT_TRUE(fixture.frameUntil([&] { return !server.find("response", "continue").empty(); }));
    ASSERT_EQ(server.find("response", "continue").size(), 1U);
    EXPECT_TRUE(server.find("response", "continue").front().at("success").get<bool>());
    EXPECT_FALSE(fixture.engine().isHalted());
}

// The editor waits for the answer of every request, so a runtime without a debugger refuses each one with the reason.
TEST_F(ApplicationsTest, TellsTheDebuggerClientThatTheRuntimeOfTheAppHasNoDebugger) {
    DebuggingServer server;
    test::EngineFixture fixture({{"haylen.json", R"({"kind": "quiet"})"}, {"source/quiet/main.quiet", "Hush."}}, nullptr, {.developmentServer = server.getUrl(), .processPlugins = [](PluginSet& set) { set.add(std::make_unique<QuietPlugin>()); }});
    ASSERT_TRUE(fixture.frameUntil([&] { return !server.find("response", "setBreakpoints").empty(); }));
    const Json answer = server.find("response", "setBreakpoints").front();
    EXPECT_FALSE(answer.at("success").get<bool>());
    EXPECT_EQ(answer.at("request_seq"), 1);
    EXPECT_EQ(answer.at("message"), "The runtime of the app has no debugger.");
}

TEST_F(ApplicationsTest, ShowsWhyAnAppOfAnotherRuntimeDoesNotStart) {
    // clang-format off
    const auto shown = [](test::EngineFixture fixture) {
        fixture.frames(2);
        const AppError* const error = fixture.engine().getError();
        return error == nullptr ? std::string() : error->getMessage();
    };
    // clang-format on

    // The entry of the app fails, the app lacks every file that its kind starts from and no runtime of the process runs its kind.
    EXPECT_NE(shown({makeTinyApp("log Starting\nfail The tiny app broke on purpose.\n"), nullptr, withTiny()}).find("The tiny app broke on purpose."), std::string::npos);
    EXPECT_NE(shown({{{"haylen.json", R"({"kind": "tiny"})"}}, nullptr, withTiny()}).find("\"source/tiny/main.tiny\" or \"source/tiny/main.tinyc\""), std::string::npos);
    EXPECT_NE(shown(test::EngineFixture({{"haylen.json", R"({"kind": "basic"})"}})).find("\"basic\""), std::string::npos);
}

} // namespace haylen::core
