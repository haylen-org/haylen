// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `429db1c91c069756a4b02ab19df1047a183041a80fbede0ea5dd60de66459c7e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/UdpSocketProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.UdpSocket`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetUdpSocket final : public haylen::net::UdpSocketProvider {
  public:
    struct Answers {
        std::function<haylen::net::UdpSocketClient::State()> getState;
        std::function<std::uint32_t()> getPort;
        std::function<void(std::string_view host, std::uint32_t port, std::span<const std::byte> data)> send;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void()> close;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::UdpSocketClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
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

    void send(std::string_view host, std::uint32_t port, std::span<const std::byte> data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(host, port, data);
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
