// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bc7a6c082eaaf44134ab30b63c16172d859ffe0997489370271277bb2c55a787`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/StartScreenProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.StartScreen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformStartScreen final : public haylen::platform::StartScreenProvider {
  public:
    struct Answers {
        std::function<bool(std::uint64_t receivedBytes, std::uint64_t totalBytes)> showProgress;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool showProgress(std::uint64_t receivedBytes, std::uint64_t totalBytes) noexcept override {
        calls.emplace_back("showProgress");
        if (answers.showProgress) {
            return answers.showProgress(receivedBytes, totalBytes);
        }
        return {};
    }
};

} // namespace haylen::test
