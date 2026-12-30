#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "net/WebSocketFixture.hpp"
#include "support/EngineFixture.hpp"
#include "support/LoopbackServer.hpp"
#include "support/TestApplication.hpp"

namespace haylen::net {

// An app that redraws on change keeps updating while a WebSocket has bytes that wait to be written, so an upload that sends no faster than the connection carries finishes without another change, and the app rests once nothing waits.
class NetRedrawTest : public WebSocketFixture {
  protected:
    static constexpr std::size_t kChunkSize = 1024 * 1024;
    static constexpr int kChunks = 16;

    // Sends the chunks of an upload from the update of the app, the next one whenever fewer bytes than two chunks wait to be written.
    class Upload final : public core::Plugin {
      public:
        explicit Upload(std::string address) : url(std::move(address)) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.upload");
            definition.setName("Upload");
            definition.hook<&Upload::update>(core::Stages::kUpdate);
        }
        void start(core::Engine& engine) override {
            socket = engine.getService<NetPlugin>().connectWebSocket(url);
        }
        void update(core::Engine&, const StageContext&) {
            if (socket->getState() != WebSocket::State::Open || sent == kChunks || socket->getBufferedAmount() >= 2 * kChunkSize) {
                return;
            }

            socket->send(chunk);
            ++sent;
        }

      private:
        std::string url;
        std::string chunk = std::string(kChunkSize, 'u');
        std::shared_ptr<WebSocket> socket;
        int sent = 0;
    };

    // Runs what a test hands it once, inside the update of the next frame.
    class Update final : public core::Plugin {
      public:
        explicit Update(std::function<void()>& work) : next(work) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.update");
            definition.setName("Update");
            definition.hook<&Update::update>(core::Stages::kUpdate);
        }
        void update(core::Engine&, const StageContext&) {
            if (next) {
                std::exchange(next, nullptr)();
            }
        }

      private:
        std::function<void()>& next;
    };

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] std::uint64_t drawn(int count) {
        const std::uint64_t before = app.device().getGpu().getCommittedFrames();
        app.frames(count);
        return app.device().getGpu().getCommittedFrames() - before;
    }

    EchoServer server;
    std::function<void()> nextUpdate;
    // clang-format off
    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<Upload>(server.getUrl("/sink")));
        set.add(std::make_unique<Update>(nextUpdate));
    })};
    // clang-format on
};

TEST_F(NetRedrawTest, FinishesAnUploadWithoutAnotherChange) {
    ASSERT_TRUE(app.frameUntil([this] { return server.getReceivedBytes() == kChunkSize * kChunks; }, std::chrono::seconds(30)));

    // The last bytes leave the count at the next pump, and then nothing waits, so the frames rest.
    app.frames(10);
    EXPECT_EQ(drawn(30), 0U);
}

// The event loop turns once in a frame, before the update, so what the update sent on a socket would wait a whole frame for the next turn.
TEST_F(NetRedrawTest, SendsWhatTheUpdateWroteOnEverySocketWithItsFrame) {
    NetPlugin& net = app.engine().getService<NetPlugin>();
    std::atomic<std::size_t> streamed = 0;
    // clang-format off
    const test::LoopbackServer reader([&streamed](test::LoopbackPeer& peer) {
        while (const std::optional<std::string> bytes = peer.read()) {
            streamed += bytes->size();
        }
    });
    // clang-format on
    const EchoServer sink;
    const std::shared_ptr<WebSocket> web = net.connectWebSocket(sink.getUrl("/sink"));
    const std::shared_ptr<Socket> stream = net.connectSocket("127.0.0.1", reader.getPort());
    const std::shared_ptr<UdpSocket> datagrams = net.openUdpSocket({.host = "127.0.0.1"});
    const std::shared_ptr<WebSocketServer> host = net.createWebSocketServer({.host = "127.0.0.1"});
    const Peer hostPeer = host->addPeer();

    // The other sides run on a loop of their own, so they hear the app without another frame.
    const std::shared_ptr<WebSocket> player = std::make_shared<WebSocket>(jobs, "ws://127.0.0.1:" + std::to_string(host->getPort()));
    const Peer playerPeer = player->addPeer();
    UdpSocket listener(jobs, {.host = "127.0.0.1"});
    std::size_t heard = 0;
    listener.received.connect([&heard](std::span<const std::uint8_t> bytes, std::string_view, int) { heard += bytes.size(); });
    bool joined = false;
    std::size_t answered = 0;
    // clang-format off
    const auto listen = [&] {
        static_cast<void>(jobs.poll(kPollBudget));
        player->pump();
        listener.pump();
        playerPeer.receive([&](const Peer::Event& event) {
            joined = joined || event.kind == Peer::EventKind::Joined;
            answered += event.data.size();
        });
    };
    ASSERT_TRUE(app.frameUntil([&] {
        listen();
        return joined && web->getState() == WebSocket::State::Open && stream->getState() == Socket::State::Open && datagrams->getState() == UdpSocket::State::Open && listener.getState() == UdpSocket::State::Open;
    }));

    const std::string_view text = "move";
    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    nextUpdate = [&] {
        web->send(text);
        stream->send(bytes);
        datagrams->send("127.0.0.1", listener.getPort(), bytes);
        hostPeer.send(2, Peer::Channel::ReliableOrdered, std::as_bytes(bytes));
    };
    // clang-format on
    app.frames(1);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while ((sink.getReceivedBytes() == 0 || streamed == 0 || heard == 0 || answered == 0) && std::chrono::steady_clock::now() < deadline) {
        listen();
    }

    EXPECT_EQ(sink.getReceivedBytes(), text.size());
    EXPECT_EQ(streamed, text.size());
    EXPECT_EQ(heard, text.size());
    EXPECT_EQ(answered, text.size());
}

// What a frame sent leaves with it also when nobody sees the frame, as on a dedicated server, so the answer to a player never waits for the next one.
TEST_F(NetRedrawTest, SendsWhatAFrameWroteThatDrawsNothing) {
    NetPlugin& net = app.engine().getService<NetPlugin>();
    const std::shared_ptr<UdpSession> host = net.createUdpSession({.role = Peer::Role::Server, .host = "127.0.0.1"});
    const Peer hostPeer = host->addPeer();
    app.device().setTakingFrames(false);
    ASSERT_TRUE(app.frameUntil([&host] { return host->getPort() > 0; }));

    // The player runs on a loop of its own, so it hears the host without another frame of the app.
    core::JobSystem playerJobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    const std::shared_ptr<UdpSession> player = UdpSession::create(playerJobs, {.role = Peer::Role::Client, .host = "127.0.0.1", .port = host->getPort()});
    const Peer playerPeer = player->addPeer();
    std::string heard;
    // clang-format off
    const auto play = [&] {
        static_cast<void>(playerJobs.poll(std::chrono::milliseconds(5)));
        player->update(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
        playerPeer.receive([&heard](const Peer::Event& event) {
            heard += event.kind == Peer::EventKind::Joined ? "joined " : "";
            heard.append(reinterpret_cast<const char*>(event.data.data()), event.data.size());
        });
        return heard;
    };
    // clang-format on
    ASSERT_TRUE(app.frameUntil([&play] { return play() == "joined "; }));

    const std::string_view answer = "answer";
    hostPeer.send(2, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(answer)));
    app.frames(1);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (play() == "joined " && std::chrono::steady_clock::now() < deadline) {}

    EXPECT_EQ(heard, "joined answer");
    EXPECT_FALSE(app.engine().isDrawing());
}

} // namespace haylen::net
