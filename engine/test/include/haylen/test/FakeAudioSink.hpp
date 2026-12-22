// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `61feb53c7cc90dc5a9e651f6c70619f9ba709b3497c0eef8d702160c8f1f67c9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SinkProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Sink`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSink final : public haylen::audio::SinkProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(std::span<const std::byte> samples)> write;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t write(std::span<const std::byte> samples) noexcept override {
        calls.emplace_back("write");
        if (answers.write) {
            return answers.write(samples);
        }
        return {};
    }
};

} // namespace haylen::test
