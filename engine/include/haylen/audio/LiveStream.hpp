#pragma once

#include <cstdint>
#include <memory>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SoundStreamProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::platform {
class AudioStream;
}

namespace haylen::audio {

// An audio stream of the engine lent to a mixer as a stream of the contract, which `MixerClient::playStream` plays through any mixer, such as the sound of a video or the samples that a script or a plugin pushes. A read hands over the frames that arrived and no more, and the stream takes a reader of its own with its first read, so the voice that played the stream before reads silence from then on.
class LiveStream final : public SoundStreamProvider {
  public:
    // Lends the stream and returns the client of the lent object, which the mixer releases once.
    [[nodiscard]] static SoundStreamClient lend(std::shared_ptr<platform::AudioStream> stream);

    // Returns the stream of the engine behind a lent stream, or null for a stream of another implementation.
    [[nodiscard]] static std::shared_ptr<platform::AudioStream> find(SoundStreamClient stream) noexcept;

    [[nodiscard]] SoundStreamClient::Format getFormat() noexcept override;
    [[nodiscard]] std::uint64_t read(varn_dataview* target) override;
    void seek(std::uint64_t frame) override;
    void release() noexcept override;

  private:
    explicit LiveStream(std::shared_ptr<platform::AudioStream> lent) noexcept;

    std::shared_ptr<platform::AudioStream> stream;
    std::uint64_t reader = 0;
};

} // namespace haylen::audio
