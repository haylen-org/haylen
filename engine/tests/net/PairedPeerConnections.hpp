#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionProvider.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"

namespace haylen::net {

// The WebRTC connections of a platform as a double that pairs its connections in memory. An offer signals the id of its connection, the first signal of the other side pairs the two and answers with the id of its own, and the answer opens both. Each step hands the connections the events that waited for them, in their order.
class PairedPeerConnections final : public platform::PeerConnectionsProvider {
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
                found->second->report({.kind = event.kind, .channel = event.channel, .data = event.data, .code = event.code, .message = event.message, .text = event.text});
            }
        }
    }

    [[nodiscard]] const std::string& getConfiguration() const noexcept {
        return configuration;
    }

    // Ends every connection and loses what was on its way, as a network that goes away does.
    void cut() {
        pending.clear();
        for (const auto& [id, connection] : connections) {
            post({.to = id, .kind = EventKind::Closed});
        }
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
        std::string code{};
        std::string message{};
        std::string text{};
    };

    class Connection final : public platform::PeerConnectionProvider {
      public:
        Connection(PairedPeerConnections& owner, int value, HaylenCallback events) : connections(owner), id(value), listener(events) {}

        void offer() override {
            if (connections.refusing) {
                connections.post({.to = id, .kind = EventKind::Failed, .code = "failed", .message = "No way to the other player."});
                connections.post({.to = id, .kind = EventKind::Closed});
                return;
            }

            connections.post({.to = id, .kind = EventKind::Signal, .text = describe("offer")});
        }

        void signal(std::string_view text) override {
            const core::Json description = core::Json::parse(text).at("description");
            partner = std::stoi(description.at("sdp").get<std::string>());
            if (description.at("type") == "offer") {
                connections.post({.to = id, .kind = EventKind::Signal, .text = describe("answer")});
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
        [[nodiscard]] std::string describe(std::string_view type) const {
            return core::Json{{"description", {{"type", type}, {"sdp", std::to_string(id)}}}}.dump();
        }

        PairedPeerConnections& connections;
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

} // namespace haylen::net
