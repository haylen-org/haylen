// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3deeb63577d72168249444aa057e1aaad816c3d027c079a63379fe118835fbf7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/AudioStreamProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.AudioStream`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAudioStream final : public haylen::platform::AudioStreamProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(std::span<const std::byte> samples)> push;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t push(std::span<const std::byte> samples) override {
        calls.emplace_back("push");
        if (answers.push) {
            return answers.push(samples);
        }
        return {};
    }
};

} // namespace haylen::test
