#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "platform/ConsoleRelay.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/Player.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLoop.hpp"
#include "support/LogListener.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::platform {

// A development server that pushes a line of the console, a request for the commands and then one batch to every app that says hello, with a module, an asset and a path outside the package, restarts the app once it reports the batch, as the developer asks with R, and keeps the messages the app sends.
class PushingServer final {
  public:
    [[nodiscard]] std::string getUrl() const {
        return server.getUrl("ws", "/haylen/development?token=test");
    }

    [[nodiscard]] std::vector<haylen::core::Json> getMessages() {
        const std::scoped_lock lock(mutex);
        return messages;
    }

  private:
    using Opcode = test::LoopbackWebSocket::Opcode;

    // The app drops its connection when its development session ends, which ends the handler without a close frame.
    void serve(test::LoopbackPeer& peer) {
        test::LoopbackWebSocket socket(peer);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || !socket.accept(*request)) {
            return;
        }

        while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
            if (frame->opcode == Opcode::Close) {
                return;
            }

            const haylen::core::Json message = haylen::core::Json::parse(frame->payload);
            record(message);

            if (message.at("type") == "hello") {
                push(socket);
            } else if (message.at("type") == "report" && !message.value("restarted", false)) {
                socket.send(Opcode::Text, R"({"type": "restart"})");
            }
        }
    }

    // Messages of the wrong shape come first, and the app drops them without stopping.
    static void push(test::LoopbackWebSocket& socket) {
        for (const std::string_view console : {R"({"type": "console", "id": 1, "line": "help"})", R"({"type": "console", "id": 2, "line": "lua '\\255'"})", R"({"type": "consoleCommands"})"}) {
            socket.send(Opcode::Text, console);
        }

        for (const std::string_view malformed : {R"({"type": 1})", R"({"type": "files", "files": [1]})", R"({"type": "files", "files": [], "removed": [2]})", R"({"type": "files", "files": [], "revision": "one"})", R"({"type": "shaderError", "path": 3})"}) {
            socket.send(Opcode::Text, malformed);
        }

        const std::vector<std::pair<std::string, std::string>> files{{"source/counter.lua", "return {value = 'pushed'}"}, {"content/data.json", R"({"level": 9})"}, {"../secret.lua", "return 'stolen'"}};
        haylen::core::Json listed = haylen::core::Json::array();
        for (const auto& [path, content] : files) {
            listed.push_back({{"path", path}, {"size", content.size()}});
        }

        socket.send(Opcode::Text, haylen::core::Json{{"type", "files"}, {"session", "run"}, {"revision", 1}, {"files", listed}, {"removed", haylen::core::Json::array()}}.dump());
        for (const auto& [path, content] : files) {
            socket.send(Opcode::Binary, content);
        }
    }

    void record(haylen::core::Json message) {
        const std::scoped_lock lock(mutex);
        messages.push_back(std::move(message));
    }

    std::mutex mutex;
    std::vector<haylen::core::Json> messages;
    test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
};

TEST(DevelopmentConnectionTest, AppliesPushedFilesAndRefusesPathsOutsideThePackage) {
    PushingServer server;
    std::vector<std::string> lines;
    std::mutex linesMutex;
    // clang-format off
    test::LogListener listener([&](haylen::core::Log::Level, std::string_view line) {
        const std::scoped_lock lock(linesMutex);
        lines.emplace_back(line);
    });
    // clang-format on

    test::LuaFixture fixture({{"source/counter.lua", "return {value = 'packaged'}"}, {"content/data.json", R"({"level": 1})"}, {"source/main.lua", "counter = require('counter')"}}, nullptr, {.developmentServer = server.getUrl()});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return counter.value") == "pushed"; }));
    EXPECT_EQ(fixture.lua("return require('haylen.assets').json('data.json').level"), "9");
    EXPECT_FALSE(fixture.engine().isRestartRequested());

    // The report of the batch goes back to the server with the session and the revision it answers and its outcome.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "report"; }); }));
    const std::vector<haylen::core::Json> messages = server.getMessages();
    EXPECT_EQ(messages.front().at("type"), "hello");
    EXPECT_EQ(messages.front().at("session"), "");
    EXPECT_EQ(messages.front().at("rules"), (haylen::core::Json{{{"folder", ""}, {"extension", ".lua"}}}));
    const auto report = std::ranges::find_if(messages, [](const haylen::core::Json& message) { return message.at("type") == "report"; });
    ASSERT_NE(report, messages.end());
    EXPECT_EQ(report->at("session"), "run");
    EXPECT_EQ(report->at("revision"), 1);
    EXPECT_EQ(report->at("outcome"), "applied");
    EXPECT_EQ(report->at("modules"), haylen::core::Json::array({"source/counter.lua"}));

    // A console result that holds bytes that are not UTF-8, such as a Lua string of raw bytes, reaches the server as valid JSON with each wrong byte replaced.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "consoleResult" && message.at("id") == 2; }); }));
    const std::vector<haylen::core::Json> results = server.getMessages();
    const auto bytes = std::ranges::find_if(results, [](const haylen::core::Json& message) { return message.at("type") == "consoleResult" && message.at("id") == 2; });
    ASSERT_NE(bytes, results.end());
    EXPECT_TRUE(bytes->at("ok").get<bool>());
    EXPECT_NE(bytes->at("output").get<std::string>().find("\xEF\xBF\xBD"), std::string::npos);

    // The restart that the server asks for restarts the app, which tells the server why.
    ASSERT_TRUE(fixture.frameUntil([&] { return std::ranges::any_of(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "report" && message.value("restarted", false); }); }));
    // The connection belongs to the development session, so the app that starts again keeps it and says hello only once.
    EXPECT_EQ(std::ranges::count_if(server.getMessages(), [](const haylen::core::Json& message) { return message.at("type") == "hello"; }), 1);
    listener.stop();
    const std::scoped_lock lock(linesMutex);
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::string& line) { return line.find("The development server sent the path \"../secret.lua\", which is not a file of the package, so it was refused.") != std::string::npos; }));
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::string& line) { return line.find("The developer restarted the app from the development server.") != std::string::npos; }));
    EXPECT_EQ(std::ranges::count_if(lines, [](const std::string& line) { return line.find("The development server sent a message that this engine does not know.") != std::string::npos; }), 5);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An app that launches another app with the address of a development server, as a runner of apps does, plays that app in development with the files the server sends, and starts again as it ships once that app quits.
TEST(DevelopmentConnectionTest, PlaysALaunchedAppInDevelopmentWithTheServerItNames) {
    PushingServer server;
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.tests"})");
    guest.write("source/counter.lua", "return {value = 'packaged'}");
    // clang-format off
    guest.write("source/main.lua", R"(
        local haylen = require('haylen')
        local preferences = require('haylen.preferences')
        local counter = require('counter')
        require('haylen.scene').push({update = function()
            if counter.value == 'pushed' then
                preferences.set('pushed', true)
                preferences.save()
                haylen.quit()
            end
        end})
    )");
    test::TemporaryDirectory launcher;
    launcher.write("haylen.json", R"({"name": "Launcher", "identifier": "com.haylen.app.tests"})");
    launcher.write("source/main.lua", R"(
        local haylen = require('haylen')
        local preferences = require('haylen.preferences')
        if preferences.get('pushed', false) then
            preferences.remove('pushed')
            preferences.save()
            haylen.quit({status = haylen.launched() and 1 or 7})
        else
            haylen.launch(')" + guest.getPath().generic_string() + "', {developmentServer = '" + server.getUrl() + R"('})
        end
    )");
    // clang-format on

    const test::TemporaryDirectory data;
    EXPECT_EQ(haylen::platform::headless::Player::run({.commandLine = {"haylen-headless", launcher.getPath().string()}, .frames = 600, .dataDirectory = data.getPath()}), 7);
    const std::vector<haylen::core::Json> messages = server.getMessages();
    EXPECT_TRUE(std::ranges::any_of(messages, [](const haylen::core::Json& message) { return message.at("type") == "hello"; }));
}

// An app that runs another app inside it with the address of a development server, as an editor runs the app it edits, plays that app in development with a session of its own, which takes the files the server sends while the app around it plays as it ships.
TEST(DevelopmentConnectionTest, PlaysAnEmbeddedAppInDevelopmentWithTheServerItNames) {
    PushingServer server;
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    guest.write("source/counter.lua", "return {value = 'packaged'}");
    // clang-format off
    guest.write("source/main.lua", R"(
        local embedded = require('haylen.embedded')
        local counter = require('counter')
        require('haylen.scene').push({update = function(self)
            if counter.value == 'pushed' and not self.sent then
                self.sent = true
                embedded.send('counter', {value = counter.value})
            end
        end})
    )");
    // clang-format on

    test::LuaFixture fixture;
    const std::string refused = fixture.lua("return select(2, pcall(require('haylen.embedded').newRuntime, '" + guest.getPath().generic_string() + "', {developmentServer = 'http://192.168.0.10:8000/'}))");
    EXPECT_NE(refused.find("The development server \"http://192.168.0.10:8000/\" is not an address that starts with \"ws://\" or \"wss://\"."), std::string::npos);

    fixture.runLua("app = require('haylen.embedded').newRuntime('" + guest.getPath().generic_string() + "', {developmentServer = '" + server.getUrl() + "'})");
    fixture.runLua("app:on('message', function(name, data) heard = data.value end)");
    fixture.runLua("app:start()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return heard") == "pushed"; }));
    EXPECT_EQ(fixture.engine().getDevelopmentSession(), nullptr);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A line of the console that the server sends just before the session ends, such as the session of a launched app that quits in the frame the line arrives, never answers into the connection that is gone.
TEST(DevelopmentConnectionTest, WithdrawsTheConsoleLinesOfASessionThatEnds) {
    PushingServer server;
    test::EngineFixture fixture;
    haylen::platform::ConsoleRelay& relay = haylen::platform::Process::getCurrent().getConsoleRelay();
    static_cast<void>(relay.take());
    static_cast<void>(relay.takeCommandRequests());

    // The batch of files follows the messages of the console, so its changes tell that they arrived.
    auto session = std::make_unique<haylen::platform::DevelopmentSession>(haylen::platform::Player::getKernel(), relay, false, std::nullopt, server.getUrl());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    bool arrived = false;
    while (!arrived && std::chrono::steady_clock::now() < deadline) {
        session->pump();
        arrived = !session->takeChanges().paths.empty();
        test::EventLoop::yield();
    }

    ASSERT_TRUE(arrived);

    session.reset();
    EXPECT_TRUE(relay.take().empty());
    EXPECT_TRUE(relay.takeCommandRequests().empty());
}

// An app that goes on after its run ended, such as on a phone, tries to connect for as long as it plays, and its log tells once that the server is away.
TEST(DevelopmentConnectionTest, TellsOnceThatTheServerIsAway) {
    std::atomic<int> attempts = 0;
    // clang-format off
    const test::LoopbackServer server([&attempts](test::LoopbackPeer& peer) {
        test::LoopbackWebSocket socket(peer);
        static_cast<void>(socket.readRequest());
        ++attempts;
    });
    std::atomic<int> warnings = 0;
    test::LogListener listener([&warnings](haylen::core::Log::Level, std::string_view line) {
        warnings += line.find("The development server is out of reach") != std::string_view::npos ? 1 : 0;
    });
    // clang-format on

    test::EngineFixture fixture;
    haylen::platform::ConsoleRelay& relay = haylen::platform::Process::getCurrent().getConsoleRelay();
    haylen::platform::DevelopmentSession session(haylen::platform::Player::getKernel(), relay, false, std::nullopt, server.getUrl("ws", "/haylen/development?token=test"));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (attempts < 3 && std::chrono::steady_clock::now() < deadline) {
        session.pump();
        test::EventLoop::yield();
    }

    // The third attempt starts only once the first two failed.
    ASSERT_GE(attempts.load(), 3);
    EXPECT_EQ(warnings.load(), 1);
}

} // namespace haylen::lua::platform
