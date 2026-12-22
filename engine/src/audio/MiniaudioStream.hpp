#pragma once

#include <miniaudio.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <vector>

#include "haylen/audio/Decoder.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::audio {

// A WAV, FLAC or MP3 file that miniaudio decodes, which it reads through a package reader one window of bytes at a time. A read of the package that fails ends the decoding, and the call that needed the bytes throws its failure.
class MiniaudioStream final : public Decoder::Stream {
  public:
    static constexpr std::size_t kWindowSize = std::size_t{64} * 1024;

    // Reads the header of the file, and throws `std::runtime_error` when it does not decode as a WAV, FLAC or MP3 file.
    explicit MiniaudioStream(std::shared_ptr<io::PackageReader> value);
    ~MiniaudioStream() override;

    [[nodiscard]] std::uint32_t getChannels() const noexcept override;
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept override;
    [[nodiscard]] std::uint64_t getLength() override;
    [[nodiscard]] std::uint64_t read(std::span<float> target) override;
    bool seek(std::uint64_t frame) override;
    [[nodiscard]] bool isWaiting() noexcept override;

  private:
    static ma_result onRead(ma_decoder* source, void* buffer, std::size_t bytesToRead, std::size_t* bytesRead);
    static ma_result onSeek(ma_decoder* source, ma_int64 offset, ma_seek_origin origin);

    // Copies the bytes at the position through the window, and reads a range at least as large as the window straight into the target.
    [[nodiscard]] std::size_t fetch(std::span<std::uint8_t> target);
    void rethrowFailure();

    std::shared_ptr<io::PackageReader> reader;
    std::vector<std::uint8_t> window;
    std::uint64_t windowOffset = 0;
    std::size_t windowSize = 0;
    std::uint64_t position = 0;
    std::exception_ptr failure;
    ma_decoder decoder{};
};

} // namespace haylen::audio
