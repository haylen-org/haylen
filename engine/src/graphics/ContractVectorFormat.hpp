#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/VectorFormat.hpp"
#include "haylen/graphics/VectorFormatClient.hpp"

namespace haylen::graphics {

// A format of vector images that a plugin adds through `haylen.graphics.VectorFormats`, which the formats of the engine ask like any other.
class ContractVectorFormat final : public VectorFormat {
  public:
    // Lists the extensions of the format once. Throws `std::invalid_argument` for a format without its object.
    explicit ContractVectorFormat(VectorFormatClient format);

    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override;
    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> encoded) const override;
    [[nodiscard]] std::unique_ptr<const VectorPicture> open(std::span<const std::uint8_t> encoded, std::string_view file) const override;

  private:
    static void collect(void* user, const void* item);

    VectorFormatClient client;
    std::vector<std::string> extensions;
    std::vector<std::string_view> views;
};

} // namespace haylen::graphics
