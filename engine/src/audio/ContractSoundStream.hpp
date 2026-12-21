#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/SoundStreamClient.hpp"

namespace haylen::audio {

// A stream that reaches its reader through `haylen.audio.SoundStream`, such as the stream of a sound or of a decoder of a plugin, which releases the stream as it ends.
class ContractSoundStream final : public Decoder::Stream {
  public:
    // Throws `std::runtime_error` for a stream without channels or a sample rate, which it releases.
    explicit ContractSoundStream(SoundStreamClient stream);
    ~ContractSoundStream() override;

    ContractSoundStream(const ContractSoundStream&) = delete;
    ContractSoundStream& operator=(const ContractSoundStream&) = delete;

    [[nodiscard]] std::uint32_t getChannels() const noexcept override;
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override;
    [[nodiscard]] std::uint64_t getLength() override;
    [[nodiscard]] std::uint64_t read(std::span<float> target) override;
    bool seek(std::uint64_t frame) override;

  private:
    SoundStreamClient client;
    SoundStreamClient::Format format;
};

} // namespace haylen::audio
