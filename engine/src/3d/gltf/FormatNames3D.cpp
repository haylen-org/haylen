#include "3d/gltf/FormatNames3D.hpp"

#include <algorithm>
#include <limits>

namespace haylen::gltf {

const std::array<std::pair<std::uint64_t, GltfAccessor3D::ComponentType>, 7> FormatNames3D::kComponentTypes{{
    {5120, GltfAccessor3D::ComponentType::Byte},
    {5121, GltfAccessor3D::ComponentType::UnsignedByte},
    {5122, GltfAccessor3D::ComponentType::Short},
    {5123, GltfAccessor3D::ComponentType::UnsignedShort},
    {5125, GltfAccessor3D::ComponentType::UnsignedInt},
    {5126, GltfAccessor3D::ComponentType::Float},
    {5130, GltfAccessor3D::ComponentType::Double},
}};

const std::array<std::pair<std::uint64_t, GltfBufferView3D::Target>, 2> FormatNames3D::kTargets{{
    {34962, GltfBufferView3D::Target::ArrayBuffer},
    {34963, GltfBufferView3D::Target::ElementArrayBuffer},
}};

const std::array<std::pair<std::uint64_t, GltfSampler3D::Filter>, 6> FormatNames3D::kFilters{{
    {9728, GltfSampler3D::Filter::Nearest},
    {9729, GltfSampler3D::Filter::Linear},
    {9984, GltfSampler3D::Filter::NearestMipmapNearest},
    {9985, GltfSampler3D::Filter::LinearMipmapNearest},
    {9986, GltfSampler3D::Filter::NearestMipmapLinear},
    {9987, GltfSampler3D::Filter::LinearMipmapLinear},
}};

const std::array<std::pair<std::uint64_t, GltfSampler3D::Wrap>, 3> FormatNames3D::kWraps{{
    {33071, GltfSampler3D::Wrap::ClampToEdge},
    {33648, GltfSampler3D::Wrap::MirroredRepeat},
    {10497, GltfSampler3D::Wrap::Repeat},
}};

// The media types of images that only an extension enables, with that extension.
const std::array<std::pair<std::string_view, std::string_view>, 3> FormatNames3D::kImageExtensions{{
    {"image/webp", "EXT_texture_webp"},
    {"image/avif", "EXT_texture_avif"},
    {"image/ktx2", "KHR_texture_basisu"},
}};

std::optional<GltfAccessor3D::ComponentType> FormatNames3D::findComponentType(std::uint64_t value) noexcept {
    return lookUp(kComponentTypes, value);
}

std::uint64_t FormatNames3D::getComponentTypeCode(GltfAccessor3D::ComponentType componentType) noexcept {
    return findCode(kComponentTypes, componentType);
}

std::uint64_t FormatNames3D::getTargetCode(GltfBufferView3D::Target target) noexcept {
    return findCode(kTargets, target);
}

std::uint64_t FormatNames3D::getFilterCode(GltfSampler3D::Filter filter) noexcept {
    return findCode(kFilters, filter);
}

std::uint64_t FormatNames3D::getWrapCode(GltfSampler3D::Wrap wrap) noexcept {
    return findCode(kWraps, wrap);
}

std::optional<GltfBufferView3D::Target> FormatNames3D::findTarget(std::uint64_t value) noexcept {
    return lookUp(kTargets, value);
}

std::optional<GltfSampler3D::Filter> FormatNames3D::findFilter(std::uint64_t value) noexcept {
    return lookUp(kFilters, value);
}

std::optional<GltfSampler3D::Wrap> FormatNames3D::findWrap(std::uint64_t value) noexcept {
    return lookUp(kWraps, value);
}

std::string FormatNames3D::describeFormat(GltfAccessor3D::Type type, GltfAccessor3D::ComponentType componentType, bool normalized) {
    const std::string_view typeName = AccessorTypes::name(type);

    std::string_view component;
    switch (componentType) {
    case GltfAccessor3D::ComponentType::Byte:
        component = normalized ? "normalized bytes" : "bytes";
        break;
    case GltfAccessor3D::ComponentType::UnsignedByte:
        component = normalized ? "normalized unsigned bytes" : "unsigned bytes";
        break;
    case GltfAccessor3D::ComponentType::Short:
        component = normalized ? "normalized shorts" : "shorts";
        break;
    case GltfAccessor3D::ComponentType::UnsignedShort:
        component = normalized ? "normalized unsigned shorts" : "unsigned shorts";
        break;
    case GltfAccessor3D::ComponentType::UnsignedInt:
        component = "unsigned integers";
        break;
    case GltfAccessor3D::ComponentType::Float:
        component = "floats";
        break;
    case GltfAccessor3D::ComponentType::Double:
        component = "doubles";
        break;
    }

    return "\"" + std::string(typeName) + "\" of " + std::string(component);
}

bool FormatNames3D::isFloating(GltfAccessor3D::ComponentType componentType) noexcept {
    return componentType == GltfAccessor3D::ComponentType::Float || componentType == GltfAccessor3D::ComponentType::Double;
}

double FormatNames3D::getLowest(GltfAccessor3D::ComponentType componentType) noexcept {
    switch (componentType) {
    case GltfAccessor3D::ComponentType::Byte:
        return std::numeric_limits<std::int8_t>::lowest();
    case GltfAccessor3D::ComponentType::Short:
        return std::numeric_limits<std::int16_t>::lowest();
    case GltfAccessor3D::ComponentType::Float:
        return std::numeric_limits<float>::lowest();
    case GltfAccessor3D::ComponentType::Double:
        return std::numeric_limits<double>::lowest();
    case GltfAccessor3D::ComponentType::UnsignedByte:
    case GltfAccessor3D::ComponentType::UnsignedShort:
    case GltfAccessor3D::ComponentType::UnsignedInt:
        return 0.0;
    }
    return 0.0;
}

double FormatNames3D::getHighest(GltfAccessor3D::ComponentType componentType) noexcept {
    switch (componentType) {
    case GltfAccessor3D::ComponentType::Byte:
        return std::numeric_limits<std::int8_t>::max();
    case GltfAccessor3D::ComponentType::UnsignedByte:
        return std::numeric_limits<std::uint8_t>::max();
    case GltfAccessor3D::ComponentType::Short:
        return std::numeric_limits<std::int16_t>::max();
    case GltfAccessor3D::ComponentType::UnsignedShort:
        return std::numeric_limits<std::uint16_t>::max();
    case GltfAccessor3D::ComponentType::UnsignedInt:
        return std::numeric_limits<std::uint32_t>::max();
    case GltfAccessor3D::ComponentType::Float:
        return std::numeric_limits<float>::max();
    case GltfAccessor3D::ComponentType::Double:
        return std::numeric_limits<double>::max();
    }
    return 0.0;
}

const FormatNames3D::ImageSource* FormatNames3D::findImageSource(std::string_view mimeType) noexcept {
    const auto found = std::ranges::find(kImageSources, mimeType, &ImageSource::mimeType);
    return found == kImageSources.end() ? nullptr : &*found;
}

std::string_view FormatNames3D::findImageExtension(std::string_view mimeType) noexcept {
    for (const auto& [type, extension] : kImageExtensions) {
        if (type == mimeType) {
            return extension;
        }
    }

    return {};
}

} // namespace haylen::gltf
