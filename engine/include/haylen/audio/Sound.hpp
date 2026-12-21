#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <utility>

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

class Decoders;
class SoundData;

// Shared handle to audio. Decoded sounds keep 32-bit float frames in memory, which suits short effects. Streamed sounds keep only a reader of the encoded file and decode it while they play, which suits long music, so a file of any size plays in bounded memory.
class Sound final {
  public:
    // The most samples of a sound decoded whole, 512 MiB of them, so a longer sound streams instead.
    static constexpr std::size_t kMaxSamples = std::size_t{1} << 27;
    Sound() = default;
    explicit Sound(std::shared_ptr<const SoundData> value) noexcept : data(std::move(value)) {}

    // Both factories read the file through the decoder of its format that the decoders find, such as the WAV, FLAC, MP3 and Ogg Vorbis decoders of the engine, and throw `std::runtime_error` when no decoder recognizes it or it cannot be decoded. A decoded sound reads the whole file now. A streamed sound also throws `std::runtime_error` for a file whose header declares a sample rate above 384000 or more than 254 channels. It reads only the header of its file here, except an MP3 file without the Xing or Info header of its encoder, which it reads through once to count its frames, and each voice that plays it reads the file in ranges as it goes.
    [[nodiscard]] static Sound decode(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader);
    [[nodiscard]] static Sound stream(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader);

    // Makes a decoded sound from raw samples, interleaved by channel, where 16-bit samples become floats. Throws `std::invalid_argument` for a sample rate or channels of 0 and for samples that do not fill whole frames, and `std::runtime_error` for no samples at all.
    [[nodiscard]] static Sound fromSamples(std::span<const float> samples, std::uint32_t channels, std::uint32_t sampleRate);
    [[nodiscard]] static Sound fromSamples(std::span<const std::int16_t> samples, std::uint32_t channels, std::uint32_t sampleRate);

    [[nodiscard]] bool isValid() const noexcept {
        return data != nullptr;
    }
    [[nodiscard]] bool isStreamed() const;
    [[nodiscard]] std::uint32_t getChannels() const;
    [[nodiscard]] std::uint32_t getSampleRate() const;
    [[nodiscard]] std::uint64_t getFrameCount() const;
    [[nodiscard]] float getDuration() const;
    [[nodiscard]] const std::shared_ptr<const SoundData>& getData() const noexcept {
        return data;
    }
    [[nodiscard]] bool operator==(const Sound& other) const noexcept {
        return data == other.data;
    }

  private:
    std::shared_ptr<const SoundData> data;
};

} // namespace haylen::audio
