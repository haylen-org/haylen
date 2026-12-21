#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"

namespace haylen::audio {

// A stream of the frames of a decoded sound, which reads them from the samples that it shares with the sound, so a plugin that reads a sound of the engine copies nothing until it reads.
class SamplesStream final : public Decoder::Stream {
  public:
    explicit SamplesStream(std::shared_ptr<const SoundData::Content> sound) noexcept;

    [[nodiscard]] std::uint32_t getChannels() const noexcept override;
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override;
    [[nodiscard]] std::uint64_t getLength() override;
    [[nodiscard]] std::uint64_t read(std::span<float> target) override;
    bool seek(std::uint64_t frame) override;

  private:
    std::shared_ptr<const SoundData::Content> content;
    std::uint64_t position = 0;
};

} // namespace haylen::audio
