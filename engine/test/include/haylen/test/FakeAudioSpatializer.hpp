// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `6b38c65144df034d2ad92074300d97da91895becdd4727be625594f8e08932a6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SpatializerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Spatializer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSpatializer final : public haylen::audio::SpatializerProvider {
  public:
    struct Answers {
        std::function<haylen::audio::SpatializerClient::SpatialMix(const haylen::audio::SpatializerClient::Listener& listener, const haylen::audio::SpatializerClient::Emitter& emitter, haylen::math::Vec3 velocity, const haylen::audio::SpatializerClient::Spatialization& settings)> spatialize;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::SpatializerClient::SpatialMix spatialize(const haylen::audio::SpatializerClient::Listener& listener, const haylen::audio::SpatializerClient::Emitter& emitter, haylen::math::Vec3 velocity, const haylen::audio::SpatializerClient::Spatialization& settings) override {
        calls.emplace_back("spatialize");
        if (answers.spatialize) {
            return answers.spatialize(listener, emitter, velocity, settings);
        }
        return {};
    }
};

} // namespace haylen::test
