#include "3d/gltf/FormatNames.hpp"

#include <algorithm>
#include <limits>

namespace haylen::gltf {

const std::array<std::pair<std::uint64_t, Accessor::ComponentType>, 7> FormatNames::kComponentTypes{{
    {5120, Accessor::ComponentType::Byte},
    {5121, Accessor::ComponentType::UnsignedByte},
    {5122, Accessor::ComponentType::Short},
    {5123, Accessor::ComponentType::UnsignedShort},
    {5125, Accessor::ComponentType::UnsignedInt},
    {5126, Accessor::ComponentType::Float},
    {5130, Accessor::ComponentType::Double},
}};

const std::array<std::pair<std::uint64_t, BufferView::Target>, 2> FormatNames::kTargets{{
    {34962, BufferView::Target::ArrayBuffer},
    {34963, BufferView::Target::ElementArrayBuffer},
}};

const std::array<std::pair<std::uint64_t, Sampler::Filter>, 6> FormatNames::kFilters{{
    {9728, Sampler::Filter::Nearest},
    {9729, Sampler::Filter::Linear},
    {9984, Sampler::Filter::NearestMipmapNearest},
    {9985, Sampler::Filter::LinearMipmapNearest},
    {9986, Sampler::Filter::NearestMipmapLinear},
    {9987, Sampler::Filter::LinearMipmapLinear},
}};

const std::array<std::pair<std::uint64_t, Sampler::Wrap>, 3> FormatNames::kWraps{{
    {33071, Sampler::Wrap::ClampToEdge},
    {33648, Sampler::Wrap::MirroredRepeat},
    {10497, Sampler::Wrap::Repeat},
}};

// The media types of images that only an extension enables, with that extension.
const std::array<std::pair<std::string_view, std::string_view>, 3> FormatNames::kImageExtensions{{
    {"image/webp", "EXT_texture_webp"},
    {"image/avif", "EXT_texture_avif"},
    {"image/ktx2", "KHR_texture_basisu"},
}};

std::optional<Accessor::ComponentType> FormatNames::findComponentType(std::uint64_t value) noexcept {
    return lookUp(kComponentTypes, value);
}

std::uint64_t FormatNames::getComponentTypeCode(Accessor::ComponentType componentType) noexcept {
    return findCode(kComponentTypes, componentType);
}

std::uint64_t FormatNames::getTargetCode(BufferView::Target target) noexcept {
    return findCode(kTargets, target);
}

std::uint64_t FormatNames::getFilterCode(Sampler::Filter filter) noexcept {
    return findCode(kFilters, filter);
}

std::uint64_t FormatNames::getWrapCode(Sampler::Wrap wrap) noexcept {
    return findCode(kWraps, wrap);
}

std::optional<BufferView::Target> FormatNames::findTarget(std::uint64_t value) noexcept {
    return lookUp(kTargets, value);
}

std::optional<Sampler::Filter> FormatNames::findFilter(std::uint64_t value) noexcept {
    return lookUp(kFilters, value);
}

std::optional<Sampler::Wrap> FormatNames::findWrap(std::uint64_t value) noexcept {
    return lookUp(kWraps, value);
}

std::string FormatNames::describeFormat(Accessor::Type type, Accessor::ComponentType componentType, bool normalized) {
    const std::string_view typeName = AccessorTypes::name(type);

    std::string_view component;
    switch (componentType) {
    case Accessor::ComponentType::Byte:
        component = normalized ? "normalized bytes" : "bytes";
        break;
    case Accessor::ComponentType::UnsignedByte:
        component = normalized ? "normalized unsigned bytes" : "unsigned bytes";
        break;
    case Accessor::ComponentType::Short:
        component = normalized ? "normalized shorts" : "shorts";
        break;
    case Accessor::ComponentType::UnsignedShort:
        component = normalized ? "normalized unsigned shorts" : "unsigned shorts";
        break;
    case Accessor::ComponentType::UnsignedInt:
        component = "unsigned integers";
        break;
    case Accessor::ComponentType::Float:
        component = "floats";
        break;
    case Accessor::ComponentType::Double:
        component = "doubles";
        break;
    }

    return "\"" + std::string(typeName) + "\" of " + std::string(component);
}

bool FormatNames::isFloating(Accessor::ComponentType componentType) noexcept {
    return componentType == Accessor::ComponentType::Float || componentType == Accessor::ComponentType::Double;
}

double FormatNames::getLowest(Accessor::ComponentType componentType) noexcept {
    switch (componentType) {
    case Accessor::ComponentType::Byte:
        return std::numeric_limits<std::int8_t>::lowest();
    case Accessor::ComponentType::Short:
        return std::numeric_limits<std::int16_t>::lowest();
    case Accessor::ComponentType::Float:
        return std::numeric_limits<float>::lowest();
    case Accessor::ComponentType::Double:
        return std::numeric_limits<double>::lowest();
    case Accessor::ComponentType::UnsignedByte:
    case Accessor::ComponentType::UnsignedShort:
    case Accessor::ComponentType::UnsignedInt:
        return 0.0;
    }
    return 0.0;
}

double FormatNames::getHighest(Accessor::ComponentType componentType) noexcept {
    switch (componentType) {
    case Accessor::ComponentType::Byte:
        return std::numeric_limits<std::int8_t>::max();
    case Accessor::ComponentType::UnsignedByte:
        return std::numeric_limits<std::uint8_t>::max();
    case Accessor::ComponentType::Short:
        return std::numeric_limits<std::int16_t>::max();
    case Accessor::ComponentType::UnsignedShort:
        return std::numeric_limits<std::uint16_t>::max();
    case Accessor::ComponentType::UnsignedInt:
        return std::numeric_limits<std::uint32_t>::max();
    case Accessor::ComponentType::Float:
        return std::numeric_limits<float>::max();
    case Accessor::ComponentType::Double:
        return std::numeric_limits<double>::max();
    }
    return 0.0;
}

const FormatNames::ImageSource* FormatNames::findImageSource(std::string_view mimeType) noexcept {
    const auto* const found = std::ranges::find(kImageSources, mimeType, &ImageSource::mimeType);
    return found == kImageSources.end() ? nullptr : &*found;
}

bool FormatNames::isImageTypeEnabled(std::string_view mimeType, const std::vector<std::string>& extensionsUsed) {
    if (mimeType == "image/png" || mimeType == "image/jpeg") {
        return true;
    }

    for (const auto& [type, extension] : kImageExtensions) {
        if (type == mimeType) {
            return std::ranges::find(extensionsUsed, extension) != extensionsUsed.end();
        }
    }

    // A media type that no extension of glTF 2.0 defines belongs to an extension the reader does not know, which the file may use without requiring it.
    return true;
}

} // namespace haylen::gltf
