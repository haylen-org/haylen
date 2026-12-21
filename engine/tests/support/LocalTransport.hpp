#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/TransportProvider.hpp"

namespace haylen::test {

// A transport that a test adds to `haylen.net.Transports` as a plugin adds the network of a store, whose peers are peers of the contract that forward to the peers of one local network. It refuses options that are no map and counts the peers that their holders released.
class LocalTransport final : public net::TransportProvider {
  public:
    explicit LocalTransport(std::shared_ptr<net::LocalNetwork> carrier) noexcept : network(std::move(carrier)) {}

    [[nodiscard]] net::PeerClient open(net::PeerClient::Role role, const core::Variant& options) override;

    [[nodiscard]] std::size_t getReleased() const noexcept {
        return released;
    }

    [[nodiscard]] const core::Variant& getLastOptions() const noexcept {
        return lastOptions;
    }

  private:
    // A peer of the contract that forwards every call to a peer of the network until its holder releases it.
    class Forwarded final : public net::PeerProvider {
      public:
        Forwarded(net::Peer peer, std::size_t& count) noexcept : inner(std::move(peer)), released(count) {}

        [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
            return inner.getLocalPlayer();
        }

        [[nodiscard]] net::PeerClient::Role getRole() noexcept override {
            return inner.getRole();
        }

        [[nodiscard]] std::uint64_t getMaxMessageSize(net::PeerClient::Channel channel) noexcept override {
            return inner.getMaxMessageSize(channel);
        }

        void send(std::uint32_t player, net::PeerClient::Channel channel, std::span<const std::byte> data) override {
            inner.send(player, channel, data);
        }

        void receive(HaylenSink events) noexcept override {
            inner.getClient().receive(events);
        }

        [[nodiscard]] net::PeerClient::Stats getStats(std::uint32_t player) override {
            return inner.getStats(player);
        }

        void disconnect(std::uint32_t player) override {
            inner.disconnect(player);
        }

        void release() noexcept override {
            inner = net::Peer(net::PeerClient());
            ++released;
        }

      private:
        net::Peer inner;
        std::size_t& released;
    };

    std::shared_ptr<net::LocalNetwork> network;
    std::vector<std::unique_ptr<Forwarded>> peers;
    std::size_t released = 0;
    core::Variant lastOptions;
};

} // namespace haylen::test
