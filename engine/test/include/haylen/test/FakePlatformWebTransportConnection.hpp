// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3ebf5df4ced91ced7c008da6fbd1700c22d87c8cc520fc1e5beb4ac963bc79b5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/WebTransportConnectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.WebTransportConnection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWebTransportConnection final : public haylen::platform::WebTransportConnectionProvider {
  public:
    struct Answers {
        std::function<std::int64_t(const haylen::platform::WebTransportConnectionClient::StreamOptions& options)> openStream;
        std::function<void(std::int64_t stream, std::span<const std::byte> data)> write;
        std::function<void(std::int64_t stream)> finishStream;
        std::function<void(std::int64_t stream, std::uint32_t errorCode)> resetStream;
        std::function<void(std::span<const std::byte> data)> sendDatagram;
        std::function<std::uint64_t()> getBufferedAmount;
        std::function<void(std::uint32_t errorCode, std::string_view reason)> close;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::int64_t openStream(const haylen::platform::WebTransportConnectionClient::StreamOptions& options) override {
        calls.emplace_back("openStream");
        if (answers.openStream) {
            return answers.openStream(options);
        }
        return {};
    }

    void write(std::int64_t stream, std::span<const std::byte> data) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(stream, data);
        }
    }

    void finishStream(std::int64_t stream) override {
        calls.emplace_back("finishStream");
        if (answers.finishStream) {
            answers.finishStream(stream);
        }
    }

    void resetStream(std::int64_t stream, std::uint32_t errorCode) override {
        calls.emplace_back("resetStream");
        if (answers.resetStream) {
            answers.resetStream(stream, errorCode);
        }
    }

    void sendDatagram(std::span<const std::byte> data) override {
        calls.emplace_back("sendDatagram");
        if (answers.sendDatagram) {
            answers.sendDatagram(data);
        }
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
        calls.emplace_back("getBufferedAmount");
        if (answers.getBufferedAmount) {
            return answers.getBufferedAmount();
        }
        return {};
    }

    void close(std::uint32_t errorCode, std::string_view reason) noexcept override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(errorCode, reason);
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
