// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `80b47c42339c95d89ba7993170d5ddf2ddaea3c0eda95f542b9c6b834a52fcd4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/WebSocketConnectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.WebSocketConnection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWebSocketConnection final : public haylen::platform::WebSocketConnectionProvider {
  public:
    struct Answers {
        std::function<void(std::span<const std::byte> data, haylen::platform::WebSocketConnectionClient::MessageKind kind)> send;
        std::function<void(std::int32_t code, std::string_view reason)> close;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void send(std::span<const std::byte> data, haylen::platform::WebSocketConnectionClient::MessageKind kind) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(data, kind);
        }
    }

    void close(std::int32_t code, std::string_view reason) noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(code, reason);
        }
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        calls.emplace_back("getBufferedAmount");
        if (answers.getBufferedAmount) {
            return answers.getBufferedAmount();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
