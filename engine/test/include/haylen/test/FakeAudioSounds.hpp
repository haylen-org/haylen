// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `51c5e8fdc529c1ccd3e121037d88a304f8ecec67855e3d95be149cc8eb0675bc`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SoundsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Sounds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSounds final : public haylen::audio::SoundsProvider {
  public:
    struct Answers {
        std::function<haylen::audio::SoundClient(haylen::io::PackageReaderClient file, const haylen::audio::SoundsClient::Options& options)> open;
        std::function<haylen::audio::SoundClient(HaylenInstance instance)> fromInstance;
        std::function<HaylenInstance(haylen::audio::SoundClient sound)> getInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::SoundClient open(haylen::io::PackageReaderClient file, const haylen::audio::SoundsClient::Options& options) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(file, options);
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SoundClient fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(haylen::audio::SoundClient sound) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(sound);
        }
        return {};
    }
};

} // namespace haylen::test
