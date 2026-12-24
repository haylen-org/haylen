#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "haylen/assets/SharedAsset.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

// The audio of a sound, which a sound of a file that hot reload read again replaces as a whole, while every voice keeps the content it started with. Every sound that shares it, such as the handles that Lua holds of an asset, plays the new content from its next voice on.
class SoundData final : public assets::SharedAsset<SoundData> {
  public:
    // The samples of a decoded sound, or the function that opens a stream of a streamed one for every voice, such as a stream of its file through the decoder of its format or a stream of the sound of a plugin, with its format. A live sound plays only from the start of each stream, since its source cannot move.
    struct Content {
        std::vector<float> samples{};
        std::function<std::unique_ptr<Decoder::Stream>()> openStream{};
        std::uint32_t channels = 0;
        std::uint32_t sampleRate = 0;
        std::uint64_t frames = 0;
        bool seekable = true;

        // The seconds of frames that a voice of a streamed sound decodes ahead.
        double readAhead = Decoder::Stream::kReadAheadSeconds;

        // The name of a streamed sound, which the failures of its voices tell, or an empty text for a sound without one.
        std::string name{};
    };

    static debug::ObjectCounter& counter;

    explicit SoundData(Content value);

    // Describes the audio to the type registry as the type `Sound`, by which the plugins of any language take the value of a sound asset.
    static void describe(core::TypeBuilder<SoundData>& type);

    [[nodiscard]] std::shared_ptr<const Content> getContent() const;
    void replace(const SoundData& value);

  private:
    mutable std::mutex mutex;
    std::shared_ptr<const Content> content;
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::audio
