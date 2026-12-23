#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

// Decodes the files of one sound format, such as Ogg Vorbis. The `Decoders` of the audio plugin hold one for each format that the engine reads, and a plugin adds a format, or reads one in its own way, with a decoder of its own. Any thread may call a decoder, so it keeps no state of a file, and each file that it opens gets a stream of its own.
class Decoder {
  public:
    // An open file of the format, which decodes into 32-bit floats interleaved by channel, in the channel count and sample rate of the file. It reads its file through the reader that it keeps, in ranges, so a file of any size streams in bounded memory. Only one thread at a time uses a stream, and a read of the file that fails throws from the call that needed the bytes.
    class Stream {
      public:
        // A second of frames covers a frame thread that stalls for that long.
        static constexpr double kReadAheadSeconds = 1.0;

        Stream() = default;
        virtual ~Stream() = default;

        Stream(const Stream&) = delete;
        Stream& operator=(const Stream&) = delete;

        [[nodiscard]] virtual std::uint32_t getChannels() const noexcept = 0;
        [[nodiscard]] virtual std::uint32_t getSampleRate() const noexcept = 0;

        // Returns the frames of the file, or 0 when the file does not tell them.
        [[nodiscard]] virtual std::uint64_t getLength() = 0;

        // Decodes frames into the target and returns how many, which is fewer than the target holds only where the file ends or its data stops decoding.
        [[nodiscard]] virtual std::uint64_t read(std::span<float> target) = 0;

        // Moves to a frame and tells whether the file has it.
        virtual bool seek(std::uint64_t frame) = 0;

        // Tells whether the next read would wait for bytes of its file that have not arrived yet, such as those of a file of the network, which `io::PackageReader::isWaiting` answers for the offset that the stream reads next. A voice decodes only once the bytes are there, so the workers that decode never wait for the network. A stream that never waits answers false.
        [[nodiscard]] virtual bool isWaiting() noexcept {
            return false;
        }

        // Returns how many seconds a voice may decode ahead of what plays, which bounds how long a change of what the stream makes takes to be heard. A stream that makes its frames as it is read, such as the one of a sound graph, gives fewer than the stream of a file, whose frames never change.
        [[nodiscard]] virtual double getReadAhead() const noexcept {
            return kReadAheadSeconds;
        }
    };

    Decoder() = default;
    virtual ~Decoder() = default;

    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;

    // The extensions of the files of the format in lowercase with their dot, such as `.ogg`.
    [[nodiscard]] virtual std::span<const std::string_view> getExtensions() const noexcept = 0;

    // Tells from the first bytes of a file whether it belongs to the format, reading only what that needs.
    [[nodiscard]] virtual bool recognizes(io::PackageReader& reader) const = 0;

    // Opens a file that the decoder recognized and reads its header. Throws `std::runtime_error` when the data does not decode.
    [[nodiscard]] virtual std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader> reader) const = 0;
};

} // namespace haylen::audio
