// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `467fe6bafcf2cb33557ed2ddcbe56aa4bd2c7b2d821fede8aebca17828a4e64f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/FramesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Frames`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreFrames final : public haylen::core::FramesProvider {
  public:
    struct Answers {
        std::function<void(HaylenOwner target)> requestFrame;
        std::function<void(HaylenOwner target, double seconds)> requestFrameAfter;
        std::function<void()> markIncomplete;
        std::function<haylen::core::FramesClient::Marker()> getMarker;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void requestFrame(HaylenOwner target) override {
        calls.emplace_back("requestFrame");
        if (answers.requestFrame) {
            answers.requestFrame(target);
        }
    }

    void requestFrameAfter(HaylenOwner target, double seconds) override {
        calls.emplace_back("requestFrameAfter");
        if (answers.requestFrameAfter) {
            answers.requestFrameAfter(target, seconds);
        }
    }

    void markIncomplete() noexcept override {
        calls.emplace_back("markIncomplete");
        if (answers.markIncomplete) {
            answers.markIncomplete();
        }
    }

    [[nodiscard]] haylen::core::FramesClient::Marker getMarker() noexcept override {
        calls.emplace_back("getMarker");
        if (answers.getMarker) {
            return answers.getMarker();
        }
        return {};
    }
};

} // namespace haylen::test
