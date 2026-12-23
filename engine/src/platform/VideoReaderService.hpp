#pragma once

#include <memory>
#include <vector>

#include "haylen/io/PackageReader.hpp"
#include "haylen/platform/VideoReaderProvider.hpp"
#include "platform/NativeVideoDecoder.hpp"

namespace haylen::platform {

// Provides `haylen.platform.VideoReader` for a decoder of a platform of the engine, which hands its frames and its samples over until the next read of each and ends with the decoder once the receiver releases it.
class VideoReaderService final : public VideoReaderProvider {
  public:
    // Hands the decoder over through the contract with the file that it reads, and returns the client of its object, which the receiver releases once. The file stays open until the release, whether or not the decoder holds it itself.
    [[nodiscard]] static VideoReaderClient lend(std::unique_ptr<NativeVideoDecoder> decoder, std::shared_ptr<io::PackageReader> file);

    [[nodiscard]] VideoReaderClient::Info getInfo() noexcept override;
    [[nodiscard]] VideoReaderClient::Frame readFrame() override;
    [[nodiscard]] VideoReaderClient::Audio readAudio(double until) override;
    void seek(double seconds) override;
    void play(double rate) noexcept override;
    void pause() noexcept override;
    [[nodiscard]] double getTime() noexcept override;
    void release() noexcept override;

  private:
    VideoReaderService(std::unique_ptr<NativeVideoDecoder> lent, std::shared_ptr<io::PackageReader> read) noexcept;

    std::shared_ptr<io::PackageReader> file;
    std::unique_ptr<NativeVideoDecoder> decoder;
    NativeVideoDecoder::Frame frame;
    std::vector<float> samples;
};

} // namespace haylen::platform
