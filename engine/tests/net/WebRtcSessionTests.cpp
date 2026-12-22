#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionProvider.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"

namespace haylen::net {

class WebRtcSessionTest : public ::testing::Test {
  public:
    // The WebRTC connections of a platform as a double that pairs its connections in memory. An offer signals the id of its connection, the first signal of the other side pairs the two and answers with the id of its own, and the answer opens both. Each step hands the connections the events that waited for them, in their order.
    class Connections final : public platform::PeerConnectionsProvider {
      public:
        using EventKind = platform::PeerConnectionsClient::EventKind;
        using Channel = platform::PeerConnectionClient::Channel;

        [[nodiscard]] platform::PeerConnectionClient open(std::string_view value, HaylenCallback events) override {
            configuration = value;
            const int id = nextId++;
            auto connection = std::make_unique<Connection>(*this, id, events);
            const platform::PeerConnectionClient client = connection->getClient();
            connections.emplace(id, std::move(connection));
            return client;
        }

        // Delivers what waited, while what the deliveries post waits for the next step.
        void step() {
            std::vector<Pending> delivering;
            std::swap(delivering, pending);
            for (const Pending& event : delivering) {
                if (const auto found = connections.find(event.to); found != connections.end()) {
                    found->second->report({.kind = event.kind, .channel = event.channel, .data = event.data, .text = event.text});
                }
            }
        }

        [[nodiscard]] const std::string& getConfiguration() const noexcept {
            return configuration;
        }

        // Makes every offer fail, as a connection that finds no way to the other player does.
        void refuseOffers() noexcept {
            refusing = true;
        }

      private:
        struct Pending {
            int to = 0;
            EventKind kind = EventKind::Signal;
            Channel channel = Channel::ReliableOrdered;
            std::vector<std::byte> data{};
            std::string text{};
        };

        class Connection final : public platform::PeerConnectionProvider {
          public:
            Connection(Connections& owner, int value, HaylenCallback events) : connections(owner), id(value), listener(events) {}

            void offer() override {
                if (connections.refusing) {
                    connections.post({.to = id, .kind = EventKind::Failed, .text = "No way to the other player."});
                    connections.post({.to = id, .kind = EventKind::Closed});
                    return;
                }

                connections.post({.to = id, .kind = EventKind::Signal, .text = "offer " + std::to_string(id)});
            }

            void signal(std::string_view text) override {
                const std::string_view kind = text.substr(0, text.find(' '));
                partner = std::stoi(std::string(text.substr(text.find(' ') + 1)));
                if (kind == "offer") {
                    connections.post({.to = id, .kind = EventKind::Signal, .text = "answer " + std::to_string(id)});
                    return;
                }

                connections.post({.to = id, .kind = EventKind::Opened});
                connections.post({.to = partner, .kind = EventKind::Opened});
            }

            void send(Channel channel, std::span<const std::byte> data) override {
                connections.post({.to = partner, .kind = EventKind::Received, .channel = channel, .data = {data.begin(), data.end()}});
            }

            // The other side hears the connection close, and the connection ends with this call.
            void release() noexcept override {
                connections.post({.to = partner, .kind = EventKind::Closed});
                connections.connections.erase(id);
            }

            void report(const platform::PeerConnectionsClient::Event& event) const {
                const HaylenPlatformPeerConnectionsEvent item = platform::PeerConnectionsClient::Event::toC(event);
                listener.invoke(item.header);
            }

          private:
            Connections& connections;
            int id = 0;
            core::ContractCallback listener;
            int partner = 0;
        };

        void post(Pending event) {
            pending.push_back(std::move(event));
        }

        std::map<int, std::unique_ptr<Connection>> connections;
        std::vector<Pending> pending;
        std::string configuration;
        int nextId = 1;
        bool refusing = false;
    };

    // The sessions of players on one double of the connections of a platform, whose step first carries the signals of every session to the session of the player they name, as the server of an app would.
    class Harness final : public PeerMembersHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "WebRtcSession";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(add(Peer::Role::Server, 1));
            for (std::uint32_t player = 2; player < clients + 2; ++player) {
                peers.push_back(add(Peer::Role::Client, player));
                findSession(player)->connect(1);
            }

            return peers;
        }

        [[nodiscard]] std::vector<Peer> startMembers(std::size_t count) override {
            std::vector<Peer> peers;
            for (std::uint32_t player = 1; player <= count; ++player) {
                peers.push_back(add(Peer::Role::Member, player));
                for (std::uint32_t other = 1; other < player; ++other) {
                    findSession(player)->connect(other);
                }
            }

            return peers;
        }

        void step() override {
            for (const Signal& signal : takeSignals()) {
                if (const std::shared_ptr<WebRtcSession> target = findSession(signal.to)) {
                    target->signal(signal.from, signal.text);
                }
            }

            connections->step();
        }

      private:
        struct Signal {
            std::uint32_t from = 0;
            std::uint32_t to = 0;
            std::string text;
        };

        [[nodiscard]] Peer add(Peer::Role role, std::uint32_t player) {
            const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections->getClient(), {});
            sessions.emplace(player, session);
            return session->addPeer(role, player);
        }

        // A session lives while the test holds its peer.
        [[nodiscard]] std::shared_ptr<WebRtcSession> findSession(std::uint32_t player) const {
            const auto found = sessions.find(player);
            return found == sessions.end() ? nullptr : found->second.lock();
        }

        [[nodiscard]] std::vector<Signal> takeSignals() const {
            std::vector<Signal> signals;
            for (const auto& [player, held] : sessions) {
                const std::shared_ptr<WebRtcSession> session = held.lock();
                if (!session) {
                    continue;
                }

                // clang-format off
                session->receive([&signals, from = player](const WebRtcSession::Event& event) {
                    EXPECT_EQ(event.kind, WebRtcSession::EventKind::Signal) << event.text;
                    signals.push_back(Signal{.from = from, .to = event.player, .text = std::string(event.text)});
                });
                // clang-format on
            }

            return signals;
        }

        std::shared_ptr<Connections> connections = std::make_shared<Connections>();
        std::map<std::uint32_t, std::weak_ptr<WebRtcSession>> sessions;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

    [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // The events that the session handed the app.
    [[nodiscard]] static std::vector<std::pair<WebRtcSession::EventKind, std::string>> readEvents(WebRtcSession& session) {
        std::vector<std::pair<WebRtcSession::EventKind, std::string>> events;
        session.receive([&events](const WebRtcSession::Event& event) { events.emplace_back(event.kind, std::string(event.text)); });
        return events;
    }

    Connections connections;
};

INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerContractTest, ::testing::Values(&WebRtcSessionTest::makeHarness));
INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerMembersContractTest, ::testing::Values(&WebRtcSessionTest::makeMembersHarness));

TEST_F(WebRtcSessionTest, IsUnsupportedWhereThePlatformHasNoConnections) {
    try {
        static_cast<void>(WebRtcSession::create(platform::PeerConnectionsClient(), {}));
        FAIL() << "A session without the service of the platform was made.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_EQ(std::string_view(error.what()), platform::PeerConnectionsClient::kAbsent);
    }
}

TEST_F(WebRtcSessionTest, HandsThePlatformTheIceServersAsTheConfigurationOfTheBrowser) {
    const WebRtcSession::Options options{.iceServers = {{.urls = {"stun:stun.example.com"}}, {.urls = {"turn:turn.example.com"}, .username = "player", .credential = "secret"}}};
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), options);
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);
    EXPECT_EQ(connections.getConfiguration(), R"({"iceServers":[{"urls":["stun:stun.example.com"]},{"credential":"secret","urls":["turn:turn.example.com"],"username":"player"}]})");

    const WebRtcSession::Options missing{.iceServers = {{.username = "player"}}};
    EXPECT_THROW(static_cast<void>(WebRtcSession::create(connections.getClient(), missing)), std::invalid_argument);
}

TEST_F(WebRtcSessionTest, HandsTheAppTheFailureOfAConnectionAndConnectsAgainAfterIt) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Client, 2);
    connections.refuseOffers();
    session->connect(1);
    connections.step();

    const std::vector<std::pair<WebRtcSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].first, WebRtcSession::EventKind::Failed);
    EXPECT_EQ(events[0].second, "No way to the other player.");

    std::size_t peerEvents = 0;
    peer.receive([&peerEvents](const Peer::Event&) { ++peerEvents; });
    EXPECT_EQ(peerEvents, 0U);
    EXPECT_NO_THROW(session->connect(1));
}

TEST_F(WebRtcSessionTest, ConnectsAClientToItsServerAlone) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Client, 2);
    session->connect(1);
    EXPECT_THROW(session->connect(1), std::invalid_argument);
    EXPECT_THROW(session->connect(3), std::invalid_argument);
    EXPECT_THROW(session->signal(3, "offer 9"), std::invalid_argument);
    EXPECT_THROW(session->connect(2), std::invalid_argument);
}

} // namespace haylen::net
