#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/graphics/VectorFormat.hpp"

namespace haylen::graphics {

// The reader of SVG documents of the engine, whose size is their view box, their width and height, or the extent of what they draw.
class SvgFormat final : public VectorFormat {
  public:
    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
        return kExtensions;
    }

    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> encoded) const override;
    [[nodiscard]] std::unique_ptr<const VectorPicture> open(std::span<const std::uint8_t> encoded, std::string_view file) const override;

  private:
    static constexpr std::array<std::string_view, 1> kExtensions{".svg"};
};

} // namespace haylen::graphics
