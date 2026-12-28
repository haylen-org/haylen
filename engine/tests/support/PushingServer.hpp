#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "support/LoopbackPeer.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"

namespace haylen::test {

// A development server that pushes a line of the console, a request for the commands and then one batch to every app that says hello, with a module, an asset and a path outside the package, restarts the app once it reports the batch, as the developer asks with R, and keeps the messages the app sends.
class PushingServer final {
  public:
    [[nodiscard]] std::string getUrl() const {
        return server.getUrl("ws", "/haylen/development?token=test");
    }

    [[nodiscard]] std::vector<core::Json> getMessages() {
        const std::scoped_lock lock(mutex);
        return messages;
    }

  private:
    using Opcode = LoopbackWebSocket::Opcode;

    // The app drops its connection when its development session ends, which ends the handler without a close frame.
    void serve(LoopbackPeer& peer) {
        LoopbackWebSocket socket(peer);
        const std::optional<LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || !socket.accept(*request)) {
            return;
        }

        while (const std::optional<LoopbackWebSocket::Frame> frame = socket.receive()) {
            if (frame->opcode == Opcode::Close) {
                return;
            }

            const core::Json message = core::Json::parse(frame->payload);
            record(message);

            if (message.at("type") == "hello") {
                push(socket);
            } else if (message.at("type") == "report" && !message.value("restarted", false)) {
                socket.send(Opcode::Text, R"({"type": "restart"})");
            }
        }
    }

    // Messages of the wrong shape come first, and the app drops them without stopping.
    static void push(LoopbackWebSocket& socket) {
        for (const std::string_view console : {R"({"type": "console", "id": 1, "line": "help"})", R"({"type": "console", "id": 2, "line": "lua '\\255'"})", R"({"type": "consoleCommands"})"}) {
            socket.send(Opcode::Text, console);
        }

        for (const std::string_view malformed : {R"({"type": 1})", R"({"type": "files", "files": [1]})", R"({"type": "files", "files": [], "removed": [2]})", R"({"type": "files", "files": [], "revision": "one"})", R"({"type": "shaderError", "path": 3})"}) {
            socket.send(Opcode::Text, malformed);
        }

        const std::vector<std::pair<std::string, std::string>> files{{"source/counter.lua", "return {value = 'pushed'}"}, {"content/data.json", R"({"level": 9})"}, {"../secret.lua", "return 'stolen'"}};
        core::Json listed = core::Json::array();
        for (const auto& [path, content] : files) {
            listed.push_back({{"path", path}, {"size", content.size()}});
        }

        socket.send(Opcode::Text, core::Json{{"type", "files"}, {"session", "run"}, {"revision", 1}, {"files", listed}, {"removed", core::Json::array()}}.dump());
        for (const auto& [path, content] : files) {
            socket.send(Opcode::Binary, content);
        }
    }

    void record(core::Json message) {
        const std::scoped_lock lock(mutex);
        messages.push_back(std::move(message));
    }

    std::mutex mutex;
    std::vector<core::Json> messages;
    LoopbackServer server{[this](LoopbackPeer& peer) { serve(peer); }};
};

} // namespace haylen::test
