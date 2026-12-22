// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `9bcfdd292e8a26209dd0494724fc7201255b38d38c3a77965d1b7b26b39a8d5d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/DecodersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Decoders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioDecoders final : public haylen::audio::DecodersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::audio::DecoderClient decoder, HaylenOwner owner)> add;
        std::function<void(HaylenHandle decoder)> remove;
        std::function<haylen::audio::SoundStreamClient(haylen::io::PackageReaderClient file)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::audio::DecoderClient decoder, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(decoder, owner);
        }
        return {};
    }

    void remove(HaylenHandle decoder) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(decoder);
        }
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
