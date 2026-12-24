// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `151751eb2be3a3cfee7607332823dde57785d03297f6af97601f2418c539f02a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/SocketProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Socket`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetSocket final : public haylen::net::SocketProvider {
  public:
    struct Answers {
        std::function<haylen::net::SocketClient::State()> getState;
        std::function<void(std::span<const std::byte> data)> send;
        std::function<void()> shutdownSend;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void()> close;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::SocketClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    void send(std::span<const std::byte> data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(data);
        }
    }

    void shutdownSend() override {
        calls.emplace_back("shutdownSend");
        if (answers.shutdownSend) {
            answers.shutdownSend();
        }
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        calls.emplace_back("getBufferedAmount");
        if (answers.getBufferedAmount) {
            return answers.getBufferedAmount();
        }
        return {};
    }

    void close() noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close();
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
