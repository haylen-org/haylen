// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `518d7921c30433b726d9020c3e0214f2b5eb36ef5bd4d918eb57a99d42989234`.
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
        std::function<void(haylen::platform::WebTransportConnectionClient::Stream stream, std::span<const std::byte> data)> write;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void write(haylen::platform::WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(stream, data);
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
