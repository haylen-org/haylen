// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `b0b527e1991484af9ba4334ba73de8b85f6812679faffb78a03b8fdad6f092cd`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/PeerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Peer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetPeer final : public haylen::net::PeerProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getLocalPlayer;
        std::function<haylen::net::PeerClient::Role()> getRole;
        std::function<std::uint64_t(haylen::net::PeerClient::Channel channel)> getMaxMessageSize;
        std::function<void(std::uint32_t player, haylen::net::PeerClient::Channel channel, std::span<const std::byte> data)> send;
        std::function<void(HaylenSink events)> receive;
        std::function<haylen::net::PeerClient::Stats(std::uint32_t player)> getStats;
        std::function<void(std::uint32_t player)> disconnect;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
        calls.emplace_back("getLocalPlayer");
        if (answers.getLocalPlayer) {
            return answers.getLocalPlayer();
        }
        return {};
    }

    [[nodiscard]] haylen::net::PeerClient::Role getRole() noexcept override {
        calls.emplace_back("getRole");
        if (answers.getRole) {
            return answers.getRole();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getMaxMessageSize(haylen::net::PeerClient::Channel channel) noexcept override {
        calls.emplace_back("getMaxMessageSize");
        if (answers.getMaxMessageSize) {
            return answers.getMaxMessageSize(channel);
        }
        return {};
    }

    void send(std::uint32_t player, haylen::net::PeerClient::Channel channel, std::span<const std::byte> data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(player, channel, data);
        }
    }

    void receive(HaylenSink events) noexcept override {
        calls.emplace_back("receive");
        if (answers.receive) {
            answers.receive(events);
        }
    }

    [[nodiscard]] haylen::net::PeerClient::Stats getStats(std::uint32_t player) override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats(player);
        }
        return {};
    }

    void disconnect(std::uint32_t player) override {
        calls.emplace_back("disconnect");
        if (answers.disconnect) {
            answers.disconnect(player);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
