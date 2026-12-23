#include "haylen/text/FontFormats.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>

#include "text/OpenTypeFormat.hpp"

namespace haylen::text {

FontFormats::FontFormats() {
    static_cast<void>(add(std::make_shared<OpenTypeFormat>(), {}));
}

core::Connection FontFormats::add(std::shared_ptr<const FontFormat> format, core::Lifetime owner) {
    if (!format || format->getExtensions().empty()) {
        throw std::invalid_argument("A font format needs the extensions of its files.");
    }

    for (const std::string_view extension : format->getExtensions()) {
        if (!extension.starts_with('.') || extension.size() < 2) {
            throw std::invalid_argument("The font format names the extension \"" + std::string(extension) + "\". Name each extension with its dot, such as \".woff2\".");
        }
    }

    return formats.add(std::move(format), std::move(owner));
}

std::shared_ptr<const FontFormat> FontFormats::find(std::span<const std::uint8_t> file) const {
    return formats.findLast([file](const FontFormat& format) { return format.recognizes(file); });
}

bool FontFormats::recognizes(std::span<const std::uint8_t> file) const {
    return find(file) != nullptr;
}

std::string FontFormats::describe(std::string_view file) {
    return file.empty() ? "The font data" : "The font \"" + std::string(file) + "\"";
}

FontFormat::Decoded FontFormats::decode(std::vector<std::uint8_t> bytes, unsigned int face, std::string_view file) const {
    const std::shared_ptr<const FontFormat> format = find(bytes);
    if (!format) {
        std::string extensions;
        for (const std::string& extension : getExtensions()) {
            extensions += (extensions.empty() ? "" : ", ") + extension;
        }

        throw std::runtime_error(describe(file) + " is damaged, or it is not a file of a font format that the engine or a plugin reads, which are " + extensions + ".");
    }

    FontFormat::Decoded decoded = format->decode(std::move(bytes), face);
    if (decoded.face) {
        checkFace(decoded.face->getMetrics(), file);
    }

    return decoded;
}

// A face of a plugin is checked like any input, so a scale of it never divides by zero and its lines have a height.
void FontFormats::checkFace(const FontFace::Metrics& metrics, std::string_view file) {
    if (metrics.unitsPerEm < 1 || metrics.unitsPerEm > kMaxUnitsPerEm || metrics.glyphCount == 0 || metrics.ascender <= metrics.descender) {
        throw std::runtime_error(describe(file) + " opened as a face with " + std::to_string(metrics.glyphCount) + " glyphs, an em square of " + std::to_string(metrics.unitsPerEm) + " units and lines from " + std::to_string(metrics.descender) + " to " + std::to_string(metrics.ascender) + ". A face needs a glyph, an em square of 1 to " + std::to_string(kMaxUnitsPerEm) + " units and an ascender above its descender. Report it to the author of the font format.");
    }
}

std::vector<std::string> FontFormats::getExtensions() const {
    std::vector<std::string> extensions;
    // clang-format off
    formats.forEach([&extensions](const FontFormat& format) {
        for (const std::string_view extension : format.getExtensions()) {
            if (std::ranges::find(extensions, extension) == extensions.end()) {
                extensions.emplace_back(extension);
            }
        }
    });
    // clang-format on
    return extensions;
}

} // namespace haylen::text
