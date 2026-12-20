#pragma once

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <tuple>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/WebSocket.hpp"
#include "support/HttpHead.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"

namespace haylen::net {

// Runs a WebSocket server that echoes on this machine, on an event loop of its own, while the tests poll the event loop of their job system for the client.
class WebSocketFixture : public ::testing::Test {
  protected:
    static constexpr std::chrono::milliseconds kPollBudget{5};

    // Echoes every message, answers pings with pongs and understands a few commands: `fragments` answers in two frames, `ping-me` pings the client and reports its pong, `bye` closes from the server side and `drop` hangs up without a close frame. The path `/refuse` answers the upgrade request with 403 instead, and the path `/sink` reads every message and answers none.
    class EchoServer final {
      public:
        EchoServer() : server([counter = received](test::LoopbackPeer& peer) { serve(peer, *counter); }) {}

        [[nodiscard]] std::string getUrl(const std::string& path = "/echo") const {
            return server.getUrl("ws", path);
        }

        // Counts the bytes of the payloads of the text and binary frames that the server read.
        [[nodiscard]] std::size_t getReceivedBytes() const noexcept {
            return received->load();
        }

      private:
        using Opcode = test::LoopbackWebSocket::Opcode;

        static void serve(test::LoopbackPeer& peer, std::atomic<std::size_t>& counter) {
            test::LoopbackWebSocket socket(peer);
            const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
            if (!request) {
                return;
            }

            if (request->target == "/refuse") {
                socket.refuse("403 Forbidden");
                return;
            }

            const bool chat = test::HttpHead::findField(request->head, "Sec-WebSocket-Protocol").value_or("").find("chat") != std::string::npos;
            socket.accept(*request, chat ? "chat" : "");
            const bool sink = request->target == "/sink";
            while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
                if (frame->opcode == Opcode::Text || frame->opcode == Opcode::Binary) {
                    counter.fetch_add(frame->payload.size());
                }

                if (frame->opcode == Opcode::Close) {
                    socket.close(1000, "");
                    return;
                }

                if (sink) {
                    continue;
                }

                if (frame->opcode == Opcode::Pong) {
                    socket.send(Opcode::Text, "pong " + frame->payload);
                } else if (frame->opcode == Opcode::Ping) {
                    socket.send(Opcode::Pong, frame->payload);
                } else if (frame->payload == "fragments") {
                    socket.send(Opcode::Text, "hel", false);
                    socket.send(Opcode::Continuation, "lo");
                } else if (frame->payload == "ping-me") {
                    socket.send(Opcode::Ping, "beat");
                } else if (frame->payload == "bye") {
                    socket.close(4001, "server bye");
                    std::ignore = socket.receive();
                    return;
                } else if (frame->payload == "drop") {
                    return;
                } else {
                    socket.send(frame->opcode, frame->payload);
                }
            }
        }

        std::shared_ptr<std::atomic<std::size_t>> received = std::make_shared<std::atomic<std::size_t>>(0);
        test::LoopbackServer server;
    };

    // Polls the event loop and pumps the socket until the condition holds, as the frames of the engine do.
    bool pumpUntil(WebSocket& socket, const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline) {
            std::ignore = jobs.poll(kPollBudget);
            socket.pump();

            if (done()) {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return false;
    }

    // Polls the event loop until the condition holds, so the sockets of the connections go on while nothing pumps a socket.
    bool waitUntil(const std::function<bool()>& done, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (!done() && std::chrono::steady_clock::now() < deadline) {
            std::ignore = jobs.poll(kPollBudget);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return done();
    }

    // Returns an address where nothing listens, so every connection attempt is refused at once.
    static std::string refusedUrl() {
        return "ws://127.0.0.1:" + std::to_string(test::LoopbackServer::findRefusedPort());
    }

    // The job system whose event loop the connections of the tests run on.
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
};

} // namespace haylen::net
