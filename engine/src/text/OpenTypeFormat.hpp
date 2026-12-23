#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/text/FontFormat.hpp"

namespace haylen::text {

// The font format of the engine: TrueType and OpenType fonts and collections, whose bytes HarfBuzz reads as they are.
class OpenTypeFormat final : public FontFormat {
  public:
    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override;
    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> file) const override;
    [[nodiscard]] Decoded decode(std::vector<std::uint8_t> file, unsigned int face) const override;

  private:
    static constexpr std::array<std::string_view, 3> kExtensions{".ttf", ".otf", ".ttc"};
};

} // namespace haylen::text
