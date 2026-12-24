// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `e27009380a86c562fe7edcd876972798ea66689a7be6422aaeaa99cf82e9c125`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/EffectsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Effects`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioEffects final : public haylen::audio::EffectsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::audio::EffectsClient::Options& options)> create;
        std::function<HaylenHandle(haylen::audio::EffectClient effect, HaylenOwner owner)> fromObject;
        std::function<haylen::audio::EffectClient(HaylenHandle effect)> share;
        std::function<HaylenInstance(HaylenHandle effect)> getInstance;
        std::function<std::uint64_t(HaylenHandle effect, varn_dataview* levels)> readFrequencies;
        std::function<std::uint64_t(HaylenHandle effect, varn_dataview* samples)> readWaveform;
        std::function<void(HaylenHandle effect)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::audio::EffectsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromObject(haylen::audio::EffectClient effect, HaylenOwner owner) override {
        calls.emplace_back("fromObject");
        if (answers.fromObject) {
            return answers.fromObject(effect, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::audio::EffectClient share(HaylenHandle effect) override {
        calls.emplace_back("share");
        if (answers.share) {
            return answers.share(effect);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle effect) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(effect);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t readFrequencies(HaylenHandle effect, varn_dataview* levels) override {
        calls.emplace_back("readFrequencies");
        if (answers.readFrequencies) {
            return answers.readFrequencies(effect, levels);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t readWaveform(HaylenHandle effect, varn_dataview* samples) override {
        calls.emplace_back("readWaveform");
        if (answers.readWaveform) {
            return answers.readWaveform(effect, samples);
        }
        return {};
    }

    void release(HaylenHandle effect) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(effect);
        }
    }
};

} // namespace haylen::test
