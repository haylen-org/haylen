// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `101de480a5ee7bdeb3135548f079e3c5a620c71c1127e1af08c32cf0a23fa9f5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/WebSocketProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.WebSocket`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetWebSocket final : public haylen::net::WebSocketProvider {
  public:
    struct Answers {
        std::function<haylen::net::WebSocketClient::State()> getState;
        std::function<void(std::span<const std::byte> data, haylen::net::WebSocketClient::MessageKind kind)> send;
        std::function<void(std::span<const std::byte> payload)> ping;
        std::function<double()> getRoundTrip;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void(std::int32_t closeCode, std::string_view reason)> close;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::WebSocketClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    void send(std::span<const std::byte> data, haylen::net::WebSocketClient::MessageKind kind) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(data, kind);
        }
    }

    void ping(std::span<const std::byte> payload) override {
        calls.emplace_back("ping");
        if (answers.ping) {
            answers.ping(payload);
        }
    }

    [[nodiscard]] double getRoundTrip() noexcept override {
        calls.emplace_back("getRoundTrip");
        if (answers.getRoundTrip) {
            return answers.getRoundTrip();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        calls.emplace_back("getBufferedAmount");
        if (answers.getBufferedAmount) {
            return answers.getBufferedAmount();
        }
        return {};
    }

    void close(std::int32_t closeCode, std::string_view reason) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(closeCode, reason);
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
