// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b56e0737151e387df7a0ba4d609cd16361c87e4b75aa729ffd28e14cb94f8b9c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/PeerConnectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.PeerConnection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformPeerConnection final : public haylen::platform::PeerConnectionProvider {
  public:
    struct Answers {
        std::function<void()> offer;
        std::function<void(std::string_view text)> signal;
        std::function<void(haylen::platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data)> send;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void offer() override {
        calls.emplace_back("offer");
        if (answers.offer) {
            answers.offer();
        }
    }

    void signal(std::string_view text) override {
        calls.emplace_back("signal");
        if (answers.signal) {
            answers.signal(text);
        }
    }

    void send(haylen::platform::PeerConnectionClient::Channel channel, std::span<const std::byte> data) override {
        calls.emplace_back("send");
        if (answers.send) {
            answers.send(channel, data);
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
