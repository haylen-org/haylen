#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/graphics/ImageDecoder.hpp"

namespace haylen::graphics {

// The decoder of the engine for PNG, JPEG, WebP, TGA, BMP and GIF files, through `Image::decode`, whose pixels the image keeps as the decoder wrote them.
class EngineImageDecoder final : public ImageDecoder {
  public:
    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
        return kExtensions;
    }

    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> encoded) const override;
    [[nodiscard]] Size measure(std::span<const std::uint8_t> encoded, std::string_view file) const override;
    [[nodiscard]] Decoded decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view file) const override;

  private:
    static constexpr std::array<std::string_view, 7> kExtensions{".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp", ".gif"};
};

} // namespace haylen::graphics
