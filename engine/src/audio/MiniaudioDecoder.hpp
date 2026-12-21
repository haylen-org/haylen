#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/audio/Decoder.hpp"

namespace haylen::audio {

// The decoder of the engine for WAV, FLAC and MP3 files, which miniaudio decodes. It recognizes a RIFF, RIFX, RF64 or Wave64 header, the marker of FLAC, and an MP3 file that starts with an ID3 tag or a frame.
class MiniaudioDecoder final : public Decoder {
  public:
    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
        return kExtensions;
    }
    [[nodiscard]] bool recognizes(io::PackageReader& reader) const override;
    [[nodiscard]] std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader> reader) const override;

  private:
    static constexpr std::array<std::string_view, 3> kExtensions{".wav", ".flac", ".mp3"};

    // A frame of MPEG audio starts with eleven bits set, then a version and a layer, each of which has one value that no frame uses.
    [[nodiscard]] static bool isMpegFrame(std::span<const std::uint8_t, 4> header) noexcept;
};

} // namespace haylen::audio
