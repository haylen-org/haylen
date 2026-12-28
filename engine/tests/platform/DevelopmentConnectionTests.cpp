#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/core/Log.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "platform/ConsoleRelay.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLoop.hpp"
#include "support/LogListener.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/PushingServer.hpp"

namespace haylen::platform {

// A line of the console that the server sends just before the session ends, such as the session of a launched app that quits in the frame the line arrives, never answers into the connection that is gone.
TEST(DevelopmentConnectionTest, WithdrawsTheConsoleLinesOfASessionThatEnds) {
    test::PushingServer server;
    test::EngineFixture fixture;
    ConsoleRelay& relay = Process::getCurrent().getConsoleRelay();
    static_cast<void>(relay.take());
    static_cast<void>(relay.takeCommandRequests());

    // The batch of files follows the messages of the console, so its changes tell that they arrived.
    auto session = std::make_unique<DevelopmentSession>(Player::getKernel(), relay, false, std::nullopt, server.getUrl());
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
    test::LogListener listener([&warnings](core::Log::Level, std::string_view line) {
        warnings += line.find("The development server is out of reach") != std::string_view::npos ? 1 : 0;
    });
    // clang-format on

    test::EngineFixture fixture;
    ConsoleRelay& relay = Process::getCurrent().getConsoleRelay();
    DevelopmentSession session(Player::getKernel(), relay, false, std::nullopt, server.getUrl("ws", "/haylen/development?token=test"));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (attempts < 3 && std::chrono::steady_clock::now() < deadline) {
        session.pump();
        test::EventLoop::yield();
    }

    // The third attempt starts only once the first two failed.
    ASSERT_GE(attempts.load(), 3);
    EXPECT_EQ(warnings.load(), 1);
}

} // namespace haylen::platform
