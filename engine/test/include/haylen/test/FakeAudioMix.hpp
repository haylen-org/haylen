// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `8716dd7502c132a8eb0520d04a43777c6cebb2129035912091cab40b47780032`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/MixProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Mix`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioMix final : public haylen::audio::MixProvider {
  public:
    struct Answers {
        std::function<std::span<const std::byte>(std::uint32_t frames)> render;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::span<const std::byte> render(std::uint32_t frames) noexcept override {
        calls.emplace_back("render");
        if (answers.render) {
            return answers.render(frames);
        }
        return {};
    }
};

} // namespace haylen::test
