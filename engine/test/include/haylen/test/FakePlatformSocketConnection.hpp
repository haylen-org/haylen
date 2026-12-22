// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `dfdd3c0922cc8457cf0aaa102dbd89cc2c84dc65a7e03899d1629208b8059a00`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SocketConnectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.SocketConnection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSocketConnection final : public haylen::platform::SocketConnectionProvider {
  public:
    struct Answers {
        std::function<void(std::span<const std::byte> data)> send;
        std::function<void()> shutdownSend;
        std::function<void()> close;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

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

    void close() noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close();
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
