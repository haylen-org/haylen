#include "haylen/graphics/VectorFormats.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "graphics/SvgFormat.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

// The reader of SVG of the engine belongs to no owner, so it answers for as long as the formats live, after every format of a plugin.
VectorFormats::VectorFormats() {
    static_cast<void>(add(std::make_shared<SvgFormat>(), {}));
}

core::Connection VectorFormats::add(std::shared_ptr<const VectorFormat> format, core::Lifetime owner) {
    if (!format || format->getExtensions().empty()) {
        throw std::invalid_argument("A format of vector images needs the extensions of its files.");
    }

    for (const std::string_view extension : format->getExtensions()) {
        if (!extension.starts_with('.') || extension.size() < 2) {
            throw std::invalid_argument(std::format("The format of vector images names the extension \"{}\". Name each extension with its dot, such as \".svg\".", extension));
        }
    }

    return formats.add(std::move(format), std::move(owner));
}

// A format of a plugin is checked like any input, so a picture without a size that a raster can cover never reaches a draw.
VectorImage VectorFormats::open(std::span<const std::uint8_t> encoded, std::string_view file) const {
    const std::shared_ptr<const VectorFormat> format = formats.findLast([&](const VectorFormat& added) { return added.recognizes(encoded); });
    if (!format) {
        std::string extensions;
        for (const std::string& extension : getExtensions()) {
            extensions += (extensions.empty() ? "" : ", ") + extension;
        }

        throw std::runtime_error(std::format("{} is damaged, or it is not a file of a format of vector images that the engine or a plugin reads, which are {}.", Image::describe(file), extensions));
    }

    std::unique_ptr<const VectorPicture> picture = format->open(encoded, file);
    const math::Vec2 size = picture->getSize();
    if (!(std::isfinite(size.x) && std::isfinite(size.y) && size.x > 0.0F && size.y > 0.0F)) {
        throw std::runtime_error(std::format("{} has no size, so it cannot be drawn.", Image::describe(file)));
    }

    return VectorImage(std::move(picture));
}

std::vector<std::string> VectorFormats::getExtensions() const {
    std::vector<std::string> extensions;
    // clang-format off
    formats.forEachFromLast([&extensions](const VectorFormat& format) {
        for (const std::string_view extension : format.getExtensions()) {
            if (std::ranges::find(extensions, extension) == extensions.end()) {
                extensions.emplace_back(extension);
            }
        }
    });
    // clang-format on

    return extensions;
}

} // namespace haylen::graphics
