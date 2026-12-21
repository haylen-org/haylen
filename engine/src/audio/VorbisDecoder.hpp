#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/audio/Decoder.hpp"

namespace haylen::audio {

// The decoder of the engine for Ogg Vorbis files, which recognizes a file whose first page holds the identification header of Vorbis.
class VorbisDecoder final : public Decoder {
  public:
    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
        return kExtensions;
    }
    [[nodiscard]] bool recognizes(io::PackageReader& reader) const override;
    [[nodiscard]] std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader> reader) const override;

  private:
    static constexpr std::array<std::string_view, 1> kExtensions{".ogg"};
};

} // namespace haylen::audio
