#include "graphics/SvgFormat.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>

#include "graphics/SvgDocument.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Vec2.hpp"

#include <nanosvg.h>

namespace haylen::graphics {

// Declarations, comments and a document type of any length may stand before the root element of a document.
bool SvgFormat::recognizes(std::span<const std::uint8_t> encoded) const {
    constexpr std::string_view kRoot = "<svg";
    return !std::ranges::search(encoded, kRoot, [](std::uint8_t byte, char letter) { return static_cast<char>(byte) == letter; }).empty();
}

// The reader changes the text it reads, which therefore is a copy, and `currentColor` becomes white, which the color of a draw then tints.
std::unique_ptr<const VectorPicture> SvgFormat::open(std::span<const std::uint8_t> encoded, std::string_view file) const {
    std::string text(encoded.begin(), encoded.end());
    constexpr std::string_view kCurrent = "currentColor";
    constexpr std::string_view kWhite = "#FFFFFF";
    for (std::size_t found = text.find(kCurrent); found != std::string::npos; found = text.find(kCurrent, found + kWhite.size())) {
        text.replace(found, kCurrent.size(), kWhite);
    }

    std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> document{nsvgParse(text.data(), "px", 96.0F), &nsvgDelete};
    if (!document || !(document->width > 0.0F && document->height > 0.0F)) {
        throw std::runtime_error(std::format("{} is not an SVG document with a size. Give its root element a view box, or a width and a height.", Image::describe(file)));
    }

    const math::Vec2 size{document->width, document->height};
    return std::make_unique<SvgDocument>(std::move(document), size);
}

} // namespace haylen::graphics
