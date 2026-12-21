#pragma once

#include <cstdint>
#include <memory>

#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SoundStreamProvider.hpp"

namespace haylen::audio {

// A stream of the engine lent through `haylen.audio.SoundStream` to the one who receives it, such as the stream of a file that the decoders of the engine open for a plugin, which keeps the stream until the receiver releases it.
class LentSoundStream final : public SoundStreamProvider {
  public:
    // Lends the stream and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static SoundStreamClient lend(std::unique_ptr<Decoder::Stream> stream);

    [[nodiscard]] SoundStreamClient::Format getFormat() noexcept override;
    [[nodiscard]] std::uint64_t read(varn_dataview* target) override;
    void seek(std::uint64_t frame) override;
    void release() noexcept override;

  private:
    LentSoundStream(std::unique_ptr<Decoder::Stream> lent, SoundStreamClient::Format value) noexcept;

    std::unique_ptr<Decoder::Stream> stream;
    SoundStreamClient::Format format;
};

} // namespace haylen::audio
