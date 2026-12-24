// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `89d55b5e3fb04acdb3290859cd5614cdc3089444c83c0b87da8d6574906e8478`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/SessionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Session`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetSession final : public haylen::net::SessionProvider {
  public:
    struct Answers {
        std::function<haylen::net::PeerClient()> addPeer;
        std::function<std::uint32_t()> getPort;
        std::function<std::string_view()> getCertificateHash;
        std::function<std::span<const std::byte>(std::uint32_t player)> getTokenData;
        std::function<void(std::uint32_t player)> connect;
        std::function<void(std::uint32_t player, std::string_view text)> signal;
        std::function<void(HaylenSink events)> receive;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::PeerClient addPeer() override {
        calls.emplace_back("addPeer");
        if (answers.addPeer) {
            return answers.addPeer();
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        calls.emplace_back("getPort");
        if (answers.getPort) {
            return answers.getPort();
        }
        return {};
    }

    [[nodiscard]] std::string_view getCertificateHash() noexcept override {
        calls.emplace_back("getCertificateHash");
        if (answers.getCertificateHash) {
            return answers.getCertificateHash();
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player) override {
        calls.emplace_back("getTokenData");
        if (answers.getTokenData) {
            return answers.getTokenData(player);
        }
        return {};
    }

    void connect(std::uint32_t player) override {
        calls.emplace_back("connect");
        if (answers.connect) {
            answers.connect(player);
        }
    }

    void signal(std::uint32_t player, std::string_view text) override {
        calls.emplace_back("signal");
        if (answers.signal) {
            answers.signal(player, text);
        }
    }

    void receive(HaylenSink events) noexcept override {
        calls.emplace_back("receive");
        if (answers.receive) {
            answers.receive(events);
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
