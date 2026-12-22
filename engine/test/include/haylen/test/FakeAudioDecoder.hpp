// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `b001c56b7c6c89c252d5c70089a5f8f663ff13287d47d628a97c8e8b33aeda61`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/DecoderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Decoder`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioDecoder final : public haylen::audio::DecoderProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<bool(haylen::io::PackageReaderClient file)> recognizes;
        std::function<haylen::audio::SoundStreamClient(haylen::io::PackageReaderClient file)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listExtensions(HaylenSink extensions) noexcept override {
        calls.emplace_back("listExtensions");
        if (answers.listExtensions) {
            answers.listExtensions(extensions);
        }
    }

    [[nodiscard]] bool recognizes(haylen::io::PackageReaderClient file) override {
        calls.emplace_back("recognizes");
        if (answers.recognizes) {
            return answers.recognizes(file);
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SoundStreamClient open(haylen::io::PackageReaderClient file) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file);
        }
        return {};
    }
};

} // namespace haylen::test
