#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include "haylen/audio/Decoder.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

// The stream of one voice of a live sound, which opens its decoder only once the first bytes of its own reader arrived, so a voice never waits for the connection of its source. It plays only forward, in the format of the first reader of the sound.
class LiveSourceStream final : public Decoder::Stream {
  public:
    LiveSourceStream(std::shared_ptr<const Decoder> decoder, std::shared_ptr<io::PackageReader> reader, std::uint32_t channels, std::uint32_t sampleRate) noexcept;

    [[nodiscard]] std::uint32_t getChannels() const noexcept override;
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override;
    [[nodiscard]] std::uint64_t getLength() override;
    [[nodiscard]] std::uint64_t read(std::span<float> target) override;
    bool seek(std::uint64_t frame) override;
    [[nodiscard]] bool isWaiting() noexcept override;

  private:
    std::shared_ptr<const Decoder> decoder;
    std::shared_ptr<io::PackageReader> reader;
    std::unique_ptr<Decoder::Stream> stream;
    std::uint32_t channels;
    std::uint32_t sampleRate;
};

} // namespace haylen::audio
