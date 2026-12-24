#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/graphics/VectorPicture.hpp"

namespace haylen::graphics {

// Reads the files of one format of vector images, such as SVG or a format that a plugin adds, which `VectorFormats` holds. Any thread may call a format, so it keeps no state of a file.
class VectorFormat {
  public:
    VectorFormat() = default;
    virtual ~VectorFormat() = default;

    VectorFormat(const VectorFormat&) = delete;
    VectorFormat& operator=(const VectorFormat&) = delete;

    // The extensions of the files of the format in lowercase with their dot, such as `.svg`.
    [[nodiscard]] virtual std::span<const std::string_view> getExtensions() const noexcept = 0;

    // Tells from the bytes of a file whether it belongs to the format.
    [[nodiscard]] virtual bool recognizes(std::span<const std::uint8_t> encoded) const = 0;

    // Reads a file that the format recognized into a picture, which keeps nothing of the bytes. Throws `std::runtime_error` for a file that does not read, naming it.
    [[nodiscard]] virtual std::unique_ptr<const VectorPicture> open(std::span<const std::uint8_t> encoded, std::string_view file) const = 0;
};

} // namespace haylen::graphics
