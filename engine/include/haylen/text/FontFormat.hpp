#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/text/FontFace.hpp"

namespace haylen::text {

// Reads the font files of one format, such as OpenType, a packed web font or a font of drawn emoji, which `FontFormats` holds. Any thread calls a format, so it keeps no state of a file.
class FontFormat {
  public:
    // A font file ready for a font: the bytes of a TrueType or OpenType font or collection, or with a face, the bytes of the file that the face reads, which stay where they are while the face lives.
    struct Decoded {
        std::vector<std::uint8_t> bytes{};
        std::shared_ptr<const FontFace> face{};
    };

    FontFormat() = default;
    virtual ~FontFormat() = default;

    FontFormat(const FontFormat&) = delete;
    FontFormat& operator=(const FontFormat&) = delete;

    // The extensions of the files of the format in lowercase with their dot, such as `.woff2`.
    [[nodiscard]] virtual std::span<const std::string_view> getExtensions() const noexcept = 0;

    // Tells from the bytes of a file whether the format reads it.
    [[nodiscard]] virtual bool recognizes(std::span<const std::uint8_t> file) const = 0;

    // Reads a file that the format recognized, unpacking it into an OpenType font or opening the face of the index, which counts from 0 in a file of several faces. Throws `std::runtime_error` for data that does not read and for a face that the file lacks.
    [[nodiscard]] virtual Decoded decode(std::vector<std::uint8_t> file, unsigned int face) const = 0;
};

} // namespace haylen::text
