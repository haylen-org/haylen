#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/audio/Decoder.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

class Decoders;
class SoundData;

// Shared handle to audio. Decoded sounds keep 32-bit float frames in memory, which suits short effects. Streamed sounds keep only what opens their streams, such as a reader of the encoded file or the audio of a plugin, and decode while they play, which suits long music, so a file of any size plays in bounded memory.
class Sound final {
  public:
    // The most samples of a sound decoded whole, 512 MiB of them, so a longer sound streams instead.
    static constexpr std::size_t kMaxSamples = std::size_t{1} << 27;
    Sound() = default;
    explicit Sound(std::shared_ptr<const SoundData> value) noexcept : data(std::move(value)) {}

    // Both factories read the file through the decoder of its format that the decoders find, such as the WAV, FLAC, MP3 and Ogg Vorbis decoders of the engine, and throw `std::runtime_error` when no decoder recognizes it or it cannot be decoded. A decoded sound reads the whole file now. A streamed sound also throws `std::runtime_error` for a file whose header declares a sample rate above 384000 or more than 254 channels. It reads only the header of its file here, except an MP3 file without the Xing or Info header of its encoder, which it reads through once to count its frames, and each voice that plays it reads the file in ranges as it goes. A sample that is not a finite number fails the decoding of a sound and ends the voice of a streamed one, with a sentence that names the sound by the name given here, such as its path.
    [[nodiscard]] static Sound decode(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader, std::string_view name = {});
    [[nodiscard]] static Sound stream(const Decoders& decoders, std::shared_ptr<io::PackageReader> reader, std::string name = {});

    // Makes a streamed sound whose voices each read a stream that the function opens, such as the audio of a plugin that decodes or makes its frames itself, which opens one stream now for the format. Throws `std::invalid_argument` for an empty function and `std::runtime_error` when it opens no stream or a stream without channels or a sample rate, or with a sample rate above 384000 or more than 254 channels.
    [[nodiscard]] static Sound fromStreams(std::function<std::unique_ptr<Decoder::Stream>()> openStream);

    // Makes a live sound, whose source plays only forward and tells no length, such as a radio station. The first reader finds the decoder of the format and serves the header, and each voice reads a reader of its own that the function opens, such as a new connection, which the voice decodes once its first bytes arrived. Its voices take no start time, no loop region and no cursor, and a voice that loops opens its source again when it ends. Throws `std::invalid_argument` for no first reader or an empty function, and what `stream` throws.
    [[nodiscard]] static Sound live(const Decoders& decoders, std::shared_ptr<io::PackageReader> first, std::function<std::shared_ptr<io::PackageReader>()> openReader, std::string name = {});

    // Makes a decoded sound from raw samples, interleaved by channel, where 16-bit samples become floats. Throws `std::invalid_argument` for a sample rate or channels of 0 and for samples that do not fill whole frames, and `std::runtime_error` for no samples at all and for a sample that is not a finite number.
    [[nodiscard]] static Sound fromSamples(std::span<const float> samples, std::uint32_t channels, std::uint32_t sampleRate);
    [[nodiscard]] static Sound fromSamples(std::span<const std::int16_t> samples, std::uint32_t channels, std::uint32_t sampleRate);

    [[nodiscard]] bool isValid() const noexcept {
        return data != nullptr;
    }
    [[nodiscard]] bool isStreamed() const;

    // Tells whether a voice of the sound may start at any time and move its cursor, which every sound but a live one may.
    [[nodiscard]] bool isSeekable() const;

    // Opens a stream that reads the frames of the sound from its start, from its memory for a decoded sound and through what opens its streams for a streamed one, such as for a plugin that mixes the sound itself. Throws `std::logic_error` for an empty sound and what opening the stream of a streamed sound throws.
    [[nodiscard]] std::unique_ptr<Decoder::Stream> open() const;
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
    [[nodiscard]] static Sound makeStreamed(std::unique_ptr<Decoder::Stream> header, std::function<std::unique_ptr<Decoder::Stream>()> openStream, bool seekable, std::string name);

    std::shared_ptr<const SoundData> data;
};

} // namespace haylen::audio
