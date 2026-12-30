#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include "haylen/net/WebSocket.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "net/WebSocketFixture.hpp"
#include "net/WebSocketTransport.hpp"
#include "support/ContractFailure.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"

namespace haylen::net {

class WebSocketTest : public WebSocketFixture {
  protected:
    // Checks that a socket whose server says nothing loses its connection after the seconds and not before.
    void expectLostAfter(float keepAlive, int seconds);

    // Accepts connections and never answers, like a server that hangs, and records whether a client sent something and whether it hung up.
    class SilentServer final {
      public:
        [[nodiscard]] std::string getUrl(const std::string& scheme) const {
            return server.getUrl(scheme);
        }
        [[nodiscard]] bool hasReceived() const noexcept {
            return received;
        }
        [[nodiscard]] bool hasHungUp() const noexcept {
            return hungUp;
        }

      private:
        void serve(test::LoopbackPeer& peer) {
            while (peer.read()) {
                received = true;
            }

            hungUp = peer.hasEnded();
        }

        std::atomic<bool> received = false;
        std::atomic<bool> hungUp = false;
        test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
    };

    // Answers connections the way a broken server does: with the status line of an HTTP error, as a server that speaks no TLS, with a reset once the client sent its request, as a server that crashes, or with an upgrade and then half a frame before it hangs up, as a server that crashes while it writes.
    class RawServer final {
      public:
        enum class Behavior : std::uint8_t {
            PlainText,
            Reset,
            BrokenFrame,
        };

        explicit RawServer(Behavior answer) : behavior(answer) {}

        [[nodiscard]] std::string getUrl(const std::string& scheme) const {
            return server.getUrl(scheme);
        }

      private:
        static constexpr std::size_t kRequestStart = 4;

        // The plain answer ends the stream of the server, since a TLS client may read it as the start of a longer record and wait for the rest, and then reads until the client hangs up. The reset reads only the start of the request and closes with the rest unread, which resets the connection while the client waits for the answer. Half a frame announces five bytes and carries two.
        void serve(test::LoopbackPeer& peer) const {
            switch (behavior) {
            case Behavior::PlainText:
                peer.write("HTTP/1.1 400 Bad Request\r\n\r\n");
                peer.shutdownSend();
                while (peer.read()) {}

                break;
            case Behavior::Reset:
                std::ignore = peer.read(kRequestStart);
                peer.close();
                break;
            case Behavior::BrokenFrame: {
                test::LoopbackWebSocket socket(peer);
                const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
                if (request && socket.accept(*request)) {
                    peer.write("\x81\x05he");
                }

                break;
            }
            }
        }

        Behavior behavior;
        test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
    };

    // Opens the connection and then reads without a word, like a server behind a network that the phone left, and records whether the client said goodbye before it hung up.
    class FrozenServer final {
      public:
        [[nodiscard]] std::string getUrl() const {
            return server.getUrl("ws");
        }
        [[nodiscard]] bool hasHungUp() const noexcept {
            return hungUp;
        }
        [[nodiscard]] bool heardGoodbye() const noexcept {
            return goodbye;
        }

      private:
        void serve(test::LoopbackPeer& peer) {
            test::LoopbackWebSocket socket(peer);
            const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
            if (!request || !socket.accept(*request)) {
                return;
            }

            while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
                goodbye = goodbye || frame->opcode == test::LoopbackWebSocket::Opcode::Close;
            }

            hungUp = true;
        }

        std::atomic<bool> goodbye = false;
        std::atomic<bool> hungUp = false;
        test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
    };

    // Waits for the first message of a client and then sends it a few large binary messages before it reads anything more, while the client still sends, the way two sides that both stream do, and finally reports what the client sent.
    class FloodServer final {
      public:
        // What follows the first message is more than the buffers of both ends of a connection hold together on any system, which reach 10 MB on Linux, so each side has bytes left to write while the other one writes.
        static constexpr int kMessages = 13;
        static constexpr int kMessageSize = 1024 * 1024;

        [[nodiscard]] std::string getUrl() const {
            return server.getUrl("ws", "/flood");
        }

      private:
        static void serve(test::LoopbackPeer& peer) {
            test::LoopbackWebSocket socket(peer);
            const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
            if (!request || !socket.accept(*request)) {
                return;
            }

            std::size_t received = 0;
            std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive();
            if (!frame) {
                return;
            }

            received += frame->payload.size();
            const std::string flood(kMessageSize, 'f');
            for (int message = 0; message < kMessages; ++message) {
                socket.send(test::LoopbackWebSocket::Opcode::Binary, flood);
            }

            while (received < static_cast<std::size_t>(kMessages) * kMessageSize) {
                frame = socket.receive();
                if (!frame) {
                    return;
                }

                received += frame->payload.size();
            }

            socket.send(test::LoopbackWebSocket::Opcode::Text, "received " + std::to_string(received));
            std::ignore = socket.receive();
        }

        test::LoopbackServer server{[](test::LoopbackPeer& peer) { serve(peer); }};
    };
};

TEST_F(WebSocketTest, ExchangesMessagesAndCloses) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl(), {.protocols = {"chat", "json"}});
    EXPECT_EQ(socket.getState(), WebSocket::State::Connecting);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send("early"); }), "notOpen");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.ping(); }), "notOpen");

    std::vector<std::string> received;
    int closedCode = 0;
    std::string closedReason;
    socket.received.connect([&received](std::string_view data, bool binary) { received.push_back((binary ? "binary " : "text ") + std::string(data)); });
    // clang-format off
    socket.closed.connect([&](int code, std::string_view reason) {
        closedCode = code;
        closedReason = reason;
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    EXPECT_EQ(socket.getProtocol(), "chat");

    socket.send("hello");
    const std::vector<std::uint8_t> bytes{0, 1, 2, 255};
    socket.sendBinary(bytes);
    socket.send("fragments");
    socket.send("ping-me");
    ASSERT_TRUE(pumpUntil(socket, [&] { return received.size() == 4; }));
    EXPECT_EQ(received[0], "text hello");
    EXPECT_EQ(received[1], "binary " + std::string("\0\1\2\xFF", 4));
    EXPECT_EQ(received[2], "text hello");
    EXPECT_EQ(received[3], "text pong beat");

    // A ping comes back as a pong with the same payload.
    std::vector<std::string> pongs;
    socket.ponged.connect([&pongs](std::string_view payload) { pongs.emplace_back(payload); });
    socket.ping("heartbeat");
    socket.ping();
    ASSERT_TRUE(pumpUntil(socket, [&] { return pongs.size() == 2; }));
    EXPECT_EQ(pongs, std::vector<std::string>({"heartbeat", ""}));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.ping(std::string(126, 'x')); }), "tooLarge");

    socket.close(1000, "done");
    EXPECT_EQ(socket.getState(), WebSocket::State::Closing);
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(closedCode, 1000);
    EXPECT_TRUE(socket.received.empty()) << "A closed socket drops its listeners.";
    socket.close();
}

TEST_F(WebSocketTest, ReportsServerClosesAndFailures) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl());
    int closedCode = 0;
    std::string closedReason;
    // clang-format off
    socket.closed.connect([&](int code, std::string_view reason) {
        closedCode = code;
        closedReason = reason;
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    EXPECT_EQ(socket.getProtocol(), "");
    socket.send("bye");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(closedCode, 4001);
    EXPECT_EQ(closedReason, "server bye");

    // A port without a server fails, and the socket still closes.
    WebSocket missing(jobs, refusedUrl());
    std::string failure;
    missing.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    missing.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    ASSERT_TRUE(pumpUntil(missing, [&] { return missing.getState() == WebSocket::State::Closed; }));
    EXPECT_FALSE(failure.empty());
    EXPECT_EQ(closedCode, 1006);

    EXPECT_THROW(WebSocket(jobs, "http://127.0.0.1"), std::invalid_argument);
    EXPECT_THROW(missing.close(1234), std::invalid_argument);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { missing.close(1000, std::string(124, 'x')); }), "tooLarge");
    EXPECT_EQ(WebSocket::stateName(WebSocket::State::Closing), "closing");
}

TEST_F(WebSocketTest, ExplainsWhyAConnectionFailed) {
    const std::string url = refusedUrl();
    WebSocket refused(jobs, url);
    std::string failure;
    refused.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    ASSERT_TRUE(pumpUntil(refused, [&] { return refused.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(failure, "The WebSocket connection to \"" + url + "\" failed. The connection to " + url.substr(std::string_view("ws://").size()) + " was refused.");

    WebSocket unknown(jobs, "ws://no-such-host.invalid/lobby");
    unknown.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    ASSERT_TRUE(pumpUntil(unknown, [&] { return unknown.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(failure, "The WebSocket connection to \"ws://no-such-host.invalid/lobby\" failed. The host \"no-such-host.invalid\" could not be resolved.");

    const EchoServer server;
    const std::string refusing = server.getUrl("/refuse");
    WebSocket forbidden(jobs, refusing);
    forbidden.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    ASSERT_TRUE(pumpUntil(forbidden, [&] { return forbidden.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(failure, "The WebSocket connection to \"" + refusing + "\" failed. The server did not accept the WebSocket and answered \"403 Forbidden\".");

    const RawServer crashing(RawServer::Behavior::Reset);
    WebSocket abandoned(jobs, crashing.getUrl("ws"));
    abandoned.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    ASSERT_TRUE(pumpUntil(abandoned, [&] { return abandoned.getState() == WebSocket::State::Closed; }));
    EXPECT_TRUE(failure.starts_with("The WebSocket connection to \"" + crashing.getUrl("ws") + "\" failed. The receive from 127.0.0.1:")) << failure;
}

// Every attempt of a socket that reconnects fails its TLS handshake with a server that speaks no TLS, and the second attempt shares the TLS context of the first.
TEST_F(WebSocketTest, ExplainsFailedTlsHandshakes) {
    const RawServer server(RawServer::Behavior::PlainText);
    const std::string url = server.getUrl("wss");
    WebSocket socket(jobs, url, {.reconnect = {.enabled = true, .initialDelay = 0.0F, .maxAttempts = 1}});
    std::vector<std::string> failures;
    int closedCode = 0;
    socket.failed.connect([&failures](const Failure& reason) { failures.emplace_back(reason.message); });
    socket.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));

    ASSERT_EQ(failures.size(), 2U);

    for (const std::string& failure : failures) {
        EXPECT_TRUE(failure.starts_with("The WebSocket connection to \"" + url + "\" failed. The TLS handshake with 127.0.0.1 failed")) << failure;
        EXPECT_TRUE(failure.ends_with(".")) << failure;
    }

    EXPECT_EQ(closedCode, 1006);
}

TEST_F(WebSocketTest, ReportsAnAbnormalCloseWhenTheServerHangsUp) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl());
    int closedCode = 0;
    std::string closedReason = "unset";
    // clang-format off
    socket.closed.connect([&](int code, std::string_view reason) {
        closedCode = code;
        closedReason = reason;
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    socket.send("drop");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(closedCode, 1006);
    EXPECT_EQ(closedReason, "");
}

// A server that accepted the WebSocket and then broke off a frame did accept it, so the socket opened before it failed.
TEST_F(WebSocketTest, ExplainsFramesThatEndEarly) {
    const RawServer server(RawServer::Behavior::BrokenFrame);
    const std::string url = server.getUrl("ws");
    WebSocket socket(jobs, url);
    bool opened = false;
    std::string failure;
    int closedCode = 0;
    socket.opened.connect([&opened] { opened = true; });
    socket.failed.connect([&failure](const Failure& reason) { failure = reason.message; });
    socket.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_TRUE(opened);
    EXPECT_EQ(failure, "The WebSocket connection to \"" + url + "\" failed. The server closed the connection in the middle of a message.");
    EXPECT_EQ(closedCode, 1006);
}

// A transport gives up a TLS handshake that never finishes at its own deadline, while nothing pumps the socket.
TEST_F(WebSocketTest, TransportsEndTlsHandshakesAtTheirDeadline) {
    const SilentServer server;
    std::mutex mutex;
    std::vector<WebSocketTransport::Event> events;
    // clang-format off
    const std::unique_ptr<WebSocketTransport> transport = WebSocketTransport::open(jobs.getScheduler(), platform::WebSocketsClient(), server.getUrl("wss"), {}, 1024, 0.3F, [&](WebSocketTransport::Event event) {
        const std::scoped_lock lock(mutex);
        events.push_back(std::move(event));
    });
    const auto reported = [&] {
        const std::scoped_lock lock(mutex);
        return events.size() == 2;
    };
    // clang-format on
    ASSERT_TRUE(waitUntil(reported, std::chrono::seconds(3)));

    const std::scoped_lock lock(mutex);
    EXPECT_EQ(events[0].kind, WebSocketTransport::Event::Kind::Failed);
    EXPECT_EQ(events[0].text, "The WebSocket connection to \"" + server.getUrl("wss") + "\" failed. The TLS handshake with 127.0.0.1 did not finish within 300 ms.");
    EXPECT_EQ(events[1].kind, WebSocketTransport::Event::Kind::Closed);
    EXPECT_EQ(events[1].code, 1006);
}

TEST_F(WebSocketTest, TimesOutAttemptsThatNeverOpen) {
    SilentServer server;
    WebSocket socket(jobs, server.getUrl("ws"), {.connectTimeout = 0.3F});
    std::string failure;
    int closedCode = 0;
    // clang-format off
    socket.failed.connect([&failure](const Failure& reason) {
        failure = reason.message;
        EXPECT_EQ(reason.code, Failure::Code::Timeout);
    });
    // clang-format on
    socket.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    const auto started = std::chrono::steady_clock::now();
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(3));
    EXPECT_EQ(failure, "The WebSocket connection to \"" + server.getUrl("ws") + "\" did not open within 0.3 seconds.");
    EXPECT_EQ(closedCode, 1006);
    EXPECT_THROW(WebSocket(jobs, server.getUrl("ws"), {.connectTimeout = 0.0F}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl("ws"), {.connectTimeout = std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl("ws"), {.connectTimeout = 3601.0F}), std::invalid_argument);
}

// A system that gathers small messages holds the second one back until the server acknowledged the first, which a server without an answer yet does late. The server tells how long it waited for the second message, since the sleep between the polls of the test may last longer than that.
TEST_F(WebSocketTest, SendsASmallMessageWithoutWaitingForTheOneBefore) {
    // clang-format off
    const test::LoopbackServer server([](test::LoopbackPeer& peer) {
        test::LoopbackWebSocket socket(peer);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || !socket.accept(*request)) {
            return;
        }

        while (socket.receive()) {
            const auto first = std::chrono::steady_clock::now();
            if (!socket.receive()) {
                return;
            }

            const auto waited = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - first);
            socket.send(test::LoopbackWebSocket::Opcode::Text, std::to_string(waited.count()));
        }
    });
    WebSocket socket(jobs, server.getUrl("ws"));
    std::vector<std::chrono::microseconds> waits;
    socket.received.connect([&waits](std::string_view microseconds, bool) {
        waits.emplace_back(std::stoll(std::string(microseconds)));
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));

    // A system acknowledges the first messages of a connection at once, so the later rounds alone tell.
    constexpr std::size_t kRounds = 40;
    constexpr std::ptrdiff_t kToldRounds = 15;
    for (std::size_t round = 1; round <= kRounds; ++round) {
        socket.send("move");
        socket.send("jump");
        ASSERT_TRUE(pumpUntil(socket, [&] { return waits.size() == round; }));
    }

    EXPECT_LT(*std::min_element(waits.end() - kToldRounds, waits.end()), std::chrono::milliseconds(20));
}

// A phone that changes its network leaves a connection that nothing ends, which the socket finds by a ping that stays without an answer, and then it connects again.
TEST_F(WebSocketTest, FindsAConnectionThatDiedInSilence) {
    struct Case {
        float keepAlive;
        int lostAfter;
    };

    for (const Case& given : {Case{.keepAlive = 5.0F, .lostAfter = 10}, Case{.keepAlive = WebSocket::Options{}.keepAlive, .lostAfter = 15}, Case{.keepAlive = 30.0F, .lostAfter = 35}}) {
        SCOPED_TRACE(given.keepAlive);
        expectLostAfter(given.keepAlive, given.lostAfter);
    }
}

void WebSocketTest::expectLostAfter(float keepAlive, int seconds) {
    const FrozenServer server;
    double now = 0.0;
    WebSocket socket(jobs, server.getUrl(), {.keepAlive = keepAlive, .reconnect = {.enabled = true}, .clock = [&now] { return now; }});
    std::vector<int> ends;
    std::string failure;
    socket.disconnected.connect([&ends](int code, std::string_view) { ends.push_back(code); });
    // clang-format off
    socket.failed.connect([&failure](const Failure& reason) {
        failure = reason.message;
        EXPECT_EQ(reason.code, Failure::Code::Timeout);
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));

    // The hours that a halted app sleeps count as one second.
    now += 7200.0;
    socket.pump();
    for (int second = 2; second < seconds; ++second) {
        now += 1.0;
        socket.pump();
    }

    EXPECT_EQ(socket.getState(), WebSocket::State::Open);
    EXPECT_TRUE(ends.empty());

    now += 1.0;
    socket.pump();
    EXPECT_EQ(socket.getState(), WebSocket::State::Reconnecting);
    EXPECT_EQ(ends, std::vector<int>{1006});
    EXPECT_NE(failure.find(std::format("did not answer for {} seconds", seconds)), std::string::npos) << failure;

    // A goodbye that the network delivers late would tell the server that the client left on purpose, so its player could not come back.
    ASSERT_TRUE(pumpUntil(socket, [&server] { return server.hasHungUp(); }));
    EXPECT_FALSE(server.heardGoodbye());
}

TEST_F(WebSocketTest, KeepsAQuietConnectionWhoseServerAnswers) {
    const EchoServer server;
    double now = 0.0;
    WebSocket socket(jobs, server.getUrl(), {.keepAlive = 5.0F, .clock = [&now] { return now; }});
    int pongs = 0;
    socket.ponged.connect([&pongs](std::string_view) { ++pongs; });
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    for (int round = 0; round < 3; ++round) {
        for (int second = 0; second < 5; ++second) {
            now += 1.0;
            socket.pump();
        }

        // The answer of the server is the only event of the quiet connection, and the app hears nothing of it.
        bool answered = false;
        // clang-format off
        ASSERT_TRUE(waitUntil([&socket, &answered] {
            answered = socket.pump() || answered;
            return answered;
        }));
        // clang-format on
        EXPECT_EQ(socket.getState(), WebSocket::State::Open);
    }

    EXPECT_EQ(pongs, 0);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.keepAlive = -1.0F}), std::invalid_argument);
}

TEST_F(WebSocketTest, GivesUpAnUpgradeRequestWithTheConnectTimeout) {
    const SilentServer server;
    WebSocket socket(jobs, server.getUrl("ws"), {.connectTimeout = 0.3F});
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));

    // The attempt stops waiting for the answer to its upgrade request when the connect timeout runs out.
    EXPECT_TRUE(waitUntil([&] { return server.hasHungUp(); }, std::chrono::seconds(3)));
}

TEST_F(WebSocketTest, ASocketClosedWhileConnectingNeverOpens) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl());
    bool opened = false;
    int closedCode = 0;
    socket.opened.connect([&opened] { opened = true; });
    socket.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    socket.close(4000, "changed my mind");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_FALSE(opened);
    EXPECT_NE(closedCode, 0);
    EXPECT_EQ(socket.getProtocol(), "");
}

TEST_F(WebSocketTest, CountsTheBytesThatWaitToBeWritten) {
    const EchoServer server;
    // An echo would wait for a pump once it fills what the socket holds for its app, and the server would stop reading with it.
    WebSocket socket(jobs, server.getUrl("/sink"));
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    EXPECT_EQ(socket.getBufferedAmount(), 0U);

    const std::string chunk(std::size_t{64} * 1024, 'c');
    const std::size_t total = 8 * chunk.size();
    for (int index = 0; index < 8; ++index) {
        socket.send(chunk);
    }

    EXPECT_EQ(socket.getBufferedAmount(), total);

    // The connection writes on its own thread, and what it wrote leaves the count only when the socket pumps, as in browsers, however fast the network takes it.
    ASSERT_TRUE(waitUntil([&] { return server.getReceivedBytes() == total; }));
    EXPECT_EQ(socket.getBufferedAmount(), total);
    socket.send("one more");
    EXPECT_EQ(socket.getBufferedAmount(), total + 8);

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getBufferedAmount() == 0 && server.getReceivedBytes() == total + 8; }));
    socket.close();
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(socket.getBufferedAmount(), 0U);
}

// A message larger than what the socket reads ahead of the app, such as a level that a server sends, arrives whole.
TEST_F(WebSocketTest, ReceivesAMessageLargerThanWhatItReadsAhead) {
    const EchoServer server;
    const std::string level(std::size_t{12} * 1024 * 1024, 'l');
    WebSocket socket(jobs, server.getUrl(), {.maxMessageSize = level.size()});
    std::string echoed;
    socket.received.connect([&echoed](std::string_view data, bool) { echoed = data; });
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    socket.send(level);
    ASSERT_TRUE(pumpUntil(socket, [&] { return !echoed.empty(); }));
    EXPECT_TRUE(echoed == level);
}

TEST_F(WebSocketTest, KeepsReadingWhileItWaitsToWrite) {
    const FloodServer server;
    WebSocket socket(jobs, server.getUrl(), {.maxMessageSize = FloodServer::kMessageSize});
    int floods = 0;
    std::string report;
    // clang-format off
    socket.received.connect([&](std::string_view data, bool binary) {
        if (binary) {
            ++floods;
        } else {
            report = data;
        }
    });
    // clang-format on
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    const std::vector<std::uint8_t> message(FloodServer::kMessageSize, 'm');
    for (int index = 0; index < FloodServer::kMessages; ++index) {
        socket.sendBinary(message);
    }

    ASSERT_TRUE(pumpUntil(socket, [&] { return !report.empty(); })) << "Both sides waited for the other to read.";
    EXPECT_EQ(floods, FloodServer::kMessages);
    EXPECT_EQ(report, "received " + std::to_string(static_cast<std::size_t>(FloodServer::kMessages) * FloodServer::kMessageSize));
}

TEST_F(WebSocketTest, DisconnectListenersSeeTheStateThatFollows) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl(), {.reconnect = {.enabled = true}});
    std::string seen;
    int closedCode = 0;
    // clang-format off
    socket.disconnected.connect([&](int, std::string_view) {
        seen = WebSocket::stateName(socket.getState());
        EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send("late"); }), "notOpen");
        EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.sendBinary({}); }), "notOpen");
        EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.ping(); }), "notOpen");
        socket.close(4000, "leaving");
    });
    // clang-format on
    socket.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    socket.send("bye");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(seen, "reconnecting");
    EXPECT_EQ(closedCode, 4000) << "The close of the listener ends the socket instead of the next attempt.";
    EXPECT_EQ(socket.getAttempt(), 0);
}

TEST_F(WebSocketTest, RefusesMessagesLargerThanTheLimit) {
    const EchoServer server;

    // The message `hello` comes back in one frame, `fragments` grows past the limit with its second frame, and the long message is larger than any frame the socket reads.
    for (const std::string& request : {std::string("hello"), std::string("fragments"), std::string(200, 'x')}) {
        WebSocket socket(jobs, server.getUrl(), {.maxMessageSize = 4});
        std::vector<std::string> received;
        std::string failure;
        Failure::Code code = Failure::Code::Failed;
        int closedCode = 0;
        socket.received.connect([&received](std::string_view data, bool) { received.emplace_back(data); });
        // clang-format off
        socket.failed.connect([&failure, &code](const Failure& reason) {
            failure = reason.message;
            code = reason.code;
        });
        // clang-format on
        socket.closed.connect([&closedCode](int reason, std::string_view) { closedCode = reason; });

        ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
        socket.send("abcd");
        socket.send(request);
        ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
        EXPECT_EQ(received, (std::vector<std::string>{"abcd"}));
        EXPECT_EQ(failure, "The WebSocket connection to \"" + server.getUrl() + "\" failed. The server sent a WebSocket message larger than the maximum of 4 bytes.");
        EXPECT_EQ(code, Failure::Code::TooLarge);
        EXPECT_EQ(closedCode, 1009);
    }

    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.maxMessageSize = 0}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.maxMessageSize = 2147483648U}), std::invalid_argument);
}

TEST_F(WebSocketTest, DestroyingNeverWaitsForAConnectionThatHangs) {
    const SilentServer server;
    auto socket = std::make_unique<WebSocket>(jobs, server.getUrl("ws"));
    ASSERT_TRUE(waitUntil([&] { return server.hasReceived(); })) << "The upgrade request waits for an answer that never comes.";

    const auto start = std::chrono::steady_clock::now();
    socket.reset();
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::milliseconds(100));
}

TEST_F(WebSocketTest, AbandonsATlsHandshakeAtOnce) {
    const SilentServer server;
    auto socket = std::make_unique<WebSocket>(jobs, server.getUrl("wss"));
    ASSERT_TRUE(waitUntil([&] { return server.hasReceived(); })) << "The client hello waits for a server hello that never comes.";

    // The transport leaves the handshake as soon as the socket is gone and closes its connection, long before the handshake would time out.
    socket.reset();
    EXPECT_TRUE(waitUntil([&] { return server.hasHungUp(); }, std::chrono::seconds(2)));
}

TEST_F(WebSocketTest, SleepingConnectionsWakeForTheApp) {
    const EchoServer server;
    WebSocket socket(jobs, server.getUrl());
    std::vector<std::string> received;
    socket.received.connect([&received](std::string_view data, bool) { received.emplace_back(data); });
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));

    // The event loop watches the socket only while it has something to do, so a send after a quiet moment goes out at once.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const auto start = std::chrono::steady_clock::now();
    socket.send("awake");
    ASSERT_TRUE(pumpUntil(socket, [&] { return received.size() == 1; }));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(1));
    socket.close();
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
}

TEST_F(WebSocketTest, BacksOffBetweenReconnectAttempts) {
    const WebSocket::Reconnect backoff{.enabled = true, .initialDelay = 1.0F, .maxDelay = 4.0F, .multiplier = 2.0F, .jitter = 0.0F, .maxAttempts = 3};
    EXPECT_EQ(WebSocket::getBackoff(backoff, 1), 1.0F);
    EXPECT_EQ(WebSocket::getBackoff(backoff, 2), 2.0F);
    EXPECT_EQ(WebSocket::getBackoff(backoff, 3), 4.0F);
    EXPECT_EQ(WebSocket::getBackoff(backoff, 9), 4.0F);

    // The fake clock decides when each attempt starts, and every attempt fails because nothing listens.
    double now = 0.0;
    WebSocket socket(jobs, refusedUrl(), {.reconnect = backoff, .clock = [&now] { return now; }});
    std::vector<std::string> log;
    int failures = 0;
    socket.failed.connect([&failures](const Failure&) { ++failures; });
    socket.reconnecting.connect([&log](int attempt, float delay) { log.push_back("reconnecting " + std::to_string(attempt) + " after " + std::to_string(static_cast<int>(delay))); });
    socket.closed.connect([&log](int code, std::string_view) { log.push_back("closed " + std::to_string(code)); });
    socket.disconnected.connect([&log](int, std::string_view) { log.push_back("disconnected"); });

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Reconnecting; }));
    EXPECT_EQ(socket.getAttempt(), 1);
    now = 0.9;
    socket.pump();
    EXPECT_EQ(socket.getState(), WebSocket::State::Reconnecting) << "The first attempt waits a whole second.";
    now = 1.0;
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getAttempt() == 2; }));
    now = 3.0;
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getAttempt() == 3; }));
    now = 7.0;
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(log, (std::vector<std::string>{"reconnecting 1 after 1", "reconnecting 2 after 2", "reconnecting 3 after 4", "closed 1006"}));
    EXPECT_EQ(failures, 4);
    EXPECT_EQ(WebSocket::stateName(WebSocket::State::Reconnecting), "reconnecting");
}

TEST_F(WebSocketTest, ReconnectsAfterTheServerDropsAndStopsWhenClosed) {
    const EchoServer server;
    double now = 0.0;
    WebSocket socket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .initialDelay = 2.0F, .jitter = 0.5F}, .clock = [&now] { return now; }, .seed = 7});
    std::vector<std::string> log;
    float wait = 0.0F;
    socket.opened.connect([&log] { log.emplace_back("open"); });
    socket.disconnected.connect([&log](int code, std::string_view reason) { log.push_back("disconnected " + std::to_string(code) + " " + std::string(reason)); });
    // clang-format off
    socket.reconnecting.connect([&](int attempt, float delay) {
        log.push_back("reconnecting " + std::to_string(attempt));
        wait = delay;
    });
    // clang-format on
    socket.closed.connect([&log](int code, std::string_view) { log.push_back("closed " + std::to_string(code)); });

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    socket.send("bye");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Reconnecting; }));
    EXPECT_GE(wait, 1.0F) << "Jitter shortens the wait by half at most.";
    EXPECT_LE(wait, 2.0F);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send("early"); }), "notOpen");
    now += static_cast<double>(wait);
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Open; }));
    EXPECT_EQ(socket.getAttempt(), 0);

    socket.close(4000, "done");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == WebSocket::State::Closed; }));
    EXPECT_EQ(log, (std::vector<std::string>{"open", "disconnected 4001 server bye", "reconnecting 1", "open", "disconnected 1000 ", "closed 1000"}));

    // Closing while the socket waits for its next attempt ends it with the code of the app.
    WebSocket waiting(jobs, refusedUrl(), {.reconnect = {.enabled = true, .initialDelay = 60.0F, .maxDelay = 60.0F}, .clock = [&now] { return now; }});
    int closedCode = 0;
    waiting.closed.connect([&closedCode](int code, std::string_view) { closedCode = code; });
    ASSERT_TRUE(pumpUntil(waiting, [&] { return waiting.getState() == WebSocket::State::Reconnecting; }));
    waiting.close(4002, "leaving");
    EXPECT_EQ(waiting.getState(), WebSocket::State::Closing);
    waiting.pump();
    EXPECT_EQ(waiting.getState(), WebSocket::State::Closed);
    EXPECT_EQ(closedCode, 4002);

    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .multiplier = 0.5F}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .initialDelay = 5.0F, .maxDelay = 1.0F}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .jitter = 2.0F}}), std::invalid_argument);

    // Delays that are not numbers would leave the socket waiting forever.
    const float notANumber = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .initialDelay = notANumber}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .maxDelay = notANumber}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .multiplier = notANumber}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .jitter = notANumber}}), std::invalid_argument);
    EXPECT_THROW(WebSocket(jobs, server.getUrl(), {.reconnect = {.enabled = true, .maxDelay = std::numeric_limits<float>::infinity()}}), std::invalid_argument);
}

} // namespace haylen::net
