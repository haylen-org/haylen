// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4e82efdb796bc8f6409e0faf8c7a44e92f4fe7b64ca7b196ada71941852cc8ba`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/WindowSizeProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WindowSize`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWindowSize final : public haylen::platform::WindowSizeProvider {
  public:
    struct Answers {
        std::function<void(haylen::math::Vec2 points)> requestSize;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void requestSize(haylen::math::Vec2 points) noexcept override {
        calls.emplace_back("requestSize");
        if (answers.requestSize) {
            answers.requestSize(points);
        }
    }
};

} // namespace haylen::test
