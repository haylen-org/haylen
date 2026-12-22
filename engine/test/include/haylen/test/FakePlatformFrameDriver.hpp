// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `323918e962faf245d4721a06fbd5c4dbce829797ec62914fb10dab63f18092d4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/FrameDriverProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.FrameDriver`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformFrameDriver final : public haylen::platform::FrameDriverProvider {
  public:
    struct Answers {
        std::function<void(std::int32_t framesPerSecond)> setFrameRate;
        std::function<haylen::platform::FrameDriverClient::Start(double time, double seconds)> offer;
        std::function<double(double time)> getWaitSeconds;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setFrameRate(std::int32_t framesPerSecond) noexcept override {
        calls.emplace_back("setFrameRate");
        if (answers.setFrameRate) {
            answers.setFrameRate(framesPerSecond);
        }
    }

    [[nodiscard]] haylen::platform::FrameDriverClient::Start offer(double time, double seconds) noexcept override {
        calls.emplace_back("offer");
        if (answers.offer) {
            return answers.offer(time, seconds);
        }
        return {};
    }

    [[nodiscard]] double getWaitSeconds(double time) noexcept override {
        calls.emplace_back("getWaitSeconds");
        if (answers.getWaitSeconds) {
            return answers.getWaitSeconds(time);
        }
        return {};
    }
};

} // namespace haylen::test
