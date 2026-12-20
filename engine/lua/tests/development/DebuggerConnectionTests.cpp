#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Runtime.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::development {

class DebuggerConnectionTest : public ::testing::Test {
  protected:
    // A development server whose client of the debugger sets a breakpoint as soon as an app says hello, and at every halt sends a batch of files, reads the stack and lets the app go on, the way an editor does through the development server of `haylen app run`.
    class DebuggingServer final {
      public:
        // A server that holds each halt for a while before it lets the app go on, so a test sees what runs while the app halts.
        explicit DebuggingServer(std::chrono::milliseconds haltHold = {}) : hold(haltHold) {}

        [[nodiscard]] std::string getUrl() const {
            return server.getUrl("ws", "/haylen/development?token=test");
        }

        // The messages of the debugger that reached the server, of the type `response` or `event`, with the command or the event of the name.
        [[nodiscard]] std::vector<haylen::core::Json> find(const std::string& type, const std::string& name) {
            const std::scoped_lock lock(mutex);
            std::vector<haylen::core::Json> found;
            for (const haylen::core::Json& message : debugMessages) {
                if (message.value("type", "") == type && message.value(type == "event" ? "event" : "command", "") == name) {
                    found.push_back(message);
                }
            }

            return found;
        }

        // Whether the app reported that it reloaded the module of the path in place.
        [[nodiscard]] bool hasReloaded(const std::string& path) {
            const std::scoped_lock lock(mutex);
            // clang-format off
            return std::ranges::any_of(reports, [&path](const haylen::core::Json& report) {
                const haylen::core::Json modules = report.value("modules", haylen::core::Json::array());
                return std::find(modules.begin(), modules.end(), haylen::core::Json(path)) != modules.end();
            });
            // clang-format on
        }

        // Sends a batch with one file to the app that is connected, as a save on the machine of the developer does.
        void push(const std::string& path, const std::string& content) {
            const std::scoped_lock lock(mutex);
            if (connected != nullptr) {
                sendBatch(*connected, path, content);
            }
        }

      private:
        using Opcode = test::LoopbackWebSocket::Opcode;

        // A connection that stays silent past the wait of the peer ends, and the test checks what arrived before it. The app closes its connection when its development session ends.
        void serve(test::LoopbackPeer& peer) {
            test::LoopbackWebSocket socket(peer);
            const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
            if (!request || !socket.accept(*request)) {
                return;
            }

            while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
                if (frame->opcode == Opcode::Close) {
                    break;
                }

                receive(socket, haylen::core::Json::parse(frame->payload));
            }

            leave(socket);
        }

        static void sendText(test::LoopbackWebSocket& socket, const haylen::core::Json& message) {
            socket.send(Opcode::Text, message.dump());
        }

        void sendRequest(test::LoopbackWebSocket& socket, const std::string& command, haylen::core::Json arguments = haylen::core::Json::object()) {
            sendText(socket, {{"type", "debug"}, {"message", {{"seq", ++sequence}, {"type", "request"}, {"command", command}, {"arguments", std::move(arguments)}}}});
        }

        void sendBatch(test::LoopbackWebSocket& socket, const std::string& path, const std::string& content) {
            sendText(socket, {{"type", "files"}, {"session", "run"}, {"revision", ++revision}, {"files", {{{"path", path}, {"size", content.size()}}}}, {"removed", haylen::core::Json::array()}});
            socket.send(Opcode::Binary, content);
        }

        void receive(test::LoopbackWebSocket& socket, const haylen::core::Json& message) {
            const std::scoped_lock lock(mutex);
            const std::string type = message.value("type", "");
            if (type == "hello") {
                connected = &socket;
                sendRequest(socket, "initialize", {{"adapterID", "haylen"}});
                sendRequest(socket, "attach");
                sendRequest(socket, "setBreakpoints", {{"source", {{"path", "source/mod.lua"}}}, {"breakpoints", {{{"line", 3}}}}});
                return;
            }

            if (type == "report") {
                reports.push_back(message);
                return;
            }

            if (type != "debug") {
                return;
            }

            const haylen::core::Json& debug = message.at("message");
            debugMessages.push_back(debug);

            if (debug.value("event", "") == "stopped") {
                sendBatch(socket, "content/data.json", R"({"level": 9})");
                sendRequest(socket, "stackTrace", {{"threadId", 1}});
            } else if (debug.value("command", "") == "stackTrace") {
                std::this_thread::sleep_for(hold);
                sendRequest(socket, "continue", {{"threadId", 1}});
            }
        }

        void leave(const test::LoopbackWebSocket& socket) {
            const std::scoped_lock lock(mutex);
            if (connected == &socket) {
                connected = nullptr;
            }
        }

        std::chrono::milliseconds hold;
        std::mutex mutex;
        std::vector<haylen::core::Json> debugMessages;
        std::vector<haylen::core::Json> reports;
        test::LoopbackWebSocket* connected = nullptr;
        int sequence = 0;
        int revision = 0;
        test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
    };
};

// The client of the debugger reaches the app through the development connection, which still carries its requests while the app halts and holds everything else for after the halt, and the breakpoints of the development session outlive restarts and reloads of the app.
TEST_F(DebuggerConnectionTest, HaltsThroughTheDevelopmentServerAcrossRestartsAndReloads) {
    DebuggingServer server;
    test::LuaFixture fixture({{"source/mod.lua", "local M = {}\nfunction M.run()\n    local value = 7\n    return value\nend\nreturn M\n"}, {"content/data.json", R"({"level": 1})"}}, nullptr, {.developmentServer = server.getUrl()});
    ASSERT_TRUE(fixture.frameUntil([&] { return !server.find("response", "setBreakpoints").empty(); }));
    // clang-format off
    const auto run = [&fixture] {
        try {
            lua::Runtime::runChunk(fixture.lua(), "result = require('mod').run()", "=test");
        } catch (const haylen::core::AppError& error) {
            ADD_FAILURE() << error.what();
        }
    };
    // clang-format on

    run();
    ASSERT_EQ(server.find("event", "stopped").size(), 1U);
    const haylen::core::Json frame = server.find("response", "stackTrace").front().at("body").at("stackFrames").at(0);
    EXPECT_EQ(frame.at("source").at("path"), "source/mod.lua");
    EXPECT_EQ(frame.at("line"), 3);
    EXPECT_EQ(fixture.lua("return result"), "7");
    EXPECT_EQ(fixture.lua("return require('haylen.assets').json('data.json').level"), "1");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return require('haylen.assets').json('data.json').level") == "9"; }));

    fixture.restart();
    run();
    EXPECT_EQ(server.find("event", "stopped").size(), 2U);

    server.push("source/mod.lua", "local M = {}\nfunction M.run()\n    local value = 8\n    return value\nend\nreturn M\n");
    ASSERT_TRUE(fixture.frameUntil([&] { return server.hasReloaded("source/mod.lua"); }));
    run();
    EXPECT_EQ(server.find("event", "stopped").size(), 3U);
    EXPECT_EQ(fixture.lua("return result"), "8");
}

// The debugger halts inside a callback of the event loop of the engine, here the continuation of a promise that a timer of the loop resolves, and its client still reaches the app through the development connection, whose event loop is its own. No timer, promise or socket of the app runs until the halt ends.
TEST_F(DebuggerConnectionTest, HaltsInsideACallbackOfTheEventLoopOfTheEngine) {
    DebuggingServer server(std::chrono::milliseconds(100));
    // clang-format off
    test::LuaFixture fixture({{"source/mod.lua", "local M = {}\nfunction M.run()\n    local value = 7\n    return value\nend\nreturn M\n"}, {"source/main.lua", R"(
        local async = require('async')
        local timer = require('haylen.timer')
        ticks = 0
        timer.every(0.001, function() ticks = ticks + 1 end)
        async.spawn(function()
            while true do
                async.sleep(1):await()
                ticks = ticks + 1
            end
        end)
        async.spawn(function()
            while not armed do
                async.sleep(1):await()
            end
            local before = ticks
            result = require('mod').run()
            during = ticks - before
        end)
    )"}}, nullptr, {.developmentServer = server.getUrl()});
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return !server.find("response", "setBreakpoints").empty(); }));
    EXPECT_EQ(fixture.lua("armed = true\nreturn armed"), "true");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return result") == "7"; }));
    EXPECT_EQ(server.find("event", "stopped").size(), 1U);
    EXPECT_EQ(server.find("response", "stackTrace").size(), 1U);
    EXPECT_EQ(fixture.lua("return during"), "0");
}

} // namespace haylen::lua::development
